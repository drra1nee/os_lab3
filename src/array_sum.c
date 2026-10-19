#include "array_sum.h"
#include "utils.h"

#include <pthread.h>

// меньше этого на поток создавать поток невыгодно
#define MIN_OPS_PER_THREAD (1u << 17)
// минимум столбцов на поток в columns
#define MIN_COLS_PER_THREAD 2048

typedef struct {
    const int *data;
    size_t k, n;
    long long *res;
    long long *partials;   // буферы потоков для arrays
    size_t id, nthreads;
    strategy_t strategy;
    pthread_barrier_t *barrier;   // для arrays
    int verbose;
    unsigned pause_sec;
} worker_arg_t;

static const char *const strategy_names[] = {"auto", "seq", "columns", "arrays"};

const char *strategy_name(strategy_t s)
{
    return strategy_names[s];
}

int parse_strategy(const char *str, strategy_t *out)
{
    for (size_t i = 0; i < sizeof(strategy_names) / sizeof(strategy_names[0]); i++) {
        if (strcmp(str, strategy_names[i]) == 0) {
            *out = (strategy_t)i;
            return 0;
        }
    }
    return -1;
}

static size_t min_sz(size_t a, size_t b)
{
    return a < b ? a : b;
}

strategy_t plan_strategy(size_t k, size_t n, size_t max_threads,
                         strategy_t requested, size_t *threads)
{
    if (max_threads == 0)
        max_threads = 1;

    switch (requested) {
    case STRAT_SEQ:
        *threads = 1;
        return STRAT_SEQ;
    case STRAT_COLUMNS:
        *threads = min_sz(max_threads, n);
        return STRAT_COLUMNS;
    case STRAT_ARRAYS:
        *threads = min_sz(max_threads, k);
        return STRAT_ARRAYS;
    case STRAT_AUTO:
        break;
    }

    // сколько потоков стоит запускать
    size_t ops = k * n;
    size_t t = min_sz(max_threads, ops / MIN_OPS_PER_THREAD);
    if (t <= 1) {
        *threads = 1;
        return STRAT_SEQ;
    }

    // массивы длинные, делим по столбцам
    if (n >= t * MIN_COLS_PER_THREAD) {
        *threads = t;
        return STRAT_COLUMNS;
    }

    // массивы короткие но их много, делим по массивам
    *threads = min_sz(t, k);
    return STRAT_ARRAYS;
}

// dst += массивы a0..a1 в столбцах c0..c1
static void add_rows(const int *data, size_t n, size_t a0, size_t a1,
                     size_t c0, size_t c1, long long *dst)
{
    for (size_t i = a0; i < a1; i++) {
        const int *row = data + i * n;
        for (size_t j = c0; j < c1; j++)
            dst[j] += row[j];
    }
}

static void *worker(void *p)
{
    worker_arg_t *w = p;
    double t0 = now_sec();
    size_t c0 = w->n * w->id / w->nthreads;
    size_t c1 = w->n * (w->id + 1) / w->nthreads;

    if (w->pause_sec)
        sleep(w->pause_sec);

    if (w->strategy == STRAT_COLUMNS) {
        memset(w->res + c0, 0, (c1 - c0) * sizeof(long long));
        add_rows(w->data, w->n, 0, w->k, c0, c1, w->res);

        if (w->verbose)
            printf("[pid %d tid %d] поток %zu: столбцы [%zu, %zu) по %zu массивам, %.3f мс\n",
                   (int)getpid(), (int)get_tid(), w->id, c0, c1, w->k,
                   (now_sec() - t0) * 1e3);
        return NULL;
    }

    // arrays, шаг 1: свои массивы в свой буфер
    size_t a0 = w->k * w->id / w->nthreads;
    size_t a1 = w->k * (w->id + 1) / w->nthreads;
    long long *part = w->partials + w->id * w->n;

    memset(part, 0, w->n * sizeof(long long));
    add_rows(w->data, w->n, a0, a1, 0, w->n, part);

    if (w->verbose)
        printf("[pid %d tid %d] поток %zu: фаза 1, массивы [%zu, %zu)\n",
               (int)getpid(), (int)get_tid(), w->id, a0, a1);

    // ждем пока все досчитают свои буферы
    int e = pthread_barrier_wait(w->barrier);
    if (e != 0 && e != PTHREAD_BARRIER_SERIAL_THREAD) {
        fprintf(stderr, "pthread_barrier_wait: %s\n", strerror(e));
        exit(EXIT_FAILURE);
    }

    // шаг 2: складываем буферы всех потоков в своих столбцах
    for (size_t j = c0; j < c1; j++) {
        long long s = 0;
        for (size_t t = 0; t < w->nthreads; t++)
            s += w->partials[t * w->n + j];
        w->res[j] = s;
    }

    if (w->verbose)
        printf("[pid %d tid %d] поток %zu: фаза 2, столбцы [%zu, %zu), %.3f мс\n",
               (int)getpid(), (int)get_tid(), w->id, c0, c1, (now_sec() - t0) * 1e3);
    return NULL;
}

static void join_all(pthread_t *tids, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        int rc = pthread_join(tids[i], NULL);
        if (rc != 0)
            fprintf(stderr, "pthread_join: %s\n", strerror(rc));
    }
}

int sum_arrays(const int *data, size_t k, size_t n, long long *res,
               const sum_opts_t *opts, sum_info_t *info)
{
    size_t t;
    strategy_t s = plan_strategy(k, n, opts->max_threads, opts->strategy, &t);

    info->strategy = s;
    info->threads = 0;
    info->proc_threads = -1;

    if (s == STRAT_SEQ) {
        memset(res, 0, n * sizeof(long long));
        add_rows(data, n, 0, k, 0, n, res);
        return 0;
    }

    pthread_t *tids = malloc(t * sizeof(pthread_t));
    worker_arg_t *args = malloc(t * sizeof(worker_arg_t));
    if (tids == NULL || args == NULL) {
        perror("malloc(threads)");
        free(tids);
        free(args);
        return -1;
    }

    long long *partials = NULL;
    pthread_barrier_t barrier;
    if (s == STRAT_ARRAYS) {
        partials = malloc(t * n * sizeof(long long));
        if (partials == NULL) {
            perror("malloc(partials)");
            free(tids);
            free(args);
            return -1;
        }
        int e = pthread_barrier_init(&barrier, NULL, (unsigned)t);
        if (e != 0) {
            fprintf(stderr, "pthread_barrier_init: %s\n", strerror(e));
            free(partials);
            free(tids);
            free(args);
            return -1;
        }
    }

    for (size_t i = 0; i < t; i++) {
        args[i] = (worker_arg_t){
            .data = data, .k = k, .n = n, .res = res, .partials = partials,
            .id = i, .nthreads = t, .strategy = s, .barrier = &barrier,
            .verbose = opts->verbose, .pause_sec = opts->pause_sec,
        };
        int e = pthread_create(&tids[i], NULL, worker, &args[i]);
        if (e != 0) {
            fprintf(stderr, "pthread_create (поток %zu): %s\n", i, strerror(e));
            // запущенные потоки зависнут на барьере, так что просто выходим
            if (s == STRAT_ARRAYS)
                exit(EXIT_FAILURE);
            join_all(tids, i);
            free(tids);
            free(args);
            return -1;
        }
    }

    info->threads = t;
    info->proc_threads = proc_thread_count();
    if (opts->verbose)
        printf("[pid %d tid %d] главный поток: создано %zu рабочих, в /proc/self/status Threads: %d\n",
               (int)getpid(), (int)get_tid(), t, info->proc_threads);

    join_all(tids, t);

    if (s == STRAT_ARRAYS)
        pthread_barrier_destroy(&barrier);
    free(partials);
    free(args);
    free(tids);
    return 0;
}

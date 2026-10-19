#include "bench.h"
#include "utils.h"

#define REPEATS 5

// лучшее время из REPEATS запусков
static int measure(const int *data, size_t k, size_t n, long long *res,
                   const sum_opts_t *o, double *best, sum_info_t *info)
{
    *best = -1.0;
    for (int r = 0; r < REPEATS; r++) {
        double t0 = now_sec();
        if (sum_arrays(data, k, n, res, o, info) != 0)
            return -1;
        double dt = now_sec() - t0;
        if (*best < 0 || dt < *best)
            *best = dt;
    }
    return 0;
}

int run_benchmark(const int *data, size_t k, size_t n, size_t max_threads, strategy_t strategy)
{
    long long *res = malloc(n * sizeof(long long));
    if (res == NULL) {
        perror("malloc(result)");
        return -1;
    }

    // T(1) без потоков, первый прогон для прогрева
    sum_info_t info;
    sum_opts_t o = {.max_threads = 1, .strategy = STRAT_SEQ};
    double t1;
    if (sum_arrays(data, k, n, res, &o, &info) != 0 ||
        measure(data, k, n, res, &o, &t1, &info) != 0) {
        free(res);
        return -1;
    }

    printf("K = %zu, N = %zu, T(1) = %.3f мс\n", k, n, t1 * 1e3);
    printf("%4s  %-8s  %7s  %10s  %6s  %6s\n", "p", "стратегия", "потоков", "время, мс", "S", "E");

    int rc = 0;
    o.strategy = strategy;
    // p = 1, 2, 4, ... и в конце max_threads
    for (size_t p = 1;; p = p * 2 > max_threads ? max_threads : p * 2) {
        o.max_threads = p;
        double tp;
        if (measure(data, k, n, res, &o, &tp, &info) != 0) {
            rc = -1;
            break;
        }
        double s = t1 / tp;
        printf("%4zu  %-8s  %7zu  %10.3f  %6.2f  %6.2f\n",
               p, strategy_name(info.strategy), info.threads, tp * 1e3, s, s / (double)p);
        if (p == max_threads)
            break;
    }

    free(res);
    return rc;
}

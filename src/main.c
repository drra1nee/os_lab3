#include "array_sum.h"
#include "bench.h"
#include "utils.h"

#include <errno.h>
#include <getopt.h>
#include <stdint.h>

#define PRINT_LIMIT 10

static void usage(const char *prog)
{
    fprintf(stderr,
            "Использование: %s -t THREADS [опции]\n"
            "  -t T      максимальное число одновременно работающих потоков(обязателен)\n"
            "  -k K      число массивов (по умолчанию 8)\n"
            "  -n N      длина массивов (по умолчанию 1000000)\n"
            "  -i        ввести K, N и массивы с клавиатуры (или: -i < файл)\n"
            "  -m MODE  стратегия: auto | seq | columns | arrays (по умолчанию auto)\n"
            "  -v        печатать PID/TID и работу каждого потока\n"
            "  -p SEC    пауза SEC секунд в каждом потоке (для ps -T)\n"
            "  -b        режим замеров ускорения и эффективности\n",
            prog);
}

static int parse_size(const char *s, size_t *out)
{
    char *end;
    errno = 0;
    unsigned long long v = strtoull(s, &end, 10);
    if (errno != 0 || *end != '\0' || v == 0 || s[0] == '-' || v > SIZE_MAX)
        return -1;
    *out = (size_t)v;
    return 0;
}

int main(int argc, char **argv)
{
    size_t threads = 0, k = 8, n = 1000000, pause_sec = 0;
    strategy_t strategy = STRAT_AUTO;
    int verbose = 0, bench = 0, input = 0, opt;

    while ((opt = getopt(argc, argv, "t:k:n:im:vp:b")) != -1) {
        int bad = 0;
        switch (opt) {
        case 't': bad = parse_size(optarg, &threads); break;
        case 'k': bad = parse_size(optarg, &k); break;
        case 'n': bad = parse_size(optarg, &n); break;
        case 'i': input = 1; break;
        case 'm': bad = parse_strategy(optarg, &strategy); break;
        case 'v': verbose = 1; break;
        case 'p': bad = parse_size(optarg, &pause_sec); break;
        case 'b': bench = 1; break;
        default: usage(argv[0]); return EXIT_FAILURE;
        }
        if (bad) {
            fprintf(stderr, "Неверное значение ключа -%c: %s\n", opt, optarg);
            usage(argv[0]);
            return EXIT_FAILURE;
        }
    }
    if (threads == 0 || optind != argc) {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    int *data = NULL;
    if (input) {
        if (read_arrays(&data, &k, &n) != 0)
            return EXIT_FAILURE;
    } else {
        if (k > SIZE_MAX / n / sizeof(int)) {
            fprintf(stderr, "K*N слишком велико\n");
            return EXIT_FAILURE;
        }
        data = malloc(k * n * sizeof(int));
        if (data == NULL) {
            perror("malloc(arrays)");
            return EXIT_FAILURE;
        }
        fill_random(data, k, n);
    }

    if (bench) {
        int rc = run_benchmark(data, k, n, threads, strategy);
        free(data);
        return rc == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    long long *res = malloc(n * sizeof(long long));
    long long *ref = malloc(n * sizeof(long long));
    if (res == NULL || ref == NULL) {
        perror("malloc(result)");
        free(ref);
        free(res);
        free(data);
        return EXIT_FAILURE;
    }

    printf("PID %d, K = %zu, N = %zu, лимит потоков = %zu\n", (int)getpid(), k, n, threads);

    int small = k <= PRINT_LIMIT && n <= PRINT_LIMIT;
    if (small) {
        for (size_t i = 0; i < k; i++) {
            printf("массив %zu:", i);
            for (size_t j = 0; j < n; j++)
                printf(" %d", data[i * n + j]);
            printf("\n");
        }
    }

    sum_opts_t opts = {threads, strategy, verbose, (unsigned)pause_sec};
    sum_info_t info;
    double t0 = now_sec();
    if (sum_arrays(data, k, n, res, &opts, &info) != 0) {
        free(ref);
        free(res);
        free(data);
        return EXIT_FAILURE;
    }
    double dt = now_sec() - t0;

    if (info.threads == 0)
        printf("Стратегия: %s (в главном потоке, работы мало), время: %.3f мс\n",
               strategy_name(info.strategy), dt * 1000);
    else
        printf("Стратегия: %s, рабочих потоков: %zu, время: %.3f мс\n",
               strategy_name(info.strategy), info.threads, dt * 1000);
    if (info.proc_threads > 0)
        printf("Потоков в процессе во время работы (/proc/self/status): %d\n", info.proc_threads);

    size_t show = n < PRINT_LIMIT ? n : PRINT_LIMIT;
    if (show == n)
        printf("Результат:");
    else
        printf("Результат (первые %zu):", show);
    for (size_t j = 0; j < show; j++)
        printf(" %lld", res[j]);
    printf("%s\n", n > show ? " ..." : "");

    // всегда сверяем с обычным последовательным сложением
    sum_opts_t seq = {1, STRAT_SEQ, 0, 0};
    sum_info_t si;
    if (sum_arrays(data, k, n, ref, &seq, &si) != 0) {
        free(ref);
        free(res);
        free(data);
        return EXIT_FAILURE;
    }
    if (memcmp(ref, res, n * sizeof(long long)) != 0) {
        fprintf(stderr, "Проверка: результат НЕ совпадает с последовательным\n");
        free(ref);
        free(res);
        free(data);
        return EXIT_FAILURE;
    }
    printf("Проверка: совпадает с последовательным сложением\n");

    free(ref);
    free(res);
    free(data);
    return EXIT_SUCCESS;
}

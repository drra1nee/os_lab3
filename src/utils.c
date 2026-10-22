#define _GNU_SOURCE
#include "utils.h"

#include <stdint.h>
#include <sys/syscall.h>
#include <time.h>

pid_t get_tid(void) {
    return (pid_t)syscall(SYS_gettid);
}

double now_sec(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

int proc_thread_count(void) {
    FILE *f = fopen("/proc/self/status", "r");
    if (f == NULL) {
        perror("fopen(/proc/self/status)");
        return -1;
    }

    char line[256];
    int threads = -1;
    while (fgets(line, sizeof(line), f) != NULL) {
        if (sscanf(line, "Threads: %d", &threads) == 1)
            break;
    }
    if (fclose(f) != 0)
        perror("fclose");
    return threads;
}

int *alloc_arrays(size_t k, size_t n) {
    if (k > SIZE_MAX / n / sizeof(int)) {
        fprintf(stderr, "K*N слишком велико\n");
        return NULL;
    }
    int *a = malloc(k * n * sizeof(int));
    if (a == NULL)
        perror("malloc(arrays)");
    return a;
}

void fill_random(int *data, size_t k, size_t n) {
    // числа от -99 до 99, чтобы маленький пример было легко проверить
    for (size_t i = 0; i < k * n; i++)
        data[i] = rand() % 199 - 99;
}

int read_arrays(int **data, size_t *k, size_t *n) {
    if (scanf("%zu %zu", k, n) != 2 || *k == 0 || *n == 0) {
        fprintf(stderr, "Сначала нужно ввести K и N (оба больше 0)\n");
        return -1;
    }
    int *a = alloc_arrays(*k, *n);
    if (a == NULL)
        return -1;
    for (size_t i = 0; i < *k * *n; i++) {
        if (scanf("%d", &a[i]) != 1) {
            fprintf(stderr, "Не удалось прочитать число %zu в массиве %zu\n", i % *n, i / *n);
            free(a);
            return -1;
        }
    }
    *data = a;
    return 0;
}

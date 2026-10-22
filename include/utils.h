#ifndef UTILS_H
#define UTILS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

pid_t get_tid(void);

double now_sec(void);

// число потоков процесса из /proc/self/status
int proc_thread_count(void);

// массивы лежат подряд, i-й начинается с data + i * N
// выделяет память под K массивов длины N, NULL при ошибке
int *alloc_arrays(size_t k, size_t n);

void fill_random(int *data, size_t k, size_t n);

// читает с клавиатуры K и N, потом K*N чисел
int read_arrays(int **data, size_t *k, size_t *n);

#endif

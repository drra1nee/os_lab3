#ifndef BENCH_H
#define BENCH_H

#include <stddef.h>

#include "array_sum.h"

// ускорение S = T(1) / T(p) и эффективность E = S / p
int run_benchmark(const int *data, size_t k, size_t n, size_t max_threads, strategy_t strategy);

#endif

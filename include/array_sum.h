#ifndef ARRAY_SUM_H
#define ARRAY_SUM_H

#include <stddef.h>

// seq      мало работы, считаем в главном потоке
// columns  у каждого потока свои столбцы
// arrays   у каждого потока свои массивы, потом складываем их суммы
// auto     выбираем по K и N
typedef enum {
    STRAT_AUTO,
    STRAT_SEQ,
    STRAT_COLUMNS,
    STRAT_ARRAYS
} strategy_t;

typedef struct {
    size_t max_threads;   // из ключа -t
    strategy_t strategy;
    int verbose;          // печатать pid/tid каждого потока
    unsigned pause_sec;   // пауза в потоках, чтобы успеть глянуть ps
} sum_opts_t;

typedef struct {
    strategy_t strategy;  // какая стратегия в итоге выбрана
    size_t threads;       // сколько потоков создали
    int proc_threads;     // Threads из /proc/self/status
} sum_info_t;

const char *strategy_name(strategy_t s);
int parse_strategy(const char *str, strategy_t *out);

// выбирает стратегию и число потоков
strategy_t plan_strategy(size_t k, size_t n, size_t max_threads,
                         strategy_t requested, size_t *threads);

// 0 если все ок, -1 если ошибка
int sum_arrays(const int *data, size_t k, size_t n, long long *res,
               const sum_opts_t *opts, sum_info_t *info);

#endif

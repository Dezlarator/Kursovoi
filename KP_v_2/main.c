/**
 * @file process.h
 * @brief Константы, типы и функции расчёта Q(X), контроля допуска и обработки данных.
 */
#ifndef PROCESS_H
#define PROCESS_H

#include <string.h>

/* Границы участков функции Q(X) и её коэффициенты */
#define X_LOW 140.0
#define X_HIGH 180.0
#define COEF_QUAD 18.0
#define OFFSET_QUAD 8.0
#define COEF_SQRT 2.0
#define OFFSET_SQRT 42.0
#define COEF_LIN 3.0
#define OFFSET_LIN 60.0

/* Настройки по умолчанию */
#define DEFAULT_Q0 50.0
#define DEFAULT_TOLERANCE 5.0
#define DEFAULT_WINDOW 5
#define DEFAULT_FILENAME "test_data.txt"

/* Ограничения и служебные значения */
#define MAX_NAME 256            /* размер буфера имени файла */
#define MAX_WINDOW 100          /* наибольший размер окна FIFO */
#define PERCENT 100.0
#define STDIN_NAME "-"          /* имя источника "стандартный ввод" */

/* Источник данных - стандартный ввод, а не файл */
#define IS_STDIN(name) (strcmp((name), STDIN_NAME) == 0)

/* Состояние контролируемого параметра */
typedef enum {
    STATE_DEVIATION = 0,
    STATE_NORM = 1
} State;

/* Настройки контроля */
typedef struct {
    double q0;
    double tolerance;
    int window_size;
    char filename[MAX_NAME];
} Config;

/* Скользящее окно FIFO на кольцевом буфере */
typedef struct {
    double data[MAX_WINDOW];
    int head;
    int count;
} Window;

/* Статистика по окну. Интервал попадания в норму совпадает с допуском:
   [q0 - tolerance; q0 + tolerance] */
typedef struct {
    double average;
    double percentage;
    int in_range;
    int count;
} Statistics;

/* Настройки */
void init_config(Config* cfg);

/* Расчёт и контроль */
double calc_quality(double x);
double calc_deviation(double q, double q0, double tolerance);
State control_state(double q, double q0, double tolerance);
void add_to_window(Window* window, int window_size, double q);
Statistics calc_statistics(const Window* window, double q0, double tolerance);

/* Вывод и обработка источника данных */
void print_result(double x, double q, const Config* cfg);
int process_source(const Config* cfg);
int append_measurement(const Config* cfg, double x);

#endif /* PROCESS_H */

/**
 * @file process.c
 * @brief Расчёт Q(X), контроль допуска, окно FIFO, чтение данных и запись в файл.
 */
#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS /* только для MSVC: fopen/fscanf помечены как небезопасные */
#endif

#include <math.h>
#include <stdio.h>

#include "process.h"

/* Настройки по умолчанию. */
void init_config(Config* cfg) {
    cfg->q0 = DEFAULT_Q0;
    cfg->tolerance = DEFAULT_TOLERANCE;
    cfg->window_size = DEFAULT_WINDOW;
    snprintf(cfg->filename, sizeof(cfg->filename), "%s", DEFAULT_FILENAME);
}

/* Показатель качества Q(X): три участка по скорости перемешивания X. */
double calc_quality(double x) {
    if (x < X_LOW) {
        return (x - X_LOW) * (x - X_LOW) / COEF_QUAD + OFFSET_QUAD;
    }
    else if (x <= X_HIGH) {
        return COEF_SQRT * sqrt(x - X_LOW) + OFFSET_SQRT;
    }
    else {
        return COEF_LIN * (x - X_HIGH) + OFFSET_LIN;
    }
}

/* Выход Q за допуск [q0 - tolerance; q0 + tolerance]:
   0 - в допуске, > 0 - выше верхней границы, < 0 - ниже нижней. */
double calc_deviation(double q, double q0, double tolerance) {
    if (q > q0 + tolerance) {
        return q - (q0 + tolerance);
    }
    if (q < q0 - tolerance) {
        return q - (q0 - tolerance);
    }
    return 0.0;
}

/* Состояние: норма, если Q в допуске (calc_deviation вернула 0). */
State control_state(double q, double q0, double tolerance) {
    return calc_deviation(q, q0, tolerance) == 0.0 ? STATE_NORM : STATE_DEVIATION;
}

/* Окно FIFO (кольцевой буфер): пока окно не полное - дописываем в конец,
   потом новое значение заменяет самое старое. */
void add_to_window(Window* window, int window_size, double q) {
    if (window->count < window_size) {
        window->data[window->count] = q;
        window->count++;
    }
    else {
        window->data[window->head] = q;
        window->head = (window->head + 1) % window_size;
    }
}

/* Статистика по окну: среднее Q и доля значений, попавших в допуск
   [q0 - tolerance; q0 + tolerance]. */
Statistics calc_statistics(const Window* window, double q0, double tolerance) {
    Statistics stats = { 0.0, 0.0, 0, 0 };
    double sum = 0.0;
    int i = 0;

    if (window->count <= 0) {
        return stats;
    }
    for (i = 0; i < window->count; i++) {
        sum += window->data[i];
        if (control_state(window->data[i], q0, tolerance) == STATE_NORM) {
            stats.in_range++;
        }
    }
    stats.count = window->count;
    stats.average = sum / window->count;
    stats.percentage = PERCENT * stats.in_range / window->count;
    return stats;
}

/* Строка таблицы: X, Q(X) и состояние (норма или отклонение). */
void print_result(double x, double q, const Config* cfg) {
    double deviation = calc_deviation(q, cfg->q0, cfg->tolerance);

    if (control_state(q, cfg->q0, cfg->tolerance) == STATE_NORM) {
        printf("%-10.2f | %-10.4f | НОРМА\n", x, q);
    }
    else {
        printf("%-10.2f | %-10.4f | ОТКЛОНЕНИЕ: %s допуска на %.4f\n", x, q,
            deviation > 0.0 ? "выше" : "ниже", fabs(deviation));
    }
}

/* Читает значения X из файла (или stdin, если имя "-"), для каждого считает
   Q(X) и печатает строку таблицы, в конце печатает статистику по окну.
   Возвращает 0 или -1, если файл не открылся. */
int process_source(const Config* cfg) {
    FILE* file = stdin;
    Window window = { {0.0}, 0, 0 };
    int read_count = 0;
    double x = 0.0;
    double q = 0.0;
    Statistics stats;
    int total_records = 0;
    int bad_records = 0;

    if (!IS_STDIN(cfg->filename)) {
        file = fopen(cfg->filename, "r");
        if (file == NULL) {
            fprintf(stderr, "ОШИБКА: не удалось открыть файл '%s'. "
                "Проверьте имя и наличие файла в рабочей папке программы "
                "или укажите полный путь.\n", cfg->filename);
            return -1;
        }
    }

    printf("\n--- Начало обработки: %s ---\n",
        IS_STDIN(cfg->filename) ? "стандартный ввод (stdin)" : cfg->filename);
    printf("Допустимый диапазон Q: [%.2f; %.2f]\n",
        cfg->q0 - cfg->tolerance, cfg->q0 + cfg->tolerance);
    printf("%-10s | %-10s | %s\n", "X", "Q(X)", "СТАТУС");
    printf("----------------------------------------\n");

    read_count = fscanf(file, "%lf", &x);
    while (read_count != EOF) {
        if (read_count != 1 || !isfinite(x)) {
            bad_records++;
            if (read_count != 1) {
                (void)fscanf(file, "%*s"); /* пропуск нечислового слова */
            }
        }
        else {
            total_records++;
            q = calc_quality(x);
            add_to_window(&window, cfg->window_size, q);
            print_result(x, q, cfg);
        }
        read_count = fscanf(file, "%lf", &x);
    }

    if (file != stdin) {
        fclose(file);
    }

    printf("----------------------------------------\n");
    if (total_records == 0 && bad_records == 0) {
        printf("Данные отсутствуют (источник пуст).\n");
        return 0;
    }
    printf("Всего обработано записей: %d\n", total_records);
    if (bad_records > 0) {
        fprintf(stderr, "ПРЕДУПРЕЖДЕНИЕ: пропущено некорректных записей: %d\n", bad_records);
    }

    if (window.count > 0) {
        stats = calc_statistics(&window, cfg->q0, cfg->tolerance);
        printf("\n--- СТАТИСТИКА (скользящее окно: %d из %d) ---\n",
            stats.count, cfg->window_size);
        printf("Среднее значение Q: %.4f\n", stats.average);
        printf("Попаданий в норму: %d из %d (%.2f%%)\n",
            stats.in_range, stats.count, stats.percentage);
    }
    return 0;
}

/* Дописывает X в конец файла. Пробел перед числом не даёт ему склеиться
   с последним значением, если в файле нет перевода строки в конце. */
int append_measurement(const Config* cfg, double x) {
    FILE* file = NULL;

    if (IS_STDIN(cfg->filename)) {
        return -1;
    }
    file = fopen(cfg->filename, "a");
    if (file == NULL) {
        return -1;
    }
    fprintf(file, " %.10g\n", x);
    fclose(file);
    return 0;
}

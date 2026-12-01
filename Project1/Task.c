#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <locale.h>
#include <math.h>
#define X_LOW 140.0
#define X_HIGH 180.0
#define COEF_QUAD 18.0
#define OFFSET_QUAD 8.0
#define COEF_SQRT 2.0
#define OFFSET_SQRT 42.0
#define COEF_LIN 3.0
#define OFFSET_LIN 60.0
#define DEFAULT_Q0 50.0
#define DEFAULT_TOLERANCE 5.0
#define DEFAULT_WINDOW 5
#define DEFAULT_FILENAME "test_data.txt"
#define MAX_LINE_LEN 256
#define MAX_WINDOW 100
#define PERCENT 100.0
#define MENU_PROCESS 1
#define MENU_SETTINGS 2
#define MENU_EXIT 3

typedef enum {
    STATE_DEVIATION = 0,
    STATE_NORM = 1
} State;

typedef enum {
    READ_OK,
    READ_BAD,
    READ_END
} ReadStatus;

typedef struct {
    double q0;
    double tolerance;
    int window_size;
    char filename[MAX_LINE_LEN];
} Config;

typedef struct {
    double average;
    double percentage;
    int in_range;
    int count;
} Statistics;
int read_line(FILE* stream, char line[], int size);
int parse_double(const char* text, double* value);
int parse_int(const char* text, int* value);
ReadStatus read_measurement(FILE* file, double* x);
void init_config(Config* cfg);
double calc_quality(double x);
State control_state(double q, double q0, double tolerance);
void add_to_window(double window[], int* count, int window_size, double q);
Statistics calc_statistics(const double window[], int count, double q0, double tolerance);
void print_greeting(void);
void print_menu(void);
void print_settings(const Config* cfg);
void print_table_header(const Config* cfg);
void print_result(double x, double q, State state);
void print_summary(int total_records, int bad_records);
void print_statistics(const Statistics* stats, int window_size);

int main(void) {
    Config cfg;
    Statistics stats;
    FILE* file = NULL;
    ReadStatus read_status = READ_END;
    State state = STATE_DEVIATION;
    char input[MAX_LINE_LEN];
    double window[MAX_WINDOW];
    double x = 0.0;
    double q = 0.0;
    double new_value = 0.0;
    int new_window = 0;
    int choice = 0;
    int length = 0;
    int win_count = 0;
    int total_records = 0;
    int bad_records = 0;

    setlocale(LC_ALL, "rus");
    setlocale(LC_NUMERIC, "C");

    init_config(&cfg);
    print_greeting();

    do {
        print_menu();
        printf("Выберите действие (%d-%d): ", MENU_PROCESS, MENU_EXIT);
        length = read_line(stdin, input, sizeof(input));
        if (length < 0) {
            printf("\nВвод завершён. Работа программы окончена.\n");
            break;
        }
        if (!parse_int(input, &choice)) {
            printf("Некорректный ввод. Попробуйте снова.\n");
            choice = 0;
            continue;
        }

        switch (choice) {
        case MENU_PROCESS:
            file = fopen(cfg.filename, "r");
            if (file == NULL) {
                printf("ОШИБКА: не удалось открыть файл '%s'. "
                    "Проверьте имя и наличие файла.\n", cfg.filename);
                break;
            }
            win_count = 0;
            total_records = 0;
            bad_records = 0;
            print_table_header(&cfg);

            while ((read_status = read_measurement(file, &x)) != READ_END) {
                if (read_status == READ_BAD) {
                    bad_records++;
                    continue;
                }
                total_records++;
                q = calc_quality(x);
                state = control_state(q, cfg.q0, cfg.tolerance);
                add_to_window(window, &win_count, cfg.window_size, q);
                print_result(x, q, state);
            }

            if (ferror(file)) {
                printf("ОШИБКА: сбой при чтении файла.\n");
            }
            fclose(file);

            print_summary(total_records, bad_records);
            if (win_count > 0) {
                stats = calc_statistics(window, win_count, cfg.q0, cfg.tolerance);
                print_statistics(&stats, cfg.window_size);
            }
            break;

        case MENU_SETTINGS:
            print_settings(&cfg);
            printf("\nВведите новое Q0 (Enter - оставить %.2f): ", cfg.q0);
            if (read_line(stdin, input, sizeof(input)) > 0) {
                if (parse_double(input, &new_value)) {
                    cfg.q0 = new_value;
                }
                else {
                    printf("Некорректное число, Q0 не изменено.\n");
                }
            }

            printf("Введите новый допуск (Enter - оставить %.2f): ", cfg.tolerance);
            if (read_line(stdin, input, sizeof(input)) > 0) {
                if (parse_double(input, &new_value) && new_value >= 0.0) {
                    cfg.tolerance = new_value;
                }
                else {
                    printf("Допуск должен быть неотрицательным числом, значение не изменено.\n");
                }
            }

            printf("Введите размер окна FIFO (1-%d, Enter - оставить %d): ",
                MAX_WINDOW, cfg.window_size);
            if (read_line(stdin, input, sizeof(input)) > 0) {
                if (parse_int(input, &new_window)
                    && new_window > 0 && new_window <= MAX_WINDOW) {
                    cfg.window_size = new_window;
                }
                else {
                    printf("Недопустимый размер окна, значение не изменено.\n");
                }
            }

            printf("Введите имя файла (Enter - оставить %s): ", cfg.filename);
            if (read_line(stdin, input, sizeof(input)) > 0) {
                strcpy(cfg.filename, input);
            }
            printf("Настройки сохранены.\n");
            break;

        case MENU_EXIT:
            printf("Завершение работы программы.\n");
            break;

        default:
            printf("Неверный выбор. Введите число от %d до %d.\n",
                MENU_PROCESS, MENU_EXIT);
            break;
        }
    } while (choice != MENU_EXIT);

    return 0;
}

int read_line(FILE* stream, char line[], int size) {
    int symbol = 0;
    int length = 0;
    int truncated = 0;

    if (fgets(line, size, stream) == NULL) {
        line[0] = '\0';
        return -1;
    }

    length = (int)strcspn(line, "\n");
    if (line[length] != '\n') {
        while ((symbol = fgetc(stream)) != '\n' && symbol != EOF) {
            truncated = 1;
        }
    }
    line[length] = '\0';

    return truncated ? size : length;
}
int parse_double(const char* text, double* value) {
    char* end = NULL;
    double result = strtod(text, &end);

    if (end == text) {
        return 0;
    }
    while (isspace((unsigned char)*end)) {
        end++;
    }
    if (*end != '\0' || !isfinite(result)) {
        return 0;
    }
    *value = result;
    return 1;
}
int parse_int(const char* text, int* value) {
    int result = 0;
    char extra = '\0';

    if (sscanf(text, "%d %c", &result, &extra) != 1) {
        return 0;
    }
    *value = result;
    return 1;
}
ReadStatus read_measurement(FILE* file, double* x) {
    char line[MAX_LINE_LEN];
    int length = 0;

    while ((length = read_line(file, line, sizeof(line))) >= 0) {
        if (length >= MAX_LINE_LEN) {
            return READ_BAD;
        }
        if (line[strspn(line, " \t\r")] != '\0') {
            return parse_double(line, x) ? READ_OK : READ_BAD;
        }
    }
    return READ_END;
}

void init_config(Config* cfg) {
    cfg->q0 = DEFAULT_Q0;
    cfg->tolerance = DEFAULT_TOLERANCE;
    cfg->window_size = DEFAULT_WINDOW;
    strcpy(cfg->filename, DEFAULT_FILENAME);
}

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

State control_state(double q, double q0, double tolerance) {
    double lower_bound = q0 - tolerance;
    double upper_bound = q0 + tolerance;

    return (q >= lower_bound && q <= upper_bound) ? STATE_NORM : STATE_DEVIATION;
}

void add_to_window(double window[], int* count, int window_size, double q) {
    int i = 0;

    if (*count < window_size) {
        window[*count] = q;
        (*count)++;
    }
    else {
        for (i = 0; i < window_size - 1; i++) {
            window[i] = window[i + 1];
        }
        window[window_size - 1] = q;
    }
}

Statistics calc_statistics(const double window[], int count, double q0, double tolerance) {
    Statistics stats = { 0.0, 0.0, 0, 0 };
    double sum = 0.0;
    int i = 0;

    if (count <= 0) {
        return stats;
    }
    for (i = 0; i < count; i++) {
        sum += window[i];
        if (control_state(window[i], q0, tolerance) == STATE_NORM) {
            stats.in_range++;
        }
    }
    stats.count = count;
    stats.average = sum / count;
    stats.percentage = PERCENT * stats.in_range / count;

    return stats;
}

void print_greeting(void) {
    printf("Программа мониторинга скорости перемешивания в реакторе.\n");
    printf("Читает значения X из файла, вычисляет показатель качества Q(X),\n");
    printf("контролирует попадание Q в допуск и считает статистику по окну.\n");
}

void print_menu(void) {
    printf("\n=== МЕНЮ МОНИТОРИНГА РЕАКТОРА ===\n");
    printf("%d. Обработать файл измерений\n", MENU_PROCESS);
    printf("%d. Изменить настройки (Q0, допуск, окно, файл)\n", MENU_SETTINGS);
    printf("%d. Выход\n", MENU_EXIT);
    printf("==================================\n");
}

void print_settings(const Config* cfg) {
    printf("\n--- Настройки ---\n");
    printf("Текущее Q0: %.2f\n", cfg->q0);
    printf("Текущий допуск: +/- %.2f\n", cfg->tolerance);
    printf("Текущий размер окна FIFO: %d\n", cfg->window_size);
    printf("Текущий файл: %s\n", cfg->filename);
}

void print_table_header(const Config* cfg) {
    printf("\n--- Начало обработки файла: %s ---\n", cfg->filename);
    printf("Допустимый диапазон Q: [%.2f; %.2f]\n",
        cfg->q0 - cfg->tolerance, cfg->q0 + cfg->tolerance);
    printf("%-10s | %-10s | %-10s\n", "X", "Q(X)", "СТАТУС");
    printf("----------------------------------------\n");
}

void print_result(double x, double q, State state) {
    printf("%-10.2f | %-10.4f | %s\n", x, q,
        state == STATE_NORM ? "НОРМА" : "ОТКЛОНЕНИЕ");
}

void print_summary(int total_records, int bad_records) {
    printf("----------------------------------------\n");
    if (total_records == 0 && bad_records == 0) {
        printf("Файл пуст.\n");
        return;
    }
    printf("Всего обработано записей: %d\n", total_records);
    if (bad_records > 0) {
        printf("ПРОПУЩЕНО некорректных строк: %d\n", bad_records);
    }
}

void print_statistics(const Statistics* stats, int window_size) {
    printf("\n--- СТАТИСТИКА (скользящее окно: %d из %d) ---\n",
        stats->count, window_size);
    printf("Среднее значение Q: %.4f\n", stats->average);
    printf("Попаданий в норму: %d из %d (%.2f%%)\n",
        stats->in_range, stats->count, stats->percentage);
}

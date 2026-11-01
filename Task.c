#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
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

int read_temperature(double* x);
double calc_quality(double x);
int control_state(double q);
void print_result(double x, double q, int status);

int main(void) {
    setlocale(LC_ALL, "rus");

    double x = 0.0;
    double q_val = 0.0;
    int status = 0;

    printf("Программа мониторинга скорости перемешивания в реакторе.\n");
    printf("Вычисляет показатель качества Q по значению параметра X.\n\n");

    if (read_temperature(&x) != 0) {
        printf("Ошибка ввода данных. Завершение работы.\n");
        return 1;
    }

    q_val = calc_quality(x);
    status = control_state(q_val);
    print_result(x, q_val, status);

    return 0;
}

int read_temperature(double* x) {
    printf("Введите X: ");
    if (scanf("%lf", x) != 1) {
        return -1;
    }
    return 0;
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

int control_state(double q) {
    double q0 = 50.0;
    double tolerance = q0 * 0.10;
    double lower_bound = q0 - tolerance;
    double upper_bound = q0 + tolerance;

    printf("Допустимый диапазон: [%.2lf; %.2lf]\n", lower_bound, upper_bound);

    if (q >= lower_bound && q <= upper_bound) {
        return 1;
    }
    else {
        return 0;
    }
}

void print_result(double x, double q, int status) {
    printf("Q(%.2lf) = %.4lf\n", x, q);
    if (status == 1) {
        printf("Состояние: Норма\n");
    }
    else {
        printf("Состояние: Отклонение\n");
    }
}
/* Лошко И. С., бТИИ-261. Вариант 35. Архив событий. */
/* Чтение сообщений, проверка регламента и вывод отчёта. */
#include <stdio.h>
#include "event.h"

void print_period(int number, int by_time, int by_fill,
                  int count, int saved, Event best);

/* Обрабатывает input.txt. Возвращает 0 при успехе и 1 при ошибке. */
int main(void)
{
    FILE *ptr_in, *ptr_out;
    Event buffer[MAX_EVENTS], event, best;
    int count = 0;     /* занято мест в буфере */
    int number = 0;    /* номер строки файла */
    int invalid = 0, received = 0;
    int before = 0;    /* всего записей до фильтрации */
    int written = 0, periods = 0, error = 0;
    int status, by_time, by_fill, saved, ch;

    ptr_in = fopen("input.txt", "rb");
    if (ptr_in == NULL) {
        fprintf(stderr, "Не удалось открыть input.txt для чтения.\n");
        return 1;
    }

    /* Архив с прежними записями не перезаписывается. */
    ptr_out = fopen("archive.txt", "r");
    if (ptr_out != NULL) {
        ch = fgetc(ptr_out);
        fclose(ptr_out);
        if (ch != EOF) {
            fprintf(stderr, "Нужен новый или пустой archive.txt.\n");
            fprintf(stderr, "Сохраните прежний архив под другим именем.\n");
            fclose(ptr_in);
            return 1;
        }
    }
    ptr_out = fopen("archive.txt", "w");
    if (ptr_out == NULL) {
        fprintf(stderr, "Не удалось открыть archive.txt.\n");
        fclose(ptr_in);
        return 1;
    }
    printf("Архив событий инфраструктуры. Вариант 35: ");
    printf("сервис аутентификации\n");
    printf("Регламент: %d мин ИЛИ заполнение %d%% (буфер %d записей)\n\n",
           INTERVAL, FILL_PERCENT, MAX_EVENTS);

    do {
        status = read_event(ptr_in, &event);
        if (status != END_INPUT) {
            number++;
        }
        if (status == EMPTY_LINE)
            continue;
        if (status == BAD_LINE) {
            invalid++;
            fprintf(stderr, "Строка %d: некорректное сообщение, "
                    "пропущено\n", number);
            continue;
        }
        if (status == GOOD_LINE) {
            if (count >= MAX_EVENTS) {
                fprintf(stderr, "Буфер заполнен.\n");
                error = 1;
                break;
            }
            buffer[count] = event;
            count++;
            received++;
        }

        /* Последнюю неполную группу тоже нужно сохранить. */
        by_time = time_span(buffer, count) >= INTERVAL;
        by_fill = count * 100 >= MAX_EVENTS * FILL_PERCENT;
        if (count > 0 && (by_time || by_fill || status == END_INPUT)) {
            saved = archive_period(ptr_out, buffer, count, &best);
            if (saved < 0) {
                fprintf(stderr, "Ошибка записи в archive.txt.\n");
                error = 1;
                break;
            }
            before += count;
            written += saved;
            periods++;
            print_period(periods, by_time, by_fill, count, saved, best);
            count = 0;
        }
    } while (status != END_INPUT);

    if (fclose(ptr_in) != 0)
        error = 1;
    if (fclose(ptr_out) != 0)
        error = 1;
    if (error) {
        fprintf(stderr, "Работа прервана. Архив может быть неполным.\n");
        return 1;
    }

    printf("=== Итого ===\n");
    printf("Получено сообщений:           %d\n", received);
    printf("Некорректных строк:           %d\n", invalid);
    printf("Записей до фильтрации:        %d\n", before);
    printf("Отброшено как дубликаты:      %d\n", before - written);
    printf("Записано в архив:             %d\n", written);
    printf("Архивных периодов:            %d\n", periods);
    return 0;
}

/* Для периода number выводит причины, размеры до и после
   фильтрации и запись best с наибольшим числом запросов. */
void print_period(int number, int by_time, int by_fill,
                  int count, int saved, Event best)
{
    printf("--- Период %d (", number);
    if (by_time)
        printf("прошло %d мин", INTERVAL);
    if (by_time && by_fill)
        printf(" и ");
    if (by_fill)
        printf("заполнение %d%%", FILL_PERCENT);
    if (!by_time && !by_fill)
        printf("конец данных");
    printf(") ---\n");
    printf("Записей до фильтрации: %d\n", count);
    printf("Удалено дубликатов:    %d\n", count - saved);
    printf("Записано в архив:      %d\n", saved);
    printf("Максимум requests:     %02d:%02d %02d %d %d\n\n",
           best.h, best.m, best.node, best.requests, best.failures);
}

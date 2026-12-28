/* Лошко И. С., бТИИ-261. Вариант 35. Архив событий. */
/* Проверка строк и обработка одного архивного периода. */
#include "event.h"

/* Читает строку из ptr_in и возвращает её статус.
   Заполняет ptr_event только при успехе. */
int read_event(FILE *ptr_in, Event *ptr_event)
{
    char line[MAX_LINE + 2];
    int ch, len = 0, bad = 0;

    ch = fgetc(ptr_in);
    if (ch == EOF)
        return END_INPUT;
    while (ch != '\n' && ch != EOF) {
        if (len < MAX_LINE + 1 && ch != '\0')
            line[len++] = (char)ch;
        else
            bad = 1;
        ch = fgetc(ptr_in);
    }

    /* Учитываем окончания строк и в Windows, и в Linux. */
    if (len > 0 && line[len - 1] == '\r')
        len--;
    if (bad || len > MAX_LINE)
        return BAD_LINE;
    line[len] = '\0';
    return parse_event(line, ptr_event);
}

/* Проверяет строку line. Возвращает статус строки и при успехе
   записывает пять чисел в структуру по адресу ptr_event. */
int parse_event(char line[], Event *ptr_event)
{
    int h, m, node, requests, failures;
    int i, digits = 0, empty = 1;
    char extra;

    for (i = 0; line[i] != '\0'; i++) {
        if (line[i] >= '0' && line[i] <= '9') {
            empty = 0;
            digits++;
            /* Любое число из 9 цифр помещается в int. */
            if (digits > MAX_DIGITS)
                return BAD_LINE;
        } else {
            if (line[i] == ':') {
                if (line[i + 1] < '0' || line[i + 1] > '9')
                    return BAD_LINE;
            } else if (line[i] != ' ' && line[i] != '\t') {
                return BAD_LINE;
            }
            digits = 0;
        }
    }
    if (empty)
        return EMPTY_LINE;

    /* Шестое поле обнаруживает лишний текст после пяти чисел. */
    if (sscanf(line, "%d:%d %d %d %d %c",
               &h, &m, &node, &requests, &failures, &extra) != 5)
        return BAD_LINE;
    if (h >= HOURS_PER_DAY || m >= HOUR || failures > requests)
        return BAD_LINE;

    ptr_event->h = h;
    ptr_event->m = m;
    ptr_event->node = node;
    ptr_event->requests = requests;
    ptr_event->failures = failures;
    return GOOD_LINE;
}

/* Возвращает время event в минутах. Если метка отстаёт от first
   более чем на 12 ч, относим её к следующим суткам. */
int event_time(Event event, Event first)
{
    int time = event.h * HOUR + event.m;
    int start = first.h * HOUR + first.m;

    if (start - time > DAY / 2)
        time += DAY;
    return time;
}

/* Возвращает разность крайних меток среди count записей buffer.
   Порядок их поступления может отличаться от хронологического. */
int time_span(Event buffer[], int count)
{
    int i, time, low, high;

    if (count <= 0)
        return 0;
    low = high = event_time(buffer[0], buffer[0]);
    for (i = 1; i < count; i++) {
        time = event_time(buffer[i], buffer[0]);
        if (time < low)
            low = time;
        if (time > high)
            high = time;
    }
    return high - low;
}

/* Из count записей buffer переносит в work первую запись каждой
   пары «узел, число запросов». Возвращает число таких записей. */
int filter_duplicates(Event buffer[], int count, Event work[])
{
    int i, j, size = 0;

    for (i = 0; i < count; i++) {
        for (j = 0; j < size; j++) {
            if (buffer[i].node == work[j].node &&
                buffer[i].requests == work[j].requests)
                break;
        }
        if (j == size) {
            work[size] = buffer[i];
            size++;
        }
    }
    return size;
}

/* Упорядочивает size записей в work по времени.
   При равенстве меток сохраняет порядок поступления. */
void sort_events(Event work[], int size)
{
    int i, j;
    Event first, temp;

    if (size < 2)
        return;
    first = work[0];
    for (i = 1; i < size; i++) {
        for (j = 0; j < size - i; j++) {
            if (event_time(work[j], first) >
                event_time(work[j + 1], first)) {
                temp = work[j];
                work[j] = work[j + 1];
                work[j + 1] = temp;
            }
        }
    }
}

/* Среди size записей work находит первый максимум requests.
   Возвращает его индекс или -1 для пустого массива. */
int find_max(Event work[], int size)
{
    int i, best = 0;

    if (size <= 0)
        return -1;
    for (i = 1; i < size; i++) {
        if (work[i].requests > work[best].requests)
            best = i;
    }
    return best;
}

/* Обрабатывает count записей buffer и пишет результат в ptr_out.
   Возвращает число записанных строк или -1 при ошибке.
   Для непустой группы сохраняет запись с максимумом в ptr_best. */
int archive_period(FILE *ptr_out, Event buffer[], int count, Event *ptr_best)
{
    Event work[MAX_EVENTS];
    int i, size, index;

    if (count < 0 || count > MAX_EVENTS)
        return -1;
    if (count == 0)
        return 0;
    size = filter_duplicates(buffer, count, work);
    sort_events(work, size);
    index = find_max(work, size);
    if (index < 0)
        return -1;
    *ptr_best = work[index];

    for (i = 0; i < size; i++) {
        if (fprintf(ptr_out, "%02d:%02d %02d %d %d\n",
                    work[i].h, work[i].m, work[i].node,
                    work[i].requests, work[i].failures) < 0)
            return -1;
    }
    return size;
}

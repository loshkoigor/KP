/* Архив событий инфраструктуры. Вариант 35: сервис аутентификации. */

#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#ifndef MAX_EVENTS
#define MAX_EVENTS 10
#endif
#define ARCHIVE_INTERVAL_MIN 30
#define HOURS_PER_DAY 24
#define MINUTES_PER_HOUR 60
#define FILL_PERCENT 80
#define LINE_SIZE 128
#define DEFAULT_ARCHIVE "archive.txt"

#define ARCHIVE_BY_TIME 1
#define ARCHIVE_BY_FILL 2

#define READ_OK 1
#define READ_EOF 0
#define READ_INVALID (-1)
#define READ_ERROR (-2)

typedef struct {
    int h;
    int m;
    int node;
    int requests;
    int failures;
} Event;

typedef struct {
    int received;
    int invalid;
    int beforeFilter;
    int duplicates;
    int written;
    int periods;
} Stats;

int sameFile(FILE *in, const char *outName);
int parseEvent(const char *line, Event *ev);
int readEvent(FILE *in, Event *ev, int *lineNo);
int toMinutes(const Event *ev);
int bufferSpanMinutes(const Event *buf, int count);
int shouldArchive(const Event *buf, int count, int maxEvents);
int addEvent(Event *buf, int *count, int maxEvents, const Event *ev);
int isDuplicate(const Event *a, const Event *b);
int filterDuplicates(const Event *src, int n, Event *dst);
int compareByTime(const void *a, const void *b);
void sortEvents(Event *buf, int n);
int findMaxRequests(const Event *buf, int n);
int writeArchive(FILE *out, const Event *buf, int n);
int archivePeriod(const Event *buf, int count, FILE *out, Stats *st,
                  Event *maxEv);
void printPeriodReport(int period, int reason, int before, int written,
                       const Event *maxEv);
void printTotalReport(const Stats *st);

int main(int argc, char *argv[])
{
    const char *inName = (argc > 1) ? argv[1] : "-";
    const char *outName = (argc > 2) ? argv[2] : DEFAULT_ARCHIVE;
    FILE *in = stdin;
    FILE *out = NULL;
    Event buffer[MAX_EVENTS];
    Event ev;
    Event maxEv;
    Stats st = {0, 0, 0, 0, 0, 0};
    int count = 0;
    int lineNo = 0;
    int status;
    int reason;
    int written;
    int code = 0;

    if (strcmp(inName, "-") != 0) {
        in = fopen(inName, "r");
        if (in == NULL) {
            fprintf(stderr, "Ошибка: не удалось открыть входной файл \"%s\"\n",
                    inName);
            return 1;
        }
    } else {
        fprintf(stderr, "Чтение со стандартного ввода "
                        "(формат: ЧЧ:ММ node requests failures).\n"
                        "Конец ввода: Ctrl+D (Linux/macOS) "
                        "или Ctrl+Z, Enter (Windows).\n");
    }

    /* Открытие на запись стёрло бы входные данные. */
    status = sameFile(in, outName);
    if (status != 0) {
        if (status > 0) {
            fprintf(stderr, "Ошибка: входной файл и архив должны различаться\n");
        } else {
            fprintf(stderr, "Ошибка: не удалось проверить путь к архиву \"%s\"\n",
                    outName);
        }
        code = 1;
        goto cleanup;
    }

    out = fopen(outName, "w");
    if (out == NULL) {
        fprintf(stderr, "Ошибка: не удалось создать архивный файл \"%s\"\n",
                outName);
        code = 1;
        goto cleanup;
    }

    printf("Архив событий инфраструктуры. Вариант 35: сервис аутентификации\n");
    printf("Регламент: %d мин ИЛИ заполнение %d%% (буфер %d записей)\n\n",
           ARCHIVE_INTERVAL_MIN, FILL_PERCENT, MAX_EVENTS);

    while ((status = readEvent(in, &ev, &lineNo)) != READ_EOF) {
        if (status == READ_ERROR) {
            fprintf(stderr, "Ошибка чтения входных данных\n");
            code = 1;
            break;
        }
        if (status == READ_INVALID) {
            st.invalid++;
            fprintf(stderr, "Строка %d: некорректное сообщение, пропущено\n",
                    lineNo);
            continue;
        }
        st.received++;

        if (!addEvent(buffer, &count, MAX_EVENTS, &ev)) {
            fprintf(stderr, "Ошибка: переполнение буфера\n");
            code = 1;
            break;
        }

        reason = shouldArchive(buffer, count, MAX_EVENTS);
        if (reason != 0) {
            written = archivePeriod(buffer, count, out, &st, &maxEv);
            if (written < 0) {
                fprintf(stderr, "Ошибка записи архива\n");
                code = 1;
                break;
            }
            st.periods++;
            printPeriodReport(st.periods, reason, count, written, &maxEv);
            count = 0;
        }
    }

    if (code == 0 && count > 0) {
        written = archivePeriod(buffer, count, out, &st, &maxEv);
        if (written < 0) {
            fprintf(stderr, "Ошибка записи архива\n");
            code = 1;
        } else {
            st.periods++;
            printPeriodReport(st.periods, 0, count, written, &maxEv);
        }
    }

cleanup:
    if (in != stdin && fclose(in) != 0) {
        fprintf(stderr, "Ошибка закрытия входного файла\n");
        code = 1;
    }
    if (out != NULL && fclose(out) != 0) {
        fprintf(stderr, "Ошибка закрытия архивного файла\n");
        code = 1;
    }
    if (code == 0) {
        printTotalReport(&st);
    }
    return code;
}

int sameFile(FILE *in, const char *outName)
{
#ifdef _WIN32
    BY_HANDLE_FILE_INFORMATION a, b;
    HANDLE input = (HANDLE)_get_osfhandle(_fileno(in));
    HANDLE output;
    int ok;

    if (GetFileType(input) != FILE_TYPE_DISK) {
        return 0;
    }
    output = CreateFileA(outName, 0, FILE_SHARE_READ | FILE_SHARE_WRITE |
                         FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (output == INVALID_HANDLE_VALUE) {
        return GetLastError() == ERROR_FILE_NOT_FOUND ? 0 : -1;
    }
    ok = GetFileInformationByHandle(input, &a) &&
         GetFileInformationByHandle(output, &b);
    if (!CloseHandle(output) || !ok) {
        return -1;
    }
    return a.dwVolumeSerialNumber == b.dwVolumeSerialNumber &&
           a.nFileIndexHigh == b.nFileIndexHigh &&
           a.nFileIndexLow == b.nFileIndexLow;
#else
    struct stat a, b;

    if (stat(outName, &b) != 0) {
        return errno == ENOENT ? 0 : -1;
    }
    if (fstat(fileno(in), &a) != 0) {
        return -1;
    }
    return a.st_dev == b.st_dev && a.st_ino == b.st_ino;
#endif
}

int parseEvent(const char *line, Event *ev)
{
    long long h, m, node, requests, failures;
    int used = 0;

    if (line == NULL || ev == NULL) {
        return 0;
    }
    if (sscanf(line, "%18lld:%18lld%*[ \t]%18lld%*[ \t]%18lld%*[ \t]%18lld %n",
               &h, &m, &node, &requests, &failures, &used) != 5) {
        return 0;
    }
    if (line[used] != '\0') {
        return 0;
    }
    if (h < 0 || h > 23 || m < 0 || m > 59) {
        return 0;
    }
    if (node < 0 || node > INT_MAX || requests < 0 || requests > INT_MAX ||
        failures < 0 || failures > requests) {
        return 0;
    }
    ev->h = (int)h;
    ev->m = (int)m;
    ev->node = (int)node;
    ev->requests = (int)requests;
    ev->failures = (int)failures;
    return 1;
}

int readEvent(FILE *in, Event *ev, int *lineNo)
{
    char line[LINE_SIZE];
    size_t len;
    int c;
    int onlySpaces;
    size_t i;

    if (in == NULL || ev == NULL || lineNo == NULL) {
        return READ_ERROR;
    }
    while (fgets(line, sizeof line, in) != NULL) {
        (*lineNo)++;
        len = strlen(line);
        if (len > 0 && line[len - 1] != '\n' && !feof(in)) {
            /* Остаток длинной строки сбрасывается до следующего сообщения. */
            while ((c = fgetc(in)) != EOF && c != '\n') {
                ;
            }
            return ferror(in) ? READ_ERROR : READ_INVALID;
        }
        onlySpaces = 1;
        for (i = 0; line[i] != '\0'; i++) {
            if (line[i] != ' ' && line[i] != '\t' &&
                line[i] != '\r' && line[i] != '\n') {
                onlySpaces = 0;
                break;
            }
        }
        if (onlySpaces) {
            continue;
        }
        return parseEvent(line, ev) ? READ_OK : READ_INVALID;
    }
    return ferror(in) ? READ_ERROR : READ_EOF;
}

int toMinutes(const Event *ev)
{
    return ev->h * MINUTES_PER_HOUR + ev->m;
}

int bufferSpanMinutes(const Event *buf, int count)
{
    int i, t;
    int minT, maxT;

    if (buf == NULL || count <= 0) {
        return 0;
    }
    minT = maxT = toMinutes(&buf[0]);
    for (i = 1; i < count; i++) {
        t = toMinutes(&buf[i]);
        if (t < minT) {
            minT = t;
        }
        if (t > maxT) {
            maxT = t;
        }
    }
    return maxT - minT;
}

/* Причины архивации объединяются битовой маской. */
int shouldArchive(const Event *buf, int count, int maxEvents)
{
    int reason = 0;

    if (buf == NULL || count <= 0 || maxEvents <= 0) {
        return 0;
    }
    if (bufferSpanMinutes(buf, count) >= ARCHIVE_INTERVAL_MIN) {
        reason |= ARCHIVE_BY_TIME;
    }
    if (count * 100 >= FILL_PERCENT * maxEvents) {
        reason |= ARCHIVE_BY_FILL;
    }
    return reason;
}

int addEvent(Event *buf, int *count, int maxEvents, const Event *ev)
{
    if (buf == NULL || count == NULL || ev == NULL) {
        return 0;
    }
    if (*count < 0 || *count >= maxEvents) {
        return 0;
    }
    buf[*count] = *ev;
    if (*count > 0 &&
        toMinutes(&buf[0]) - toMinutes(ev) > HOURS_PER_DAY * MINUTES_PER_HOUR / 2) {
        buf[*count].h += HOURS_PER_DAY;
    }
    (*count)++;
    return 1;
}

/* Время и число отказов не входят в критерий дубликата. */
int isDuplicate(const Event *a, const Event *b)
{
    return a->node == b->node && a->requests == b->requests;
}

/* Сохраняется первая поступившая запись из каждой группы дубликатов. */
int filterDuplicates(const Event *src, int n, Event *dst)
{
    int i, j;
    int k = 0;
    int dup;

    if (src == NULL || dst == NULL || n <= 0) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        dup = 0;
        for (j = 0; j < k; j++) {
            if (isDuplicate(&src[i], &dst[j])) {
                dup = 1;
                break;
            }
        }
        if (!dup) {
            dst[k++] = src[i];
        }
    }
    return k;
}

/* При одинаковом времени порядок определяется узлом, запросами и отказами. */
int compareByTime(const void *a, const void *b)
{
    const Event *x = (const Event *)a;
    const Event *y = (const Event *)b;
    int tx = toMinutes(x);
    int ty = toMinutes(y);

    if (tx != ty) {
        return (tx > ty) - (tx < ty);
    }
    if (x->node != y->node) {
        return (x->node > y->node) - (x->node < y->node);
    }
    if (x->requests != y->requests) {
        return (x->requests > y->requests) - (x->requests < y->requests);
    }
    return (x->failures > y->failures) - (x->failures < y->failures);
}

void sortEvents(Event *buf, int n)
{
    if (buf == NULL || n < 2) {
        return;
    }
    qsort(buf, (size_t)n, sizeof(Event), compareByTime);
}

/* При равном максимуме сохраняется первый элемент отсортированного массива. */
int findMaxRequests(const Event *buf, int n)
{
    int i;
    int best;

    if (buf == NULL || n <= 0) {
        return -1;
    }
    best = 0;
    for (i = 1; i < n; i++) {
        if (buf[i].requests > buf[best].requests) {
            best = i;
        }
    }
    return best;
}

int writeArchive(FILE *out, const Event *buf, int n)
{
    int i;

    if (out == NULL || buf == NULL || n < 0) {
        return -1;
    }
    for (i = 0; i < n; i++) {
        if (fprintf(out, "%02d:%02d %02d %d %d\n",
                    buf[i].h % HOURS_PER_DAY, buf[i].m, buf[i].node,
                    buf[i].requests, buf[i].failures) < 0) {
            return -1;
        }
    }
    return fflush(out) == 0 ? n : -1;
}

/* Обработка выполняется в рабочей копии без изменения исходного буфера. */
int archivePeriod(const Event *buf, int count, FILE *out, Stats *st,
                  Event *maxEv)
{
    Event work[MAX_EVENTS];
    int k, idx, written;

    if (buf == NULL || out == NULL || st == NULL || maxEv == NULL) {
        return -1;
    }
    if (count < 0 || count > MAX_EVENTS) {
        return -1;
    }
    if (count == 0) {
        return 0;
    }
    k = filterDuplicates(buf, count, work);
    sortEvents(work, k);
    idx = findMaxRequests(work, k);
    if (idx >= 0) {
        *maxEv = work[idx];
    }
    written = writeArchive(out, work, k);
    if (written < 0) {
        return -1;
    }
    st->beforeFilter += count;
    st->duplicates += count - k;
    st->written += written;
    return written;
}

void printPeriodReport(int period, int reason, int before, int written,
                       const Event *maxEv)
{
    printf("--- Период %d (", period);
    if (reason == 0) {
        printf("конец данных");
    } else {
        if (reason & ARCHIVE_BY_TIME) {
            printf("прошло %d мин", ARCHIVE_INTERVAL_MIN);
        }
        if ((reason & ARCHIVE_BY_TIME) && (reason & ARCHIVE_BY_FILL)) {
            printf(" и ");
        }
        if (reason & ARCHIVE_BY_FILL) {
            printf("заполнение %d%%", FILL_PERCENT);
        }
    }
    printf(") ---\n");
    printf("Записей до фильтрации: %d\n", before);
    printf("Удалено дубликатов:    %d\n", before - written);
    printf("Записано в архив:      %d\n", written);
    if (written > 0 && maxEv != NULL) {
        printf("Максимум requests:     %02d:%02d %02d %d %d\n",
               maxEv->h % HOURS_PER_DAY, maxEv->m, maxEv->node,
               maxEv->requests, maxEv->failures);
    }
    printf("\n");
}

void printTotalReport(const Stats *st)
{
    printf("=== Итого ===\n");
    printf("Получено сообщений:           %d\n", st->received);
    printf("Некорректных строк:           %d\n", st->invalid);
    printf("Записей до фильтрации:        %d\n", st->beforeFilter);
    printf("Отброшено как дубликаты:      %d\n", st->duplicates);
    printf("Записано в архив:             %d\n", st->written);
    printf("Архивных периодов:            %d\n", st->periods);
}

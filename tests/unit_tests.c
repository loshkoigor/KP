/* Модульные тесты функций бизнес-логики. Запуск: make unit */

#define main app_main
#include "../src/main.c"
#undef main

static int total = 0;
static int failed = 0;

#define CHECK(cond)                                             \
    do {                                                        \
        total++;                                                \
        if (!(cond)) {                                          \
            failed++;                                           \
            printf("FAIL строка %d: %s\n", __LINE__, #cond);    \
        }                                                       \
    } while (0)

static void testParse(void)
{
    Event e;

    CHECK(parseEvent("10:15 03 87 64", &e) == 1);
    CHECK(e.h == 10 && e.m == 15 && e.node == 3);
    CHECK(e.requests == 87 && e.failures == 64);
    CHECK(parseEvent("23:59 1 5 5\n", &e) == 1);
    CHECK(parseEvent("24:00 1 5 1", &e) == 0);
    CHECK(parseEvent("10:60 1 5 1", &e) == 0);
    CHECK(parseEvent("10:00 1 5 6", &e) == 0);
    CHECK(parseEvent("10:00 -1 5 1", &e) == 0);
    CHECK(parseEvent("10:00 1+5 1", &e) == 0);
    CHECK(parseEvent("10:00 0000000000000000012 4", &e) == 0);
    CHECK(parseEvent("10:00 1 5", &e) == 0);
    CHECK(parseEvent("10:00 1 5 1 9", &e) == 0);
    CHECK(parseEvent(NULL, &e) == 0);
}

static void testTimeAndRules(void)
{
    Event buf[10] = {{10, 0, 1, 10, 0}, {10, 29, 2, 20, 0}};
    int i;

    CHECK(toMinutes(&buf[0]) == 600);
    CHECK(bufferSpanMinutes(buf, 2) == 29);
    CHECK(bufferSpanMinutes(buf, 0) == 0);
    CHECK(shouldArchive(buf, 2, 10) == 0);
    buf[1].m = 30;
    CHECK(shouldArchive(buf, 2, 10) == ARCHIVE_BY_TIME);
    for (i = 0; i < 8; i++) {
        buf[i] = buf[0];
    }
    CHECK(shouldArchive(buf, 7, 10) == 0);
    CHECK(shouldArchive(buf, 8, 10) == ARCHIVE_BY_FILL);
    buf[7].m = 30;
    CHECK(shouldArchive(buf, 8, 10) == (ARCHIVE_BY_TIME | ARCHIVE_BY_FILL));
}

static void testAdd(void)
{
    Event buf[2];
    Event late = {23, 50, 1, 1, 0};
    Event early = {0, 10, 2, 2, 0};
    int count = 0;

    CHECK(addEvent(buf, &count, 2, &late) == 1);
    CHECK(addEvent(buf, &count, 2, &early) == 1);
    CHECK(count == 2);
    CHECK(early.h == 0 && buf[1].h == HOURS_PER_DAY);
    CHECK(bufferSpanMinutes(buf, count) == 20);
    CHECK(addEvent(buf, &count, 2, &early) == 0);
    CHECK(count == 2 && buf[0].node == 1 && buf[1].node == 2);
}

static void testFilterSortMax(void)
{
    Event src[4] = {
        {10, 5, 2, 50, 1},
        {10, 1, 1, 50, 2},
        {10, 7, 2, 50, 9},
        {10, 3, 3, 40, 0}
    };
    Event dst[4];

    CHECK(isDuplicate(&src[0], &src[2]) == 1);
    CHECK(isDuplicate(&src[0], &src[1]) == 0);
    CHECK(filterDuplicates(src, 4, dst) == 3);
    CHECK(dst[0].failures == 1);
    sortEvents(dst, 3);
    CHECK(dst[0].node == 1 && dst[1].node == 3 && dst[2].node == 2);
    CHECK(compareByTime(&dst[0], &dst[1]) < 0);
    CHECK(compareByTime(&dst[0], &dst[0]) == 0);
    CHECK(findMaxRequests(dst, 3) == 0);
    CHECK(findMaxRequests(dst, 0) == -1);
}

static void testArchive(void)
{
    Event buf[3] = {
        {10, 5, 2, 50, 1},
        {10, 1, 1, 70, 2},
        {10, 7, 2, 50, 9}
    };
    Event original[3];
    Event maxEv;
    Stats st = {0, 0, 0, 0, 0, 0};
    char line[LINE_SIZE];
    FILE *f = tmpfile();

    CHECK(f != NULL);
    if (f == NULL) {
        return;
    }
    memcpy(original, buf, sizeof buf);
    CHECK(archivePeriod(buf, 0, f, &st, &maxEv) == 0);
    CHECK(ftell(f) == 0);
    CHECK(archivePeriod(buf, 3, f, &st, &maxEv) == 2);
    CHECK(memcmp(original, buf, sizeof buf) == 0);
    CHECK(st.beforeFilter == 3 && st.duplicates == 1 && st.written == 2);
    CHECK(maxEv.requests == 70);
    rewind(f);
    CHECK(fgets(line, sizeof line, f) != NULL &&
          strcmp(line, "10:01 01 70 2\n") == 0);
    CHECK(fgets(line, sizeof line, f) != NULL &&
          strcmp(line, "10:05 02 50 1\n") == 0);
    CHECK(fgets(line, sizeof line, f) == NULL && feof(f));
    fclose(f);
}

int main(void)
{
    testParse();
    testTimeAndRules();
    testAdd();
    testFilterSortMax();
    testArchive();
    printf("Проверок: %d, провалено: %d\n", total, failed);
    return failed == 0 ? 0 : 1;
}

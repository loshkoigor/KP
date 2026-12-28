/* Лошко И. С., бТИИ-261. Вариант 35. Архив событий. */
#ifndef EVENT_H
#define EVENT_H

/* Формат события, границы буфера и операции над записями. */

#include <stdio.h>

#define MAX_EVENTS 10
#define FILL_PERCENT 80
#define INTERVAL 30
#define HOUR 60
#define HOURS_PER_DAY 24
#define DAY (HOURS_PER_DAY * HOUR)
#define MAX_LINE 126
#define MAX_DIGITS 9

/* Результаты чтения и разбора одного сообщения. */
#define END_INPUT 0
#define GOOD_LINE 1
#define EMPTY_LINE 2
#define BAD_LINE (-1)

typedef struct Event {
    int h;          /* час */
    int m;          /* минута */
    int node;       /* номер узла */
    int requests;   /* число запросов */
    int failures;   /* число отказов */
} Event;

int parse_event(char line[], Event *ptr_event);
int read_event(FILE *ptr_in, Event *ptr_event);
int event_time(Event event, Event first);
int time_span(Event buffer[], int count);
int filter_duplicates(Event buffer[], int count, Event work[]);
void sort_events(Event work[], int size);
int find_max(Event work[], int size);
int archive_period(FILE *ptr_out, Event buffer[], int count, Event *ptr_best);

#endif

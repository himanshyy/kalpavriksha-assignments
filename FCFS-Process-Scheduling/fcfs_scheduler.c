#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <unistd.h>

#define NAME_LEN 32
#define TOKEN_LEN 32
#define MAX_TOKENS 8
#define LINE_LEN 256
#define MAP_SIZE 101
#define MAX_VALUE 100000

typedef enum
{
    STATE_NEW,
    STATE_READY,
    STATE_RUNNING,
    STATE_WAITING,
    STATE_TERMINATED
} State;

typedef enum
{
    EVENT_KILL,
    EVENT_STATUS,
    EVENT_CREATE
} EventType;

static const char *state_names[] = {"NEW", "READY", "RUNNING", "WAITING", "TERMINATED"};

typedef struct Pcb
{
    char name[NAME_LEN];

    int id;
    int burst;
    int io_start;
    int io_time;

    int cpu_done;
    int io_left;
    int io_elapsed;

    int waiting_time;
    int ready_since;
    int arrival_time;

    int order;
    int finish_time;
    int killed;

    State state;

    struct Pcb *next_in_map;
    struct Pcb *next_in_queue;

} Pcb;

typedef struct
{
    Pcb *head;
    Pcb *tail;
    int size;
} Queue;

typedef struct Event
{
    EventType type;

    int id;
    int time;
    int applied;
    char name[NAME_LEN];

    int burst;
    int io_start;
    int io_time;

    struct Event *next;

} Event;

typedef struct
{
    Event *head;
    Event *tail;
} EventList;

typedef struct
{
    Pcb *slots[MAP_SIZE];
} HashMap;

typedef struct
{
    Pcb **items;
    int count;
    int capacity;
} ProcessList;

typedef struct
{
    Queue ready;
    Queue waiting;
    Queue finished;

    Pcb *running;

    int clock;

} Scheduler;

static void memory_error(void)
{
    fputs("Error: out of memory\n", stderr);
    exit(1);
}

static void queue_add(Queue *queue, Pcb *process)
{
    process->next_in_queue = NULL;

    if (queue->tail == NULL)
    {
        queue->head = process;
    }
    else
    {
        queue->tail->next_in_queue = process;
    }

    queue->tail = process;
    queue->size++;
}

static Pcb *queue_take(Queue *queue)
{
    Pcb *process = queue->head;

    if (process == NULL)
    {
        return NULL;
    }

    queue->head = process->next_in_queue;

    if (queue->head == NULL)
    {
        queue->tail = NULL;
    }

    process->next_in_queue = NULL;
    queue->size--;

    return process;
}

static void queue_remove(Queue *queue, Pcb *target)
{
    Pcb *before = NULL;
    Pcb *current = queue->head;

    while (current != NULL && current != target)
    {
        before = current;
        current = current->next_in_queue;
    }

    if (current == NULL)
    {
        return;
    }

    if (before == NULL)
    {
        queue->head = current->next_in_queue;
    }
    else
    {
        before->next_in_queue = current->next_in_queue;
    }

    if (queue->tail == current)
    {
        queue->tail = before;
    }

    current->next_in_queue = NULL;
    queue->size--;
}

static unsigned int map_slot(int id)
{
    return (unsigned int)id % MAP_SIZE;
}

static Pcb *map_find(HashMap *map, int id)
{
    Pcb *process = map->slots[map_slot(id)];

    while (process != NULL && process->id != id)
    {
        process = process->next_in_map;
    }
    return process;
}

static void map_add(HashMap *map, Pcb *process)
{
    unsigned int slot = map_slot(process->id);
    process->next_in_map = map->slots[slot];
    map->slots[slot] = process;
}

static void list_add(ProcessList *processes, Pcb *process)
{
    if (processes->count == processes->capacity)
    {
        int new_capacity;

        if (processes->capacity == 0)
        {
            new_capacity = 8;
        }
        else
        {
            new_capacity = processes->capacity * 2;
        }

        Pcb **bigger = realloc(
            processes->items,
            new_capacity * sizeof(Pcb *));

        if (bigger == NULL)
        {
            memory_error();
        }

        processes->items = bigger;
        processes->capacity = new_capacity;
    }

    process->order = processes->count;
    processes->items[processes->count] = process;
    processes->count++;
}

static int parse_number(const char *text, int *value)
{
    char *end;
    long result;
    errno = 0;

    result = strtol(text, &end, 10);

    if (end == text || *end != '\0' || errno != 0 || result < 0 || result > MAX_VALUE)
    {
        return 0;
    }

    *value = (int)result;

    return 1;
}

static int parse_io_field(const char *text, int *value)
{
    if (strcmp(text, "-") == 0)
    {
        *value = 0;
        return 1;
    }
    return parse_number(text, value);
}

static int split_tokens(const char *line, char tokens[][TOKEN_LEN], int max_tokens)
{
    int count = 0;
    int length;

    while (*line != '\0')
    {
        line += strspn(line, " \t\r\n");
        if (*line == '\0')
        {
            break;
        }

        length = (int)strcspn(line, " \t\r\n");

        if (count == max_tokens)
        {
            return max_tokens + 1;
        }

        if (length >= TOKEN_LEN)
        {
            return -1;
        }

        memcpy(tokens[count], line, length);
        tokens[count][length] = '\0';

        count++;
        line += length;
    }
    return count;
}

static const char *check_process(const Pcb *process, HashMap *map)
{
    if (process->id <= 0)
    {
        return "PID must be between 1 and 100000";
    }

    if (process->burst <= 0)
    {
        return "burst time must be between 1 and 100000";
    }

    if (process->io_time > 0 && (process->io_start < 1 || process->io_start >= process->burst))
    {
        return "I/O start must be at least 1 and less than burst time";
    }

    if (map_find(map, process->id) != NULL)
    {
        return "duplicate PID";
    }

    return NULL;
}

static int read_line(char *line, int size)
{
    int letter;
    int length;

    if (fgets(line, size, stdin) == NULL)
    {
        return 0;
    }

    length = (int)strlen(line);

    if (length == size - 1 && line[length - 1] != '\n')
    {
        letter = getchar();

        if (letter == EOF || letter == '\n')
        {
            return 1;
        }

        while (letter != '\n' && letter != EOF)
        {
            letter = getchar();
        }

        return -1;
    }

    return 1;
}

static void add_process(char tokens[][TOKEN_LEN], int count, int line_no, HashMap *map, ProcessList *processes)
{
    Pcb draft;
    Pcb *process;
    const char *error;

    if (count != 5)
    {
        printf(
            "Line %d ignored: expected "
            "<name> <pid> <burst> <io_start> <io_duration>\n",
            line_no);
        return;
    }

    if (strlen(tokens[0]) >= NAME_LEN)
    {
        printf("Line %d ignored: process name too long\n", line_no);
        return;
    }

    memset(&draft, 0, sizeof(draft));

    snprintf(draft.name, NAME_LEN, "%s", tokens[0]);

    if (!parse_number(tokens[1], &draft.id) || !parse_number(tokens[2], &draft.burst) || !parse_io_field(tokens[3], &draft.io_start) || !parse_io_field(tokens[4], &draft.io_time))
    {

        printf("Line %d ignored: invalid numeric values\n", line_no);
        return;
    }

    error = check_process(&draft, map);

    if (error != NULL)
    {
        printf("Line %d ignored: %s\n", line_no, error);
        return;
    }

    if (draft.io_time == 0)
    {
        draft.io_start = 0;
    }

    process = malloc(sizeof(Pcb));

    if (process == NULL)
    {
        memory_error();
    }

    *process = draft;
    process->state = STATE_NEW;

    map_add(map, process);
    list_add(processes, process);
}

static void add_event(EventList *events, EventType type, char tokens[][TOKEN_LEN], int count, int line_no)
{
    Event *event;

    int id;
    int time;

    event = calloc(1, sizeof(Event));

    if (event == NULL)
    {
        memory_error();
    }

    event->type = type;

    if (type == EVENT_CREATE)
    {

        if (count != 7 || strlen(tokens[1]) >= NAME_LEN || !parse_number(tokens[2], &id) || !parse_number(tokens[3], &event->burst) || !parse_io_field(tokens[4], &event->io_start) || !parse_io_field(tokens[5], &event->io_time) || !parse_number(tokens[6], &time) || id <= 0 || event->burst <= 0 || (event->io_time > 0 && (event->io_start < 1 || event->io_start >= event->burst)))
        {
            printf("Line %d ignored: expected "
                   "CREATE <name> <pid> <burst> "
                   "<io_start> <io_duration> <create_time>\n",
                   line_no);

            free(event);
            return;
        }
        snprintf(event->name, NAME_LEN, "%s", tokens[1]);

        event->id = id;
        event->time = time;
    }
    else
    {
        if (count != 3 || !parse_number(tokens[1], &id) || !parse_number(tokens[2], &time) || id <= 0)
        {
            if (type == EVENT_KILL)
            {
                printf("Line %d ignored: expected KILL <pid> <kill_time>\n", line_no);
            }
            else
            {
                printf("Line %d ignored: expected STATUS <pid> <time>\n", line_no);
            }

            free(event);
            return;
        }

        event->id = id;
        event->time = time;
    }

    event->next = NULL;

    if (events->tail == NULL)
    {
        events->head = event;
    }
    else
    {
        events->tail->next = event;
    }

    events->tail = event;
}

static void read_input(HashMap *map, ProcessList *processes, EventList *events)
{
    char line[LINE_LEN];
    char tokens[MAX_TOKENS][TOKEN_LEN];

    int line_no = 0;
    int status;
    int count;

    printf("Enter processes, CREATE, KILL and STATUS events "
           "(Ctrl+D to finish):\n");

    while ((status = read_line(line, LINE_LEN)) != 0)
    {
        line_no++;

        if (status < 0)
        {
            printf("Line %d ignored: line too long\n", line_no);
            continue;
        }

        count = split_tokens(line, tokens, MAX_TOKENS);

        if (count < 0)
        {
            printf("Line %d ignored: a word is too long\n", line_no);
            continue;
        }

        if (count == 0)
        {
            continue;
        }

        if (strcasecmp(tokens[0], "KILL") == 0)
        {

            add_event(events, EVENT_KILL, tokens, count, line_no);
        }
        else if (strcasecmp(tokens[0], "STATUS") == 0)
        {

            add_event(events, EVENT_STATUS, tokens, count, line_no);
        }
        else if (strcasecmp(tokens[0], "CREATE") == 0)
        {

            add_event(events, EVENT_CREATE, tokens, count, line_no);
        }
        else
        {

            add_process(tokens, count, line_no, map, processes);
        }
    }
}

static void create_runtime_process(Scheduler *scheduler, HashMap *map, ProcessList *processes, Event *event)
{
    Pcb draft;
    Pcb *process;

    const char *error;

    memset(&draft, 0, sizeof(draft));

    snprintf(draft.name, NAME_LEN, "%s", event->name);

    draft.id = event->id;
    draft.burst = event->burst;
    draft.io_start = event->io_start;
    draft.io_time = event->io_time;

    error = check_process(&draft, map);

    if (error != NULL)
    {

        printf(
            "[t=%d] CREATE ignored for PID %d: %s\n",
            scheduler->clock,
            event->id,
            error);

        return;
    }
    process = malloc(sizeof(Pcb));

    if (process == NULL)
    {
        memory_error();
    }
    *process = draft;

    process->state = STATE_READY;
    process->arrival_time = scheduler->clock;
    process->ready_since = scheduler->clock;

    map_add(map, process);
    list_add(processes, process);

    queue_add(&scheduler->ready, process);

    printf("[t=%d] New process %s (%d) created and added to READY\n", scheduler->clock, process->name, process->id);
}

static void kill_process(Scheduler *scheduler, Pcb *process)
{
    if (process->state == STATE_RUNNING)
    {

        scheduler->running = NULL;
    }
    else if (process->state == STATE_READY)
    {

        process->waiting_time +=
            scheduler->clock - process->ready_since;

        queue_remove(&scheduler->ready, process);
    }
    else if (process->state == STATE_WAITING)
    {

        queue_remove(&scheduler->waiting, process);
    }

    process->io_left = 0;
    process->killed = 1;

    process->finish_time = scheduler->clock;
    process->state = STATE_TERMINATED;

    queue_add(&scheduler->finished, process);

    printf(
        "[t=%d] %s (%d) killed\n",
        scheduler->clock,
        process->name,
        process->id);
}

static void show_status(const Scheduler *scheduler, const Pcb *process)
{
    printf("[t=%d] STATUS %s (%d): %s, CPU %d/%d, "
           "IO left %d, Waiting %d\n",
           scheduler->clock, process->name, process->id, state_names[process->state], process->cpu_done, process->burst, process->io_left, process->waiting_time);
}

static void apply_events(
    Scheduler *scheduler,
    HashMap *map,
    ProcessList *processes,
    EventList *events)
{
    Event *event;
    Pcb *process;

    /* First process all due CREATE events */
    for (event = events->head; event != NULL; event = event->next)
    {
        if (event->applied || event->time > scheduler->clock)
        {
            continue;
        }

        if (event->type == EVENT_CREATE)
        {
            event->applied = 1;

            create_runtime_process(
                scheduler,
                map,
                processes,
                event);
        }
    }

    /* Then process KILL and STATUS events */
    for (event = events->head; event != NULL; event = event->next)
    {
        if (event->applied || event->time > scheduler->clock)
        {
            continue;
        }

        event->applied = 1;

        process = map_find(map, event->id);

        if (process == NULL)
        {
            printf(
                "[t=%d] Event ignored: PID %d not found\n",
                scheduler->clock,
                event->id);

            continue;
        }

        if (event->type == EVENT_STATUS)
        {
            show_status(scheduler, process);
        }
        else if (event->type == EVENT_KILL &&
                 process->state != STATE_TERMINATED)
        {
            kill_process(scheduler, process);
        }
    }
}

static void pick_process(Scheduler *scheduler)
{
    if (scheduler->running != NULL)
    {
        return;
    }

    scheduler->running = queue_take(&scheduler->ready);

    if (scheduler->running == NULL)
    {
        return;
    }

    scheduler->running->waiting_time += scheduler->clock - scheduler->running->ready_since;

    scheduler->running->state = STATE_RUNNING;

    printf("[t=%d] %s (%d) running\n", scheduler->clock, scheduler->running->name, scheduler->running->id);
}

static void update_waiting(Scheduler *scheduler)
{
    Pcb *process;
    int count = scheduler->waiting.size;

    while (count > 0)
    {
        process = queue_take(&scheduler->waiting);

        process->io_left--;
        process->io_elapsed++;

        if (process->io_left == 0)
        {
            process->state = STATE_READY;
            process->ready_since = scheduler->clock;

            queue_add(&scheduler->ready, process);

            printf("[t=%d] %s (%d) I/O done, back to READY\n", scheduler->clock, process->name, process->id);
        }
        else
        {
            queue_add(&scheduler->waiting, process);
        }

        count--;
    }
}

static void run_tick(Scheduler *scheduler)
{
    Pcb *current = scheduler->running;

    if (current != NULL)
    {
        current->cpu_done++;

        printf("[t=%d] CPU executing %s (%d)\n", scheduler->clock, current->name, current->id);
    }
    else
    {
        printf("[t=%d] CPU IDLE\n", scheduler->clock);
    }

#ifndef FAST_MODE
    sleep(1);
#endif
    scheduler->clock++;

    update_waiting(scheduler);

    if (current == NULL)
    {
        return;
    }

    if (current->cpu_done == current->burst)
    {

        current->finish_time = scheduler->clock;
        current->state = STATE_TERMINATED;

        queue_add(&scheduler->finished, current);

        scheduler->running = NULL;

        printf("[t=%d] %s (%d) finished\n", scheduler->clock, current->name, current->id);
    }
    else if (current->io_time > 0 && current->cpu_done == current->io_start)
    {
        current->io_left = current->io_time;
        current->state = STATE_WAITING;

        queue_add(&scheduler->waiting, current);

        scheduler->running = NULL;

        printf("[t=%d] %s (%d) started I/O\n", scheduler->clock, current->name, current->id);
    }
}

static int has_pending_create(EventList *events)
{
    Event *event;

    for (event = events->head; event != NULL; event = event->next)
    {
        if (event->type == EVENT_CREATE && !event->applied)
        {
            return 1;
        }
    }

    return 0;
}

static void run_scheduler(Scheduler *scheduler, HashMap *map, ProcessList *processes, EventList *events)
{
    Pcb *process;
    int position;

    for (position = 0; position < processes->count; position++)
    {
        process = processes->items[position];
        process->state = STATE_READY;
        process->arrival_time = 0;
        process->ready_since = 0;

        queue_add(&scheduler->ready, process);
    }

    while (scheduler->finished.size < processes->count || has_pending_create(events))
    {
        apply_events(scheduler, map, processes, events);

        if (scheduler->finished.size == processes->count &&
            !has_pending_create(events))
        {
            break;
        }
        pick_process(scheduler);

        run_tick(scheduler);
    }
}

static void print_results(Scheduler *scheduler, ProcessList *processes)
{
    Pcb **sorted;
    Pcb *process;

    int position;
    int turnaround;

    sorted = calloc((size_t)processes->count, sizeof(Pcb *));

    if (sorted == NULL)
    {
        memory_error();
    }

    while ((process = queue_take(&scheduler->finished)) != NULL)
    {
        sorted[process->order] = process;
    }

    printf("\n================ FINAL REPORT ================\n");

    printf(
        "%-6s %-12s %-8s %-8s %-10s %-12s %-10s %-10s\n", "PID", "Name", "CPU", "IO", "Status", "Turnaround", "Waiting", "Executed");

    for (position = 0; position < processes->count; position++)
    {
        process = sorted[position];

        if (process == NULL)
        {
            continue;
        }

        turnaround = process->finish_time - process->arrival_time;

        printf(
            "%-6d %-12s %-8d %-8d %-10s %-12d %-10d %-10d\n", process->id, process->name, process->burst, process->io_elapsed, process->killed ? "KILLED" : "COMPLETED", turnaround, process->waiting_time, process->cpu_done);
    }

    printf("===============================================\n");

    free(sorted);
}

static void free_events(EventList *events)
{
    Event *next;

    while (events->head != NULL)
    {
        next = events->head->next;

        free(events->head);

        events->head = next;
    }

    events->tail = NULL;
}

static void free_hashmap(HashMap *map)
{
    int position;

    Pcb *current;
    Pcb *next;

    for (position = 0; position < MAP_SIZE; position++)
    {
        current = map->slots[position];

        while (current != NULL)
        {
            next = current->next_in_map;

            free(current);

            current = next;
        }

        map->slots[position] = NULL;
    }
}

int main(void)
{
    HashMap map = {0};

    ProcessList processes = {0};
    EventList events = {0};

    Scheduler scheduler = {0};

    read_input(&map, &processes, &events);

    if (processes.count == 0 && !has_pending_create(&events))
    {
        printf("No valid processes to schedule.\n");

        free_events(&events);
        free(processes.items);

        return 0;
    }

    printf("\n========== EXECUTION TIMELINE ==========\n");

    run_scheduler(&scheduler, &map, &processes, &events);

    print_results(&scheduler, &processes);

    free_events(&events);
    free_hashmap(&map);

    free(processes.items);

    return 0;
}
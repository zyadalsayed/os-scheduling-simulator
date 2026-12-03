/*
 * CPU Scheduling and Memory Management Simulator
 * Operating Systems (INCS102), Winter 2026, GIU
 *
 * Build: gcc simulator.c -o simulator
 * Run:   ./simulator config.txt processes.txt output_log.txt
 *
 * RULES FOR THIS FILE
 *  - This is the ONLY file we submit. Keep the name exactly simulator.c.
 *  - Only edit your own role's section. Ask the owner before touching theirs.
 *  - main must always compile with the exact command above.
 *  - Do NOT use math.h / ceil(): the official command has no -lm.
 *    Use ceil_div(a, b) below instead.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ======================================================================
 * SHARED CONTRACT (roles 1 and 6) -- DRAFT, agree on the call, then fix
 * ====================================================================== */

#define MAX_PROCS 256
#define MAX_BLOCKS 512
#define PID_LEN 16

typedef enum { ALG_FCFS, ALG_SJF, ALG_SRT, ALG_PRIORITY, ALG_PREEMPTIVE_PRIORITY, ALG_RR } Algorithm;

typedef struct {
    int ram_size;            /* KB */
    int os_size;             /* KB, OS occupies [0-os_size] */
    Algorithm algorithm;
    int time_quantum;        /* RR only */
    int context_switch_time; /* time units */
    int swap_rate;           /* KB per time unit */
} Config;

typedef struct {
    char pid[PID_LEN];  /* exactly as in processes.txt, e.g. "P1" */
    int arrival;
    int burst;
    int remaining;
    int priority;       /* lower number = higher priority */
    int memory_kb;
    int arrived;        /* 1 once current time >= arrival */
    int in_ram;         /* 1 if loaded in RAM */
    int start_addr;     /* valid only if in_ram */
    int finished;       /* 1 once terminated */
} Process;

typedef struct {
    int start;          /* KB */
    int size;           /* KB, end = start + size */
    int owner;          /* index into processes[], -1 = hole, -2 = OS */
} MemBlock;

/* Integer rounding up: ceil(a / b) for positive ints. Use this, not ceil(). */
static int ceil_div(int a, int b) { return (a + b - 1) / b; }

/* ======================================================================
 * ROLE 6: INPUT AND OUTPUT
 * argv check, config parsing (any order, strip \r), process file parsing,
 * all log-line print helpers. Every line: single spaces, no trailing
 * spaces, ends with "\n".
 * ====================================================================== */

/* TODO role 6 */

/* ======================================================================
 * ROLE 4: MEMORY
 * Block list, first fit at the lowest address, hole merging,
 * freeing on termination.
 * ====================================================================== */

/* TODO role 4 */

/* ======================================================================
 * ROLE 8: MEMORY MAP AND RELEASE
 * Memory map block ("Tt: Memory map before Pi executes"),
 * backing store line, termination line with the merged hole.
 * ====================================================================== */

/* TODO role 8 */

/* ======================================================================
 * ROLE 5: SWAPPING
 * Can-it-be-loaded check, victim validity + 3 tie-breaks,
 * swap times, swap lines, "cannot be loaded" line.
 * ====================================================================== */

/* TODO role 5 */

/* ======================================================================
 * ROLE 2: SCHEDULING (pick-next functions + tie-breaks)
 * FCFS, SJF, Priority, SRT, Preemptive Priority.
 * Ties: earlier arrival wins.
 * ====================================================================== */

/* TODO role 2 */

/* ======================================================================
 * ROLE 7: PREEMPTION (SRT and Preemptive Priority)
 * Preemption check each time unit, 1-unit rule after overhead,
 * arrivals during overhead ignored.
 * ====================================================================== */

/* TODO role 7 */

/* ======================================================================
 * ROLE 3: ROUND ROBIN
 * Ready queue, arrivals during overhead, quantum-end ordering,
 * quantum counts execution only.
 * ====================================================================== */

/* TODO role 3 */

/* ======================================================================
 * ROLE 1: ENGINE
 * Main time loop, dispatch order (context switch -> swap -> map ->
 * execute), idle lines, termination, CPU utilization.
 * ====================================================================== */

/* TODO role 1 */

int main(int argc, char *argv[]) {
    if (argc != 4) {
        fprintf(stderr, "Usage: %s config.txt processes.txt output_log.txt\n", argv[0]);
        return 1;
    }
    /* TODO: parse inputs (role 6), run simulation (role 1), write log */
    (void)ceil_div;
    return 0;
}

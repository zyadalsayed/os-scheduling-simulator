#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PROCS 256
#define MAX_BLOCKS 520
#define PID_LEN 16

typedef enum { FCFS, SJF, SRT, PRIORITY, PREEMPTIVE_PRIORITY, RR } Algorithm;

typedef struct {
    int ram_size;
    int os_size;
    Algorithm algorithm;
    int time_quantum;
    int cs_time;
    int swap_rate;
} Config;

typedef struct {
    char pid[PID_LEN];
    int arrival;
    int burst;
    int remaining;
    int priority;     // lower = more important
    int mem_kb;
    int arrived;      // 1 once now >= arrival
    int finished;
    int in_ram;
    int start;        // address in ram, only valid if in_ram
} Process;

typedef struct {
    int start;
    int size;
    int owner;        // process index, -1 = hole, -2 = os
} MemBlock;

// shared state, everyone reads these
Config cfg;
Process procs[MAX_PROCS];   // in arrival order, a process = its index here
int nprocs = 0;
MemBlock mem[MAX_BLOCKS];   // sorted by address
int nblocks = 0;
int rq[MAX_PROCS];          // rr ready queue (process indexes)
int rq_len = 0;
FILE *out;                  // the log file
int now = 0;

static int ceil_div(int a, int b) { return (a + b - 1) / b; }

/* ===== role 6 - momen: input/output ===== */
// read with fscanf so stray \r from windows files gets skipped

int load_config(const char *path) { (void)path; return 0; }      // fills cfg, 0 = ok
int load_processes(const char *path) { (void)path; return 0; }   // fills procs + nprocs, 0 = ok

void log_exec(int a, int b, int p) { (void)a; (void)b; (void)p; }
void log_cs(int a, int b, int from, int to) { (void)a; (void)b; (void)from; (void)to; }
void log_idle(int a, int b) { (void)a; (void)b; }
void log_swap_in(int a, int b, int p) { (void)a; (void)b; (void)p; }
void log_swap_out_in(int a, int b, int victim, int vstart, int p) { (void)a; (void)b; (void)victim; (void)vstart; (void)p; }
void log_skip(int t, int p) { (void)t; (void)p; }
void log_term(int t, int p, int hole_start, int hole_end) { (void)t; (void)p; (void)hole_start; (void)hole_end; }
void log_util(int exec_time, int end_time) { (void)exec_time; (void)end_time; }

/* ===== role 4 - mo hassan: memory ===== */

void mem_init(void) {}                                     // os block + one big hole
int find_hole(int size) { (void)size; return -1; }        // first hole that fits, -1 if none
void place(int p, int b) { (void)p; (void)b; }             // put p at the start of hole b
void free_proc(int p, int *hole_start, int *hole_end) {    // free + merge, gives the merged hole
    (void)p; *hole_start = 0; *hole_end = 0;
}

/* ===== role 5 - zyad: swapping ===== */

int find_victim(int p) { (void)p; return -1; }   // best valid victim for p, -1 if none
int can_load(int p) { (void)p; return 1; }       // 1 if in ram, a hole fits, or a victim exists
int load_proc(int p, int t) { (void)p; (void)t; return 0; }  // swaps in (and out), logs it, returns time taken

/* ===== role 8 - ahmed: memory map + termination ===== */

void print_map(int t, int p) { (void)t; (void)p; }   // "Tt: Memory map before Pi executes" block
void terminate(int t, int p) { (void)t; (void)p; }   // marks finished, frees memory, logs it

/* ===== role 2 - mohsen: scheduling ===== */

// next process for fcfs/sjf/srt/priority/preemptive priority
// skip[i] = 1 means ignore process i this round, -1 if nothing ready
int pick_next(const int *skip) { (void)skip; return -1; }

/* ===== role 7 - anas: preemption ===== */

int should_preempt(int running) { (void)running; return 0; }   // srt/pprio: 1 if someone ready beats running

/* ===== role 3 - omar: round robin ===== */

void rq_push(int p) { (void)p; }                        // add to the back
void rq_remove(int p) { (void)p; }                      // take out wherever it is
int rq_first(const int *skip) { (void)skip; return -1; }  // first in queue not skipped, -1 if none

/* ===== role 1 - mo amr: engine ===== */

void run(void) {}   // main time loop, uses everything above

int main(int argc, char *argv[]) {
    if (argc != 4) {
        fprintf(stderr, "usage: %s config.txt processes.txt output_log.txt\n", argv[0]);
        return 1;
    }
    if (load_config(argv[1]) != 0 || load_processes(argv[2]) != 0) return 1;
    out = fopen(argv[3], "wb");
    if (!out) return 1;
    mem_init();
    run();
    fclose(out);
    (void)ceil_div;
    return 0;
}

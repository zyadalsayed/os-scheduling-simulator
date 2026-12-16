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

int load_config(const char *path) {                        // fills cfg, 0 = ok
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); return 1; }

    char line[256], key[64], val[64];
    int have_algorithm = 0;
    cfg.time_quantum = 1;
    cfg.swap_rate = 1;
    while (fgets(line, sizeof line, f)) {
        char *s = line;
        if (strncmp(s, "\xEF\xBB\xBF", 3) == 0) s += 3;     // utf-8 BOM (notepad)
        char *hash = strchr(s, '#');
        if (hash) *hash = '\0';
        if (sscanf(s, " %63[A-Za-z_] = %63s", key, val) != 2) continue;

        if      (strcmp(key, "RAM_SIZE") == 0)            cfg.ram_size = atoi(val);
        else if (strcmp(key, "OS_SIZE") == 0)             cfg.os_size = atoi(val);
        else if (strcmp(key, "TIME_QUANTUM") == 0)        cfg.time_quantum = atoi(val);
        else if (strcmp(key, "CONTEXT_SWITCH_TIME") == 0) cfg.cs_time = atoi(val);
        else if (strcmp(key, "SWAP_RATE") == 0)           cfg.swap_rate = atoi(val);
        else if (strcmp(key, "ALGORITHM") == 0) {
            have_algorithm = 1;
            if      (strcmp(val, "FCFS") == 0)                cfg.algorithm = FCFS;
            else if (strcmp(val, "SJF") == 0)                 cfg.algorithm = SJF;
            else if (strcmp(val, "SRT") == 0)                 cfg.algorithm = SRT;
            else if (strcmp(val, "PRIORITY") == 0)            cfg.algorithm = PRIORITY;
            else if (strcmp(val, "PREEMPTIVE_PRIORITY") == 0) cfg.algorithm = PREEMPTIVE_PRIORITY;
            else if (strcmp(val, "RR") == 0)                  cfg.algorithm = RR;
            else have_algorithm = 0;
        }
    }
    fclose(f);

    if (!have_algorithm) { fprintf(stderr, "missing or unknown ALGORITHM in %s\n", path); return 1; }
    if (cfg.ram_size <= 0) { fprintf(stderr, "missing RAM_SIZE in %s\n", path); return 1; }
    if (cfg.time_quantum < 1) cfg.time_quantum = 1;
    if (cfg.swap_rate < 1) cfg.swap_rate = 1;
    return 0;
}

int load_processes(const char *path) {                     // fills procs + nprocs, 0 = ok
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); return 1; }

    char line[256], pid[64];
    nprocs = 0;
    while (fgets(line, sizeof line, f)) {
        char *hash = strchr(line, '#');
        if (hash) *hash = '\0';

        Process p;
        memset(&p, 0, sizeof p);
        // header and empty lines don't match, skip them
        if (sscanf(line, "%63s %d %d %d %d",
                   pid, &p.arrival, &p.burst, &p.priority, &p.mem_kb) != 5)
            continue;
        if (strlen(pid) >= PID_LEN) { fprintf(stderr, "pid %s is too long\n", pid); fclose(f); return 1; }
        if (nprocs == MAX_PROCS) { fprintf(stderr, "more than %d processes\n", MAX_PROCS); fclose(f); return 1; }
        strcpy(p.pid, pid);
        p.remaining = p.burst;
        procs[nprocs++] = p;
    }
    fclose(f);

    // sort by arrival, same arrival keeps file order
    for (int i = 1; i < nprocs; i++) {
        Process x = procs[i];
        int j = i - 1;
        while (j >= 0 && procs[j].arrival > x.arrival) { procs[j + 1] = procs[j]; j--; }
        procs[j + 1] = x;
    }
    return 0;
}

void log_exec(int a, int b, int p) {
    fprintf(out, "T%d to T%d: %s executing in [%d-%d]\n",
            a, b, procs[p].pid, procs[p].start, procs[p].start + procs[p].mem_kb);
}

void log_cs(int a, int b, int from, int to) {
    fprintf(out, "T%d to T%d: CPU idle, context switch from %s to %s\n",
            a, b, procs[from].pid, procs[to].pid);
}

void log_idle(int a, int b) {
    fprintf(out, "T%d to T%d: CPU idle, no process ready\n", a, b);
}

// p must be placed already
void log_swap_in(int a, int b, int p) {
    fprintf(out, "T%d to T%d: CPU idle, swap in %s (%d KB) to [%d-%d]\n",
            a, b, procs[p].pid, procs[p].mem_kb, procs[p].start, procs[p].start + procs[p].mem_kb);
}

// vstart = old start of the victim
void log_swap_out_in(int a, int b, int victim, int vstart, int p) {
    fprintf(out, "T%d to T%d: CPU idle, swap out %s (%d KB) from [%d-%d], swap in %s (%d KB) to [%d-%d]\n",
            a, b, procs[victim].pid, procs[victim].mem_kb, vstart, vstart + procs[victim].mem_kb,
            procs[p].pid, procs[p].mem_kb, procs[p].start, procs[p].start + procs[p].mem_kb);
}

void log_skip(int t, int p) {
    fprintf(out, "T%d: %s cannot be loaded, not enough memory, skipped\n", t, procs[p].pid);
}

void log_term(int t, int p, int hole_start, int hole_end) {
    fprintf(out, "T%d: %s terminated, [%d-%d] freed, hole is now [%d-%d]\n",
            t, procs[p].pid, procs[p].start, procs[p].start + procs[p].mem_kb, hole_start, hole_end);
}

void log_util(int exec_time, int end_time) {
    double util = end_time ? 100.0 * exec_time / end_time : 0.0;
    fprintf(out, "CPU utilization = %d/%d = %.2f%%\n", exec_time, end_time, util);
}

/* ===== role 4 - mo hassan: memory ===== */

void mem_init(void) {
    mem[0].start = 0;
    mem[0].size = cfg.os_size;
    mem[0].owner = -2;
    nblocks = 1;

    if (cfg.ram_size > cfg.os_size) {
        mem[1].start = cfg.os_size;
        mem[1].size = cfg.ram_size - cfg.os_size;
        mem[1].owner = -1;
        nblocks = 2;
    }
}

int find_hole(int size) {
    for (int i = 0; i < nblocks; i++) {
        if (mem[i].owner == -1 && mem[i].size >= size) {
            return i;
        }
    }
    return -1;
}

void place(int p, int b) {
    if (p < 0 || p >= MAX_PROCS || b < 0 || b >= nblocks) return;
    if (mem[b].owner != -1 || mem[b].size < procs[p].mem_kb) return;

    int need = procs[p].mem_kb;
    int leftover = mem[b].size - need;

    if (leftover > 0) {
        if (nblocks >= MAX_BLOCKS) return;
        for (int i = nblocks; i > b + 1; i--) {
            mem[i] = mem[i - 1];
        }
        mem[b + 1].start = mem[b].start + need;
        mem[b + 1].size = leftover;
        mem[b + 1].owner = -1;
        nblocks++;
    }

    mem[b].size = need;
    mem[b].owner = p;

    procs[p].in_ram = 1;
    procs[p].start = mem[b].start;
}

void free_proc(int p, int *hole_start, int *hole_end) {
    int b = -1;
    if (p >= 0 && p < MAX_PROCS) {
        for (int i = 0; i < nblocks; i++) {
            if (mem[i].owner == p) {
                b = i;
                break;
            }
        }
    }
    if (b == -1) {
        if (p >= 0 && p < MAX_PROCS) procs[p].in_ram = 0;
        if (hole_start) *hole_start = 0;
        if (hole_end) *hole_end = 0;
        return;
    }

    mem[b].owner = -1;
    procs[p].in_ram = 0;

    if (b + 1 < nblocks && mem[b + 1].owner == -1) {
        mem[b].size += mem[b + 1].size;
        for (int i = b + 1; i < nblocks - 1; i++) {
            mem[i] = mem[i + 1];
        }
        nblocks--;
    }

    if (b > 0 && mem[b - 1].owner == -1) {
        mem[b - 1].size += mem[b].size;
        for (int i = b; i < nblocks - 1; i++) {
            mem[i] = mem[i + 1];
        }
        nblocks--;
        b--;
    }

    if (hole_start) *hole_start = mem[b].start;
    if (hole_end) *hole_end = mem[b].start + mem[b].size;
}

/* ===== role 5 - zyad: swapping ===== */

// best valid victim for p, -1 if none
int find_victim(int p) {
    int best = -1, best_size = 0, best_adj = 0, best_start = 0;

    for (int i = 0; i < nblocks; i++) {
        int v = mem[i].owner;
        if (v < 0 || v == p || !procs[v].in_ram) continue;

        int adj = 0;                                        // holes right before and after it
        if (i > 0 && mem[i - 1].owner == -1) adj += mem[i - 1].size;
        if (i + 1 < nblocks && mem[i + 1].owner == -1) adj += mem[i + 1].size;
        if (mem[i].size + adj < procs[p].mem_kb) continue;

        int size = procs[v].mem_kb;
        if (best == -1 || size < best_size ||
            (size == best_size && adj > best_adj) ||
            (size == best_size && adj == best_adj && mem[i].start < best_start)) {
            best = v;
            best_size = size;
            best_adj = adj;
            best_start = mem[i].start;
        }
    }
    return best;
}

// 1 if in ram, a hole fits, or a victim exists. only looks, changes nothing
int can_load(int p) {
    if (procs[p].in_ram) return 1;
    return find_hole(procs[p].mem_kb) != -1 || find_victim(p) != -1;
}

// swaps in (and out if needed), logs it, returns time taken
int load_proc(int p, int t) {
    if (procs[p].in_ram) return 0;

    int b = find_hole(procs[p].mem_kb);
    if (b != -1) {
        place(p, b);
        int time = ceil_div(procs[p].mem_kb, cfg.swap_rate);
        log_swap_in(t, t + time, p);
        return time;
    }

    int v = find_victim(p);
    int vstart = procs[v].start;
    int hs, he;
    free_proc(v, &hs, &he);                                 // victim's region + its holes merge here
    place(p, find_hole(procs[p].mem_kb));
    int time = ceil_div(procs[v].mem_kb + procs[p].mem_kb, cfg.swap_rate);
    log_swap_out_in(t, t + time, v, vstart, p);
    return time;
}

/* ===== role 8 - ahmed: memory map + termination ===== */
#define FMT_MAP_HEADER  "T%d: Memory map before %s executes\n"
#define FMT_MAP_OS      "    [%d-%d] OS %d KB\n"
#define FMT_MAP_PROC    "    [%d-%d] %s %d KB\n"
#define FMT_MAP_HOLE    "    [%d-%d] Hole %d KB\n"
#define FMT_BACKING     "    Backing store: "
#define BACKING_EMPTY   "empty"

void print_map(int t, int p) {
    fprintf(out, FMT_MAP_HEADER, t, procs[p].pid);

    for (int i = 0; i < nblocks; i++) {
        int s = mem[i].start;
        int e = mem[i].start + mem[i].size;
        if (mem[i].owner == -2)
            fprintf(out, FMT_MAP_OS, s, e, mem[i].size);
        else if (mem[i].owner == -1)
            fprintf(out, FMT_MAP_HOLE, s, e, mem[i].size);
        else
            fprintf(out, FMT_MAP_PROC, s, e, procs[mem[i].owner].pid, mem[i].size);
    }

    // backing store = arrived, unfinished processes that are not in RAM
    fputs(FMT_BACKING, out);
    int first = 1;
    for (int i = 0; i < nprocs; i++) {
        if (procs[i].arrived && !procs[i].finished && !procs[i].in_ram) {
            fprintf(out, "%s%s %d KB", first ? "" : ", ", procs[i].pid, procs[i].mem_kb);
            first = 0;
        }
    }
    if (first) fputs(BACKING_EMPTY, out);
    fputc('\n', out);
}

void terminate(int t, int p) {
    int hs = 0, he = 0;
    procs[p].finished = 1;
    procs[p].remaining = 0;
    free_proc(p, &hs, &he);      // Mo Hassan's function: frees and merges, returns the merged hole
    procs[p].in_ram = 0;
    log_term(t, p, hs, he);      // Momen's helper prints the termination/hole line
}

/* ===== role 2 - mohsen: scheduling ===== */

// next process for fcfs/sjf/srt/priority/preemptive priority
// skip[i] = 1 means ignore process i this round, -1 if nothing ready
int pick_next(const int *skip) {
    int best = -1;
    for(int i = 0; i<nprocs;i++){
        if(!procs[i].arrived || procs[i].finished || (skip && skip[i])) continue;
        if(best == -1)
            best = i;
        else{
            if (cfg.algorithm == FCFS) {
                if(procs[i].arrival < procs[best].arrival) best = i;
            } else if (cfg.algorithm == SJF) {
                if(procs[i].burst < procs[best].burst) best = i;
            } else if (cfg.algorithm == SRT) {
                if(procs[i].remaining < procs[best].remaining) best = i;
            } else if (cfg.algorithm == PRIORITY || cfg.algorithm == PREEMPTIVE_PRIORITY) {
                if(procs[i].priority < procs[best].priority) best = i;
            }
        }
    }
    return best; 
}

/* ===== role 7 - anas: preemption ===== */

// srt/pprio only. ran = how many units running has executed since it was dispatched.
// 0 if ran < 1 (a dispatched process always gets at least 1 unit after overhead),
// else 1 if some ready process beats running (shorter remaining / smaller priority number;
// a tie never preempts, running arrived first)
int should_preempt(int running, int ran) {
    int i, beats;

    if (ran < 1) return 0;

    if (cfg.algorithm != SRT && cfg.algorithm != PREEMPTIVE_PRIORITY)
        return 0;

    for (i = 0; i < nprocs; i++) {
        if (i == running || !procs[i].arrived || procs[i].finished)
            continue;

        if (cfg.algorithm == SRT)
            beats = procs[i].remaining < procs[running].remaining;

        else
            beats = procs[i].priority < procs[running].priority;

        if (beats && can_load(i)) return 1;
    }
    return 0;
}
/* ===== role 3 - omar: round robin ===== */
// all the rr rules live here, the engine just calls these when algorithm == RR

// the queue itself (rq[] and rq_len at the top)
void rq_push(int p) {                                      // add to the back
    for (int i = 0; i < rq_len; i++) {
        if (rq[i] == p) return;
    }
    if (rq_len < MAX_PROCS) {
        rq[rq_len++] = p;
    }
}

void rq_remove(int p) {                                    // take out wherever it is, keep the rest in order
    for (int i = 0; i < rq_len; i++) {
        if (rq[i] == p) {
            for (int j = i; j < rq_len - 1; j++) {
                rq[j] = rq[j + 1];
            }
            rq_len--;
            return;
        }
    }
}

int rq_first(const int *skip) {                            // first in queue not skipped, -1 if none
    for (int i = 0; i < rq_len; i++) {
        int p = rq[i];
        if (!skip || !skip[p]) {
            return p;
        }
    }
    return -1;
}

// engine calls this every time unit t, even during context switch / swap,
// pushes every process whose arrival == t to the back of the queue
void rr_arrivals(int t) {
    for (int i = 0; i < nprocs; i++) {
        if (procs[i].arrival == t) {
            procs[i].arrived = 1;
            rq_push(i);
        }
    }
}

// how long p runs this turn: min(quantum, remaining). overhead never counts
int rr_slice(int p) {
    if (procs[p].remaining < cfg.time_quantum) {
        return procs[p].remaining;
    }
    return cfg.time_quantum;
}

// p's quantum ended at t and it still has time left:
// push p back first, THEN the ones arriving exactly at t (they go behind it).
// engine does NOT call rr_arrivals(t) itself for this t.
// returns 1 if nobody else is waiting -> p just keeps going, no context switch
// (engine still prints a new memory map + new execution line)
int rr_quantum_end(int p, int t) {
    rq_push(p);
    rr_arrivals(t);
    if (rq[0] == p) {
        rq_remove(p);
        return 1;
    }
    return 0;
}

/* ===== role 1 - mo amr: engine ===== */

// main time loop, uses everything above.
// sets procs[i].arrived = 1 when now reaches its arrival (all algorithms), then for rr also calls rr_arrivals
static int arr_done = -1;   // arrivals up to this time are already handled

// marks every process with arrival <= t as arrived (rr: also puts it in the queue, in arrival order)
static void arrive_upto(int t) {
    for (int i = 0; i < nprocs; i++) {
        if (procs[i].arrival > arr_done && procs[i].arrival <= t) {
            if (cfg.algorithm == RR) rr_arrivals(procs[i].arrival);
            else procs[i].arrived = 1;
        }
    }
    if (t > arr_done) arr_done = t;
}

// time of the next arrival after now, -1 if everyone has arrived
static int next_arrival(void) {
    int best = -1;
    for (int i = 0; i < nprocs; i++) {
        if (!procs[i].arrived && procs[i].arrival > now && (best == -1 || procs[i].arrival < best))
            best = procs[i].arrival;
    }
    return best;
}

static int select_next(const int *skip) {
    return cfg.algorithm == RR ? rq_first(skip) : pick_next(skip);
}

void run(void) {
    int skip[MAX_PROCS];
    int checked[MAX_PROCS];        // srt/pprio: already arrived/considered before or during run
    int last = -1;                 // last process that executed (for context switches)
    int cont = -1;                 // rr: process that keeps the CPU with no dispatch overhead
    int done = 0, exec_total = 0, last_term = 0;

    now = 0;
    arr_done = -1;
    arrive_upto(0);

    while (done < nprocs) {
        int p;

        if (cont != -1) {
            p = cont;
            cont = -1;
        } else {
            // 1. pick a process, skipping the ones that cannot be loaded
            memset(skip, 0, sizeof skip);
            p = -1;
            for (;;) {
                int c = select_next(skip);
                if (c == -1) break;
                if (can_load(c)) { p = c; break; }
                log_skip(now, c);
                skip[c] = 1;
            }

            // nothing can run: idle until the next arrival
            if (p == -1) {
                int na = next_arrival();
                if (na == -1) break;           // nothing left that could ever run
                log_idle(now, na);
                now = na;
                arrive_upto(now);
                continue;
            }
            for (int i = 0; i < nprocs; i++) checked[i] = procs[i].arrived;
            if (cfg.algorithm == RR) rq_remove(p);

            // 2. context switch, 3. swapping (both non-preemptive)
            if (last != -1 && last != p && cfg.cs_time > 0) {
                log_cs(now, now + cfg.cs_time, last, p);
                now += cfg.cs_time;
            }
            if (!procs[p].in_ram) now += load_proc(p, now);
            arrive_upto(now);                  // arrivals during the overhead
        }

        // 4. memory map, then execution
        print_map(now, p);
        int start = now;
        last = p;

        if (cfg.algorithm == RR) {
            int slice = rr_slice(p);
            now += slice;
            procs[p].remaining -= slice;
            exec_total += slice;
            log_exec(start, now, p);
            if (procs[p].remaining == 0) {
                arrive_upto(now);
                terminate(now, p);
                done++;
                last_term = now;
            } else {
                arrive_upto(now - 1);          // arrivals during the quantum go ahead of p
                if (rr_quantum_end(p, now)) cont = p;
                arr_done = now;                // rr_quantum_end handled arrivals at now
            }
        } else if (cfg.algorithm == SRT || cfg.algorithm == PREEMPTIVE_PRIORITY) {
            int def_t[MAX_PROCS], def_p[MAX_PROCS], ndef = 0;
            int ran = 0;
            while (procs[p].remaining > 0) {
                now++;
                procs[p].remaining--;
                exec_total++;
                ran++;
                arrive_upto(now);
                if (procs[p].remaining > 0) {
                    if (should_preempt(p, ran)) break;
                    // record newly arrived processes that would preempt p here but cannot fit in RAM
                    int cskip[MAX_PROCS];
                    memset(cskip, 0, sizeof cskip);
                    for (int i = 0; i < nprocs; i++)
                        if (checked[i]) cskip[i] = 1;
                    for (;;) {
                        int c = pick_next(cskip);
                        if (c == -1 || c == p) break;
                        int beats = (cfg.algorithm == SRT)
                            ? (procs[c].remaining < procs[p].remaining)
                            : (procs[c].priority < procs[p].priority);
                        if (!beats) break;
                        def_t[ndef] = now;
                        def_p[ndef] = c;
                        ndef++;
                        checked[c] = 1;
                        cskip[c] = 1;
                    }
                    for (int i = 0; i < nprocs; i++)
                        if (procs[i].arrived) checked[i] = 1;
                }
            }
            log_exec(start, now, p);
            for (int i = 0; i < ndef; i++) log_skip(def_t[i], def_p[i]);
            if (procs[p].remaining == 0) {
                terminate(now, p);
                done++;
                last_term = now;
            }
        } else {                                // FCFS, SJF, PRIORITY: run to the end
            now += procs[p].remaining;
            exec_total += procs[p].remaining;
            procs[p].remaining = 0;
            log_exec(start, now, p);
            arrive_upto(now);
            terminate(now, p);
            done++;
            last_term = now;
        }
    }

    log_util(exec_total, last_term);
}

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

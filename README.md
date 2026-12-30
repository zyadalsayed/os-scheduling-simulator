# CPU Scheduling and Memory Simulator

[![build](https://github.com/zyadalsayed/os-scheduling-simulator/actions/workflows/build.yml/badge.svg)](https://github.com/zyadalsayed/os-scheduling-simulator/actions/workflows/build.yml)
![C](https://img.shields.io/badge/C-GCC-555555)

A single-CPU operating system simulator written in C. It schedules processes with six algorithms, moves them in and out of a limited RAM, and logs what the CPU and memory are doing at every moment.

This was a joint project. Eight of us built it for the Operating Systems course at the German International University (GIU) in Cairo, Winter 2026.

## What it simulates

**Scheduling**

| Algorithm | Picks | Preemptive |
| :--- | :--- | :---: |
| First Come First Served (`FCFS`) | Earliest arrival | No |
| Shortest Job First (`SJF`) | Shortest burst | No |
| Shortest Remaining Time (`SRT`) | Least time left | Yes |
| Priority (`PRIORITY`) | Lowest priority number | No |
| Preemptive Priority (`PREEMPTIVE_PRIORITY`) | Lowest priority number | Yes |
| Round Robin (`RR`) | Next in the queue, for one time quantum | Yes |

**Memory**

- Processes get one contiguous block, placed with **first fit**.
- When a process ends or is swapped out, its block **merges** with the free space next to it.
- If nothing fits, the simulator **swaps out a victim**: the smallest process whose block plus neighbouring free space is big enough. Ties go to the one with more free space around it, then the lowest address.
- A process that can't be loaded at all is skipped without using any time, and tried again later.

**Overhead**

Context switches and swaps take real time while the CPU sits idle, so the final CPU utilization shows what each algorithm actually costs.

## Example

Process P4 needs 25 KB, but the biggest hole is 20 KB, so P1 is swapped out to make room:

```text
T19 to T20: CPU idle, context switch from P2 to P4
T20 to T25: CPU idle, swap out P1 (20 KB) from [20-40], swap in P4 (25 KB) to [20-45]
T25: Memory map before P4 executes
    [0-20] OS 20 KB
    [20-45] P4 25 KB
    [45-50] Hole 5 KB
    [50-80] P3 30 KB
    [80-100] Hole 20 KB
    Backing store: P1 20 KB
T25 to T27: P4 executing in [20-45]
T27: P4 terminated, [20-45] freed, hole is now [20-50]
```

The full input and log are in [`tests/swap_smallest_victim`](tests/swap_smallest_victim).

## Running it

You only need GCC.

```bash
gcc simulator.c -o simulator
./simulator tests/sample_rr/config.txt tests/sample_rr/processes.txt output_log.txt
```

`config.txt` holds the system settings:

```text
RAM_SIZE = 128
OS_SIZE = 48
ALGORITHM = RR
TIME_QUANTUM = 3
CONTEXT_SWITCH_TIME = 1
SWAP_RATE = 10
```

`processes.txt` lists one process per line:

```text
PID ARRIVAL BURST PRIORITY MEMORY_KB
P1 0 5 2 40
P2 1 4 1 20
P3 2 3 3 30
```

Sizes are in KB, and `SWAP_RATE` is how many KB move per time unit.

`bash run_tests.sh` runs 14 scenarios and compares each log with the expected one, line by line.

## Team

| Member | Part |
| :--- | :--- |
| **Mohamed Amr** ([@kniveexe](https://github.com/kniveexe)) | Simulation engine |
| **Mohsen Mohamed Khafagy** ([@CorporalChicken](https://github.com/CorporalChicken)) | Scheduling algorithms |
| **Omar Ahmed Bahaa** ([@omarahmed1048](https://github.com/omarahmed1048)) | Round Robin |
| **Mohammed Hassan Elsayed** ([@Mohassan84](https://github.com/Mohassan84)) | Memory allocation |
| **Zyad Amr Alsayed** ([@zyadalsayed](https://github.com/zyadalsayed)) | Swapping, shared structure and test runner |
| **Momen** ([@momenalguindy123](https://github.com/momenalguindy123)) | Input files and logging |
| **Anas Ossama Mohamed** ([@AnasMuharram](https://github.com/AnasMuharram)) | Preemption |
| **Ahmed** ([@AlR2987](https://github.com/AlR2987)) | Memory map and termination |

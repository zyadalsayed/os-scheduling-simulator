# OS Project: CPU Scheduling and Memory Simulator

Private team repo for INCS102 (Operating Systems), Winter 2026.
**Due Thursday Dec 17, 11:59 pm. Team target: submit Tuesday Dec 15.**

## Files

| Path | What it is |
| --- | --- |
| `simulator.c` | The only file we submit. One section per role. |
| `tests/<name>/` | One folder per test: `config.txt`, `processes.txt`, `expected.txt` |
| `run_tests.sh` | Compiles with the official command and diffs every test |

## Rules

1. Edit only your role's section of `simulator.c`.
2. Never commit straight to `main`. Make a branch, then open a pull request (PR).
3. `main` must always compile: `gcc simulator.c -o simulator`
4. Fetch/pull before you start working, commit small and often.
5. No `math.h` / `ceil()` (no `-lm` in the official command). Use `ceil_div()`.
6. Every new test needs a second person to check its `expected.txt` by hand.

## Branch names

`role1-engine`, `role2-scheduling`, `role3-rr`, `role4-memory`,
`role5-swapping`, `role6-io`, `role7-preemption`, `role8-memmap`

## Adding a test

1. Make a folder `tests/<algorithm>_<what_it_checks>/` (e.g. `tests/srt_arrival_during_cs/`).
2. Put `config.txt`, `processes.txt` and a hand-traced `expected.txt` in it.
3. Get someone else to check `expected.txt`, then commit.

## Running tests

```
bash run_tests.sh
```
On Windows, run it in Git Bash. Test the final version on Linux (Ubuntu VM or WSL) too.

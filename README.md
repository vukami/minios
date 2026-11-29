# MiniOS-Sim

CEN 302 Operating Systems, Project 01 (Fall 2026). A command-line simulator in C11 that shows how an operating system schedules processes, synchronizes threads, handles deadlocks and manages memory.

- **Variant:** v = 32 → extra scheduler **mlfq**, synchronization problem **barber**, allocator **buddy**, page replacement **lfu** (student number kept out of this public repository, as the guide asks)
- **Capstone:** to be chosen before the final
- **Bonus features attempted:** none yet

## Status

| Milestone | Content | Status |
|---|---|---|
| M1 (29 Nov) | Module A: FCFS, SJF, SRTF, priority with aging, RR, Gantt chart, metrics, trace, CSV, compare, tests | done |
| M2 (13 Dec) | Modules B and C, variant problem, `./minios variant` | not started |
| Final (27 Dec) | Module D, variant items, capstone, report, video | not started |

## Build and test

Ubuntu 24.04, GCC:

```bash
make          # builds ./minios with -std=c11 -Wall -Wextra -pthread, zero warnings
make test     # runs every case in tests/cases and prints PASS or FAIL
make clean
```

## Scheduling: `./minios sched`

```bash
./minios sched -a fcfs|sjf|srtf|prio|rr [-q QUANTUM] [-c SWITCH_COST] [--aging N] [--trace] [--csv] FILE
./minios sched --compare [-q QUANTUM] FILE
```

Examples:

```bash
./minios sched -a fcfs --trace tests/sched-io.txt     # every state transition, then Gantt and metrics
./minios sched -a fcfs --csv tests/sched-io.txt       # CSV only: pid,arrival,completion,turnaround,waiting,response
./minios sched -a rr -q 2 tests/rr-worked.txt         # worked example of brief §4 A5
./minios sched -a prio --aging 2 tests/prio-aging.txt
./minios sched -a rr -q 2 -c 1 tests/rr-worked.txt    # each context switch costs 1 idle tick
./minios sched --compare -q 2 tests/rr-worked.txt     # all five algorithms in one table
```

Input format (lines starting with `#` are comments):

```
# pid arrival priority bursts (CPU IO CPU IO ... CPU)
P1 0 3 5 3 2
P2 1 1 3
```

## Design (Module A)

- `src/sched/pcb.h`: the process control block (pid, state, original and current priority, bursts, current burst index, remaining time, READY entry order, metric timestamps).
- `src/sched/workload.c`: reads and validates the input file. Bad input prints one `error:` line to standard error and exits with status 1.
- `src/sched/sim.c`: **one** simulation loop for every algorithm. At each tick: (1) arrivals and I/O completions enter READY in pid order, (2) the running process finishes its burst, uses up its quantum or is preempted, (3) the CPU is dispatched if free, then one tick is executed.
- `src/sched/policy.c`: the pluggable policy. Each algorithm is a `policy_t` with a `key` function (smaller runs first), a preemptive flag, a quantum and an aging step. Ties: earlier entry into READY, then smaller pid.
- `src/sched/report.c`: Gantt chart, per-process table, averages, utilization, throughput, CSV.

Rules decided where the brief leaves room:

- A context switch is counted when the CPU starts a process different from the last process that ran, even if the CPU was idle in between.
- With `-c C`, the dispatched process is RUNNING during the C switch ticks but does not execute; the Gantt chart shows them as IDLE. Response time is measured at dispatch.
- With `--aging N`, the priority gained while waiting stays while the process runs and is reset to the original priority when its CPU burst ends.

## Tests

`tests/cases/NAME.args` holds the arguments, `tests/cases/NAME.expected` the exact expected output. Cases include both check cases of the brief and the guide (`sched-io`, the RR worked example), an I/O return at the same tick as an arrival, SJF, SRTF preemption, priority with aging, RR with switch cost, `--compare` and a malformed input.

## Use of AI tools

Claude (Anthropic) was used to help design and write the Module A code and tests. Every expected output was checked against the check cases in the brief or worked out by hand.

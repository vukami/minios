# MiniOS-Sim

CEN 302 Operating Systems, Project 01 (Fall 2026). A command-line simulator in C11 that shows how an operating system schedules processes, synchronizes threads, handles deadlocks and manages memory.

- **Variant:** v = 32 → extra scheduler **mlfq**, synchronization problem **barber**, allocator **buddy**, page replacement **lfu** (student number kept out of this public repository, as the guide asks)
- **Capstone:** to be chosen before the final
- **Bonus features attempted:** none yet

## Status

| Milestone | Content | Status |
|---|---|---|
| M1 (29 Nov) | Module A: FCFS, SJF, SRTF, priority with aging, RR, Gantt chart, metrics, trace, CSV, compare, tests | done |
| M2 (13 Dec) | Module B: race, producer–consumer with own `csem_t`, dining philosophers, sleeping barber (variant). Module C: Banker's algorithm, deadlock detection and recovery. `./minios variant`, `make tsan` clean | done |
| Final (27 Dec) | Module D, variant items, capstone, report, video | not started |

## Build and test

Ubuntu 24.04, GCC:

```bash
make          # builds ./minios with -std=c11 -Wall -Wextra -pthread, zero warnings
make test     # runs every case in tests/cases and prints PASS or FAIL
make asan     # rebuild with AddressSanitizer + UBSan and run the tests
make tsan     # rebuild with ThreadSanitizer and run every thread command in its safe modes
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

## Synchronization: `./minios sync` (Module B, real threads)

```bash
./minios sync race   -t THREADS -n INCREMENTS [--unsafe]
./minios sync pc     -p PRODUCERS -c CONSUMERS -b BUFFER -n ITEMS [--seed S]
./minios sync philo  -n PHILOSOPHERS -m MEALS --strategy naive|ordered|waiter [--seed S]
./minios sync barber -c CHAIRS -n CUSTOMERS [--seed S]      # variant problem (B4)
```

Examples:

```bash
./minios sync race -t 8 -n 100000 --unsafe            # lost increments: actual < expected
./minios sync pc -p 3 -c 2 -b 4 -n 50 --seed 7        # ends with the exactly-once check
./minios sync philo -n 5 -m 10 --strategy naive       # watchdog prints "DEADLOCK suspected", exit 2
./minios sync barber -c 3 -n 30 --seed 5              # ends with VERIFIED
```

- `src/sync/csem.c`: my counting semaphore `csem_t` (`csem_init`, `csem_wait`, `csem_post`, `csem_destroy`), built only from `pthread_mutex_t` and `pthread_cond_t`. `csem_wait` waits in a `while` loop because of spurious wake-ups.
- `race`: a mutex around the increment; `--unsafe` drops it, so two threads can both load the same value, add 1 and store it back, and one increment is lost.
- `pc`: circular buffer guarded by `empty` and `full` semaphores plus a mutex. Assertions on every operation keep the count in 0..B; at the end every item is checked as consumed exactly once (count and checksum).
- `philo`: `naive` takes left then right and can deadlock (all four Coffman conditions hold); `ordered` always takes the lower-numbered fork first (breaks circular wait); `waiter` lets at most n − 1 philosophers sit (also breaks circular wait). A watchdog thread ends a stuck run within 2 s.
- `barber`: one barber thread, customers arrive at random intervals and leave at once if every chair is taken. A customer takes a chair under the lock and then posts the `customers` semaphore, so the barber can never miss a wake-up. Invariants asserted: never more than CHAIRS waiting, the barber never cuts without a customer, served + turned away = CUSTOMERS.
- At most 64 threads exist at any time and every command ends on its own.

## Deadlocks: `./minios deadlock` (Module C)

```bash
./minios deadlock bank   FILE     # Banker's algorithm: safe sequence, then each request
./minios deadlock detect FILE     # detection; recovery by terminating victims
```

`bank` input (`tests/bank-check.txt` is the check case of the brief):

```
5 3                  # processes, resource types
TOTAL 10 5 7
ALLOC T0 0 1 0       # one ALLOC and one MAX line per process
MAX   T0 7 5 3
REQ   T1 1 0 2       # requests, handled in file order
```

It prints Available and Need, runs the safety algorithm (always the lowest-numbered unfinished process whose Need ≤ Work), then for each request one of `GRANTED`, `DENIED: exceeds need`, `WAIT: resources not available` or `DENIED: unsafe state`. A request is granted only if the state after it is still safe; otherwise the state is left unchanged. After a grant the new Available and safe sequence are printed.

`detect` input:

```
5 3
AVAIL 0 0 0
ALLOC   T0 0 1 0     # one ALLOC and one REQUEST line per process
REQUEST T0 0 0 0
```

A process that holds nothing cannot be deadlocked. The others finish in order (lowest-numbered first) while their Request ≤ Work; whoever cannot finish is deadlocked. While a deadlock exists, the deadlocked process holding the fewest resources in total is terminated (ties: higher pid), its resources go back to Available and detection runs again. Every step is printed.

## Variant: `./minios variant`

```bash
./minios variant STUDENT_NO               # v = N mod 36 and the four picks
./minios variant STUDENT_NO --workload    # personal scheduling input (8 processes)
./minios variant STUDENT_NO --refs        # personal reference string (30 pages)
```

`src/variant/gen.c` is the generator of the brief, unchanged. The order of the `gen_next` calls follows the brief exactly; the check case (N = 220201047) is a test.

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

`tests/cases/NAME.args` holds the arguments, `tests/cases/NAME.expected` the exact expected output. Cases include both check cases of the brief and the guide (`sched-io`, the RR worked example), an I/O return at the same tick as an arrival, SJF, SRTF preemption, priority with aging, RR with switch cost, `--compare` and a malformed input. Module C: the Banker's check case, a file with all four request outcomes, a malformed file, detection with recovery and detection without a deadlock. Variant: the brief's check case for the picks, `--workload` and `--refs`. Module B uses threads and random sleeps, so it is checked by its own assertions and final verification line and by `make tsan`, not by fixed expected output.

## Use of AI tools

Claude (Anthropic) was used to help design and write the code and tests of Modules A, B and C and the variant command. Every expected output was checked against the check cases in the brief or worked out by hand.

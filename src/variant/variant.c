/* ./minios variant (brief §8.1 and §8.2). */
#include "variant/variant.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/util.h"
#include "variant/gen.h"

static uint32_t parse_student_no(const char *s)
{
    char *end;
    errno = 0;
    if (s[0] < '0' || s[0] > '9')
        die("student number must be digits, got '%s'", s);
    unsigned long long v = strtoull(s, &end, 10);
    if (errno != 0 || *end != '\0' || v > UINT32_MAX)
        die("student number must be digits and fit in 32 bits, got '%s'", s);
    return (uint32_t)v;
}

/* v = N mod 36, then each pick is one "digit" of v (§8.1 table). */
static void print_picks(uint32_t n)
{
    static const char *sched[] = {"hrrn", "lottery", "mlfq"};
    static const char *sync[] = {"rw", "barber", "smokers"};
    static const char *alloc[] = {"next", "buddy"};
    static const char *repl[] = {"clock", "lfu"};
    unsigned v = n % 36;
    printf("v = %u\n", v);
    printf("scheduler: %s\n", sched[v % 3]);
    printf("sync problem: %s\n", sync[(v / 3) % 3]);
    printf("allocator: %s\n", alloc[(v / 9) % 2]);
    printf("page replacement: %s\n", repl[(v / 18) % 2]);
}

/* Personal scheduling input in the format of §4 A1. The order of the
 * gen_next calls is fixed by the brief, so it must not change. */
static void print_workload(uint32_t n)
{
    gen_seed(n);
    unsigned arrival = 0;
    for (int i = 1; i <= 8; i++) {
        arrival += gen_next(4);
        unsigned priority = gen_next(5);
        unsigned count = 1 + 2 * gen_next(3);   /* 1, 3 or 5 bursts: CPU (IO CPU)* */
        printf("P%d %u %u", i, arrival, priority);
        for (unsigned b = 0; b < count; b++)
            printf(" %u", 1 + gen_next(8));
        putchar('\n');
    }
}

/* Personal page reference string: 30 page numbers in 0..7. */
static void print_refs(uint32_t n)
{
    gen_seed(n);
    for (int i = 0; i < 30; i++)
        printf(i ? " %u" : "%u", gen_next(8));
    putchar('\n');
}

int variant_main(int argc, char *argv[])
{
    if (argc < 1 || argc > 2)
        die("usage: ./minios variant STUDENT_NO [--workload | --refs]");
    uint32_t n = parse_student_no(argv[0]);
    if (argc == 1)
        print_picks(n);
    else if (strcmp(argv[1], "--workload") == 0)
        print_workload(n);
    else if (strcmp(argv[1], "--refs") == 0)
        print_refs(n);
    else
        die("unknown option '%s' (use --workload or --refs)", argv[1]);
    return 0;
}

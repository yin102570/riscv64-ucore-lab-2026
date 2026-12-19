#include <ulib.h>
#include <stdio.h>
#include <string.h>

#define JOBS 3

static const uint32_t service_ticks[JOBS] = {18, 6, 12};
static const uint32_t weights[JOBS] = {1, 2, 4};

static void
run_job(uint32_t target)
{
    uint32_t start = lab6_getrunticks();
    volatile uint32_t checksum = (uint32_t)getpid();
    while ((uint32_t)(lab6_getrunticks() - start) < target) {
        checksum = checksum * 1664525U + 1013904223U;
    }
    cprintf("BENCH_DONE pid=%d target_ticks=%d checksum=%d\n",
            getpid(), target, checksum);
    exit(0);
}

int
main(void)
{
    int pids[JOBS];
    memset(pids, 0, sizeof(pids));

    for (int i = 0; i < JOBS; i++) {
        lab6_setschedhint(service_ticks[i]);
        lab6_setpriority(weights[i]);
        pids[i] = fork();
        if (pids[i] == 0) {
            run_job(service_ticks[i]);
        }
        if (pids[i] < 0) {
            panic("schedbench fork failed\n");
        }
    }

    cprintf("schedbench: jobs created in long, short, medium order\n");
    for (int i = 0; i < JOBS; i++) {
        int status = 0;
        if (waitpid(pids[i], &status) != 0) {
            panic("schedbench wait failed\n");
        }
    }
    cprintf("schedbench pass.\n");
    return 0;
}

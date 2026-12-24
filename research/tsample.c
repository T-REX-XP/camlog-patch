// tsample pid seconds: each thread's CPU time, and where the running ones are, read from /proc/pid/as (read-only).
#include <devctl.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sched.h>
#include <sys/debug.h>
#include <sys/neutrino.h>
#include <sys/procfs.h>
#include <sys/states.h>
#include <time.h>
#include <unistd.h>
#define MAXT 256
#define MAXH 8192
static struct { int tid; unsigned ip; unsigned n; } hit[MAXH];
static unsigned long long first[MAXT], last[MAXT];
static unsigned char seen[MAXT], prio[MAXT];
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(int c, char **v)
{
    if (c < 3) return 0;
    char path[64]; int i, looks = 0, used = 0;
    snprintf(path, sizeof path, "/proc/%s/as", v[1]);
    int fd = open(path, O_RDONLY);
    if (fd < 0) { perror(path); return 1; }
    struct sched_param p; memset(&p, 0, sizeof p); p.sched_priority = 30; sched_setscheduler(0, SCHED_RR, &p);
    const double t0 = now(), end = t0 + atof(v[2]);
    while (now() < end) {
        procfs_status s; memset(&s, 0, sizeof s); s.tid = 1;
        while (devctl(fd, DCMD_PROC_TIDSTATUS, &s, sizeof s, 0) == EOK) {
            const int t = s.tid;
            if (t < MAXT) {
                if (!seen[t]) { seen[t] = 1; first[t] = s.sutime; }
                last[t] = s.sutime; prio[t] = s.priority;
                if (s.state == STATE_RUNNING || s.state == STATE_READY) {
                    const unsigned ip = (unsigned)s.ip;
                    for (i = 0; i < used && (hit[i].tid != t || hit[i].ip != ip); i++) {}
                    if (i < MAXH) { if (i == used) { hit[i].tid = t; hit[i].ip = ip; used++; } hit[i].n++; }
                }
            }
            memset(&s, 0, sizeof s); s.tid = t + 1;
        }
        looks++;
        usleep(4000);
    }
    const double wall = now() - t0;
    printf("%d looks in %.1f s\n", looks, wall);
    for (i = 1; i < MAXT; i++) if (seen[i] && last[i] > first[i])
        printf("T %d prio %d cpu %.2f%% of a core\n", i, prio[i], (last[i] - first[i]) / 1e7 / wall);
    for (i = 0; i < used; i++) printf("H %d %08x %u\n", hit[i].tid, hit[i].ip, hit[i].n);
    return 0;
}

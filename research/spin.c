// spin seconds: keeps all cores at full clock with threads of the lowest priority, which run only when nothing else wants to.
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syspage.h>
#include <unistd.h>
static void *run(void *p) { for (;;) {} return p; }
int main(int c, char **v)
{
    if (c < 2 || atoi(v[1]) < 1) return 0;
    struct sched_param p; pthread_t t; int i;
    memset(&p, 0, sizeof p); p.sched_priority = 1;
    if (sched_setscheduler(0, SCHED_RR, &p) < 0) return 1;
    for (i = 0; i < _syspage_ptr->num_cpu; i++) pthread_create(&t, 0, run, 0);
    p.sched_priority = 10; pthread_setschedparam(pthread_self(), SCHED_RR, &p);
    sleep(atoi(v[1]));
    return 0;
}

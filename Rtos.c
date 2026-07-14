
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>
#include <sched.h>
#include <string.h>
#include <sys/mman.h>

#define PERIOD_NS      1000000L      // 1 ms
#define ITERATIONS     10000

/*-------------------------------------------------------------*/
static inline long diff_ns(struct timespec a, struct timespec b)
{
    return (a.tv_sec - b.tv_sec) * 1000000000L +
           (a.tv_nsec - b.tv_nsec);
}

/*-------------------------------------------------------------*/
static inline void timespec_add_ns(struct timespec *t, long ns)
{
    t->tv_nsec += ns;

    while (t->tv_nsec >= 1000000000L)
    {
        t->tv_nsec -= 1000000000L;
        t->tv_sec++;
    }
}

/*-------------------------------------------------------------*/
void *rt_thread(void *arg)
{
    struct timespec wakeup;
    struct timespec now;
    struct timespec exec_start;
    struct timespec exec_end;

    long jitter;
    long exec_time;

    long min_jitter = 1000000000L;
    long max_jitter = -1000000000L;
    long total_jitter = 0;

    clock_gettime(CLOCK_MONOTONIC, &wakeup);

    printf("\nStarting 1 kHz Real-Time Loop...\n\n");

    for(int i = 0; i < ITERATIONS; i++)
    {
        timespec_add_ns(&wakeup, PERIOD_NS);

        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME,  &wakeup, NULL);

        clock_gettime(CLOCK_MONOTONIC, &now);

        jitter = diff_ns(now, wakeup);

        if(jitter < min_jitter)  min_jitter = jitter;

        if(jitter > max_jitter) max_jitter = jitter;

        total_jitter += jitter;

        clock_gettime(CLOCK_MONOTONIC, &exec_start);

        /*
         * ---------------------------------------
         * space for real-time work
         * ---------------------------------------
         */

        volatile double x = 0;

        for(int j = 0; j < 500; j++)
            x += j * 0.001;

        /*
         * ---------------------------------------
         */

        clock_gettime(CLOCK_MONOTONIC, &exec_end);

        exec_time = diff_ns(exec_end, exec_start);

        if(i % 100 == 0)
        {
            printf("Cycle %-5d | Jitter = %8ld ns | Exec = %8ld ns\n", i, jitter, exec_time);
        }
    }

    printf("\n=====================================\n");
    printf("Test Finished\n");
    printf("=====================================\n");

    printf("Min Jitter : %ld ns\n", min_jitter);
    printf("Max Jitter : %ld ns\n", max_jitter);
    printf("Avg Jitter : %.2f ns\n", (double)total_jitter / ITERATIONS);

    return NULL;
}

/*-------------------------------------------------------------*/
int main()
{
    pthread_t thread;
    pthread_attr_t attr;
    struct sched_param param;

    printf("\nPREEMPT_RT Jitter Test\n");

    /* Lock memory */
    if(mlockall(MCL_CURRENT | MCL_FUTURE))
    {
        perror("mlockall");
    }

    pthread_attr_init(&attr);

    pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);

    pthread_attr_setschedpolicy(&attr, SCHED_FIFO);

    param.sched_priority = 80;

    pthread_attr_setschedparam(&attr, &param);

    int ret = pthread_create(&thread, &attr,rt_thread, NULL);

    if(ret)
    {
        printf("pthread_create failed : %s\n",
               strerror(ret));
        return -1;
    }

    pthread_join(thread, NULL);

    return 0;
}

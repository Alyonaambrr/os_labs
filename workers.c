#include <stdio.h>
#include <time.h>
#include <iso646.h>
#include <pthread.h>

#include "./include/monitor.h"

const int CNT_MAX = 42;
const struct timespec second = { .tv_sec = 1, .tv_nsec = 0 };

void* provider_worker(void* arg) {
    printf("provider thread was born\n");

    monitor_t* monitor = (monitor_t*)arg;

    int cnt = 1;
    while (cnt <= CNT_MAX) {
        pthread_mutex_lock(monitor->mutex);

        while (monitor->ready)
            pthread_cond_wait(monitor->can_produce, monitor->mutex);

        monitor->data = cnt;
        monitor->ready = true;
        printf("\tprovider produced event #%d\n", cnt++);
        pthread_cond_signal(monitor->can_process);

        pthread_mutex_unlock(monitor->mutex);

        if (cnt <= CNT_MAX)
            nanosleep(&second, NULL);
    }

    printf("provider thread died\n");
    return NULL;
}

void* consumer_worker(void* arg) {
    printf("consumer thread was born\n");

    monitor_t* monitor = (monitor_t*)arg;

    bool finish = false;
    while (not finish) {
        pthread_mutex_lock(monitor->mutex);

        while (not monitor->ready)
            pthread_cond_wait(monitor->can_process, monitor->mutex);

        int cnt = monitor->data;
        monitor->ready = false;
        printf("\tconsumer processed event #%d\n", cnt);
        pthread_cond_signal(monitor->can_produce);

        pthread_mutex_unlock(monitor->mutex);

        finish = (cnt == CNT_MAX);
    }

    printf("consumer thread died\n");
    return NULL;
}

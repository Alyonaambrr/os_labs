#define _POSIX_C_SOURCE 200809L

#include "monitor.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum { CNT_MAX = 42 };

static void wait_one_second(void) {
    struct timespec remaining = { .tv_sec = 1 };
    while (nanosleep(&remaining, &remaining) == -1) {
        if (errno != EINTR) {
            perror("nanosleep");
            exit(EXIT_FAILURE);
        }
    }
}

static void* provider_worker(void* arg) {
    monitor_t* monitor = arg;

    for (int id = 1; id <= CNT_MAX; ++id) {
        wait_one_second();
        const event_t event = { .id = id };
        monitor_send(monitor, &event);
    }

    return NULL;
}

static void* consumer_worker(void* arg) {
    monitor_t* monitor = arg;

    for (int i = 0; i < CNT_MAX; ++i)
        monitor_process(monitor);

    return NULL;
}

int main(void) {
    monitor_t monitor;
    pthread_t provider_thread;
    pthread_t consumer_thread;

    setbuf(stdout, NULL);
    monitor_init(&monitor);

    check_pthread(pthread_create(&provider_thread, NULL, provider_worker, &monitor));
    check_pthread(pthread_create(&consumer_thread, NULL, consumer_worker, &monitor));

    check_pthread(pthread_join(provider_thread, NULL));
    check_pthread(pthread_join(consumer_thread, NULL));

    monitor_destroy(&monitor);
    return 0;
}

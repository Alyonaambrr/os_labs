#include "monitor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void check_pthread(int error) {
    if (error != 0) {
        fprintf(stderr, "pthread: %s\n", strerror(error));
        exit(EXIT_FAILURE);
    }
}

void monitor_init(monitor_t* monitor) {
    check_pthread(pthread_mutex_init(&monitor->mutex, NULL));
    check_pthread(pthread_cond_init(&monitor->changed, NULL));
    monitor->event = NULL;
}

void monitor_destroy(monitor_t* monitor) {
    check_pthread(pthread_cond_destroy(&monitor->changed));
    check_pthread(pthread_mutex_destroy(&monitor->mutex));
}

void monitor_send(monitor_t* monitor, const event_t* event) {
    check_pthread(pthread_mutex_lock(&monitor->mutex));

    monitor->event = event;
    printf("provider produced event #%d\n", event->id);
    check_pthread(pthread_cond_signal(&monitor->changed));

    while (monitor->event != NULL)
        check_pthread(pthread_cond_wait(&monitor->changed, &monitor->mutex));

    check_pthread(pthread_mutex_unlock(&monitor->mutex));
}

void monitor_process(monitor_t* monitor) {
    check_pthread(pthread_mutex_lock(&monitor->mutex));

    while (monitor->event == NULL)
        check_pthread(pthread_cond_wait(&monitor->changed, &monitor->mutex));

    printf("consumer processed event #%d\n", monitor->event->id);
    monitor->event = NULL;
    check_pthread(pthread_cond_signal(&monitor->changed));

    check_pthread(pthread_mutex_unlock(&monitor->mutex));
}

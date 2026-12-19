#ifndef MONITOR_H
#define MONITOR_H

#include <pthread.h>

typedef struct {
    int id;
} event_t;

typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t changed;
    const event_t* event;
} monitor_t;

void check_pthread(int error);
void monitor_init(monitor_t* monitor);
void monitor_destroy(monitor_t* monitor);
void monitor_send(monitor_t* monitor, const event_t* event);
void monitor_process(monitor_t* monitor);

#endif

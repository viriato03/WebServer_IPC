// thread_pool.h
#ifndef THREAD_POOL_H
#define THREAD_POOL_H

#include <pthread.h>

#include "config.h"
#include "semaphores.h"
#include "shared_mem.h"

typedef struct {
    pthread_t *threads;
    int num_threads;

    // Internal synchronization
    pthread_mutex_t lock;
    pthread_cond_t notify;

    // Internal queue
    int *task_queue;
    int queue_front;
    int queue_rear;
    int queue_count;
    int queue_size;

    server_config_t *config;
    semaphores_t *sems;
    shared_data_t *data;

    void (*handler)(server_config_t *, int, shared_data_t *, semaphores_t *);
    int shutdown;
} thread_pool_t;

thread_pool_t *create_thread_pool(server_config_t *config, int queue_size,
                                  semaphores_t *sems, shared_data_t *data,
                                  void (*handler)(server_config_t *, int,
                                                  shared_data_t *,
                                                  semaphores_t *));

void thread_pool_submit(thread_pool_t *pool, int client_fd);

void destroy_thread_pool(thread_pool_t *pool);

#endif

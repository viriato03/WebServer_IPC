// thread_pool.c
#include "thread_pool.h"
#include "config.h"
#include "http.h"
#include "logger.h"
#include "stats.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>


void *worker_thread(void *arg) {
    thread_pool_t *pool = (thread_pool_t *) arg;

    while (1) {
        pthread_mutex_lock(&pool->lock);

        while (pool->queue_count == 0 && !pool->shutdown) {
            pthread_cond_wait(&pool->notify, &pool->lock);
        }

        if (pool->shutdown) {
            pthread_mutex_unlock(&pool->lock);
            break;
        }

        int client_fd = pool->task_queue[pool->queue_front];
        pool->queue_front = (pool->queue_front + 1) % pool->queue_size;
        pool->queue_count--;

        pthread_mutex_unlock(&pool->lock);

        pool->handler(pool->config, client_fd, pool->data, pool->sems);
    }
    return NULL;
}

thread_pool_t *create_thread_pool(server_config_t *config, int queue_size,
                                  semaphores_t *sems, shared_data_t *data,
                                  void (*handler)(server_config_t *, int,
                                                  shared_data_t *,
                                                  semaphores_t *)) {
    thread_pool_t *pool = malloc(sizeof(thread_pool_t));
    int num_threads = config->threads_per_worker;

    pool->threads = malloc(sizeof(pthread_t) * num_threads);
    pool->num_threads = num_threads;
    pool->sems = sems;
    pool->data = data;
    pool->handler = handler;
    pool->config = config;
    pool->shutdown = 0;

    // Initialize internal queue
    pool->task_queue = malloc(sizeof(int) * queue_size);
    pool->queue_size = queue_size;
    pool->queue_front = 0;
    pool->queue_rear = 0;
    pool->queue_count = 0;

    // Initialize synchronization primitives
    pthread_mutex_init(&pool->lock, NULL);
    pthread_cond_init(&pool->notify, NULL);

    for (int i = 0; i < num_threads; i++) {
        pthread_create(&pool->threads[i], NULL, worker_thread, pool);
    }

    return pool;
}

void thread_pool_submit(thread_pool_t *pool, int client_fd) {
    pthread_mutex_lock(&pool->lock);

    if (pool->queue_count < pool->queue_size) {
        pool->task_queue[pool->queue_rear] = client_fd;
        pool->queue_rear = (pool->queue_rear + 1) % pool->queue_size;
        pool->queue_count++;
        pthread_cond_signal(&pool->notify);
    } else {
        const char *body = "Server is busy, please try again later.";
        send_http_response(client_fd, 503, "Service Unavailable", "text/plain",
                           body, strlen(body));
        log_request(LOG_LEVEL_WARN, pool->sems->log_mutex, client_fd, "unknown",
                    "UNKNOWN", 503, strlen(body));
        simple_log(pool->sems->log_mutex, LOG_LEVEL_WARN, "thread_pool",
                   "Thread pool queue full, dropped request %d", client_fd);
        update_stats(pool->data, pool->sems, strlen(body), 503, 0, 0);
        close(client_fd);
    }

    pthread_mutex_unlock(&pool->lock);
}

void destroy_thread_pool(thread_pool_t *pool) {
    if (pool == NULL) { return; }

    pthread_mutex_lock(&pool->lock);
    pool->shutdown = 1;
    pthread_cond_broadcast(&pool->notify);
    pthread_mutex_unlock(&pool->lock);

    // Join all threads
    for (int i = 0; i < pool->num_threads; i++) {
        pthread_join(pool->threads[i], NULL);
    }

    pthread_mutex_destroy(&pool->lock);
    pthread_cond_destroy(&pool->notify);

    free(pool->task_queue);
    free(pool->threads);
    free(pool);
}

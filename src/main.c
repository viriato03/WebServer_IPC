#include "config.h"
#include "logger.h"
#include "master.h"
#include "semaphores.h"
#include "stats.h"
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

extern sig_atomic_t keep_running;

server_config_t config = {.port = 8080,
                          .num_workers = 4,
                          .document_root = "/var/www/html",
                          .threads_per_worker = 10,
                          .max_queue_size = 100,
                          .cache_size_mb = 64,
                          .timeout_seconds = 30,
                          .log_level = LOG_LEVEL_INFO,
                          .log_file = "access.log"};

typedef struct {
    shared_data_t *data;
    semaphores_t *sems;
} stats_thread_args_t;

void *stats_thread_func(void *arg) {
    stats_thread_args_t *args = (stats_thread_args_t *) arg;
    while (keep_running) {
        sleep(30);
        if (keep_running) { print_stats(args->data, args->sems); }
    }
    free(args);
    return NULL;
}

int main() {
    if (load_config("server.conf", &config) != 0) {
        simple_log(NULL, LOG_LEVEL_ERROR, "main", "Failed to load config");
        return 1;
    }

    simple_log(NULL, LOG_LEVEL_INFO, "main",
               "Configuration loaded successfully");
    log_config();

    shared_data_t *shm_data = create_shared_memory();
    if (shm_data == NULL) {
        simple_log(NULL, LOG_LEVEL_ERROR, "main",
                   "Failed to create shared memory");
        return 1;
    }
    simple_log(NULL, LOG_LEVEL_INFO, "main", "Shared memory initialized");

    init_stats(shm_data);

    semaphores_t sems;
    if (init_semaphores(&sems, config.max_queue_size) != 0) {
        simple_log(NULL, LOG_LEVEL_ERROR, "main",
                   "Failed to initialize semaphores");
        return 1;
    }

    simple_log(NULL, LOG_LEVEL_INFO, "main",
               "Semaphores initialized successfully");

    int sockfd = create_server_socket(config.port);
    if (sockfd < 0) {
        simple_log(NULL, LOG_LEVEL_ERROR, "main",
                   "Failed to create server socket, err: %d", sockfd);
        destroy_semaphores(&sems);
        return 1;
    }

    simple_log(NULL, LOG_LEVEL_INFO, "main",
               "Server socket created successfully");

    simple_log(NULL, LOG_LEVEL_INFO, "main",
               "Listening for connections on port %d", config.port);

    int ipc_sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, ipc_sockets) < 0) {
        simple_log(NULL, LOG_LEVEL_ERROR, "main",
                   "Failed to create IPC socketpair");
        return 1;
    }

    simple_log(NULL, LOG_LEVEL_INFO, "main", "Spawning %d worker processes",
               config.num_workers);

    spawn_workers(&config, &sems, shm_data, ipc_sockets[1]);

    close(ipc_sockets[1]);

    // Start stats thread
    pthread_t stats_thread;
    stats_thread_args_t *stats_args = malloc(sizeof(stats_thread_args_t));
    stats_args->data = shm_data;
    stats_args->sems = &sems;
    if (pthread_create(&stats_thread, NULL, stats_thread_func, stats_args) !=
        0) {
        simple_log(NULL, LOG_LEVEL_ERROR, "main",
                   "Failed to create stats thread");
    }

    struct sigaction sa;
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;// Disable SA_RESTART

    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    while (keep_running) {
        simple_log(NULL, LOG_LEVEL_DEBUG, "main", "Keep Running %d",
                   keep_running);

        simple_log(NULL, LOG_LEVEL_DEBUG, "main",
                   "Waiting for new connections...");

        simple_log(NULL, LOG_LEVEL_DEBUG, "main", "Current queue count: %d",
                   shm_data->queue.count);

        simple_log(NULL, LOG_LEVEL_DEBUG, "main",
                   "Current active connections: %d",
                   shm_data->stats.active_connections);

        simple_log(NULL, LOG_LEVEL_DEBUG, "main", "Total requests so far: %ld",
                   shm_data->stats.total_requests);

        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_fd =
                accept(sockfd, (struct sockaddr *) &client_addr, &client_len);

        simple_log(NULL, LOG_LEVEL_DEBUG, "main", "Accept returned FD: %d",
                   client_fd);

        if (client_fd < 0) {
            if (keep_running == 0) { break; }
            if (keep_running) {
                simple_log(NULL, LOG_LEVEL_ERROR, "main", "Accept failed");
            }
            continue;
        }

        simple_log(NULL, LOG_LEVEL_DEBUG, "main",
                   "New connection accepted from FD: %d", client_fd);

        enqueue_connection(shm_data, &sems, client_fd, ipc_sockets[0]);
        close(client_fd);
    }

    simple_log(NULL, LOG_LEVEL_INFO, "main", "Exiting gracefully...");

    // Cancel stats thread to ensure it doesn't sleep for 30s during shutdown
    pthread_cancel(stats_thread);
    pthread_join(stats_thread, NULL);

    for (int i = 0; i < config.num_workers; ++i) { wait(NULL); }
    simple_log(NULL, LOG_LEVEL_DEBUG, "main", "All workers collected.");

    close(sockfd);
    simple_log(NULL, LOG_LEVEL_DEBUG, "main", "Server socket closed.");

    print_stats(shm_data, &sems);

    destroy_semaphores(&sems);
    simple_log(NULL, LOG_LEVEL_DEBUG, "main", "Semaphores destroyed.");

    destroy_shared_memory(shm_data);
    simple_log(NULL, LOG_LEVEL_DEBUG, "main", "Shared memory destroyed.");

    return 0;
}

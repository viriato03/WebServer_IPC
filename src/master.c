// master.c
#include "http.h"
#include "ipc.h"
#include "logger.h"
#include "semaphores.h"
#include "shared_mem.h"
#include "stats.h"
#include "worker.h"
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

volatile sig_atomic_t keep_running = 1;

void signal_handler(int _) {
    (void) _;
    keep_running = 0;
}

int create_server_socket(int port) {
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);

    if (sockfd < 0) { return -1; }

    int opt = 1;

    setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;

    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    int err = bind(sockfd, (struct sockaddr *) &addr, sizeof(addr));
    if (err < 0) {
        close(sockfd);
        return err;
    }

    err = listen(sockfd, 128);
    if (err < 0) {
        close(sockfd);
        return err;
    }

    return sockfd;
}

void enqueue_connection(shared_data_t *data, semaphores_t *sems, int client_fd,
                        int ipc_socket_write) {
    if (sem_trywait(sems->empty_slots) != 0) {
        if (errno == EAGAIN) {
            const char *body = "Server is busy, please try again later.";
            send_http_response(client_fd, 503, "Service Unavailable",
                               "text/plain", body, strlen(body));
            simple_log(sems->log_mutex, LOG_LEVEL_WARN, "master",
                       "Queue full, dropped connection from FD %d", client_fd);
            log_request(LOG_LEVEL_WARN, sems->log_mutex, client_fd, "UNKNOWN",
                        "UNKNOWN", 503, strlen(body));
            update_stats(data, sems, strlen(body), 503, 0, 0);
            return;
        }
    }
    sem_wait(sems->queue_mutex);

    data->queue.sockets[data->queue.rear] = client_fd;
    data->queue.rear = (data->queue.rear + 1) % MAX_QUEUE_SIZE;
    data->queue.count++;

    if (send_fd(ipc_socket_write, client_fd) < 0) {
        simple_log(sems->log_mutex, LOG_LEVEL_ERROR, "master",
                   "Failed to send FD: %s", strerror(errno));
    }

    sem_post(sems->queue_mutex);
    sem_post(sems->filled_slots);
}

void spawn_workers(server_config_t *config, semaphores_t *sems,
                   shared_data_t *data, int ipc_socket_read) {
    for (int i = 0; i < config->num_workers; ++i) {
        pid_t pid = fork();
        if (pid == 0) {
            // Child process
            worker_main(config, sems, data, ipc_socket_read);
        } else if (pid < 0) {
            simple_log(NULL, LOG_LEVEL_ERROR, "master",
                       "Failed to fork worker process");
        }
    }
}

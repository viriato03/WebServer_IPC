#include "worker.h"
#include "http.h"
#include "ipc.h"
#include "logger.h"
#include "stats.h"
#include "thread_pool.h"
#include "cache.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

extern sig_atomic_t keep_running;

void send_error_page(int client_fd, int status_code, const char *status_msg,
                     const char *req_method, const char *req_path,
                     server_config_t *config, shared_data_t *data,
                     semaphores_t *sems, struct timespec start) {
    char file_path[1024];
    snprintf(file_path, sizeof(file_path), "%serror/%d.html",
             config->document_root, status_code);

    struct stat st;
    char *body = NULL;
    size_t body_len = 0;
    int file_fd = open(file_path, O_RDONLY);
    int allocated = 0;

    if (file_fd >= 0) {
        if (fstat(file_fd, &st) == 0) {
            body = malloc(st.st_size);
            if (body) {
                if (read(file_fd, body, st.st_size) == st.st_size) {
                    body_len = st.st_size;
                    allocated = 1;
                } else {
                    free(body);
                    body = NULL;
                }
            }
        }
        close(file_fd);
    }

    if (!body) {
        const char *default_msg;
        if (status_code == 404) default_msg = "404 Not Found";
        else if (status_code == 500)
            default_msg = "500 Internal Server Error";
        else if (status_code == 403)
            default_msg = "403 Forbidden";
        else if (status_code == 400)
            default_msg = "Bad Request";
        else
            default_msg = "Error";

        body = (char *) default_msg;
        body_len = strlen(default_msg);
    }

    log_request(LOG_LEVEL_INFO, NULL, client_fd, req_method, req_path,
                status_code, body_len);

    struct timespec end;
    clock_gettime(CLOCK_MONOTONIC, &end);
    long elapsed_ms = (end.tv_sec - start.tv_sec) * 1000 +
                      (end.tv_nsec - start.tv_nsec) / 1000000;
    update_stats(data, sems, body_len, status_code, elapsed_ms, 0);

    send_http_response(client_fd, status_code, status_msg, "text/html", body,
                       body_len);

    if (allocated) { free(body); }
}

const char *get_mime_type(const char *filename) {
    const char *dot = strrchr(filename, '.');
    if (!dot) return "application/octet-stream";
    if (strcmp(dot, ".html") == 0) return "text/html";
    if (strcmp(dot, ".css") == 0) return "text/css";
    if (strcmp(dot, ".js") == 0) return "application/javascript";
    if (strcmp(dot, ".jpg") == 0 || strcmp(dot, ".jpeg") == 0)
        return "image/jpeg";
    if (strcmp(dot, ".png") == 0) return "image/png";
    if (strcmp(dot, ".gif") == 0) return "image/gif";
    if (strcmp(dot, ".pdf") == 0) return "application/pdf";
    return "text/plain";
}

void handle_client(server_config_t *config, int client_fd, shared_data_t *data,
                   semaphores_t *sems) {
    update_active_connections(data, sems, 1);
    char buffer[4096];
    ssize_t bytes_read = recv(client_fd, buffer, sizeof(buffer) - 1, 0);

    if (bytes_read < 0) {
        simple_log(NULL, LOG_LEVEL_ERROR, "handle_client",
                   "recv failed on FD %d: %s", client_fd, strerror(errno));
    }

    simple_log(NULL, LOG_LEVEL_DEBUG, "handle_client", "Handling client FD %d",
               client_fd);
    simple_log(NULL, LOG_LEVEL_DEBUG, "handle_client",
               "Received %zd bytes from client FD %d", bytes_read, client_fd);

    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    if (bytes_read > 0) {
        buffer[bytes_read] = '\0';
        simple_log(NULL, LOG_LEVEL_DEBUG, "handle_client",
                   "Request from client FD %d:\n%s", client_fd, buffer);
        http_request_t req;

        if (parse_http_request(buffer, &req) == 0) {
            char file_path[1024];

            if (strstr(req.path, "..")) {
                send_error_page(client_fd, 403, "Forbidden", req.method,
                                req.path, config, data, sems, start);
                update_active_connections(data, sems, -1);
                close(client_fd);
                return;
            }

            snprintf(file_path, sizeof(file_path), "%s%s",
                     config->document_root, req.path);

            struct stat path_stat;
            if (stat(file_path, &path_stat) == 0 &&
                S_ISDIR(path_stat.st_mode)) {
                if (file_path[strlen(file_path) - 1] != '/') {
                    strcat(file_path, "/");
                }
                strcat(file_path, "index.html");
            }

            size_t file_size = 0;
            char *response_body = cache_get(file_path, &file_size);
            int cache_hit = 1;

            if (!response_body) {
                cache_hit = 0;
                int file_fd = open(file_path, O_RDONLY);
                if (file_fd >= 0) {
                    fstat(file_fd, &path_stat);
                    file_size = path_stat.st_size;

                    response_body = malloc(file_size);
                    if (response_body) {
                        if (read(file_fd, response_body, file_size) == (ssize_t) file_size) {
                            cache_put(file_path, response_body, file_size);
                        } else {
                            free(response_body);
                            response_body = NULL;
                        }
                    }
                    close(file_fd);
                }
            }

            if (response_body) {

                // if (cache_hit) {
                //     printf("\n[DEBUG] >>> CACHE HIT! Served from RAM <<<\n");
                // } else {
                //     printf("\n[DEBUG] ... Cache Miss (Read from Disk) ...\n");
                // }

                const char *mime_type = get_mime_type(file_path);
                log_request(LOG_LEVEL_INFO, NULL, client_fd, req.method,
                            req.path, 200, file_size);

                clock_gettime(CLOCK_MONOTONIC, &end);
                long elapsed_ms = (end.tv_sec - start.tv_sec) * 1000 +
                                  (end.tv_nsec - start.tv_nsec) / 1000000;

                update_stats(data, sems, file_size, 200, elapsed_ms, cache_hit);

                send_http_response(client_fd, 200, "OK", mime_type,
                                   response_body, file_size);

                free(response_body);
            } else {
                send_error_page(client_fd, 404, "Not Found", req.method,
                                req.path, config, data, sems, start);
            }

        } else {
            send_error_page(client_fd, 400, "Bad Request", "UNKNOWN", "UNKNOWN",
                            config, data, sems, start);
        }
    }
    update_active_connections(data, sems, -1);
    close(client_fd);
}

void worker_main(server_config_t *config, semaphores_t *sems,
                 shared_data_t *data, int ipc_socket) {
    simple_log(sems->log_mutex, LOG_LEVEL_INFO, "worker",
               "Worker process started (PID: %d)", getpid());

    cache_init(config->cache_size_mb);

    thread_pool_t *pool = create_thread_pool(config, MAX_QUEUE_SIZE, sems, data,
                                             handle_client);

    simple_log(sems->log_mutex, LOG_LEVEL_INFO, "worker",
               "Thread pool created with %d threads, for worker %d",
               config->threads_per_worker, getpid());

    while (keep_running) {
        if (sem_wait(sems->filled_slots) != 0) {
            if (!keep_running) break;
            continue;
        }

        if (!keep_running) break;

        sem_wait(sems->queue_mutex);

        int dummy_fd = data->queue.sockets[data->queue.front];
        data->queue.front = (data->queue.front + 1) % MAX_QUEUE_SIZE;
        data->queue.count--;

        sem_post(sems->queue_mutex);
        sem_post(sems->empty_slots);

        int client_fd = recv_fd(ipc_socket);

        simple_log(
                sems->log_mutex, LOG_LEVEL_DEBUG, "worker",
                "Worker %d dequeued client FD %d (dummy: %d), queue count: %d",
                getpid(), client_fd, dummy_fd, data->queue.count);

        if (client_fd >= 0) {
            thread_pool_submit(pool, client_fd);
        } else {
            simple_log(sems->log_mutex, LOG_LEVEL_ERROR, "worker",
                       "Failed to receive FD from master: %s", strerror(errno));
        }
    }

    simple_log(sems->log_mutex, LOG_LEVEL_INFO, "worker",
               "Worker process exiting (PID: %d)", getpid());

    destroy_thread_pool(pool);
    simple_log(sems->log_mutex, LOG_LEVEL_INFO, "worker",
               "Thread pool destroyed for worker %d", getpid());

    cache_destroy();

    exit(0);
}
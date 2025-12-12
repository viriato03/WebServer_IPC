// logger.c
#include "logger.h"
#include "config.h"
#include <arpa/inet.h>
#include <semaphore.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>

static void check_and_clear_log(const char *filename, int cache_size_mb) {
    struct stat st;
    if (stat(filename, &st) == 0) {
        long max_size = (long) cache_size_mb * 1024 * 1024;
        if (st.st_size > max_size) {
            FILE *fp = fopen(filename, "w");
            if (fp) { fclose(fp); }
        }
    }
}

char *log_level_to_string(log_level_t level) {
    switch (level) {
        case LOG_LEVEL_ERROR:
            return "ERRO";
        case LOG_LEVEL_INFO:
            return "INFO";
        case LOG_LEVEL_WARN:
            return "WARN";
        case LOG_LEVEL_DEBUG:
            return "DBUG";
        default:
            return "UNKNOWN";
    }
}

void simple_log(sem_t *log_sem, log_level_t log_level, const char *file,
                const char *format, ...) {
    time_t now = time(NULL);

    struct tm *tm_info = localtime(&now);

    char timestamp[64];
    strftime(timestamp, sizeof(timestamp), "%d/%b/%Y:%H:%M:%S %z", tm_info);

    if (log_sem) sem_wait(log_sem);

    if (log_level <= config.log_level) {
        check_and_clear_log(config.log_file, config.cache_size_mb);
        FILE *log = fopen(config.log_file, "a");

        char buffer[2048];
        va_list args;

        va_start(args, format);
        vsnprintf(buffer, sizeof(buffer), format, args);
        va_end(args);

        fprintf(stdout, "[%s] %s %s -- [%s]\n", log_level_to_string(log_level),
                file, timestamp, buffer);
        fflush(stdout);

        if (log) {
            fprintf(log, "[%s] %s %s -- [%s]\n", log_level_to_string(log_level),
                    file, timestamp, buffer);
            fclose(log);
        }
    }
    if (log_sem) sem_post(log_sem);
}

static void get_client_ip(int fd, char *buffer, size_t size) {
    struct sockaddr_in addr;
    socklen_t addr_len = sizeof(addr);
    if (fd >= 0 && getpeername(fd, (struct sockaddr *) &addr, &addr_len) == 0) {
        inet_ntop(AF_INET, &addr.sin_addr, buffer, size);
    } else {
        snprintf(buffer, size, "-");
    }
}

void log_request(log_level_t log_level, sem_t *log_sem, int client_fd,
                 const char *method, const char *path, int status,
                 size_t bytes) {

    time_t now = time(NULL);

    struct tm *tm_info = localtime(&now);

    char timestamp[64];
    strftime(timestamp, sizeof(timestamp), "%d/%b/%Y:%H:%M:%S %z", tm_info);

    char client_ip[INET_ADDRSTRLEN];
    get_client_ip(client_fd, client_ip, sizeof(client_ip));

    if (log_sem) sem_wait(log_sem);

    if (log_level <= config.log_level) {
        check_and_clear_log(config.log_file, config.cache_size_mb);
        FILE *log = fopen(config.log_file, "a");

        fprintf(stdout, "[%s] %s - - [%s] \"%s %s HTTP/1.1\" %d %zu\n",
                log_level_to_string(log_level), client_ip, timestamp, method,
                path, status, bytes);
        fflush(stdout);

        if (log) {
            fprintf(log, "[%s] %s - - [%s] \"%s %s HTTP/1.1\" %d %zu\n",
                    log_level_to_string(log_level), client_ip, timestamp,
                    method, path, status, bytes);
            fclose(log);
        }
    }

    if (log_sem) sem_post(log_sem);
}

void log_config() {
    time_t now = time(NULL);

    struct tm *tm_info = localtime(&now);

    char timestamp[64];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", tm_info);

    if (config.log_level >= LOG_LEVEL_INFO) {
        FILE *log = fopen(config.log_file, "a");

        fprintf(stdout, "[%s] %s -- Server Configuration:\n",
                log_level_to_string(LOG_LEVEL_INFO), timestamp);
        fprintf(stdout, "    PORT=%d\n", config.port);
        fprintf(stdout, "    NUM_WORKERS=%d\n", config.num_workers);
        fprintf(stdout, "    THREADS_PER_WORKER=%d\n",
                config.threads_per_worker);
        fprintf(stdout, "    DOCUMENT_ROOT=%s\n", config.document_root);
        fprintf(stdout, "    MAX_QUEUE_SIZE=%d\n", config.max_queue_size);
        fprintf(stdout, "    CACHE_SIZE_MB=%d\n", config.cache_size_mb);
        fprintf(stdout, "    TIMEOUT_SECONDS=%d\n", config.timeout_seconds);
        fprintf(stdout, "    LOG_FILE=%s\n", config.log_file);
        fprintf(stdout, "    LOG_LEVEL=%zu\n", config.log_level);
        fflush(stdout);

        if (log) {
            fprintf(log, "[%s] %s -- Server Configuration:\n",
                    log_level_to_string(LOG_LEVEL_INFO), timestamp);
            fprintf(log, "    PORT=%d\n", config.port);
            fprintf(log, "    NUM_WORKERS=%d\n", config.num_workers);
            fprintf(log, "    THREADS_PER_WORKER=%d\n",
                    config.threads_per_worker);
            fprintf(log, "    DOCUMENT_ROOT=%s\n", config.document_root);
            fprintf(log, "    MAX_QUEUE_SIZE=%d\n", config.max_queue_size);
            fprintf(log, "    CACHE_SIZE_MB=%d\n", config.cache_size_mb);
            fprintf(log, "    TIMEOUT_SECONDS=%d\n", config.timeout_seconds);
            fprintf(log, "    LOG_FILE=%s\n", config.log_file);
            fprintf(log, "    LOG_LEVEL=%zu\n", config.log_level);
            fclose(log);
        }
    }
}

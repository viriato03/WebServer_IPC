// logger.h
#ifndef LOGGER_H
#define LOGGER_H

#include "config.h"
#include <semaphore.h>

typedef enum {
    LOG_LEVEL_ERROR,
    LOG_LEVEL_INFO,
    LOG_LEVEL_WARN,
    LOG_LEVEL_DEBUG
} log_level_t;

void simple_log(sem_t *log_sem, log_level_t log_level, const char *file,
                const char *format, ...);

void log_request(log_level_t log_level, sem_t *log_sem, int client_fd,
                 const char *method, const char *path, int status,
                 size_t bytes);

void log_config();

#endif

// config.h
#ifndef CONFIG_H
#define CONFIG_H

#include <stddef.h>

typedef struct {
    int port;
    char document_root[256];
    int num_workers;
    int threads_per_worker;
    int max_queue_size;
    char log_file[256];
    int cache_size_mb;
    int timeout_seconds;
    size_t log_level;
} server_config_t;

extern server_config_t config;

int load_config(const char *filename, server_config_t *config);

#endif

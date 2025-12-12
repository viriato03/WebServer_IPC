// config.c
#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


typedef enum {
    CONFIG_UNKNOWN,
    CONFIG_PORT,
    CONFIG_NUM_WORKERS,
    CONFIG_THREADS_PER_WORKER,
    CONFIG_DOCUMENT_ROOT,
    CONFIG_MAX_QUEUE_SIZE,
    CONFIG_CACHE_SIZE_MB,
    CONFIG_TIMEOUT_SECONDS,
    CONFIG_LOG_FILE,
    CONFIG_LOG_LEVEL
} config_key_t;

static config_key_t get_config_key(const char *key) {
    if (strcmp(key, "PORT") == 0) return CONFIG_PORT;
    if (strcmp(key, "NUM_WORKERS") == 0) return CONFIG_NUM_WORKERS;
    if (strcmp(key, "THREADS_PER_WORKER") == 0)
        return CONFIG_THREADS_PER_WORKER;
    if (strcmp(key, "DOCUMENT_ROOT") == 0) return CONFIG_DOCUMENT_ROOT;
    if (strcmp(key, "MAX_QUEUE_SIZE") == 0) return CONFIG_MAX_QUEUE_SIZE;
    if (strcmp(key, "CACHE_SIZE_MB") == 0) return CONFIG_CACHE_SIZE_MB;
    if (strcmp(key, "TIMEOUT_SECONDS") == 0) return CONFIG_TIMEOUT_SECONDS;
    if (strcmp(key, "LOG_FILE") == 0) return CONFIG_LOG_FILE;
    if (strcmp(key, "LOG_LEVEL") == 0) return CONFIG_LOG_LEVEL;
    return CONFIG_UNKNOWN;
}

int parse_log_level(const char *level_str) {
    if (strcmp(level_str, "ERROR") == 0) return 0;
    if (strcmp(level_str, "INFO") == 0) return 1;
    if (strcmp(level_str, "WARN") == 0) return 2;
    if (strcmp(level_str, "DEBUG") == 0) return 3;
    return 1;// Default to INFO
}

int load_config(const char *filename, server_config_t *config) {
    FILE *fp = fopen(filename, "r");

    if (!fp) { return -1; }

    char line[512], key[128], value[256];
    while (fgets(line, sizeof(line), fp)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        if (sscanf(line, "%[^=]=%s", key, value) == 2) {
            switch (get_config_key(key)) {
                case CONFIG_PORT:
                    config->port = atoi(value);
                    break;
                case CONFIG_NUM_WORKERS:
                    config->num_workers = atoi(value);
                    break;
                case CONFIG_THREADS_PER_WORKER:
                    config->threads_per_worker = atoi(value);
                    break;
                case CONFIG_DOCUMENT_ROOT:
                    strncpy(config->document_root, value,
                            sizeof(config->document_root) - 1);
                    config->document_root[sizeof(config->document_root) - 1] =
                            '\0';
                    break;
                case CONFIG_MAX_QUEUE_SIZE:
                    config->max_queue_size = atoi(value);
                    break;
                case CONFIG_CACHE_SIZE_MB:
                    config->cache_size_mb = atoi(value);
                    break;
                case CONFIG_TIMEOUT_SECONDS:
                    config->timeout_seconds = atoi(value);
                    break;
                case CONFIG_LOG_FILE:
                    strncpy(config->log_file, value,
                            sizeof(config->log_file) - 1);
                    config->log_file[sizeof(config->log_file) - 1] = '\0';
                    break;
                case CONFIG_LOG_LEVEL:
                    config->log_level = parse_log_level(value);
                    break;
                default:
                    // Unknown key
                    break;
            }
        }
    }

    fclose(fp);

    char *env_val;

    if ((env_val = getenv("PORT"))) config->port = atoi(env_val);
    if ((env_val = getenv("NUM_WORKERS"))) config->num_workers = atoi(env_val);
    if ((env_val = getenv("THREADS_PER_WORKER")))
        config->threads_per_worker = atoi(env_val);
    if ((env_val = getenv("DOCUMENT_ROOT"))) {
        strncpy(config->document_root, env_val,
                sizeof(config->document_root) - 1);
        config->document_root[sizeof(config->document_root) - 1] = '\0';
    }
    if ((env_val = getenv("MAX_QUEUE_SIZE")))
        config->max_queue_size = atoi(env_val);
    if ((env_val = getenv("CACHE_SIZE_MB")))
        config->cache_size_mb = atoi(env_val);
    if ((env_val = getenv("TIMEOUT_SECONDS")))
        config->timeout_seconds = atoi(env_val);
    if ((env_val = getenv("LOG_FILE"))) {
        strncpy(config->log_file, env_val, sizeof(config->log_file) - 1);
        config->log_file[sizeof(config->log_file) - 1] = '\0';
    }
    if ((env_val = getenv("LOG_LEVEL")))
        config->log_level = parse_log_level(env_val);

    return 0;
}

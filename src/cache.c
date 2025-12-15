#include "cache.h"
#include "logger.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct cache_entry {
    char *filename;
    char *data;
    size_t size;
    struct cache_entry *next;
} cache_entry_t;

static cache_entry_t *head = NULL;
static size_t current_cache_size = 0;
static size_t max_cache_size = 0;
static pthread_rwlock_t cache_lock = PTHREAD_RWLOCK_INITIALIZER;

void cache_init(size_t max_size_mb) {
    max_cache_size = max_size_mb * 1024 * 1024;
    current_cache_size = 0;
    head = NULL;
    pthread_rwlock_init(&cache_lock, NULL);
}

char *cache_get(const char *filename, size_t *out_size) {
    pthread_rwlock_rdlock(&cache_lock);
    cache_entry_t *current = head;
    while (current != NULL) {
        if (strcmp(current->filename, filename) == 0) {
            char *copy = malloc(current->size);
            if (copy) {
                memcpy(copy, current->data, current->size);
                *out_size = current->size;
            }
            pthread_rwlock_unlock(&cache_lock);
            return copy;
        }
        current = current->next;
    }
    pthread_rwlock_unlock(&cache_lock);
    return NULL;
}

static void evict_oldest() {
    if (!head) return;
    if (!head->next) {
        current_cache_size -= head->size;
        free(head->filename);
        free(head->data);
        free(head);
        head = NULL;
        return;
    }
    cache_entry_t *current = head;
    while (current->next && current->next->next) current = current->next;
    cache_entry_t *to_remove = current->next;
    current_cache_size -= to_remove->size;
    free(to_remove->filename);
    free(to_remove->data);
    free(to_remove);
    current->next = NULL;
}

void cache_put(const char *filename, const char *data, size_t size) {
    if (size > max_cache_size) return;
    pthread_rwlock_wrlock(&cache_lock);

    cache_entry_t *current = head;
    while (current) {
        if (strcmp(current->filename, filename) == 0) {
            pthread_rwlock_unlock(&cache_lock);
            return;
        }
        current = current->next;
    }

    while (current_cache_size + size > max_cache_size && head) evict_oldest();

    cache_entry_t *new_entry = malloc(sizeof(cache_entry_t));
    if (new_entry) {
        new_entry->filename = strdup(filename);
        new_entry->data = malloc(size);
        if (new_entry->data) {
            memcpy(new_entry->data, data, size);
            new_entry->size = size;
            new_entry->next = head;
            head = new_entry;
            current_cache_size += size;
        } else {
            free(new_entry->filename);
            free(new_entry);
        }
    }
    pthread_rwlock_unlock(&cache_lock);
}

void cache_destroy() {
    pthread_rwlock_wrlock(&cache_lock);
    while (head) evict_oldest();
    pthread_rwlock_unlock(&cache_lock);
    pthread_rwlock_destroy(&cache_lock);
}
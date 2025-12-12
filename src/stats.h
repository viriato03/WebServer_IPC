#ifndef STATS_H
#define STATS_H

#include "semaphores.h"
#include "shared_mem.h"

void init_stats(shared_data_t *data);

void update_stats(shared_data_t *data, semaphores_t *sems, int bytes,
                  int status, long response_time_ms, int cache_hit);
void update_active_connections(shared_data_t *data, semaphores_t *sems,
                               int delta);
void print_stats(shared_data_t *data, semaphores_t *sems);

#endif

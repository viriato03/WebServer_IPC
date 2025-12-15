#include "stats.h"
#include "logger.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

void init_stats(shared_data_t *data) {
    if (data) {
        memset(&data->stats, 0, sizeof(server_stats_t));
        data->stats.start_time = time(NULL);
    }
}

void update_stats(shared_data_t *data, semaphores_t *sems, int bytes,
                  int status, long response_time_ms, int cache_hit) {
    if (!data || !sems) return;

    sem_wait(sems->stats_mutex);

    data->stats.total_requests++;
    data->stats.bytes_transferred += bytes;
    data->stats.total_response_time_ms += response_time_ms;
    if (cache_hit) { data->stats.cache_hits++; }

    if (status >= 200 && status < 300) {
        data->stats.status_200++;
    } else if (status >= 400 && status < 500) {
        data->stats.status_404++;
    } else if (status >= 500) {
        data->stats.status_500++;
    }

    sem_post(sems->stats_mutex);
}

void update_active_connections(shared_data_t *data, semaphores_t *sems,
                               int delta) {
    if (!data || !sems) return;
    sem_wait(sems->stats_mutex);
    data->stats.active_connections += delta;
    sem_post(sems->stats_mutex);
}

void print_stats(shared_data_t *data, semaphores_t *sems) {
    if (!data || !sems) return;

    sem_wait(sems->stats_mutex);

    time_t now = time(NULL);
    double uptime = difftime(now, data->stats.start_time);
    double avg_response_time = 0;
    if (data->stats.total_requests > 0) {
        avg_response_time = (double) data->stats.total_response_time_ms /
                            data->stats.total_requests;
    }
    double cache_hit_rate = 0;
    if (data->stats.total_requests > 0) {
        cache_hit_rate =
                ((double) data->stats.cache_hits / data->stats.total_requests) *
                100.0;
    }

    char stats_buffer[1024];
    snprintf(stats_buffer, sizeof(stats_buffer),
             "\n--------------------------------------------------\n"
             "Uptime: %.0f seconds\n"
             "Total Requests: %ld\n"
             "Successful (2xx): %ld\n"
             "Client Errors (4xx): %ld\n"
             "Server Errors (5xx): %ld\n"
             "Bytes Transferred: %ld\n"
             "Average Response Time: %.1f ms\n"
             "Active Connections: %d\n"
             "Cache Hit Rate: %.1f%%\n"
             "--------------------------------------------------",
             uptime, data->stats.total_requests, data->stats.status_200,
             data->stats.status_404, data->stats.status_500,
             data->stats.bytes_transferred, avg_response_time,
             data->stats.active_connections, cache_hit_rate);

    simple_log(sems->log_mutex, LOG_LEVEL_INFO, "stats", "%s", stats_buffer);

    sem_post(sems->stats_mutex);
}

// master.h
#ifndef MASTER_H
#define MASTER_H

#include "config.h"
#include "semaphores.h"
#include "shared_mem.h"

void signal_handler(int signum);

int create_server_socket(int port);

void spawn_workers(server_config_t *config, semaphores_t *sems,
                   shared_data_t *data, int ipc_socket_read);

void enqueue_connection(shared_data_t *data, semaphores_t *sems, int client_fd,
                        int ipc_socket_write);

#endif

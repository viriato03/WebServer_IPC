#ifndef WORKER_H
#define WORKER_H

#include "config.h"
#include "semaphores.h"
#include "shared_mem.h"

void worker_main(server_config_t *config, semaphores_t *sems,
                 shared_data_t *data, int ipc_socket);

#endif

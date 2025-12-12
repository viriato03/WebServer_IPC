#ifndef IPC_H
#define IPC_H

#include <sys/socket.h>

int send_fd(int socket, int fd_to_send);
int recv_fd(int socket);

#endif

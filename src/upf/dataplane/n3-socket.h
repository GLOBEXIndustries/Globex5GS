#ifndef UPF_DATAPLANE_N3_SOCKET_H
#define UPF_DATAPLANE_N3_SOCKET_H

#include "ogs-core.h"

/* One control socket plus worker_count receive sockets on the same endpoint.
 * The caller owns worker_socks and removes their poll registrations or joins
 * their workers before closing them. The caller's node owns node->sock. */
int upf_n3_socket_group_open(ogs_socknode_t *node, unsigned int worker_count,
        ogs_sock_t *worker_socks[]);
void upf_n3_socket_group_close(ogs_sock_t *worker_socks[],
        unsigned int worker_count);

#endif

/* SPDX-License-Identifier: AGPL-3.0-or-later */

#ifndef UPF_DATAPLANE_N6_STEERING_H
#define UPF_DATAPLANE_N6_STEERING_H

/* The descriptor must belong to the dedicated multiqueue IP TUN. The
 * steering program is device-wide and must be removed on shutdown. */
int upf_n6_attach_steering(int tun_fd);
void upf_n6_detach_steering(int tun_fd);

#endif

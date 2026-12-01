/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* Copyright (C) 2026 Globex Industries */

#ifndef UPF_MULTICAST_H
#define UPF_MULTICAST_H

#include "ogs-app.h"
#include "ogs-pfcp.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct upf_sess_s upf_sess_t;

#define UPF_MULTICAST_MAX_DOMAINS 16
#define UPF_MULTICAST_MAX_DISCOVERY 8

typedef enum {
    UPF_MULTICAST_DROP,
    UPF_MULTICAST_ROUTED,
    UPF_MULTICAST_DISCOVERY,
} upf_multicast_kind_t;

typedef struct {
    int family;
    uint8_t group[OGS_IPV6_LEN];
    uint16_t port;
} upf_multicast_discovery_t;

typedef struct {
    ogs_pfcp_dev_t *dev;
    char dnn[OGS_MAX_DNN_LEN + 1];
    bool ipv4;
    bool ipv6;
    bool mdns;
    unsigned int discovery_count;
    upf_multicast_discovery_t discovery[UPF_MULTICAST_MAX_DISCOVERY];
} upf_multicast_domain_t;

typedef struct {
    bool configured;
    unsigned int domain_count;
    upf_multicast_domain_t domain[UPF_MULTICAST_MAX_DOMAINS];
} upf_multicast_config_t;

int upf_multicast_parse_config(ogs_yaml_iter_t *key);
const upf_multicast_domain_t *upf_multicast_domain(
        const ogs_pfcp_dev_t *dev);

static inline bool upf_multicast_destination(const ogs_pkbuf_t *pkbuf)
{
    const uint8_t *ip = (const uint8_t *)pkbuf->data;
    return (pkbuf->len >= 20 && (ip[0] >> 4) == 4 &&
                (ip[16] & 0xf0) == 0xe0) ||
           (pkbuf->len >= 40 && (ip[0] >> 4) == 6 && ip[24] == 0xff);
}

upf_multicast_kind_t upf_multicast_classify(
        const upf_multicast_domain_t *domain, const ogs_pkbuf_t *packet);
bool upf_multicast_decrement(ogs_pkbuf_t *packet);
bool upf_multicast_owns_address(const upf_multicast_domain_t *domain,
        const upf_sess_t *sess, int family);
ogs_pfcp_pdr_t *upf_multicast_downlink_pdr(
        const upf_multicast_domain_t *domain,
        upf_sess_t *sess, ogs_pkbuf_t *packet);
bool upf_multicast_uplink_allowed(const upf_multicast_domain_t *domain,
        const upf_sess_t *sess, const ogs_pfcp_pdr_t *pdr, int family);

#ifdef __cplusplus
}
#endif

#endif

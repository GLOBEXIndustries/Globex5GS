/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* Copyright (C) 2026 Globex Industries */

#include "context.h"

static const uint8_t mdns4[] = {224, 0, 0, 251};
static const uint8_t llmnr4[] = {224, 0, 0, 252};
static const uint8_t mdns6[OGS_IPV6_LEN] = {0xff, 0x02, [15] = 0xfb};
static const uint8_t llmnr6[OGS_IPV6_LEN] = {0xff, 0x02, [13] = 1, [15] = 3};
static const uint8_t discovery6[OGS_IPV6_LEN] = {0xff, 0x02, [15] = 0x0c};

static bool transient_link_local(const uint8_t *group)
{
    /* The low 32 bits are the group ID (RFC 3307, updated by RFC 10028).
     * Keep low control IDs and the solicited-node range out of the relay. */
    return group[0] == 0xff && group[1] == 0x12 && group[12] < 0xff &&
        (group[12] || group[13] || group[14]);
}

static bool optional_discovery(int family, const uint8_t *group, uint16_t port)
{
    if (family == AF_INET)
        return port == 5355 && !memcmp(group, llmnr4, OGS_IPV4_LEN);

    return (port == 5355 && !memcmp(group, llmnr6, OGS_IPV6_LEN)) ||
        ((port == 1900 || port == 3702) &&
            !memcmp(group, discovery6, OGS_IPV6_LEN)) ||
        transient_link_local(group);
}

static bool parse_bool(const char *value, bool *out)
{
    if (!ogs_strcasecmp(value, "true"))
        *out = true;
    else if (!ogs_strcasecmp(value, "false"))
        *out = false;
    else
        return false;
    return true;
}

static bool parse_discovery(ogs_yaml_iter_t *key, upf_multicast_domain_t *domain)
{
    ogs_yaml_iter_t array;

    ogs_yaml_iter_recurse(key, &array);
    if (ogs_yaml_iter_type(&array) != YAML_SEQUENCE_NODE)
        return false;

    while (ogs_yaml_iter_next(&array)) {
        ogs_yaml_iter_t item;
        upf_multicast_discovery_t *entry;
        const char *group = NULL, *port = NULL;
        char *end = NULL;
        long number;

        if (domain->discovery_count == UPF_MULTICAST_MAX_DISCOVERY)
            return false;
        entry = &domain->discovery[domain->discovery_count];
        ogs_yaml_iter_recurse(&array, &item);
        if (ogs_yaml_iter_type(&item) != YAML_MAPPING_NODE)
            return false;

        while (ogs_yaml_iter_next(&item)) {
            const char *field = ogs_yaml_iter_key(&item);
            if (!ogs_yaml_iter_has_value(&item))
                return false;
            if (!strcmp(field, "group") && !group)
                group = ogs_yaml_iter_value(&item);
            else if (!strcmp(field, "udp_port") && !port)
                port = ogs_yaml_iter_value(&item);
            else
                return false;
        }

        if (!group || !port || !*port)
            return false;
        number = strtol(port, &end, 10);
        if (*end || number < 1 || number > UINT16_MAX)
            return false;
        if (inet_pton(AF_INET, group, entry->group) == 1)
            entry->family = AF_INET;
        else if (inet_pton(AF_INET6, group, entry->group) == 1)
            entry->family = AF_INET6;
        else
            return false;
        entry->port = number;
        if (!optional_discovery(entry->family, entry->group, entry->port))
            return false;
        for (unsigned int i = 0; i < domain->discovery_count; i++) {
            const upf_multicast_discovery_t *prev = &domain->discovery[i];
            if (prev->family == entry->family && prev->port == entry->port)
                return false;
        }
        domain->discovery_count++;
    }
    return true;
}

static bool parse_domain(ogs_yaml_iter_t *item, upf_multicast_domain_t *domain)
{
    const char *dev = NULL, *dnn = NULL;
    bool seen_ipv4 = false, seen_ipv6 = false;
    bool seen_mdns = false, seen_discovery = false;
    bool subnet4 = false, subnet6 = false;
    ogs_pfcp_subnet_t *subnet = NULL;

    while (ogs_yaml_iter_next(item)) {
        const char *key = ogs_yaml_iter_key(item);
        const char *value = ogs_yaml_iter_has_value(item) ?
            ogs_yaml_iter_value(item) : NULL;

        if (!strcmp(key, "dev") && value && !dev)
            dev = value;
        else if (!strcmp(key, "dnn") && value && !dnn)
            dnn = value;
        else if (!strcmp(key, "ipv4") && value && !seen_ipv4) {
            if (!(seen_ipv4 = parse_bool(value, &domain->ipv4)))
                return false;
        } else if (!strcmp(key, "ipv6") && value && !seen_ipv6) {
            if (!(seen_ipv6 = parse_bool(value, &domain->ipv6)))
                return false;
        } else if (!strcmp(key, "mdns") && value && !seen_mdns) {
            if (!(seen_mdns = parse_bool(value, &domain->mdns)))
                return false;
        } else if (!strcmp(key, "discovery") && !seen_discovery) {
            if (!(seen_discovery = parse_discovery(item, domain)))
                return false;
        } else
            return false;
    }
    if (!dev || !*dev || !dnn || !*dnn || strlen(dnn) > OGS_MAX_DNN_LEN ||
            strspn(dnn, "abcdefghijklmnopqrstuvwxyz"
                "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.") != strlen(dnn) ||
            !seen_ipv4 || !seen_ipv6 || (!domain->ipv4 && !domain->ipv6))
        return false;

    domain->dev = ogs_pfcp_dev_find_by_ifname(dev);
    /* The inherited device opener determines TAP mode by its name. */
    if (!domain->dev || strcmp(dev, domain->dev->ifname) || strstr(dev, "tap"))
        return false;
    ogs_cpystrn(domain->dnn, dnn, sizeof(domain->dnn));

    ogs_list_for_each(&ogs_pfcp_self()->subnet_list, subnet) {
        if (subnet->dev != domain->dev ||
            (subnet->dnn[0] && ogs_strcasecmp(subnet->dnn, dnn)))
            continue;
        subnet4 |= subnet->family == AF_INET;
        subnet6 |= subnet->family == AF_INET6;
    }
    if ((domain->ipv4 && !subnet4) || (domain->ipv6 && !subnet6))
        return false;
    for (unsigned int i = 0; i < domain->discovery_count; i++) {
        const upf_multicast_discovery_t *entry = &domain->discovery[i];
        if ((entry->family == AF_INET ? !domain->ipv4 : !domain->ipv6) ||
                (domain->mdns && entry->port == 5353))
            return false;
    }
    return true;
}

int upf_multicast_parse_config(ogs_yaml_iter_t *key)
{
    upf_multicast_config_t *config = &upf_self()->multicast;
    ogs_yaml_iter_t array;

    ogs_yaml_iter_recurse(key, &array);
    if (config->configured || ogs_yaml_iter_type(&array) != YAML_SEQUENCE_NODE)
        goto invalid;
    config->configured = true;
    while (ogs_yaml_iter_next(&array)) {
        ogs_yaml_iter_t item;
        upf_multicast_domain_t *domain;

        if (config->domain_count == UPF_MULTICAST_MAX_DOMAINS)
            goto invalid;
        domain = &config->domain[config->domain_count];
        ogs_yaml_iter_recurse(&array, &item);
        if (ogs_yaml_iter_type(&item) != YAML_MAPPING_NODE ||
            !parse_domain(&item, domain) || upf_multicast_domain(domain->dev))
            goto invalid;
        config->domain_count++;
    }
    return OGS_OK;

invalid:
    ogs_error("Invalid upf.multicast domain %u: use a unique TUN device, "
            "one DNN, explicit ipv4/ipv6 flags and supported discovery pairs",
            config->domain_count + 1);
    return OGS_ERROR;
}

const upf_multicast_domain_t *upf_multicast_domain(const ogs_pfcp_dev_t *dev)
{
    const upf_multicast_config_t *config = &upf_self()->multicast;

    for (unsigned int i = 0; i < config->domain_count; i++)
        if (config->domain[i].dev == dev)
            return &config->domain[i];
    return NULL;
}

static bool udp_valid(const uint8_t *udp, size_t length)
{
    return length >= 8 && ((unsigned int)udp[4] << 8 | udp[5]) == length;
}

static bool discovery_enabled(const upf_multicast_domain_t *domain,
        int family, const uint8_t *group, const uint8_t *udp, size_t length,
        uint8_t hop)
{
    size_t addr_size = family == AF_INET ? OGS_IPV4_LEN : OGS_IPV6_LEN;
    uint16_t port;

    if (!udp_valid(udp, length))
        return false;
    port = (uint16_t)(udp[2] << 8 | udp[3]);
    if (domain->mdns && port == 5353 &&
            !memcmp(group, family == AF_INET ? mdns4 : mdns6, addr_size))
        return hop == 255;
    if (hop != 1 && hop != 255 && port == 5355 &&
            !memcmp(group, family == AF_INET ? llmnr4 : llmnr6, addr_size))
        return false;
    if (hop != 1 && family == AF_INET6 && transient_link_local(group))
        return false;
    for (unsigned int i = 0; i < domain->discovery_count; i++) {
        const upf_multicast_discovery_t *entry = &domain->discovery[i];
        if (entry->family == family && entry->port == port &&
                !memcmp(entry->group, group, addr_size))
            return true;
    }
    return false;
}

/* Return the terminal next-header and its offset. Fragments are excluded
 * until the UPF can apply the same transport rule to every fragment. */
static bool ipv6_payload(const uint8_t *ip, size_t length,
        uint8_t *protocol, size_t *offset)
{
    *offset = 40;
    *protocol = ip[6];
    while (*protocol == IPPROTO_HOPOPTS || *protocol == IPPROTO_DSTOPTS ||
            *protocol == IPPROTO_ROUTING || *protocol == IPPROTO_AH) {
        size_t remaining = length - *offset;
        const uint8_t *ext = ip + *offset;
        size_t size;

        if (remaining < 8)
            return false;
        if (*protocol == IPPROTO_AH)
            size = (ext[1] + 2U) * 4U;
        else
            size = (ext[1] + 1U) * 8U;
        if (size > remaining)
            return false;
        *protocol = ext[0];
        *offset += size;
    }
    return *protocol != IPPROTO_FRAGMENT;
}

upf_multicast_kind_t upf_multicast_classify(
        const upf_multicast_domain_t *domain, const ogs_pkbuf_t *packet)
{
    const uint8_t *ip = packet->data;
    const size_t length = packet->len;

    if (!domain || !upf_multicast_destination(packet))
        return UPF_MULTICAST_DROP;
    if ((ip[0] >> 4) == 4) {
        size_t header = (ip[0] & 15) * 4U;
        uint16_t aligned_header[30];

        if (!domain->ipv4 || header < 20 || header > length ||
                ((unsigned int)ip[2] << 8 | ip[3]) != length || !ip[8] ||
                ip[9] == IPPROTO_IGMP || ip[12] == 0 || ip[12] == 127 ||
                ip[12] >= 224 || (ip[6] & 0x3f) || ip[7])
            return UPF_MULTICAST_DROP;
        memcpy(aligned_header, ip, header);
        if (ogs_in_cksum(aligned_header, header))
            return UPF_MULTICAST_DROP;
        if (ip[16] == 224 && ip[17] == 0 && ip[18] == 0) {
            if (ip[9] == IPPROTO_UDP &&
                    discovery_enabled(domain, AF_INET, ip + 16,
                        ip + header, length - header, ip[8]))
                return UPF_MULTICAST_DISCOVERY;
            return UPF_MULTICAST_DROP;
        }
        if (ip[12] == 169 && ip[13] == 254)
            return UPF_MULTICAST_DROP;
        if (ip[9] == IPPROTO_UDP &&
                !udp_valid(ip + header, length - header))
            return UPF_MULTICAST_DROP;
    } else {
        struct in6_addr source;
        unsigned int scope = ip[25] & 15;
        uint8_t protocol;
        size_t offset;

        memcpy(&source, ip + 8, sizeof(source));
        if (!domain->ipv6 || (ip[25] & 0x80) || !ip[7] ||
                ((unsigned int)ip[4] << 8 | ip[5]) != length - 40 ||
                IN6_IS_ADDR_UNSPECIFIED(&source) ||
                IN6_IS_ADDR_LOOPBACK(&source) ||
                IN6_IS_ADDR_MULTICAST(&source) ||
                !ipv6_payload(ip, length, &protocol, &offset))
            return UPF_MULTICAST_DROP;
        if (scope == 2) {
            if (protocol == IPPROTO_UDP &&
                    discovery_enabled(domain, AF_INET6, ip + 24,
                        ip + offset, length - offset, ip[7]))
                return UPF_MULTICAST_DISCOVERY;
            return UPF_MULTICAST_DROP;
        }
        if ((scope != 3 && scope != 4 && scope != 5 &&
                scope != 8 && scope != 14) || IN6_IS_ADDR_LINKLOCAL(&source))
            return UPF_MULTICAST_DROP;
        if (protocol == IPPROTO_ICMPV6 &&
                (length == offset ||
                    (ip[offset] >= 130 && ip[offset] <= 137) ||
                    ip[offset] == 143 ||
                    (ip[offset] >= 151 && ip[offset] <= 153)))
            return UPF_MULTICAST_DROP;
        if (protocol == IPPROTO_UDP &&
                !udp_valid(ip + offset, length - offset))
            return UPF_MULTICAST_DROP;
    }
    return UPF_MULTICAST_ROUTED;
}

bool upf_multicast_decrement(ogs_pkbuf_t *packet)
{
    uint8_t *ip = packet->data;

    if ((ip[0] >> 4) == 4) {
        size_t header = (ip[0] & 15) * 4U;
        uint16_t aligned_header[30], checksum;

        if (ip[8] <= 1)
            return false;
        ip[8]--;
        ip[10] = ip[11] = 0;
        memcpy(aligned_header, ip, header);
        checksum = ogs_in_cksum(aligned_header, header);
        memcpy(ip + 10, &checksum, sizeof(checksum));
    } else {
        if (ip[7] <= 1)
            return false;
        ip[7]--;
    }
    return true;
}

bool upf_multicast_owns_address(const upf_multicast_domain_t *domain,
        const upf_sess_t *sess, int family)
{
    const ogs_pfcp_ue_ip_t *address =
        family == AF_INET ? sess->ipv4 : sess->ipv6;
    ogs_hash_t *index = family == AF_INET ?
        upf_self()->ipv4_hash : upf_self()->ipv6_hash;
    size_t length = family == AF_INET ?
        OGS_IPV4_LEN : OGS_IPV6_DEFAULT_PREFIX_LEN / 8;

    return domain && address && address->subnet->dev == domain->dev &&
        sess->apn_dnn && !ogs_strcasecmp(sess->apn_dnn, domain->dnn) &&
        ogs_hash_get(index, address->addr, length) == sess;
}

static bool access_type(ogs_pfcp_3gpp_interface_type_t type)
{
    return type == OGS_PFCP_3GPP_INTERFACE_TYPE_N3_3GPP_ACCESS ||
        type == OGS_PFCP_3GPP_INTERFACE_TYPE_S5_S8_U ||
        type == OGS_PFCP_3GPP_INTERFACE_TYPE_S1_U;
}

ogs_pfcp_pdr_t *upf_multicast_downlink_pdr(const upf_multicast_domain_t *domain,
        upf_sess_t *sess, ogs_pkbuf_t *packet)
{
    ogs_pfcp_pdr_t *pdr = NULL;

    /* PFCP stores PDRs in precedence order. Apply the first matching
     * filter and its policy, including intentional drops or closed gates. */
    ogs_list_for_each(&sess->pfcp.pdr_list, pdr) {
        const ogs_pfcp_far_t *far;
        if (pdr->src_if != OGS_PFCP_INTERFACE_CORE ||
                !pdr->src_if_type_presence ||
                pdr->src_if_type != OGS_PFCP_3GPP_INTERFACE_TYPE_N6 ||
                (pdr->dnn && ogs_strcasecmp(pdr->dnn, domain->dnn)))
            continue;
        if (pdr->sdf_filter_incomplete)
            return NULL;
        if (ogs_list_first(&pdr->rule_list) &&
                !ogs_pfcp_pdr_rule_find_by_packet(pdr, packet))
            continue;

        far = pdr->far;
        if (!far || far->dst_if != OGS_PFCP_INTERFACE_ACCESS ||
                (far->dnn && ogs_strcasecmp(far->dnn, domain->dnn)) ||
                (far->dst_if_type_presence && !access_type(far->dst_if_type)) ||
                (far->apply_action & OGS_PFCP_APPLY_ACTION_DROP) ||
                (pdr->qer && pdr->qer->gate_status.downlink != OGS_PFCP_GATE_OPEN))
            return NULL;
        if (far->apply_action & OGS_PFCP_APPLY_ACTION_FORW) {
            if (!far->gnode || !far->outer_header_creation.teid ||
                    (!far->outer_header_creation.gtpu4 &&
                        !far->outer_header_creation.gtpu6))
                return NULL;
        } else if (!(far->apply_action & OGS_PFCP_APPLY_ACTION_BUFF))
            return NULL;
        return pdr;
    }
    return NULL;
}

bool upf_multicast_uplink_allowed(const upf_multicast_domain_t *domain,
        const upf_sess_t *sess, const ogs_pfcp_pdr_t *pdr, int family)
{
    const ogs_pfcp_far_t *far = pdr->far;

    return far && upf_multicast_owns_address(domain, sess, family) &&
        pdr->src_if == OGS_PFCP_INTERFACE_ACCESS &&
        pdr->src_if_type_presence &&
        access_type(pdr->src_if_type) &&
        !pdr->sdf_filter_incomplete &&
        (!pdr->dnn || !ogs_strcasecmp(pdr->dnn, domain->dnn)) &&
        (!far->dnn || !ogs_strcasecmp(far->dnn, domain->dnn)) &&
        (far->apply_action & OGS_PFCP_APPLY_ACTION_FORW) &&
        !(far->apply_action & OGS_PFCP_APPLY_ACTION_DROP) &&
        (!pdr->qer || pdr->qer->gate_status.uplink == OGS_PFCP_GATE_OPEN);
}

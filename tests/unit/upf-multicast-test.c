/* SPDX-License-Identifier: AGPL-3.0-or-later */
/* Copyright (C) 2026 Globex Industries */

#include "upf/context.h"
#include "core/abts.h"

static void ip4_checksum(uint8_t *ip)
{
    uint16_t header[10], checksum;
    ip[10] = ip[11] = 0;
    memcpy(header, ip, sizeof(header));
    checksum = ogs_in_cksum(header, sizeof(header));
    memcpy(ip + 10, &checksum, sizeof(checksum));
}

static void udp_packet(ogs_pkbuf_t *packet, uint8_t *data, int family,
        const char *group, uint16_t port, uint8_t hop)
{
    size_t header = family == AF_INET ? 20 : 40;
    memset(data, 0, header + 9);
    packet->data = data;
    packet->len = header + 9;
    if (family == AF_INET) {
        data[0] = 0x45;
        data[3] = packet->len;
        data[8] = hop;
        data[9] = IPPROTO_UDP;
        ogs_assert(inet_pton(AF_INET, "192.0.2.9", data + 12) == 1);
        ogs_assert(inet_pton(AF_INET, group, data + 16) == 1);
        ip4_checksum(data);
    } else {
        data[0] = 0x60;
        data[5] = 9;
        data[6] = IPPROTO_UDP;
        data[7] = hop;
        ogs_assert(inet_pton(AF_INET6, "2001:db8:1::9", data + 8) == 1);
        ogs_assert(inet_pton(AF_INET6, group, data + 24) == 1);
    }
    data[header + 2] = port >> 8;
    data[header + 3] = port;
    data[header + 5] = 9;
    data[header + 8] = 0x42;
}

static void test_multicast_scope(abts_case *tc, void *unused)
{
    upf_multicast_domain_t domain = {.ipv4 = true, .ipv6 = true};
    ogs_pkbuf_t packet = {0};
    uint8_t data[49];

    udp_packet(&packet, data, AF_INET, "233.252.0.7", 4242, 32);
    ABTS_TRUE(tc, upf_multicast_destination(&packet));
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_DROP,
            upf_multicast_classify(NULL, &packet));
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_ROUTED,
            upf_multicast_classify(&domain, &packet));
    ABTS_TRUE(tc, upf_multicast_decrement(&packet));
    ABTS_INT_EQUAL(tc, 31, data[8]);
    ABTS_INT_EQUAL(tc, 0x42, data[28]);
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_ROUTED,
            upf_multicast_classify(&domain, &packet));
    data[9] = IPPROTO_GRE;
    ip4_checksum(data);
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_ROUTED,
            upf_multicast_classify(&domain, &packet));
    data[9] = IPPROTO_IGMP;
    ip4_checksum(data);
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_DROP,
            upf_multicast_classify(&domain, &packet));
    udp_packet(&packet, data, AF_INET, "233.252.0.7", 4242, 32);
    data[6] = 0x20; /* More fragments */
    ip4_checksum(data);
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_DROP,
            upf_multicast_classify(&domain, &packet));

    udp_packet(&packet, data, AF_INET, "224.0.0.251", 5353, 255);
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_DROP,
            upf_multicast_classify(&domain, &packet));
    domain.mdns = true;
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_DISCOVERY,
            upf_multicast_classify(&domain, &packet));
    ABTS_INT_EQUAL(tc, 255, data[8]);
    udp_packet(&packet, data, AF_INET, "224.0.0.251", 5353, 254);
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_DROP,
            upf_multicast_classify(&domain, &packet));
    udp_packet(&packet, data, AF_INET, "224.0.0.5", 5353, 255);
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_DROP,
            upf_multicast_classify(&domain, &packet));

    udp_packet(&packet, data, AF_INET6, "ff15::1234", 8123, 64);
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_ROUTED,
            upf_multicast_classify(&domain, &packet));
    ABTS_TRUE(tc, upf_multicast_decrement(&packet));
    ABTS_INT_EQUAL(tc, 63, data[7]);
    ABTS_INT_EQUAL(tc, 0x42, data[48]);
    data[6] = IPPROTO_ICMPV6;
    data[40] = 135; /* Neighbor Solicitation */
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_DROP,
            upf_multicast_classify(&domain, &packet));
    udp_packet(&packet, data, AF_INET6, "ff02::fb", 5353, 255);
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_DISCOVERY,
            upf_multicast_classify(&domain, &packet));
    udp_packet(&packet, data, AF_INET6, "ff01::fb", 5353, 255);
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_DROP,
            upf_multicast_classify(&domain, &packet));

    domain.discovery_count = 1;
    domain.discovery[0].family = AF_INET6;
    domain.discovery[0].port = 8123;
    ogs_assert(inet_pton(AF_INET6, "ff12::fd00:1234",
                domain.discovery[0].group) == 1);
    udp_packet(&packet, data, AF_INET6, "ff12::fd00:1234", 8123, 1);
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_DISCOVERY,
            upf_multicast_classify(&domain, &packet));
    ABTS_TRUE(tc, !upf_multicast_decrement(&packet));
    data[7] = 2;
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_DROP,
            upf_multicast_classify(&domain, &packet));
    domain.discovery[0].port = 5355;
    ogs_assert(inet_pton(AF_INET6, "ff02::1:3",
                domain.discovery[0].group) == 1);
    udp_packet(&packet, data, AF_INET6, "ff02::1:3", 5355, 255);
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_DISCOVERY,
            upf_multicast_classify(&domain, &packet));
    domain.ipv6 = false;
    udp_packet(&packet, data, AF_INET6, "ff15::1234", 8123, 64);
    ABTS_INT_EQUAL(tc, UPF_MULTICAST_DROP,
            upf_multicast_classify(&domain, &packet));
}

static void test_pfcp_policy(abts_case *tc, void *unused)
{
    upf_multicast_domain_t domain = {.dnn = "internet"};
    upf_sess_t sess = {0};
    ogs_pfcp_pdr_t pdr[2] = {0};
    ogs_pfcp_far_t far[2] = {0};
    ogs_pfcp_qer_t qer = {0};
    ogs_pfcp_rule_t rule = {0};
    ogs_pkbuf_t packet = {0};
    uint8_t data[29];

    udp_packet(&packet, data, AF_INET, "239.76.2.8", 8123, 64);
    ogs_list_init(&sess.pfcp.pdr_list);
    for (unsigned int i = 0; i < OGS_ARRAY_SIZE(pdr); i++) {
        pdr[i].src_if = OGS_PFCP_INTERFACE_CORE;
        pdr[i].src_if_type_presence = true;
        pdr[i].src_if_type = OGS_PFCP_3GPP_INTERFACE_TYPE_N6;
        pdr[i].far = &far[i];
        far[i].dst_if = OGS_PFCP_INTERFACE_ACCESS;
        far[i].dst_if_type_presence = true;
        far[i].dst_if_type = OGS_PFCP_3GPP_INTERFACE_TYPE_N3_3GPP_ACCESS;
        far[i].apply_action = OGS_PFCP_APPLY_ACTION_FORW;
        far[i].gnode = &far[i]; /* Selection only, no socket write */
        far[i].outer_header_creation.gtpu4 = 1;
        far[i].outer_header_creation.teid = 100 + i;
        ogs_list_init(&pdr[i].rule_list);
        ogs_list_add(&sess.pfcp.pdr_list, &pdr[i]);
    }
    pdr[0].qer = &qer;
    ABTS_PTR_EQUAL(tc, &pdr[0],
            upf_multicast_downlink_pdr(&domain, &sess, &packet));
    far[0].dnn = "ims";
    ABTS_PTR_EQUAL(tc, NULL,
            upf_multicast_downlink_pdr(&domain, &sess, &packet));
    far[0].dnn = "internet";
    pdr[0].sdf_filter_incomplete = true;
    ABTS_PTR_EQUAL(tc, NULL,
            upf_multicast_downlink_pdr(&domain, &sess, &packet));
    pdr[0].sdf_filter_incomplete = false;
    qer.gate_status.downlink = OGS_PFCP_GATE_CLOSE;
    ABTS_PTR_EQUAL(tc, NULL,
            upf_multicast_downlink_pdr(&domain, &sess, &packet));
    qer.gate_status.downlink = OGS_PFCP_GATE_OPEN;
    far[0].apply_action = OGS_PFCP_APPLY_ACTION_DROP;
    ABTS_PTR_EQUAL(tc, NULL,
            upf_multicast_downlink_pdr(&domain, &sess, &packet));
    far[0].gnode = NULL;
    far[0].apply_action = OGS_PFCP_APPLY_ACTION_FORW;
    ABTS_PTR_EQUAL(tc, NULL,
            upf_multicast_downlink_pdr(&domain, &sess, &packet));
    far[0].apply_action = OGS_PFCP_APPLY_ACTION_BUFF | OGS_PFCP_APPLY_ACTION_NOCP;
    ABTS_PTR_EQUAL(tc, &pdr[0],
            upf_multicast_downlink_pdr(&domain, &sess, &packet));
    ogs_assert(ogs_ipfw_compile_rule(&rule.ipfw,
                "permit out 17 from any to 239.76.2.8 8124") == OGS_OK);
    ogs_list_add(&pdr[0].rule_list, &rule);
    ABTS_PTR_EQUAL(tc, &pdr[1],
            upf_multicast_downlink_pdr(&domain, &sess, &packet));
    data[23] = 8124 & 0xff;
    ABTS_PTR_EQUAL(tc, &pdr[0],
            upf_multicast_downlink_pdr(&domain, &sess, &packet));
}

abts_suite *test_upf_multicast(abts_suite *suite)
{
    suite = ADD_SUITE(suite)
    abts_run_test(suite, test_multicast_scope, NULL);
    abts_run_test(suite, test_pfcp_policy, NULL);
    return suite;
}

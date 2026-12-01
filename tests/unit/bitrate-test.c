/* SPDX-License-Identifier: AGPL-3.0-or-later */

#include "core/abts.h"
#include "ogs-dbi.h"
#include "ogs-nas-5gs.h"
#include "ogs-pfcp.h"
#include "ogs-sbi.h"

#include "NGAP_BitRate.h"
#include "aper_decoder.h"
#include "aper_encoder.h"

static const struct {
    uint64_t configured;
    uint64_t nas;
} rates[] = {
    { UINT64_C(1000000000), UINT64_C(1000000000) },
    { UINT64_C(2000000000), UINT64_C(2000000000) },
    { UINT64_C(2147483647), UINT64_C(2147456000) },
    { UINT64_C(4294967295), UINT64_C(4294912000) },
    { UINT64_C(5000000000), UINT64_C(5000000000) },
    { UINT64_C(6000000000), UINT64_C(6000000000) },
    { UINT64_C(10000000000), UINT64_C(10000000000) },
    { UINT64_C(20000000000), UINT64_C(20000000000) },
    { UINT64_C(25000000000), UINT64_C(25000000000) },
    { UINT64_C(4000000000000), UINT64_C(4000000000000) },
};

static void test_bitrate_codecs(abts_case *tc, void *data)
{
    unsigned int i;

    for (i = 0; i < OGS_ARRAY_SIZE(rates); i++) {
        uint64_t value = rates[i].configured, decoded = 0;
        uint64_t kbps = value / 1000 + (value % 1000 != 0);
        uint8_t encoded[16] = { 0 };
        NGAP_BitRate_t ngap = { 0 }, *ngap_decoded = NULL;
        asn_enc_rval_t applied;
        asn_dec_rval_t parsed;
        ogs_nas_session_ambr_t nas = { 0 }, nas_decoded = { 0 };
        ogs_pfcp_bitrate_t pfcp = { 0 }, pfcp_decoded = { 0 };
        ogs_tlv_octet_t octet = { 0 };
        ogs_pkbuf_t *pkbuf = NULL;
        char *sbi_rate;

        nas.length = sizeof(nas) - sizeof(nas.length);
        ogs_nas_bitrate_from_uint64(&nas.uplink, value);
        ogs_nas_bitrate_from_uint64(&nas.downlink, value);
        pkbuf = ogs_pkbuf_alloc(NULL, sizeof(nas));
        ogs_assert(pkbuf);
        ogs_pkbuf_put(pkbuf, sizeof(nas));
        ABTS_INT_EQUAL(tc, sizeof(nas), ogs_nas_5gs_encode_session_ambr(pkbuf, &nas));
        ogs_pkbuf_push(pkbuf, sizeof(nas));
        ABTS_INT_EQUAL(tc, sizeof(nas), ogs_nas_5gs_decode_session_ambr(&nas_decoded, pkbuf));
        ABTS_TRUE(tc, ogs_nas_bitrate_to_uint64(&nas_decoded.uplink) == rates[i].nas);
        ABTS_TRUE(tc, ogs_nas_bitrate_to_uint64(&nas_decoded.downlink) == rates[i].nas);
        ogs_pkbuf_free(pkbuf);

        ABTS_INT_EQUAL(tc, OGS_OK, asn_uint642INTEGER(&ngap, value));
        applied = aper_encode_to_buffer(&asn_DEF_NGAP_BitRate, NULL,
                &ngap, encoded, sizeof(encoded));
        ABTS_TRUE(tc, applied.encoded > 0);
        if (applied.encoded > 0) {
            parsed = aper_decode_complete(NULL, &asn_DEF_NGAP_BitRate,
                    (void **)&ngap_decoded, encoded, (applied.encoded + 7) / 8);
            ABTS_INT_EQUAL(tc, RC_OK, parsed.code);
            ABTS_PTR_NOTNULL(tc, ngap_decoded);
            if (ngap_decoded) {
                ABTS_INT_EQUAL(tc, OGS_OK, asn_INTEGER2uint64(ngap_decoded, &decoded));
                ABTS_TRUE(tc, decoded == value);
                ASN_STRUCT_FREE(asn_DEF_NGAP_BitRate, ngap_decoded);
            }
        }
        ASN_STRUCT_RESET(asn_DEF_NGAP_BitRate, &ngap);

        pfcp.uplink = pfcp.downlink = value;
        ABTS_INT_EQUAL(tc, OGS_PFCP_BITRATE_LEN,
                ogs_pfcp_build_bitrate(&octet, &pfcp, encoded, sizeof(encoded)));
        ABTS_INT_EQUAL(tc, OGS_PFCP_BITRATE_LEN,
                ogs_pfcp_parse_bitrate(&pfcp_decoded, &octet));
        ABTS_TRUE(tc, pfcp_decoded.uplink == kbps * 1000);
        ABTS_TRUE(tc, pfcp_decoded.downlink == kbps * 1000);

        sbi_rate = ogs_sbi_bitrate_to_string(value, OGS_SBI_BITRATE_KBPS);
        ABTS_PTR_NOTNULL(tc, sbi_rate);
        ABTS_INT_EQUAL(tc, OGS_OK, ogs_sbi_bitrate_parse(sbi_rate, &decoded));
        ABTS_TRUE(tc, decoded == value);
        ogs_free(sbi_rate);
    }
}

static void test_bitrate_overflow(abts_case *tc, void *data)
{
    const uint64_t max_pfcp_bps = OGS_PFCP_MAX_BITRATE_KBPS * 1000;
    uint64_t decoded = 0;
    uint8_t bytes[OGS_PFCP_BITRATE_LEN];
    ogs_pfcp_bitrate_t pfcp = { 0 }, parsed = { 0 };
    ogs_tlv_octet_t octet = { 0 };
    char *max_string;
    NGAP_BitRate_t ngap = { 0 };
    ogs_nas_bitrate_t nas = { 0 };

    ABTS_INT_EQUAL(tc, OGS_OK, asn_uint642INTEGER(&ngap, UINT64_C(4000000000000)));
    ABTS_INT_EQUAL(tc, 0, asn_check_constraints(&asn_DEF_NGAP_BitRate, &ngap, NULL, NULL));
    ABTS_INT_EQUAL(tc, OGS_OK, asn_uint642INTEGER(&ngap, UINT64_C(4000000000001)));
    ABTS_INT_EQUAL(tc, -1, asn_check_constraints(&asn_DEF_NGAP_BitRate, &ngap, NULL, NULL));
    ASN_STRUCT_RESET(asn_DEF_NGAP_BitRate, &ngap);

    ogs_nas_bitrate_from_uint64(&nas, UINT64_MAX);
    ABTS_TRUE(tc, ogs_nas_bitrate_to_uint64(&nas) == UINT64_C(18446000000000000000));

    pfcp.uplink = max_pfcp_bps;
    pfcp.downlink = UINT64_MAX;
    ogs_pfcp_build_bitrate(&octet, &pfcp, bytes, sizeof(bytes));
    ogs_pfcp_parse_bitrate(&parsed, &octet);
    ABTS_TRUE(tc, parsed.uplink == max_pfcp_bps && parsed.downlink == max_pfcp_bps);

    max_string = ogs_sbi_bitrate_to_string(UINT64_MAX, OGS_SBI_BITRATE_BPS);
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_sbi_bitrate_parse(max_string, &decoded));
    ABTS_TRUE(tc, decoded == UINT64_MAX);
    ogs_free(max_string);
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_sbi_bitrate_parse("18446744073709551616 bps", &decoded));
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_sbi_bitrate_parse("999999999999 Tbps", &decoded));
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_sbi_bitrate_parse("-1 Gbps", &decoded));
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_sbi_bitrate_parse("20 bogus", &decoded));
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_sbi_bitrate_parse("20.125 Gbps", &decoded));
    ABTS_TRUE(tc, decoded == UINT64_C(20125000000));
}

static void test_bson_bitrate(abts_case *tc, void *data)
{
    bson_iter_t iter;
    bson_t *document;
    ogs_bitrate_t rate = { 0 };

    document = BCON_NEW("ambr", "{",
            "downlink", "{", "value", BCON_INT64(20000000000), "unit", BCON_INT32(0), "}",
            "uplink", "{", "value", BCON_DOUBLE(4294967295.0), "unit", BCON_INT32(0), "}",
            "}");
    ABTS_TRUE(tc, bson_iter_init_find(&iter, document, "ambr"));
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_parse_bitrate(&iter, &rate));
    ABTS_TRUE(tc, rate.downlink == UINT64_C(20000000000));
    ABTS_TRUE(tc, rate.uplink == UINT64_C(4294967295));
    bson_destroy(document);

    document = BCON_NEW("ambr", "{",
            "downlink", "{", "value", BCON_INT32(20), "unit", BCON_INT32(3), "}",
            "uplink", "{", "value", BCON_INT64(INT64_MAX), "unit", BCON_INT32(3), "}",
            "}");
    ABTS_TRUE(tc, bson_iter_init_find(&iter, document, "ambr"));
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_dbi_parse_bitrate(&iter, &rate));
    ABTS_TRUE(tc, rate.uplink == UINT64_C(4294967295));
    bson_destroy(document);

    document = BCON_NEW("ambr", "{",
            "downlink", "{", "value", BCON_INT32(-1), "unit", BCON_INT32(256), "}",
            "}");
    ABTS_TRUE(tc, bson_iter_init_find(&iter, document, "ambr"));
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_dbi_parse_bitrate(&iter, &rate));
    bson_destroy(document);

    document = BCON_NEW("ambr", "{",
            "downlink", "{", "value", BCON_INT64(INT64_MAX), "unit", BCON_INT32(0), "}",
            "}");
    ABTS_TRUE(tc, bson_iter_init_find(&iter, document, "ambr"));
    ABTS_INT_EQUAL(tc, OGS_OK, ogs_dbi_parse_bitrate(&iter, &rate));
    ABTS_TRUE(tc, rate.downlink == INT64_MAX);
    bson_destroy(document);

    document = BCON_NEW("ambr", "{",
            "downlink", "{", "value", BCON_DOUBLE(20.5), "unit", BCON_INT32(3), "}",
            "}");
    ABTS_TRUE(tc, bson_iter_init_find(&iter, document, "ambr"));
    ABTS_INT_EQUAL(tc, OGS_ERROR, ogs_dbi_parse_bitrate(&iter, &rate));
    bson_destroy(document);
}

abts_suite *test_bitrate(abts_suite *suite)
{
    suite = ADD_SUITE(suite);
    abts_run_test(suite, test_bitrate_codecs, NULL);
    abts_run_test(suite, test_bitrate_overflow, NULL);
    abts_run_test(suite, test_bson_bitrate, NULL);
    return suite;
}

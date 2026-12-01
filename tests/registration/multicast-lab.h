#ifndef TEST_MULTICAST_LAB_H
#define TEST_MULTICAST_LAB_H

void test_multicast_lab(abts_case *tc, ogs_socknode_t *gtpu,
        test_ue_t **ues, unsigned int count, bool first_session_released);
void test_multicast_benchmark(abts_case *tc, ogs_socknode_t *gtpu,
        test_ue_t **ues, unsigned int count, unsigned int released);

#endif

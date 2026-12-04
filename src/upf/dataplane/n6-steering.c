/* SPDX-License-Identifier: AGPL-3.0-or-later */

#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif

#include "n6-steering.h"
#include "ogs-core.h"

#if defined(__linux__)
#include <linux/bpf.h>
#include <linux/if_tun.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

#if defined(__linux__) && defined(TUNSETSTEERINGEBPF) && defined(SYS_bpf)

#define N6_FILTER_INSNS 96
#define HASH_MULTIPLIER 16777619U
#define HASH_OFFSET 0x811c9dc5U

typedef struct n6_filter_s {
    struct bpf_insn insn[N6_FILTER_INSNS];
    unsigned int count;
} n6_filter_t;

/* Socket filter packet loads use R6 as skb and return the data in R0.
 * R7 carries the hash, R8 the IP header length and R9 the IP protocol. */
static unsigned int emit(n6_filter_t *filter, uint8_t code,
        uint8_t dst, uint8_t src, uint32_t imm)
{
    unsigned int index = filter->count++;

    ogs_assert(index < OGS_ARRAY_SIZE(filter->insn));
    filter->insn[index] = (struct bpf_insn){
        .code = code, .dst_reg = dst, .src_reg = src, .imm = (int32_t)imm,
    };
    return index;
}

static void patch_jump(n6_filter_t *filter, unsigned int from, unsigned int to)
{
    ogs_assert(to > from && to - from - 1 <= INT16_MAX);
    filter->insn[from].off = to - from - 1;
}

static void mix(n6_filter_t *filter)
{
    emit(filter, BPF_ALU | BPF_XOR | BPF_X, BPF_REG_7, BPF_REG_0, 0);
    emit(filter, BPF_ALU | BPF_MUL | BPF_K, BPF_REG_7, 0, HASH_MULTIPLIER);
}

static void mix_address_words(n6_filter_t *filter, unsigned int first,
        unsigned int end)
{
    unsigned int offset;

    for (offset = first; offset < end; offset += sizeof(uint32_t)) {
        emit(filter, BPF_LD | BPF_W | BPF_ABS, 0, 0, offset);
        mix(filter);
    }
}

static void mix_protocol(n6_filter_t *filter, unsigned int offset)
{
    emit(filter, BPF_LD | BPF_B | BPF_ABS, 0, 0, offset);
    emit(filter, BPF_ALU | BPF_MOV | BPF_X, BPF_REG_9, BPF_REG_0, 0);
    mix(filter);
}

static void fold_hash(n6_filter_t *filter, unsigned int bits)
{
    emit(filter, BPF_ALU | BPF_MOV | BPF_X, BPF_REG_0, BPF_REG_7, 0);
    emit(filter, BPF_ALU | BPF_RSH | BPF_K, BPF_REG_0, 0, bits);
    emit(filter, BPF_ALU | BPF_XOR | BPF_X, BPF_REG_0, BPF_REG_7, 0);
}

/* MurmurHash3's 32-bit finalizer diffuses aligned port ranges across queues.
 * The driver takes the low 16 bits modulo its active queue count. */
static void finalize_hash(n6_filter_t *filter)
{
    fold_hash(filter, 16);
    emit(filter, BPF_ALU | BPF_MUL | BPF_K, BPF_REG_0, 0, 0x85ebca6bU);
    emit(filter, BPF_ALU | BPF_MOV | BPF_X, BPF_REG_7, BPF_REG_0, 0);
    fold_hash(filter, 13);
    emit(filter, BPF_ALU | BPF_MUL | BPF_K, BPF_REG_0, 0, 0xc2b2ae35U);
    emit(filter, BPF_ALU | BPF_MOV | BPF_X, BPF_REG_7, BPF_REG_0, 0);
    fold_hash(filter, 16);
}

static void build_filter(n6_filter_t *filter)
{
    unsigned int ipv4, ipv6, ipv6_ports, bad_ihl, fragment, tcp, no_ports;
    unsigned int finish;

    emit(filter, BPF_ALU64 | BPF_MOV | BPF_X, BPF_REG_6, BPF_REG_1, 0);
    emit(filter, BPF_ALU | BPF_MOV | BPF_K, BPF_REG_7, 0, HASH_OFFSET);
    emit(filter, BPF_LD | BPF_B | BPF_ABS, 0, 0, 0);
    emit(filter, BPF_ALU | BPF_MOV | BPF_X, BPF_REG_8, BPF_REG_0, 0);
    emit(filter, BPF_ALU | BPF_RSH | BPF_K, BPF_REG_0, 0, 4);
    ipv4 = emit(filter, BPF_JMP | BPF_JEQ | BPF_K, BPF_REG_0, 0, 4);
    ipv6 = emit(filter, BPF_JMP | BPF_JEQ | BPF_K, BPF_REG_0, 0, 6);
    emit(filter, BPF_ALU | BPF_MOV | BPF_K, BPF_REG_0, 0, 0);
    emit(filter, BPF_JMP | BPF_EXIT, 0, 0, 0);

    patch_jump(filter, ipv6, filter->count);
    mix_address_words(filter, 8, 40);
    mix_protocol(filter, 6);
    /* IPv6 extension headers, including fragments, use the address pair
     * and fixed Next Header. No fragment is classified using ports. */
    emit(filter, BPF_ALU | BPF_MOV | BPF_K, BPF_REG_8, 0, 40);
    ipv6_ports = emit(filter, BPF_JMP | BPF_JA, 0, 0, 0);

    patch_jump(filter, ipv4, filter->count);
    mix_address_words(filter, 12, 20);
    mix_protocol(filter, 9);
    emit(filter, BPF_ALU | BPF_AND | BPF_K, BPF_REG_8, 0, 0x0f);
    bad_ihl = emit(filter, BPF_JMP | BPF_JLT | BPF_K, BPF_REG_8, 0, 5);
    emit(filter, BPF_ALU | BPF_LSH | BPF_K, BPF_REG_8, 0, 2);
    emit(filter, BPF_LD | BPF_H | BPF_ABS, 0, 0, 6);
    fragment = emit(filter, BPF_JMP | BPF_JSET | BPF_K, BPF_REG_0, 0, 0x3fff);

    patch_jump(filter, ipv6_ports, filter->count);
    tcp = emit(filter, BPF_JMP | BPF_JEQ | BPF_K, BPF_REG_9, 0, IPPROTO_TCP);
    no_ports = emit(filter, BPF_JMP | BPF_JNE | BPF_K, BPF_REG_9, 0, IPPROTO_UDP);
    patch_jump(filter, tcp, filter->count);
    emit(filter, BPF_LD | BPF_W | BPF_IND, 0, BPF_REG_8, 0);
    mix(filter);

    finish = filter->count;
    patch_jump(filter, no_ports, finish);
    patch_jump(filter, fragment, finish);
    patch_jump(filter, bad_ihl, finish);
    finalize_hash(filter);
    emit(filter, BPF_JMP | BPF_EXIT, 0, 0, 0);
}

int upf_n6_attach_steering(int tun_fd)
{
    static const char license[] = "GPL";
    n6_filter_t filter = {0};
    union bpf_attr attr = {0};
    char log[4096] = {0};
    int fd;

    build_filter(&filter);
    attr.prog_type = BPF_PROG_TYPE_SOCKET_FILTER;
    attr.insn_cnt = filter.count;
    attr.insns = (uintptr_t)filter.insn;
    attr.license = (uintptr_t)license;
    fd = (int)syscall(SYS_bpf, BPF_PROG_LOAD, &attr, sizeof(attr));
    if (fd < 0 && errno == EACCES) {
        /* Retry a verifier rejection with its diagnostics enabled. */
        attr.log_level = 1;
        attr.log_buf = (uintptr_t)log;
        attr.log_size = sizeof(log);
        fd = (int)syscall(SYS_bpf, BPF_PROG_LOAD, &attr, sizeof(attr));
    }
    if (fd < 0) {
        ogs_log_message(OGS_LOG_ERROR, errno,
                "Cannot load native UPF N6 steering eBPF socket filter");
        if (log[0])
            ogs_error("N6 steering verifier: %s", log);
        return OGS_ERROR;
    }

    if (ioctl(tun_fd, TUNSETSTEERINGEBPF, &fd) < 0) {
        ogs_log_message(OGS_LOG_ERROR, errno,
                "Cannot attach native UPF N6 steering to the TUN");
        close(fd);
        return OGS_ERROR;
    }
    close(fd);
    ogs_info("Native UPF N6 fixed flow steering attached");
    return OGS_OK;
}

void upf_n6_detach_steering(int tun_fd)
{
    int fd = -1;

    if (ioctl(tun_fd, TUNSETSTEERINGEBPF, &fd) < 0)
        ogs_log_message(OGS_LOG_WARN, errno,
                "Cannot remove native UPF N6 steering from the TUN");
}

#else

int upf_n6_attach_steering(int tun_fd)
{
    ogs_error("Native UPF N6 steering requires Linux TUN eBPF support");
    return OGS_ERROR;
}

void upf_n6_detach_steering(int tun_fd)
{
}

#endif

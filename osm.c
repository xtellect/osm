/*
 * Copyright 2026 Praveen Vaddadi <thynktank@gmail.com>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-8.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#define _XOPEN_SOURCE 700
#define _DEFAULT_SOURCE
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#ifndef OSM_NO_LIBOPCODES
#define PACKAGE "osm"
#define PACKAGE_VERSION "0.1.0"
#include <bfd.h>
#include <dis-asm.h>
#endif
#define OSM_VERSION "1.0.0"
#define OSM_MAX_LINE 4096
#define OSM_MAX_OPERANDS 4
#define OSM_MAX_RAW 192
#define OSM_MAX_MNEMONIC 32
#define OSM_MAX_LABEL 192
#define OSM_REDMOV_CACHE 16
#define F_CF 0x01
#define F_PF 0x02
#define F_AF 0x04
#define F_ZF 0x08
#define F_SF 0x10
#define F_OF 0x20
#define F_DF 0x40
#define F_ARITH (F_CF | F_PF | F_AF | F_ZF | F_SF | F_OF)
#define F_LOGIC (F_CF | F_PF | F_ZF | F_SF | F_OF)
#define CLI_F(name, field, dflt)                                               \
    { name, offsetof(ctx_t, field), dflt }

#define MAX_WRITTEN_MEM 128
#define BOUNDARY_INVALIDATE()                                                  \
    do {                                                                       \
        if (overflow)                                                          \
            rm_invalidate_all(cache);                                          \
        else                                                                   \
            rm_invalidate_written(cache, written_mem, num_written);            \
    } while (0)

#define OSM_DAG_MAX 256
#ifndef OSM_NO_LIBOPCODES
#endif
#ifndef OSM_NO_LIBOPCODES
#endif
typedef enum {
    OP_NONE = 0,
    OP_REG,
    OP_IMM,
    OP_MEM,
    OP_LABEL,
    OP_INDIRECT
} op_kind_t;

typedef struct {
    op_kind_t kind;
    char raw[OSM_MAX_RAW];
    int reg_id;
    int reg_width;
    long imm_val;
    bool imm_known;
    long disp;
    bool has_disp;
    int base_reg;
    int index_reg;
    int scale;
    char sym[80];
} operand_t;

typedef enum {
    K_REAL = 0,
    K_LABEL,
    K_DIRECTIVE,
    K_COMMENT,
    K_BLANK
} insn_kind_t;

typedef struct insn {
    insn_kind_t kind;
    int lineno;
    char mnemonic[OSM_MAX_MNEMONIC];
    char base[OSM_MAX_MNEMONIC];
    int suffix;
    operand_t operands[OSM_MAX_OPERANDS];
    int num_operands;
    int defs_flags;
    int uses_flags;
    char label_name[OSM_MAX_LABEL];
    char full_line[OSM_MAX_LINE];
    bool deleted;
    bool dirty;
    int est_size;
    char *pre_directive;
    struct insn *next;
    struct insn *prev;
} insn_t;

typedef struct {
    int add2inc, sub2dec;
    int addadd;
    int redmov;
    int redtest;
    int zee;
    int self_mov;
    int missdisp;
    int lea_simplified;
    int uop_compressed;
    int stlf_bypassed;
    int prefetch_inserted;
    int scheduled;
    int frame_omitted;
    int tail_calls;
    int rebound;
    int parallelized;
    int cmov_converted;
    int rbp_harvested;
    int rat_stalls_fixed;
    int dag_scheduled;
    int vzeroupper_inserted;
    int aligned_loops;
    int aligned_cmp_jcc;
    int pref_alias_nops;
    int branch_sep_nops;
    int dce_deleted;
    int inc2add;
    int nop_killer;
    int strength_reduced;
    int dep_breaks;
    int movzx_folded;
    int mem_folded;
    int jumps_threaded;
    int lea_load_fused;
    int store_load_fwd;
    int sub_to_cmp;
    int test_folded;
    int const_folded;
    int push_pop_elim;
    int sign_ext_folded;
    int neg_to_sub;
    int double_branch;
    int movabs_shrunk;
    int total_input_insns;
    int total_output_insns;
    int passes_run;
} stats_t;

typedef struct {
    insn_t *head;
    insn_t *tail;
    int count;
    stats_t stats;
    bool do_align;
    bool do_uop_compress;
    bool do_stlf;
    bool do_prefetch;
    bool do_schedule;
    bool do_frame_omit;
    bool do_tail_call;
    bool do_rebind;
    bool do_parallel;
    bool do_cmov;
    bool do_rat_stall;
    bool do_dag_schedule;
    bool do_vzeroupper;
    bool do_pref_alias;
    bool do_branch_sep;
    bool do_dce;
    bool do_inc2add;
    bool do_pref_nta;
    bool do_nop_killer;
    bool do_strength_reduce;
    bool do_dep_break;
    bool do_movzx_fold;
    bool do_mem_fold;
    bool do_jump_thread;
    bool do_lea_load_fuse;
    bool do_store_load_fwd;
    bool do_test_fold;
    bool do_const_fold;
    bool do_push_pop_elim;
    bool do_sign_ext_fold;
    bool do_double_branch;
    bool do_movabs_shrink;
    bool verbose;
    int max_passes;
} ctx_t;

typedef struct {
    const char *flag;
    size_t off;
    bool def;
} cli_flag_t;

static const cli_flag_t CLI_FLAGS[] = {
    CLI_F("--no-align", do_align, false),
    CLI_F("--no-uop-compress", do_uop_compress, true),
    CLI_F("--no-stlf", do_stlf, true),
    CLI_F("--no-frame-omit", do_frame_omit, true),
    CLI_F("--no-tail-call", do_tail_call, true),
    CLI_F("--no-schedule", do_schedule, true),
    CLI_F("--no-cmov", do_cmov, true),
    CLI_F("--no-rat-stall", do_rat_stall, true),
    CLI_F("--no-dag-schedule", do_dag_schedule, true),
    CLI_F("--no-vzeroupper", do_vzeroupper, true),
    CLI_F("--prefetch", do_prefetch, true),
    CLI_F("--rebind", do_rebind, true),
    CLI_F("--parallel", do_parallel, true),
    CLI_F("--pref-alias", do_pref_alias, false),
    CLI_F("--branch-sep", do_branch_sep, false),
    CLI_F("--dce", do_dce, true),
    CLI_F("--inc2add", do_inc2add, false),
    CLI_F("--prefetch-nta", do_pref_nta, true),
    CLI_F("--nop-killer", do_nop_killer, true),
    CLI_F("--strength-reduce", do_strength_reduce, true),
    CLI_F("--dep-break", do_dep_break, true),
    CLI_F("--movzx-fold", do_movzx_fold, true),
    CLI_F("--mem-fold", do_mem_fold, true),
    CLI_F("--jump-thread", do_jump_thread, true),
    CLI_F("--lea-load-fuse", do_lea_load_fuse, true),
    CLI_F("--store-load-fwd", do_store_load_fwd, true),
    CLI_F("--test-fold", do_test_fold, true),
    CLI_F("--const-fold", do_const_fold, true),
    CLI_F("--push-pop-elim", do_push_pop_elim, true),
    CLI_F("--sign-ext-fold", do_sign_ext_fold, true),
    CLI_F("--double-branch", do_double_branch, true),
    CLI_F("--movabs-shrink", do_movabs_shrink, true),
    {NULL, 0, false}};

typedef struct {
    const char *name;
    int id;
    int width;
} reg_entry_t;

static const reg_entry_t REG_TABLE[] = {
    {"rax", 0, 64},     {"eax", 0, 32},     {"ax", 0, 16},
    {"ah", 0, 8},       {"al", 0, 8},       {"rcx", 1, 64},
    {"ecx", 1, 32},     {"cx", 1, 16},      {"ch", 1, 8},
    {"cl", 1, 8},       {"rdx", 2, 64},     {"edx", 2, 32},
    {"dx", 2, 16},      {"dh", 2, 8},       {"dl", 2, 8},
    {"rbx", 3, 64},     {"ebx", 3, 32},     {"bx", 3, 16},
    {"bh", 3, 8},       {"bl", 3, 8},       {"rsp", 4, 64},
    {"esp", 4, 32},     {"sp", 4, 16},      {"spl", 4, 8},
    {"rbp", 5, 64},     {"ebp", 5, 32},     {"bp", 5, 16},
    {"bpl", 5, 8},      {"rsi", 6, 64},     {"esi", 6, 32},
    {"si", 6, 16},      {"sil", 6, 8},      {"rdi", 7, 64},
    {"edi", 7, 32},     {"di", 7, 16},      {"dil", 7, 8},
    {"r8", 8, 64},      {"r8d", 8, 32},     {"r8w", 8, 16},
    {"r8b", 8, 8},      {"r9", 9, 64},      {"r9d", 9, 32},
    {"r9w", 9, 16},     {"r9b", 9, 8},      {"r10", 10, 64},
    {"r10d", 10, 32},   {"r10w", 10, 16},   {"r10b", 10, 8},
    {"r11", 11, 64},    {"r11d", 11, 32},   {"r11w", 11, 16},
    {"r11b", 11, 8},    {"r12", 12, 64},    {"r12d", 12, 32},
    {"r12w", 12, 16},   {"r12b", 12, 8},    {"r13", 13, 64},
    {"r13d", 13, 32},   {"r13w", 13, 16},   {"r13b", 13, 8},
    {"r14", 14, 64},    {"r14d", 14, 32},   {"r14w", 14, 16},
    {"r14b", 14, 8},    {"r15", 15, 64},    {"r15d", 15, 32},
    {"r15w", 15, 16},   {"r15b", 15, 8},    {"rip", 16, 64},
    {"eip", 16, 32},    {"ip", 16, 16},     {"xmm0", 20, 128},
    {"xmm1", 21, 128},  {"xmm2", 22, 128},  {"xmm3", 23, 128},
    {"xmm4", 24, 128},  {"xmm5", 25, 128},  {"xmm6", 26, 128},
    {"xmm7", 27, 128},  {"xmm8", 28, 128},  {"xmm9", 29, 128},
    {"xmm10", 30, 128}, {"xmm11", 31, 128}, {"xmm12", 32, 128},
    {"xmm13", 33, 128}, {"xmm14", 34, 128}, {"xmm15", 35, 128},
    {"ymm0", 20, 256},  {"ymm1", 21, 256},  {"ymm2", 22, 256},
    {"ymm3", 23, 256},  {"ymm4", 24, 256},  {"ymm5", 25, 256},
    {"ymm6", 26, 256},  {"ymm7", 27, 256},  {"ymm8", 28, 256},
    {"ymm9", 29, 256},  {"ymm10", 30, 256}, {"ymm11", 31, 256},
    {"ymm12", 32, 256}, {"ymm13", 33, 256}, {"ymm14", 34, 256},
    {"ymm15", 35, 256}, {"cs", 40, 16},     {"ds", 41, 16},
    {"es", 42, 16},     {"fs", 43, 16},     {"gs", 44, 16},
    {"ss", 45, 16},     {NULL, -1, 0}};

static const reg_entry_t *lookup_reg(const char *name) {
    for (const reg_entry_t *e = REG_TABLE; e->name; e++)
        if (strcmp(e->name, name) == 0)
            return e;
    return NULL;
}

static const char *reg_name_for(int id, int width) {
    for (const reg_entry_t *e = REG_TABLE; e->name; e++)
        if (e->id == id && e->width == width)
            return e->name;
    return NULL;
}

typedef struct {
    const char *base;
    int defs_flags;
    int uses_flags;
} insn_effect_t;

static const insn_effect_t EFFECTS[] = {
    {"add", F_ARITH, 0},
    {"sub", F_ARITH, 0},
    {"and", F_LOGIC, 0},
    {"or", F_LOGIC, 0},
    {"xor", F_LOGIC, 0},
    {"cmp", F_ARITH, 0},
    {"test", F_LOGIC, 0},
    {"inc", F_PF | F_AF | F_ZF | F_SF | F_OF, 0},
    {"dec", F_PF | F_AF | F_ZF | F_SF | F_OF, 0},
    {"neg", F_ARITH, 0},
    {"not", 0, 0},
    {"shl", F_ARITH, 0},
    {"shr", F_ARITH, 0},
    {"sar", F_ARITH, 0},
    {"sal", F_ARITH, 0},
    {"mul", F_ARITH, 0},
    {"imul", F_ARITH, 0},
    {"div", F_ARITH, 0},
    {"idiv", F_ARITH, 0},
    {"adc", F_ARITH, F_CF},
    {"sbb", F_ARITH, F_CF},
    {"rcl", F_CF | F_OF, F_CF},
    {"rcr", F_CF | F_OF, F_CF},
    {"rol", F_CF | F_OF, 0},
    {"ror", F_CF | F_OF, 0},
    {"mov", 0, 0},
    {"movs", 0, 0},
    {"movz", 0, 0},
    {"movabs", 0, 0},
    {"lea", 0, 0},
    {"push", 0, 0},
    {"pop", 0, 0},
    {"call", F_ARITH, 0},
    {"ret", 0, 0},
    {"jmp", 0, 0},
    {"je", 0, F_ZF},
    {"jne", 0, F_ZF},
    {"jz", 0, F_ZF},
    {"jnz", 0, F_ZF},
    {"jg", 0, F_ZF | F_SF | F_OF},
    {"jge", 0, F_SF | F_OF},
    {"jl", 0, F_SF | F_OF},
    {"jle", 0, F_ZF | F_SF | F_OF},
    {"ja", 0, F_CF | F_ZF},
    {"jae", 0, F_CF},
    {"jnae", 0, F_CF},
    {"jb", 0, F_CF},
    {"jnb", 0, F_CF},
    {"jbe", 0, F_CF | F_ZF},
    {"jc", 0, F_CF},
    {"jnc", 0, F_CF},
    {"jo", 0, F_OF},
    {"jno", 0, F_OF},
    {"js", 0, F_SF},
    {"jns", 0, F_SF},
    {"jp", 0, F_PF},
    {"jnp", 0, F_PF},
    {"jpe", 0, F_PF},
    {"jpo", 0, F_PF},
    {"seto", 0, F_OF},
    {"setno", 0, F_OF},
    {"setc", 0, F_CF},
    {"setnc", 0, F_CF},
    {"setb", 0, F_CF},
    {"setnb", 0, F_CF},
    {"setae", 0, F_CF},
    {"setnae", 0, F_CF},
    {"sete", 0, F_ZF},
    {"setne", 0, F_ZF},
    {"setz", 0, F_ZF},
    {"setnz", 0, F_ZF},
    {"setbe", 0, F_CF | F_ZF},
    {"seta", 0, F_CF | F_ZF},
    {"sets", 0, F_SF},
    {"setns", 0, F_SF},
    {"setp", 0, F_PF},
    {"setnp", 0, F_PF},
    {"setl", 0, F_SF | F_OF},
    {"setge", 0, F_SF | F_OF},
    {"setle", 0, F_ZF | F_SF | F_OF},
    {"setg", 0, F_ZF | F_SF | F_OF},
    {"cmove", 0, F_ZF},
    {"cmovne", 0, F_ZF},
    {"cmovz", 0, F_ZF},
    {"cmovnz", 0, F_ZF},
    {"cmovg", 0, F_ZF | F_SF | F_OF},
    {"cmovge", 0, F_SF | F_OF},
    {"cmovl", 0, F_SF | F_OF},
    {"cmovle", 0, F_ZF | F_SF | F_OF},
    {"cmova", 0, F_CF | F_ZF},
    {"cmovae", 0, F_CF},
    {"cmovb", 0, F_CF},
    {"cmovbe", 0, F_CF | F_ZF},
    {"cmovc", 0, F_CF},
    {"cmovnc", 0, F_CF},
    {"cmovo", 0, F_OF},
    {"cmovno", 0, F_OF},
    {"cmovs", 0, F_SF},
    {"cmovns", 0, F_SF},
    {"cmovp", 0, F_PF},
    {"cmovnp", 0, F_PF},
    {"nop", 0, 0},
    {"xchg", 0, 0},
    {"bswap", 0, 0},
    {"cqto", 0, 0},
    {"cltq", 0, 0},
    {"cltd", 0, 0},
    {"cwtl", 0, 0},
    {NULL, 0, 0}};

static const insn_effect_t *lookup_effect(const char *base) {
    for (const insn_effect_t *e = EFFECTS; e->base; e++)
        if (strcmp(e->base, base) == 0)
            return e;
    return NULL;
}

typedef struct {
    const char *base;
    int reg_lat;
    bool single_port;
} uops_entry_t;

static const uops_entry_t UOPS_TABLE[] = {
    {"add", 1, false},     {"sub", 1, false},     {"and", 1, false},
    {"or", 1, false},      {"xor", 1, false},     {"cmp", 1, false},
    {"test", 1, false},    {"inc", 1, false},     {"dec", 1, false},
    {"neg", 1, false},     {"not", 1, false},     {"mov", 1, false},
    {"lea", 1, false},     {"adc", 1, false},     {"sbb", 1, false},
    {"shl", 1, false},     {"shr", 1, false},     {"sar", 1, false},
    {"sal", 1, false},     {"imul", 3, true},     {"mul", 3, true},
    {"mulx", 3, true},     {"div", 26, true},     {"idiv", 26, true},
    {"bsf", 3, true},      {"bsr", 3, true},      {"popcnt", 3, true},
    {"lzcnt", 3, true},    {"tzcnt", 3, true},    {"crc32", 3, true},
    {"addsd", 4, false},   {"addss", 4, false},   {"subsd", 4, false},
    {"subss", 4, false},   {"mulsd", 4, false},   {"mulss", 4, false},
    {"divsd", 13, true},   {"divss", 11, true},   {"sqrtsd", 18, true},
    {"sqrtss", 12, true},  {"addpd", 4, false},   {"addps", 4, false},
    {"subpd", 4, false},   {"subps", 4, false},   {"mulpd", 4, false},
    {"mulps", 4, false},   {"divpd", 14, true},   {"divps", 11, true},
    {"sqrtpd", 18, true},  {"sqrtps", 12, true},  {"vaddpd", 4, false},
    {"vaddps", 4, false},  {"vsubpd", 4, false},  {"vsubps", 4, false},
    {"vmulpd", 4, false},  {"vmulps", 4, false},  {"vdivpd", 14, true},
    {"vdivps", 11, true},  {"vsqrtpd", 18, true}, {"vsqrtps", 12, true},
    {"vpshufb", 1, true},  {"pshufb", 1, true},   {"palignr", 1, true},
    {"vpalignr", 1, true}, {"pshufd", 1, true},   {"vpshufd", 1, true},
    {"pshuflw", 1, true},  {"vpshuflw", 1, true}, {"pshufhw", 1, true},
    {"vpshufhw", 1, true}, {"shufps", 1, true},   {"shufpd", 1, true},
    {"vshufps", 1, true},  {"vshufpd", 1, true},  {NULL, 0, false}};

static int insn_latency(const insn_t *ins, bool has_mem_read) {
    for (const uops_entry_t *e = UOPS_TABLE; e->base; e++) {
        if (!strcmp(ins->base, e->base)) {
            int lat = e->reg_lat;
            if (has_mem_read)
                lat += 4;
            return lat;
        }
    }
    return has_mem_read ? 5 : 1;
}

static char *str_dup_(const char *s) {
    size_t n = strlen(s) + 1;
    char *d = (char *)malloc(n);
    if (!d) {
        perror("malloc");
        exit(2);
    }
    memcpy(d, s, n);
    return d;
}

static char *trim(char *s) {
    while (*s && isspace((unsigned char)*s))
        s++;
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1]))
        *--end = '\0';
    return s;
}

static const char *eat_ws(const char *p) {
    while (*p && isspace((unsigned char)*p))
        p++;
    return p;
}

static const char *parse_reg(const char *p, const reg_entry_t **out) {
    *out = NULL;
    char buf[16];
    size_t i = 0;
    while (*p && isalnum((unsigned char)*p) && i < sizeof(buf) - 1)
        buf[i++] = *p++;
    buf[i] = '\0';
    *out = lookup_reg(buf);
    return p;
}

static void parse_operand(const char *raw_in, operand_t *op) {
    memset(op, 0, sizeof(*op));
    op->reg_id = -1;
    op->base_reg = -1;
    op->index_reg = -1;
    op->scale = 1;
    {
        size_t rl = strlen(raw_in);
        if (rl >= sizeof(op->raw))
            rl = sizeof(op->raw) - 1;
        memcpy(op->raw, raw_in, rl);
        op->raw[rl] = '\0';
    }
    const char *p = eat_ws(raw_in);
    if (!*p) {
        op->kind = OP_NONE;
        return;
    }
    if (*p == '*') {
        op->kind = OP_INDIRECT;
        p++;
        if (*p == '%') {
            const reg_entry_t *e;
            parse_reg(p + 1, &e);
            if (e) {
                op->reg_id = e->id;
                op->reg_width = e->width;
            }
        }
        return;
    }
    if (*p == '%') {
        op->kind = OP_REG;
        const reg_entry_t *e;
        parse_reg(p + 1, &e);
        if (e) {
            op->reg_id = e->id;
            op->reg_width = e->width;
        }
        return;
    }
    if (*p == '$') {
        op->kind = OP_IMM;
        const char *imm = p + 1;
        char *end;
        long v = strtol(imm, &end, 0);
        const char *t = eat_ws(end);
        if (end != imm && *t == '\0') {
            op->imm_val = v;
            op->imm_known = true;
        }
        return;
    }
    const char *paren = strchr(p, '(');
    if (paren) {
        op->kind = OP_MEM;
        if (paren > p) {
            char head[80];
            size_t hlen = (size_t)(paren - p);
            if (hlen >= sizeof(head))
                hlen = sizeof(head) - 1;
            memcpy(head, p, hlen);
            head[hlen] = '\0';
            char *t = trim(head);
            if (*t) {
                char *end;
                long v = strtol(t, &end, 0);
                if (end != t && *end == '\0') {
                    op->disp = v;
                    op->has_disp = true;
                } else {
                    snprintf(op->sym, sizeof(op->sym), "%s", t);
                }
            }
        }
        const char *q = eat_ws(paren + 1);
        if (*q == '%') {
            const reg_entry_t *e;
            q = parse_reg(q + 1, &e);
            if (e)
                op->base_reg = e->id;
        }
        q = eat_ws(q);
        if (*q == ',') {
            q = eat_ws(q + 1);
            if (*q == '%') {
                const reg_entry_t *e;
                q = parse_reg(q + 1, &e);
                if (e)
                    op->index_reg = e->id;
            }
            q = eat_ws(q);
        }
        if (*q == ',') {
            q = eat_ws(q + 1);
            char *end;
            long s = strtol(q, &end, 0);
            if (end != q)
                op->scale = (int)s;
        }
        return;
    }
    op->kind = OP_LABEL;
}

static const char *SUFFIXED_BASES[] = {
    "add",  "sub", "and",  "or",      "xor",  "cmp",   "test", "mov", "lea",
    "push", "pop", "inc",  "dec",     "neg",  "not",   "imul", "mul", "div",
    "idiv", "shl", "shr",  "sar",     "sal",  "rol",   "ror",  "rcl", "rcr",
    "adc",  "sbb", "xchg", "cmpxchg", "xadd", "bswap", NULL};

static int is_suffixable(const char *base) {
    for (int i = 0; SUFFIXED_BASES[i]; i++)
        if (strcmp(base, SUFFIXED_BASES[i]) == 0)
            return 1;
    return 0;
}

static void split_mnemonic(const char *mnem, char *base_out, int *suffix_out) {
    *suffix_out = 0;
    size_t len = strlen(mnem);
    if (len > 4 && mnem[0] == 'm' && mnem[1] == 'o' && mnem[2] == 'v' &&
        (mnem[3] == 's' || mnem[3] == 'z')) {
        char c = mnem[len - 1];
        int s = 0;
        if (c == 'b')
            s = 1;
        else if (c == 'w')
            s = 2;
        else if (c == 'l')
            s = 4;
        else if (c == 'q')
            s = 8;
        if (s) {
            base_out[0] = 'm';
            base_out[1] = 'o';
            base_out[2] = 'v';
            base_out[3] = mnem[3];
            base_out[4] = '\0';
            *suffix_out = s;
            return;
        }
    }
    if (len >= 2) {
        char c = mnem[len - 1];
        int s = 0;
        if (c == 'b')
            s = 1;
        else if (c == 'w')
            s = 2;
        else if (c == 'l')
            s = 4;
        else if (c == 'q')
            s = 8;
        if (s) {
            char tmp[OSM_MAX_MNEMONIC];
            size_t bl = len - 1;
            if (bl >= sizeof(tmp))
                bl = sizeof(tmp) - 1;
            memcpy(tmp, mnem, bl);
            tmp[bl] = '\0';
            if (is_suffixable(tmp)) {
                memcpy(base_out, tmp, bl + 1);
                *suffix_out = s;
                return;
            }
        }
    }
    strncpy(base_out, mnem, OSM_MAX_MNEMONIC - 1);
    base_out[OSM_MAX_MNEMONIC - 1] = '\0';
}

static int split_operands(const char *s,
                          char ops[OSM_MAX_OPERANDS][OSM_MAX_RAW]) {
    int depth = 0, n = 0;
    size_t i = 0;
    bool seen = false;
    s = eat_ws(s);
    if (!*s)
        return 0;
    while (*s) {
        if (*s == '(')
            depth++;
        else if (*s == ')')
            depth--;
        if (*s == ',' && depth == 0) {
            ops[n][i] = '\0';
            n++;
            if (n >= OSM_MAX_OPERANDS)
                return n;
            i = 0;
            seen = false;
            s = eat_ws(s + 1);
            continue;
        }
        if (i < OSM_MAX_RAW - 1) {
            ops[n][i++] = *s;
            seen = true;
        }
        s++;
    }
    if (seen || n > 0) {
        ops[n][i] = '\0';
        while (i > 0 && isspace((unsigned char)ops[n][i - 1]))
            ops[n][--i] = '\0';
        n++;
    }
    return n;
}

static void parse_instruction_line(insn_t *ins, const char *line) {
    const char *p = eat_ws(line);
    const char *mstart = p;
    while (*p && !isspace((unsigned char)*p))
        p++;
    size_t mlen = (size_t)(p - mstart);
    if (mlen >= OSM_MAX_MNEMONIC)
        mlen = OSM_MAX_MNEMONIC - 1;
    memcpy(ins->mnemonic, mstart, mlen);
    ins->mnemonic[mlen] = '\0';
    split_mnemonic(ins->mnemonic, ins->base, &ins->suffix);
    p = eat_ws(p);
    char ops_buf[OSM_MAX_LINE];
    size_t bi = 0;
    int paren = 0;
    while (*p && bi < sizeof(ops_buf) - 1) {
        if (*p == '#' && paren == 0)
            break;
        if (p[0] == '/' && p[1] == '/' && paren == 0)
            break;
        if (*p == '(')
            paren++;
        else if (*p == ')')
            paren--;
        ops_buf[bi++] = *p++;
    }
    ops_buf[bi] = '\0';
    char *t = trim(ops_buf);
    if (t != ops_buf)
        memmove(ops_buf, t, strlen(t) + 1);
    char ops_split[OSM_MAX_OPERANDS][OSM_MAX_RAW];
    memset(ops_split, 0, sizeof(ops_split));
    int n = split_operands(ops_buf, ops_split);
    if (n > OSM_MAX_OPERANDS)
        n = OSM_MAX_OPERANDS;
    ins->num_operands = n;
    for (int i = 0; i < n; i++)
        parse_operand(ops_split[i], &ins->operands[i]);
}

static void compute_effects(insn_t *ins) {
    ins->defs_flags = 0;
    ins->uses_flags = 0;
    if (ins->kind != K_REAL)
        return;
    const insn_effect_t *e = lookup_effect(ins->base);
    if (e) {
        ins->defs_flags = e->defs_flags;
        ins->uses_flags = e->uses_flags;
        return;
    }
    ins->defs_flags = F_ARITH;
    ins->uses_flags = F_ARITH;
}

static insn_t *new_insn(void) {
    insn_t *ins = (insn_t *)calloc(1, sizeof(insn_t));
    if (!ins) {
        perror("calloc");
        exit(2);
    }
    return ins;
}

static void list_append(ctx_t *ctx, insn_t *ins) {
    ins->next = NULL;
    ins->prev = ctx->tail;
    if (ctx->tail)
        ctx->tail->next = ins;
    else
        ctx->head = ins;
    ctx->tail = ins;
    ctx->count++;
}

static int read_file(ctx_t *ctx, const char *path) {
    FILE *f = (strcmp(path, "-") == 0) ? stdin : fopen(path, "r");
    if (!f) {
        fprintf(stderr, "osm: cannot open '%s': %s\n", path, strerror(errno));
        return -1;
    }
    char line[OSM_MAX_LINE];
    int lineno = 0;
    while (fgets(line, sizeof(line), f)) {
        lineno++;
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r'))
            line[--l] = '\0';
        insn_t *ins = new_insn();
        ins->lineno = lineno;
        strncpy(ins->full_line, line, sizeof(ins->full_line) - 1);
        ins->full_line[sizeof(ins->full_line) - 1] = '\0';
        const char *p = line;
        while (*p && isspace((unsigned char)*p))
            p++;
        bool appended = false;
        bool is_label_line = false;
        {
            const char *qq = p;
            while (*qq && *qq != ':' && !isspace((unsigned char)*qq) &&
                   *qq != '#' && *qq != '(' && *qq != ',')
                qq++;
            if (*qq == ':')
                is_label_line = true;
        }
        if (!*p) {
            ins->kind = K_BLANK;
        } else if (*p == '#' || (p[0] == '/' && p[1] == '/')) {
            ins->kind = K_COMMENT;
        } else if (*p == '.' && !is_label_line) {
            ins->kind = K_DIRECTIVE;
        } else {
            const char *q = p;
            while (*q && *q != ':' && !isspace((unsigned char)*q) &&
                   *q != '#' && *q != '(' && *q != ',')
                q++;
            if (*q == ':') {
                ins->kind = K_LABEL;
                size_t ll = (size_t)(q - p);
                if (ll >= OSM_MAX_LABEL)
                    ll = OSM_MAX_LABEL - 1;
                memcpy(ins->label_name, p, ll);
                ins->label_name[ll] = '\0';
                snprintf(ins->full_line, sizeof(ins->full_line),
                         "%s:", ins->label_name);
                list_append(ctx, ins);
                appended = true;
                const char *rest = eat_ws(q + 1);
                if (*rest && *rest != '#') {
                    insn_t *ins2 = new_insn();
                    ins2->lineno = lineno;
                    strncpy(ins2->full_line, rest, sizeof(ins2->full_line) - 1);
                    ins2->full_line[sizeof(ins2->full_line) - 1] = '\0';
                    ins2->kind = K_REAL;
                    parse_instruction_line(ins2, rest);
                    compute_effects(ins2);
                    list_append(ctx, ins2);
                    ctx->stats.total_input_insns++;
                }
            } else {
                ins->kind = K_REAL;
                parse_instruction_line(ins, p);
                compute_effects(ins);
            }
        }
        if (!appended) {
            list_append(ctx, ins);
            if (ins->kind == K_REAL)
                ctx->stats.total_input_insns++;
        }
    }
    if (f != stdin)
        fclose(f);
    return 0;
}

static bool ends_block(const insn_t *ins) {
    if (ins->kind != K_REAL)
        return false;
    const char *b = ins->base;
    if (b[0] == 'j')
        return true;
    if (strcmp(b, "call") == 0)
        return true;
    if (strcmp(b, "ret") == 0)
        return true;
    if (strcmp(b, "iret") == 0)
        return true;
    if (strcmp(b, "syscall") == 0)
        return true;
    if (strcmp(b, "sysenter") == 0)
        return true;
    if (strcmp(b, "sysexit") == 0)
        return true;
    if (strcmp(b, "int") == 0)
        return true;
    if (strcmp(b, "ud2") == 0)
        return true;
    if (strcmp(b, "hlt") == 0)
        return true;
    return false;
}

static insn_t *next_real(insn_t *ins) {
    insn_t *p = ins ? ins->next : NULL;
    while (p) {
        if (p->deleted) {
            p = p->next;
            continue;
        }
        if (p->kind == K_REAL || p->kind == K_LABEL)
            return p;
        p = p->next;
    }
    return NULL;
}

static insn_t *prev_real(insn_t *ins) {
    insn_t *p = ins ? ins->prev : NULL;
    while (p) {
        if (p->deleted) {
            p = p->prev;
            continue;
        }
        if (p->kind == K_REAL || p->kind == K_LABEL)
            return p;
        p = p->prev;
    }
    return NULL;
}

static insn_t *find_label_insn(ctx_t *ctx, const char *name) {
    for (insn_t *p = ctx->head; p; p = p->next)
        if (p->kind == K_LABEL && strcmp(p->label_name, name) == 0)
            return p;
    return NULL;
}

static bool flags_dead_from(ctx_t *ctx, insn_t *start, int mask, int budget,
                            int depth) {
    if (mask == 0)
        return true;
    if (depth > 4)
        return false;
    while (start && budget > 0) {
        if (start->deleted) {
            start = start->next;
            continue;
        }
        if (start->kind == K_LABEL || start->kind == K_DIRECTIVE ||
            start->kind == K_BLANK || start->kind == K_COMMENT) {
            start = start->next;
            continue;
        }
        if (start->uses_flags & mask)
            return false;
        mask &= ~start->defs_flags;
        if (mask == 0)
            return true;
        if (strcmp(start->base, "ret") == 0)
            return true;
        if (strcmp(start->base, "call") == 0)
            return true;
        if (start->base[0] == 'j') {
            insn_t *target = NULL;
            if (start->num_operands == 1 && start->operands[0].kind == OP_LABEL)
                target = find_label_insn(ctx, start->operands[0].raw);
            if (strcmp(start->base, "jmp") == 0) {
                if (!target)
                    return false;
                return flags_dead_from(ctx, target->next, mask, budget - 1,
                                       depth + 1);
            }
            if (!flags_dead_from(ctx, start->next, mask, budget - 1, depth + 1))
                return false;
            if (!target)
                return false;
            return flags_dead_from(ctx, target->next, mask, budget - 1,
                                   depth + 1);
        }
        start = start->next;
        budget--;
    }
    return false;
}

static bool cf_dead_from(ctx_t *ctx, insn_t *start, int budget, int depth) {
    return flags_dead_from(ctx, start, F_CF, budget, depth);
}

static int insn_dst_reg(const insn_t *ins) {
    if (ins->kind != K_REAL || ins->num_operands == 0)
        return -1;
    const operand_t *dst = &ins->operands[ins->num_operands - 1];
    return dst->kind == OP_REG ? dst->reg_id : -1;
}

static bool insn_writes_memory(const insn_t *ins) {
    if (ins->kind != K_REAL)
        return false;
    const char *b = ins->base;
    if (ins->num_operands == 0)
        return false;
    const operand_t *dst = &ins->operands[ins->num_operands - 1];
    if (dst->kind == OP_MEM) {
        if (strcmp(b, "lea") == 0)
            return false;
        if (strcmp(b, "cmp") == 0)
            return false;
        if (strcmp(b, "test") == 0)
            return false;
        return true;
    }
    if (strcmp(b, "push") == 0)
        return true;
    if (strcmp(b, "call") == 0)
        return true;
    if ((strcmp(ins->mnemonic, "movsb") == 0) ||
        (strcmp(ins->mnemonic, "movsw") == 0) ||
        (strcmp(ins->mnemonic, "movsl") == 0) ||
        (strcmp(ins->mnemonic, "movsq") == 0))
        return true;
    if (strcmp(ins->mnemonic, "stosb") == 0 ||
        strcmp(ins->mnemonic, "stosw") == 0 ||
        strcmp(ins->mnemonic, "stosl") == 0 ||
        strcmp(ins->mnemonic, "stosq") == 0)
        return true;
    return false;
}

static void pass_kill_self_mov(ctx_t *ctx) {
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->kind != K_REAL || ins->deleted)
            continue;
        if (strcmp(ins->base, "mov") != 0)
            continue;
        if (ins->num_operands != 2)
            continue;
        const operand_t *src = &ins->operands[0];
        const operand_t *dst = &ins->operands[1];
        if (src->kind != OP_REG || dst->kind != OP_REG)
            continue;
        if (src->reg_id != dst->reg_id)
            continue;
        if (src->reg_width != dst->reg_width)
            continue;
        if (src->reg_width == 32)
            continue;
        ins->deleted = true;
        ctx->stats.self_mov++;
    }
}

static void pass_zee(ctx_t *ctx) {
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->kind != K_REAL || ins->deleted)
            continue;
        if (strcmp(ins->base, "mov") != 0 || ins->suffix != 4)
            continue;
        if (ins->num_operands != 2)
            continue;
        const operand_t *src = &ins->operands[0];
        const operand_t *dst = &ins->operands[1];
        if (src->kind != OP_REG || dst->kind != OP_REG)
            continue;
        if (src->reg_id != dst->reg_id)
            continue;
        if (src->reg_width != 32 || dst->reg_width != 32)
            continue;
        int reg = src->reg_id;
        insn_t *p = prev_real(ins);
        if (!p || p->kind != K_REAL)
            continue;
        if (insn_dst_reg(p) != reg)
            continue;
        const operand_t *pdst = &p->operands[p->num_operands - 1];
        if (pdst->reg_width == 32) {
            ins->deleted = true;
            ctx->stats.zee++;
            continue;
        }
        if (pdst->reg_width == 64 && strcmp(p->base, "mov") == 0 &&
            p->operands[0].kind == OP_MEM) {
            const char *src_name = reg_name_for(reg, 32);
            if (src_name) {
                p->suffix = 4;
                snprintf(p->mnemonic, sizeof(p->mnemonic), "movl");
                snprintf(p->base, sizeof(p->base), "mov");
                operand_t *new_dst = &p->operands[p->num_operands - 1];
                new_dst->reg_width = 32;
                snprintf(new_dst->raw, sizeof(new_dst->raw), "%%%s", src_name);
                p->dirty = true;
                p->est_size -= 1;
                ins->deleted = true;
                ctx->stats.zee++;
            }
        }
    }
}

static void pass_add2inc(ctx_t *ctx) {
    if (ctx->do_inc2add)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->kind != K_REAL || ins->deleted)
            continue;
        if (ins->num_operands != 2)
            continue;
        bool to_inc = false, to_dec = false;
        if (strcmp(ins->base, "add") == 0) {
            if (ins->operands[0].kind == OP_IMM && ins->operands[0].imm_known) {
                long v = ins->operands[0].imm_val;
                if (v == 1)
                    to_inc = true;
                if (v == -1)
                    to_dec = true;
            }
        } else if (strcmp(ins->base, "sub") == 0) {
            if (ins->operands[0].kind == OP_IMM && ins->operands[0].imm_known) {
                long v = ins->operands[0].imm_val;
                if (v == 1)
                    to_dec = true;
                if (v == -1)
                    to_inc = true;
            }
        }
        if (!to_inc && !to_dec)
            continue;
        if (!cf_dead_from(ctx, ins->next, 16, 0))
            continue;
        const char *new_base = to_inc ? "inc" : "dec";
        const char *suf = (ins->suffix == 1)   ? "b"
                          : (ins->suffix == 2) ? "w"
                          : (ins->suffix == 4) ? "l"
                          : (ins->suffix == 8) ? "q"
                                               : "";
        snprintf(ins->mnemonic, sizeof(ins->mnemonic), "%s%s", new_base, suf);
        strncpy(ins->base, new_base, sizeof(ins->base) - 1);
        ins->base[sizeof(ins->base) - 1] = '\0';
        ins->operands[0] = ins->operands[1];
        memset(&ins->operands[1], 0, sizeof(operand_t));
        ins->num_operands = 1;
        compute_effects(ins);
        ins->dirty = true;
        if (to_inc)
            ctx->stats.add2inc++;
        else
            ctx->stats.sub2dec++;
    }
}

static void pass_addadd(ctx_t *ctx) {
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->kind != K_REAL || ins->deleted)
            continue;
        if (ins->num_operands != 2)
            continue;
        bool is_add = strcmp(ins->base, "add") == 0;
        bool is_sub = strcmp(ins->base, "sub") == 0;
        if (!is_add && !is_sub)
            continue;
        if (ins->operands[0].kind != OP_IMM || !ins->operands[0].imm_known)
            continue;
        if (ins->operands[1].kind != OP_REG)
            continue;
        int dst = ins->operands[1].reg_id;
        int width = ins->operands[1].reg_width;
        int suf = ins->suffix;
        insn_t *q = NULL;
        for (insn_t *r = ins->next; r; r = r->next) {
            if (r->deleted)
                continue;
            if (r->kind == K_REAL) {
                q = r;
                break;
            }
            if (r->kind == K_LABEL)
                break;
        }
        if (!q)
            continue;
        bool q_add = strcmp(q->base, "add") == 0;
        bool q_sub = strcmp(q->base, "sub") == 0;
        if (!(q_add || q_sub))
            continue;
        if (q->num_operands != 2)
            continue;
        if (q->operands[0].kind != OP_IMM || !q->operands[0].imm_known)
            continue;
        if (q->operands[1].kind != OP_REG)
            continue;
        if (q->operands[1].reg_id != dst || q->operands[1].reg_width != width)
            continue;
        if (q->suffix != suf)
            continue;
        long v1 = ins->operands[0].imm_val;
        long v2 = q->operands[0].imm_val;
        long result = (is_add ? v1 : -v1) + (q_add ? v2 : -v2);
        if (result == 0) {
            ins->deleted = true;
            q->deleted = true;
            ctx->stats.addadd++;
            continue;
        }
        const char *new_base;
        long new_imm;
        if (result >= 0) {
            new_base = "add";
            new_imm = result;
        } else {
            new_base = "sub";
            new_imm = -result;
        }
        const char *sufstr = (suf == 1)   ? "b"
                             : (suf == 2) ? "w"
                             : (suf == 4) ? "l"
                             : (suf == 8) ? "q"
                                          : "";
        snprintf(ins->mnemonic, sizeof(ins->mnemonic), "%s%s", new_base,
                 sufstr);
        strncpy(ins->base, new_base, sizeof(ins->base) - 1);
        ins->base[sizeof(ins->base) - 1] = '\0';
        ins->operands[0].imm_val = new_imm;
        ins->operands[0].imm_known = true;
        snprintf(ins->operands[0].raw, sizeof(ins->operands[0].raw), "$%ld",
                 new_imm);
        compute_effects(ins);
        ins->dirty = true;
        q->deleted = true;
        ctx->stats.addadd++;
    }
}

static void pass_redtest(ctx_t *ctx) {
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->kind != K_REAL || ins->deleted)
            continue;
        bool is_test =
            (strcmp(ins->base, "test") == 0 && ins->num_operands == 2 &&
             ins->operands[0].kind == OP_REG &&
             ins->operands[1].kind == OP_REG &&
             ins->operands[0].reg_id == ins->operands[1].reg_id);
        bool is_cmp0 =
            (strcmp(ins->base, "cmp") == 0 && ins->num_operands == 2 &&
             ins->operands[0].kind == OP_IMM && ins->operands[0].imm_known &&
             ins->operands[0].imm_val == 0 && ins->operands[1].kind == OP_REG);
        if (!is_test && !is_cmp0)
            continue;
        int test_reg =
            is_test ? ins->operands[0].reg_id : ins->operands[1].reg_id;
        int test_w =
            is_test ? ins->operands[0].reg_width : ins->operands[1].reg_width;
        insn_t *p = prev_real(ins);
        if (!p || p->kind != K_REAL)
            continue;
        const char *pb = p->base;
        bool ok = (strcmp(pb, "add") == 0 || strcmp(pb, "sub") == 0 ||
                   strcmp(pb, "and") == 0 || strcmp(pb, "or") == 0 ||
                   strcmp(pb, "xor") == 0 || strcmp(pb, "sbb") == 0 ||
                   strcmp(pb, "adc") == 0 || strcmp(pb, "neg") == 0 ||
                   strcmp(pb, "shl") == 0 || strcmp(pb, "shr") == 0 ||
                   strcmp(pb, "sar") == 0 || strcmp(pb, "sal") == 0 ||
                   strcmp(pb, "inc") == 0 || strcmp(pb, "dec") == 0);
        if (!ok)
            continue;
        if (p->num_operands < 1)
            continue;
        const operand_t *pdst = &p->operands[p->num_operands - 1];
        if (pdst->kind != OP_REG)
            continue;
        if (pdst->reg_id != test_reg)
            continue;
        if (pdst->reg_width < test_w)
            continue;
        bool consumer_safe = false;
        for (insn_t *q = next_real(ins); q; q = next_real(q)) {
            if (q->kind != K_REAL)
                break;
            if (q->uses_flags) {
                if (q->uses_flags & (F_CF | F_OF)) {
                    consumer_safe = false;
                    break;
                }
                consumer_safe = true;
                break;
            }
            if (q->defs_flags) {
                consumer_safe = true;
                break;
            }
            if (strcmp(q->base, "call") == 0 || strcmp(q->base, "ret") == 0) {
                consumer_safe = true;
                break;
            }
            if (q->base[0] == 'j') {
                consumer_safe = false;
                break;
            }
        }
        if (!consumer_safe)
            continue;
        ins->deleted = true;
        ctx->stats.redtest++;
    }
}

static void pass_lea_simplify(ctx_t *ctx) {
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->kind != K_REAL || ins->deleted)
            continue;
        if (strcmp(ins->base, "lea") != 0)
            continue;
        if (ins->num_operands != 2)
            continue;
        const operand_t *src = &ins->operands[0];
        const operand_t *dst = &ins->operands[1];
        if (src->kind != OP_MEM || dst->kind != OP_REG)
            continue;
        if (src->sym[0])
            continue;
        if (src->index_reg >= 0)
            continue;
        if (src->base_reg != dst->reg_id)
            continue;
        if (src->disp != 0)
            continue;
        ins->deleted = true;
        ctx->stats.lea_simplified++;
    }
}

static void pass_missdisp(ctx_t *ctx) {
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->kind != K_REAL || ins->deleted)
            continue;
        if (ins->num_operands != 2)
            continue;
        bool is_add = strcmp(ins->base, "add") == 0;
        bool is_sub = strcmp(ins->base, "sub") == 0;
        if (!is_add && !is_sub)
            continue;
        if (ins->operands[0].kind != OP_IMM || !ins->operands[0].imm_known)
            continue;
        if (ins->operands[1].kind != OP_REG)
            continue;
        if (ins->operands[1].reg_width != 64)
            continue;
        int reg = ins->operands[1].reg_id;
        long delta =
            is_add ? ins->operands[0].imm_val : -ins->operands[0].imm_val;
        insn_t *q = next_real(ins);
        if (!q || q->kind != K_REAL)
            continue;
        if (strcmp(q->base, "mov") != 0)
            continue;
        if (q->num_operands != 2)
            continue;
        if (q->operands[0].kind != OP_MEM)
            continue;
        operand_t *mem = &q->operands[0];
        if (mem->base_reg != reg)
            continue;
        if (mem->sym[0])
            continue;
        if (q->operands[1].kind != OP_REG)
            continue;
        if (q->operands[1].reg_id != reg)
            continue;
        long new_disp = mem->disp + delta;
        mem->disp = new_disp;
        mem->has_disp = (new_disp != 0);
        const char *bn = reg_name_for(mem->base_reg, 64);
        const char *in =
            (mem->index_reg >= 0) ? reg_name_for(mem->index_reg, 64) : NULL;
        if (bn) {
            if (in) {
                if (new_disp)
                    snprintf(mem->raw, sizeof(mem->raw), "%ld(%%%s,%%%s,%d)",
                             new_disp, bn, in, mem->scale);
                else
                    snprintf(mem->raw, sizeof(mem->raw), "(%%%s,%%%s,%d)", bn,
                             in, mem->scale);
            } else {
                if (new_disp)
                    snprintf(mem->raw, sizeof(mem->raw), "%ld(%%%s)", new_disp,
                             bn);
                else
                    snprintf(mem->raw, sizeof(mem->raw), "(%%%s)", bn);
            }
        }
        ins->deleted = true;
        q->dirty = true;
        ctx->stats.missdisp++;
    }
}

typedef struct {
    insn_t *start;
    insn_t *end;
    char name[OSM_MAX_LABEL];
} fn_range_t;

static fn_range_t *find_functions(ctx_t *ctx, int *out_n);

typedef struct {
    char mem_raw[OSM_MAX_RAW];
    int reg_id;
    int reg_width;
    bool valid;
} redmov_entry_t;

static void rm_invalidate_all(redmov_entry_t cache[OSM_REDMOV_CACHE]) {
    for (int i = 0; i < OSM_REDMOV_CACHE; i++)
        cache[i].valid = false;
}

static void rm_invalidate_reg(redmov_entry_t cache[OSM_REDMOV_CACHE],
                              int reg_id) {
    for (int i = 0; i < OSM_REDMOV_CACHE; i++)
        if (cache[i].valid && cache[i].reg_id == reg_id)
            cache[i].valid = false;
}

static void rm_insert(redmov_entry_t cache[OSM_REDMOV_CACHE], const char *mem,
                      int reg_id, int width) {
    int slot = -1;
    for (int i = 0; i < OSM_REDMOV_CACHE; i++)
        if (!cache[i].valid) {
            slot = i;
            break;
        }
    if (slot < 0) {
        for (int i = 0; i < OSM_REDMOV_CACHE - 1; i++)
            cache[i] = cache[i + 1];
        slot = OSM_REDMOV_CACHE - 1;
    }
    cache[slot].valid = true;
    cache[slot].reg_id = reg_id;
    cache[slot].reg_width = width;
    strncpy(cache[slot].mem_raw, mem, sizeof(cache[slot].mem_raw) - 1);
    cache[slot].mem_raw[sizeof(cache[slot].mem_raw) - 1] = '\0';
}

static int rm_lookup(redmov_entry_t cache[OSM_REDMOV_CACHE], const char *mem,
                     int width) {
    for (int i = 0; i < OSM_REDMOV_CACHE; i++)
        if (cache[i].valid && cache[i].reg_width == width &&
            strcmp(cache[i].mem_raw, mem) == 0)
            return cache[i].reg_id;
    return -1;
}

static void rm_invalidate_written(redmov_entry_t cache[OSM_REDMOV_CACHE],
                                  const char written_mem[][OSM_MAX_RAW],
                                  int num_written) {
    for (int i = 0; i < OSM_REDMOV_CACHE; i++) {
        if (!cache[i].valid)
            continue;
        for (int k = 0; k < num_written; k++)
            if (!strcmp(cache[i].mem_raw, written_mem[k])) {
                cache[i].valid = false;
                break;
            }
    }
}

static void pass_redmov(ctx_t *ctx) {
    redmov_entry_t cache[OSM_REDMOV_CACHE];
    int n_fns;
    fn_range_t *fns = find_functions(ctx, &n_fns);
    for (int fi = 0; fi < n_fns; fi++) {
        char written_mem[MAX_WRITTEN_MEM][OSM_MAX_RAW];
        int num_written = 0;
        bool overflow = false;
        for (insn_t *ins = fns[fi].start; ins && ins != fns[fi].end->next;
             ins = ins->next) {
            if (ins->deleted || ins->kind != K_REAL)
                continue;
            if (!strcmp(ins->base, "call")) {
                overflow = true;
                break;
            }
            if (insn_writes_memory(ins)) {
                for (int j = 0; j < ins->num_operands; j++) {
                    if (ins->operands[j].kind == OP_MEM) {
                        if (num_written < MAX_WRITTEN_MEM) {
                            strncpy(written_mem[num_written],
                                    ins->operands[j].raw, OSM_MAX_RAW - 1);
                            written_mem[num_written][OSM_MAX_RAW - 1] = '\0';
                            num_written++;
                        } else {
                            overflow = true;
                            break;
                        }
                    }
                }
            }
            if (overflow)
                break;
        }
        rm_invalidate_all(cache);
        for (insn_t *ins = fns[fi].start; ins && ins != fns[fi].end->next;
             ins = ins->next) {
            if (ins->deleted)
                continue;
            if (ins->kind == K_LABEL) {
                BOUNDARY_INVALIDATE();
                continue;
            }
            if (ins->kind != K_REAL)
                continue;
            if (!strcmp(ins->base, "call")) {
                rm_invalidate_all(cache);
                continue;
            }
            bool is_load =
                (!strcmp(ins->base, "mov") && ins->num_operands == 2 &&
                 ins->operands[0].kind == OP_MEM &&
                 ins->operands[1].kind == OP_REG);
            if (is_load) {
                int width = ins->operands[1].reg_width;
                int wr = ins->operands[1].reg_id;
                const char *memstr = ins->operands[0].raw;
                int prior = rm_lookup(cache, memstr, width);
                if (prior == wr) {
                    ins->deleted = true;
                    ctx->stats.redmov++;
                    if (ends_block(ins))
                        BOUNDARY_INVALIDATE();
                    continue;
                }
                rm_invalidate_reg(cache, wr);
                if (prior >= 0) {
                    const char *src_name = reg_name_for(prior, width);
                    if (src_name) {
                        operand_t *src = &ins->operands[0];
                        src->kind = OP_REG;
                        src->reg_id = prior;
                        src->reg_width = width;
                        src->base_reg = -1;
                        src->index_reg = -1;
                        src->scale = 1;
                        src->has_disp = false;
                        src->disp = 0;
                        src->sym[0] = '\0';
                        snprintf(src->raw, sizeof(src->raw), "%%%s", src_name);
                        ins->dirty = true;
                        ctx->stats.redmov++;
                    }
                }
                rm_insert(cache, memstr, wr, width);
                if (ends_block(ins))
                    BOUNDARY_INVALIDATE();
                continue;
            }
            if (insn_writes_memory(ins))
                rm_invalidate_all(cache);
            int wr = insn_dst_reg(ins);
            if (wr >= 0)
                rm_invalidate_reg(cache, wr);
            if (ends_block(ins))
                BOUNDARY_INVALIDATE();
        }
    }
    free(fns);
}

static void pass_uop_compress(ctx_t *ctx) {
    if (!ctx->do_uop_compress)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->kind != K_REAL || ins->deleted)
            continue;
        if (strcmp(ins->base, "mov") == 0 && ins->num_operands == 2 &&
            ins->operands[0].kind == OP_IMM && ins->operands[0].imm_known &&
            ins->operands[0].imm_val == 0 && ins->operands[1].kind == OP_REG) {
            int width = ins->operands[1].reg_width;
            int reg = ins->operands[1].reg_id;
            if ((width == 32 || width == 64) && reg >= 0 && reg <= 15) {
                if (flags_dead_from(ctx, ins->next, F_ARITH, 16, 0)) {
                    const char *r32 = reg_name_for(reg, 32);
                    if (r32) {
                        snprintf(ins->mnemonic, sizeof(ins->mnemonic), "xorl");
                        snprintf(ins->base, sizeof(ins->base), "xor");
                        ins->suffix = 4;
                        operand_t r;
                        memset(&r, 0, sizeof(r));
                        r.kind = OP_REG;
                        r.reg_id = reg;
                        r.reg_width = 32;
                        r.base_reg = -1;
                        r.index_reg = -1;
                        r.scale = 1;
                        snprintf(r.raw, sizeof(r.raw), "%%%s", r32);
                        ins->operands[0] = r;
                        ins->operands[1] = r;
                        ins->num_operands = 2;
                        compute_effects(ins);
                        ins->dirty = true;
                        ctx->stats.uop_compressed++;
                        continue;
                    }
                }
            }
        }
        if (strcmp(ins->base, "cmp") == 0 && ins->num_operands == 2 &&
            ins->operands[0].kind == OP_IMM && ins->operands[0].imm_known &&
            ins->operands[0].imm_val == 0 && ins->operands[1].kind == OP_REG) {
            int width = ins->operands[1].reg_width;
            int reg = ins->operands[1].reg_id;
            const char *rn = reg_name_for(reg, width);
            if (!rn)
                continue;
            const char *suf = (width == 8)    ? "b"
                              : (width == 16) ? "w"
                              : (width == 32) ? "l"
                                              : "q";
            snprintf(ins->mnemonic, sizeof(ins->mnemonic), "test%s", suf);
            snprintf(ins->base, sizeof(ins->base), "test");
            ins->suffix = (width == 8)    ? 1
                          : (width == 16) ? 2
                          : (width == 32) ? 4
                                          : 8;
            operand_t r;
            memset(&r, 0, sizeof(r));
            r.kind = OP_REG;
            r.reg_id = reg;
            r.reg_width = width;
            r.base_reg = -1;
            r.index_reg = -1;
            r.scale = 1;
            snprintf(r.raw, sizeof(r.raw), "%%%s", rn);
            ins->operands[0] = r;
            ins->operands[1] = r;
            ins->num_operands = 2;
            compute_effects(ins);
            ins->dirty = true;
            ctx->stats.uop_compressed++;
        }
    }
}

static void pass_stlf(ctx_t *ctx) {
    if (!ctx->do_stlf)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->kind != K_REAL || ins->deleted)
            continue;
        if (strcmp(ins->base, "mov") != 0)
            continue;
        if (ins->num_operands != 2)
            continue;
        if (ins->operands[0].kind != OP_REG)
            continue;
        if (ins->operands[1].kind != OP_MEM)
            continue;
        int src_reg = ins->operands[0].reg_id;
        int src_width = ins->operands[0].reg_width;
        const char *mem_str = ins->operands[1].raw;
        if (src_reg < 0 || src_reg > 15)
            continue;
        for (insn_t *q = ins->next; q; q = q->next) {
            if (q->deleted)
                continue;
            if (q->kind == K_LABEL)
                break;
            if (q->kind != K_REAL)
                continue;
            if (strcmp(q->base, "mov") == 0 && q->num_operands == 2 &&
                q->operands[0].kind == OP_MEM &&
                q->operands[1].kind == OP_REG &&
                strcmp(q->operands[0].raw, mem_str) == 0) {
                int dst_reg = q->operands[1].reg_id;
                int dst_width = q->operands[1].reg_width;
                if (dst_width > src_width)
                    break;
                if (dst_reg < 0 || dst_reg > 15)
                    break;
                if (src_reg == dst_reg && dst_width == src_width) {
                    q->deleted = true;
                } else {
                    const char *src_name = reg_name_for(src_reg, dst_width);
                    if (!src_name)
                        break;
                    operand_t r;
                    memset(&r, 0, sizeof(r));
                    r.kind = OP_REG;
                    r.reg_id = src_reg;
                    r.reg_width = dst_width;
                    r.base_reg = -1;
                    r.index_reg = -1;
                    r.scale = 1;
                    snprintf(r.raw, sizeof(r.raw), "%%%s", src_name);
                    q->operands[0] = r;
                    q->dirty = true;
                }
                ctx->stats.stlf_bypassed++;
                break;
            }
            bool mem_alias_risk = insn_writes_memory(q);
            if (mem_alias_risk) {
                const operand_t *store_mem = &ins->operands[1];
                if ((store_mem->base_reg == 4 || store_mem->base_reg == 5) &&
                    store_mem->index_reg < 0 && store_mem->sym[0] == '\0') {
                    bool all_disjoint = true;
                    for (int o = 0; o < q->num_operands; o++) {
                        if (q->operands[o].kind == OP_MEM) {
                            const operand_t *q_mem = &q->operands[o];
                            if (q_mem->base_reg == store_mem->base_reg &&
                                q_mem->index_reg < 0 && q_mem->sym[0] == '\0') {
                                long diff = q_mem->disp - store_mem->disp;
                                if (diff < 0)
                                    diff = -diff;
                                if (diff < 8) {
                                    all_disjoint = false;
                                    break;
                                }
                            } else {
                                all_disjoint = false;
                                break;
                            }
                        }
                    }
                    if (all_disjoint)
                        mem_alias_risk = false;
                }
            }
            if (mem_alias_risk)
                break;
            if (insn_dst_reg(q) == src_reg)
                break;
            if (!strcmp(q->base, "call"))
                break;
            if (ends_block(q))
                break;
        }
    }
}

typedef struct {
    uint64_t regs_read;
    uint64_t regs_written;
    int flags_read;
    int flags_written;
    bool mem_read;
    bool mem_write;
    bool unschedulable;
} rw_set_t;

static void compute_rw(const insn_t *ins, rw_set_t *out) {
    memset(out, 0, sizeof(*out));
    if (ins->kind != K_REAL) {
        out->unschedulable = true;
        return;
    }
    const char *b = ins->base;
    static const char *unsched[] = {
        "call", "ret",    "iret",   "syscall", "sysenter", "int", "ud2",
        "hlt",  "mfence", "lfence", "sfence",  "xchg",     NULL};
    if (b[0] == 'j' || !strncmp(b, "lock", 4)) {
        out->unschedulable = true;
        return;
    }
    for (const char **p = unsched; *p; p++)
        if (!strcmp(b, *p)) {
            out->unschedulable = true;
            return;
        }
    out->flags_read = ins->uses_flags;
    out->flags_written = ins->defs_flags;
    int n = ins->num_operands;
    bool dst_is_w_only =
        (!strcmp(b, "mov") || !strcmp(b, "movabs") || !strcmp(b, "lea") ||
         !strcmp(b, "pop") || !strncmp(b, "movs", 4) ||
         !strncmp(b, "movz", 4) || !strncmp(b, "set", 3) ||
         !strncmp(b, "cmov", 4) || (!strcmp(b, "imul") && n == 3));
    bool dst_is_r_only = (!strcmp(b, "cmp") || !strcmp(b, "test"));
    for (int i = 0; i < n; i++) {
        const operand_t *op = &ins->operands[i];
        bool is_dst = (i == n - 1);
        switch (op->kind) {
        case OP_REG:
            if (op->reg_id >= 0 && op->reg_id < 64) {
                if (is_dst) {
                    if (!dst_is_r_only)
                        out->regs_written |= (1ULL << op->reg_id);
                    if (!dst_is_w_only)
                        out->regs_read |= (1ULL << op->reg_id);
                } else {
                    out->regs_read |= (1ULL << op->reg_id);
                }
            }
            break;
        case OP_MEM:
            if (op->base_reg >= 0 && op->base_reg < 64)
                out->regs_read |= (1ULL << op->base_reg);
            if (op->index_reg >= 0 && op->index_reg < 64)
                out->regs_read |= (1ULL << op->index_reg);
            if (is_dst) {
                if (!strcmp(b, "lea")) {
                } else if (dst_is_r_only)
                    out->mem_read = true;
                else {
                    out->mem_write = true;
                }
            } else {
                out->mem_read = true;
            }
            break;
        case OP_IMM:
        case OP_LABEL:
        case OP_INDIRECT:
        case OP_NONE:
            break;
        }
    }
    if (!strcmp(b, "push")) {
        out->regs_read |= (1ULL << 4);
        out->regs_written |= (1ULL << 4);
        out->mem_write = true;
    }
    if (!strcmp(b, "pop")) {
        out->regs_read |= (1ULL << 4);
        out->regs_written |= (1ULL << 4);
        out->mem_read = true;
    }
    if (!strcmp(b, "div") || !strcmp(b, "idiv")) {
        out->regs_read |= (1ULL << 0) | (1ULL << 2);
        out->regs_written |= (1ULL << 0) | (1ULL << 2);
    }
    if ((!strcmp(b, "mul") || (!strcmp(b, "imul") && n == 1))) {
        out->regs_read |= (1ULL << 0);
        out->regs_written |= (1ULL << 0) | (1ULL << 2);
    }
    static const char *sign_ext_ax[] = {"cltq", "cdqe", "cwtl", "cwde",
                                        "cbtw", "cbw",  NULL};
    static const char *sign_ext_dxax[] = {"cltd", "cdq", "cqto", "cqo",
                                          "cwtd", "cwd", NULL};
    for (const char **p = sign_ext_ax; *p; p++)
        if (!strcmp(b, *p)) {
            out->regs_read |= (1ULL << 0);
            out->regs_written |= (1ULL << 0);
            break;
        }
    for (const char **p = sign_ext_dxax; *p; p++)
        if (!strcmp(b, *p)) {
            out->regs_read |= (1ULL << 0);
            out->regs_written |= (1ULL << 0) | (1ULL << 2);
            break;
        }
    if (!strcmp(b, "enter") || !strcmp(b, "leave") || !strcmp(b, "leaveq")) {
        out->unschedulable = true;
    }
    if (!strncmp(b, "rep", 3))
        out->unschedulable = true;
    static const char *string_ops[] = {"movs", "stos", "lods",
                                       "scas", "cmps", NULL};
    for (const char **p = string_ops; *p; p++) {
        size_t sl = strlen(*p);
        if (!strncmp(ins->mnemonic, *p, sl) &&
            strchr("bwlq", ins->mnemonic[sl]) &&
            ins->mnemonic[sl + 1] == '\0') {
            out->unschedulable = true;
            break;
        }
    }
    if (!strncmp(b, "cmpxchg", 7)) {
        out->regs_read |= (1ULL << 0);
        out->regs_written |= (1ULL << 0);
        out->unschedulable = true;
    }
    if (n == 0 && !lookup_effect(b)) {
        out->unschedulable = true;
    }
}

static bool can_swap(ctx_t *ctx, const insn_t *a, const insn_t *b) {
    rw_set_t ra, rb;
    compute_rw(a, &ra);
    compute_rw(b, &rb);
    if (ra.unschedulable || rb.unschedulable)
        return false;
    if (ra.regs_written & rb.regs_read)
        return false;
    if (ra.regs_read & rb.regs_written)
        return false;
    if (ra.regs_written & rb.regs_written)
        return false;
    if (ra.flags_written & rb.flags_read)
        return false;
    if (ra.flags_read & rb.flags_written)
        return false;
    int waw = ra.flags_written & rb.flags_written;
    if (waw && !flags_dead_from(ctx, b->next, waw, 12, 0))
        return false;
    if (ra.mem_write && (rb.mem_read || rb.mem_write))
        return false;
    if (rb.mem_write && (ra.mem_read || ra.mem_write))
        return false;
    return true;
}

static bool is_single_port_alu(const insn_t *ins) {
    if (ins->kind != K_REAL)
        return false;
    for (const uops_entry_t *e = UOPS_TABLE; e->base; e++)
        if (!strcmp(ins->base, e->base))
            return e->single_port;
    const char *b = ins->base;
    if (!strncmp(b, "vperm", 5) || !strncmp(b, "vpermilp", 8) ||
        !strncmp(b, "vbroadcast", 10))
        return true;
    return false;
}

static bool is_general_alu(const insn_t *ins) {
    if (ins->kind != K_REAL)
        return false;
    static const char *ops[] = {"add", "sub", "and", "or",  "xor", "mov",
                                "lea", "inc", "dec", "neg", "not", "shl",
                                "shr", "sar", "sal", NULL};
    for (const char **p = ops; *p; p++)
        if (!strcmp(ins->base, *p))
            return true;
    return false;
}

static void pass_schedule_port(ctx_t *ctx) {
    if (!ctx->do_schedule)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted)
            continue;
        if (ins->kind != K_REAL)
            continue;
        if (!is_single_port_alu(ins))
            continue;
        insn_t *cand = NULL;
        int budget = 8;
        for (insn_t *q = ins->next; q && budget > 0; q = q->next) {
            if (q->deleted)
                continue;
            if (q->kind == K_LABEL)
                break;
            if (q->kind == K_DIRECTIVE) {
                continue;
            }
            if (q->kind != K_REAL)
                continue;
            budget--;
            if (is_single_port_alu(q))
                continue;
            if (!is_general_alu(q))
                continue;
            bool ok = true;
            for (insn_t *m = ins; m && m != q; m = m->next) {
                if (m->deleted)
                    continue;
                if (m->kind != K_REAL)
                    continue;
                if (!can_swap(ctx, m, q)) {
                    ok = false;
                    break;
                }
            }
            if (ok) {
                cand = q;
                break;
            }
        }
        if (!cand)
            continue;
        insn_t *cp = cand->prev;
        insn_t *cn = cand->next;
        if (cp)
            cp->next = cn;
        if (cn)
            cn->prev = cp;
        if (ctx->tail == cand)
            ctx->tail = cp;
        cand->prev = ins->prev;
        cand->next = ins;
        if (ins->prev)
            ins->prev->next = cand;
        else
            ctx->head = cand;
        ins->prev = cand;
        ctx->stats.scheduled++;
    }
}

static void pass_frame_omit(ctx_t *ctx) {
    if (!ctx->do_frame_omit)
        return;
    int nfn = 0;
    fn_range_t *fns = find_functions(ctx, &nfn);
    for (int i = 0; i < nfn; i++) {
        insn_t *fn_label = fns[i].start;
        insn_t *fn_end = fns[i].end;
        insn_t *first = NULL;
        for (insn_t *p = fn_label->next; p && p != fn_end->next; p = p->next) {
            if (p->deleted)
                continue;
            if (p->kind != K_REAL)
                continue;
            if (!strcmp(p->base, "endbr64"))
                continue;
            first = p;
            break;
        }
        if (!first)
            continue;
        if (strcmp(first->mnemonic, "pushq") != 0)
            continue;
        if (first->num_operands != 1)
            continue;
        if (first->operands[0].kind != OP_REG)
            continue;
        if (first->operands[0].reg_id != 5)
            continue;
        insn_t *second = NULL;
        for (insn_t *p = first->next; p && p != fn_end->next; p = p->next) {
            if (p->deleted)
                continue;
            if (p->kind != K_REAL)
                continue;
            second = p;
            break;
        }
        if (!second)
            continue;
        if (strcmp(second->mnemonic, "movq") != 0)
            continue;
        if (second->num_operands != 2)
            continue;
        if (second->operands[0].kind != OP_REG ||
            second->operands[0].reg_id != 4)
            continue;
        if (second->operands[1].kind != OP_REG ||
            second->operands[1].reg_id != 5)
            continue;
        bool unsafe = false;
        insn_t *pops[8];
        int npop = 0;
        for (insn_t *q = second->next; q && q != fn_end->next; q = q->next) {
            if (q->deleted)
                continue;
            if (q->kind != K_REAL)
                continue;
            if (!strcmp(q->mnemonic, "popq") && q->num_operands == 1 &&
                q->operands[0].kind == OP_REG && q->operands[0].reg_id == 5) {
                if (npop < 8)
                    pops[npop++] = q;
                continue;
            }
            for (int j = 0; j < q->num_operands; j++) {
                const operand_t *op = &q->operands[j];
                if (op->kind == OP_REG && op->reg_id == 5) {
                    unsafe = true;
                    break;
                }
                if (op->kind == OP_MEM &&
                    (op->base_reg == 5 || op->index_reg == 5)) {
                    unsafe = true;
                    break;
                }
            }
            if (unsafe)
                break;
        }
        if (unsafe || npop == 0)
            continue;
        first->deleted = true;
        second->deleted = true;
        for (int k = 0; k < npop; k++)
            pops[k]->deleted = true;
        ctx->stats.frame_omitted++;
    }
    free(fns);
}

static void pass_tail_call(ctx_t *ctx) {
    if (!ctx->do_tail_call)
        return;
    int nfn = 0;
    fn_range_t *fns = find_functions(ctx, &nfn);
    for (int i = 0; i < nfn; i++) {
        bool stack_clean = true;
        for (insn_t *p = fns[i].start->next; p && p != fns[i].end->next;
             p = p->next) {
            if (p->deleted)
                continue;
            if (p->kind != K_REAL)
                continue;
            const char *b = p->base;
            if (!strcmp(b, "push") || !strcmp(b, "pop")) {
                stack_clean = false;
                break;
            }
            if ((!strcmp(b, "add") || !strcmp(b, "sub")) &&
                p->num_operands == 2 && p->operands[1].kind == OP_REG &&
                p->operands[1].reg_id == 4) {
                stack_clean = false;
                break;
            }
        }
        if (!stack_clean)
            continue;
        for (insn_t *p = fns[i].start->next; p && p != fns[i].end->next;
             p = p->next) {
            if (p->deleted)
                continue;
            if (p->kind != K_REAL)
                continue;
            if (strcmp(p->base, "call") != 0)
                continue;
            if (p->num_operands != 1)
                continue;
            insn_t *q = next_real(p);
            if (!q || q->kind != K_REAL)
                continue;
            if (strcmp(q->base, "ret") != 0)
                continue;
            const operand_t *t = &p->operands[0];
            if (t->kind != OP_LABEL && t->kind != OP_INDIRECT)
                continue;
            snprintf(p->mnemonic, sizeof(p->mnemonic), "jmp");
            snprintf(p->base, sizeof(p->base), "jmp");
            p->dirty = true;
            compute_effects(p);
            q->deleted = true;
            ctx->stats.tail_calls++;
        }
    }
    free(fns);
}

static uint64_t insn_touch_regs(const insn_t *p) {
    if (p->kind != K_REAL || p->deleted)
        return 0;
    uint64_t used = 0;
    for (int j = 0; j < p->num_operands; j++) {
        const operand_t *op = &p->operands[j];
        if (op->kind == OP_REG && op->reg_id >= 0 && op->reg_id < 64)
            used |= (1ULL << op->reg_id);
        if (op->kind == OP_INDIRECT && op->reg_id >= 0 && op->reg_id < 64)
            used |= (1ULL << op->reg_id);
        if (op->kind == OP_MEM) {
            if (op->base_reg >= 0 && op->base_reg < 64)
                used |= (1ULL << op->base_reg);
            if (op->index_reg >= 0 && op->index_reg < 64)
                used |= (1ULL << op->index_reg);
        }
    }
    if (!strcmp(p->base, "call")) {
        used |=
            (1ULL << 0) | (1ULL << 1) | (1ULL << 2) | (1ULL << 6) | (1ULL << 7);
        used |= (1ULL << 8) | (1ULL << 9) | (1ULL << 10) | (1ULL << 11);
    }
    return used;
}

static void rewrite_operand_reg(operand_t *op, int from_id, int to_id) {
    if (op->kind == OP_REG && op->reg_id == from_id) {
        const char *nm = reg_name_for(to_id, op->reg_width);
        if (nm) {
            op->reg_id = to_id;
            snprintf(op->raw, sizeof(op->raw), "%%%s", nm);
        }
    } else if (op->kind == OP_MEM) {
        bool changed = false;
        if (op->base_reg == from_id) {
            op->base_reg = to_id;
            changed = true;
        }
        if (op->index_reg == from_id) {
            op->index_reg = to_id;
            changed = true;
        }
        if (changed) {
            const char *bn =
                (op->base_reg >= 0) ? reg_name_for(op->base_reg, 64) : NULL;
            const char *in =
                (op->index_reg >= 0) ? reg_name_for(op->index_reg, 64) : NULL;
            char inner[OSM_MAX_RAW * 4];
            char head[OSM_MAX_RAW];
            head[0] = '\0';
            if (op->sym[0] && op->has_disp)
                snprintf(head, sizeof(head), "%s%s%ld", op->sym,
                         op->disp >= 0 ? "+" : "", op->disp);
            else if (op->sym[0])
                snprintf(head, sizeof(head), "%s", op->sym);
            else if (op->has_disp)
                snprintf(head, sizeof(head), "%ld", op->disp);
            if (bn && in)
                snprintf(inner, sizeof(inner), "%s(%%%s,%%%s,%d)", head, bn, in,
                         op->scale);
            else if (bn)
                snprintf(inner, sizeof(inner), "%s(%%%s)", head, bn);
            else if (in)
                snprintf(inner, sizeof(inner), "%s(,%%%s,%d)", head, in,
                         op->scale);
            else
                snprintf(inner, sizeof(inner), "%s", head);
            size_t il = strlen(inner);
            if (il >= sizeof(op->raw))
                il = sizeof(op->raw) - 1;
            memcpy(op->raw, inner, il);
            op->raw[il] = '\0';
        }
    } else if (op->kind == OP_INDIRECT && op->reg_id == from_id) {
        const char *nm = reg_name_for(to_id, op->reg_width);
        if (nm) {
            op->reg_id = to_id;
            snprintf(op->raw, sizeof(op->raw), "*%%%s", nm);
        }
    }
}

static bool insn_uses_cl_as_shift_count(const insn_t *ins) {
    if (ins->kind != K_REAL)
        return false;
    const char *b = ins->base;
    if (strcmp(b, "shl") != 0 && strcmp(b, "shr") != 0 &&
        strcmp(b, "sar") != 0 && strcmp(b, "sal") != 0 &&
        strcmp(b, "rol") != 0 && strcmp(b, "ror") != 0 &&
        strcmp(b, "rcl") != 0 && strcmp(b, "rcr") != 0)
        return false;
    if (ins->num_operands < 2)
        return false;
    const operand_t *cnt = &ins->operands[0];
    return cnt->kind == OP_REG && cnt->reg_id == 1;
}

static bool insn_mentions_reg(const insn_t *ins, int reg_id) {
    for (int i = 0; i < ins->num_operands; i++) {
        const operand_t *op = &ins->operands[i];
        if (op->kind == OP_REG && op->reg_id == reg_id)
            return true;
        if (op->kind == OP_INDIRECT && op->reg_id == reg_id)
            return true;
        if (op->kind == OP_MEM) {
            if (op->base_reg == reg_id)
                return true;
            if (op->index_reg == reg_id)
                return true;
        }
    }
    return false;
}

static bool is_fresh_write(const insn_t *ins, int reg_id) {
    if (ins->kind != K_REAL)
        return false;
    if (strcmp(ins->base, "mov") != 0 && strcmp(ins->base, "movabs") != 0)
        return false;
    if (ins->num_operands != 2)
        return false;
    if (ins->operands[1].kind != OP_REG)
        return false;
    if (ins->operands[1].reg_id != reg_id)
        return false;
    const operand_t *src = &ins->operands[0];
    if (src->kind == OP_REG && src->reg_id == reg_id)
        return false;
    if (src->kind == OP_INDIRECT && src->reg_id == reg_id)
        return false;
    if (src->kind == OP_MEM &&
        (src->base_reg == reg_id || src->index_reg == reg_id))
        return false;
    return true;
}

static bool find_rbp_frame(insn_t *fn_start, insn_t *fn_limit,
                           insn_t **out_push, insn_t **out_mov) {
    *out_push = NULL;
    *out_mov = NULL;
    bool has_pop = false;
    for (insn_t *p = fn_start->next; p && p != fn_limit; p = p->next) {
        if (p->deleted)
            continue;
        if (p->kind != K_REAL)
            continue;
        const char *m = p->mnemonic;
        if (!*out_push && !strcmp(m, "pushq") && p->num_operands == 1 &&
            p->operands[0].kind == OP_REG && p->operands[0].reg_id == 5) {
            *out_push = p;
            continue;
        }
        if (*out_push && !*out_mov && !strcmp(m, "movq") &&
            p->num_operands == 2 && p->operands[0].kind == OP_REG &&
            p->operands[0].reg_id == 4 && p->operands[1].kind == OP_REG &&
            p->operands[1].reg_id == 5) {
            *out_mov = p;
            continue;
        }
        if (!strcmp(m, "popq") && p->num_operands == 1 &&
            p->operands[0].kind == OP_REG && p->operands[0].reg_id == 5) {
            has_pop = true;
            continue;
        }
        for (int j = 0; j < p->num_operands; j++) {
            const operand_t *op = &p->operands[j];
            if (op->kind == OP_REG && op->reg_id == 5)
                return false;
            if (op->kind == OP_MEM && (op->base_reg == 5 || op->index_reg == 5))
                return false;
        }
    }
    return *out_push && *out_mov && has_pop;
}

static insn_t *block_end_from(insn_t *start, insn_t *limit) {
    insn_t *last = start;
    for (insn_t *q = start; q && q != limit; q = q->next) {
        if (q->deleted)
            continue;
        if (q->kind == K_LABEL && q != start)
            return last;
        if (q->kind == K_REAL) {
            last = q;
            if (ends_block(q))
                return last;
        }
    }
    return last;
}

static void pass_rebind(ctx_t *ctx) {
    if (!ctx->do_rebind)
        return;
    int nfn = 0;
    fn_range_t *fns = find_functions(ctx, &nfn);
    for (int i = 0; i < nfn; i++) {
        insn_t *fn_first = fns[i].start->next;
        insn_t *fn_limit = fns[i].end->next;
        insn_t *rbp_push = NULL;
        insn_t *rbp_mov = NULL;
        bool can_use_rbp =
            find_rbp_frame(fns[i].start, fn_limit, &rbp_push, &rbp_mov);
        bool used_rbp_in_func = false;
        insn_t *blk = fn_first;
        while (blk && blk != fn_limit) {
            if (blk->deleted || (blk->kind != K_REAL && blk->kind != K_LABEL)) {
                blk = blk->next;
                continue;
            }
            insn_t *bend = block_end_from(blk, fn_limit);
            uint64_t used = 0;
            bool has_call = false;
            for (insn_t *p = blk; p && p != fn_limit; p = p->next) {
                if (p->deleted)
                    continue;
                if (p->kind != K_REAL) {
                    if (p == bend)
                        break;
                    continue;
                }
                used |= insn_touch_regs(p);
                if (!strcmp(p->base, "call"))
                    has_call = true;
                if (p == bend)
                    break;
            }
            if (!has_call) {
                int dead = -1;
                if (!(used & (1ULL << 11)))
                    dead = 11;
                else if (!(used & (1ULL << 10)))
                    dead = 10;
                else if (can_use_rbp)
                    dead = 5;
                if (dead >= 0) {
                    const int chain_regs[] = {0, 1, 2};
                    for (int kk = 0; kk < 3; kk++) {
                        int chain_reg = chain_regs[kk];
                        for (insn_t *p = blk; p && p != fn_limit; p = p->next) {
                            if (p->deleted) {
                                if (p == bend)
                                    break;
                                else
                                    continue;
                            }
                            if (p->kind != K_REAL) {
                                if (p == bend)
                                    break;
                                else
                                    continue;
                            }
                            if (!is_fresh_write(p, chain_reg)) {
                                if (p == bend)
                                    break;
                                continue;
                            }
                            insn_t *chain[64];
                            int nchain = 0;
                            chain[nchain++] = p;
                            bool ok = true;
                            if (chain_reg == 1 &&
                                insn_uses_cl_as_shift_count(p))
                                ok = false;
                            insn_t *terminator = NULL;
                            for (insn_t *q = p->next; ok && q && q != fn_limit;
                                 q = q->next) {
                                if (q->deleted)
                                    continue;
                                if (q->kind == K_LABEL) {
                                    ok = false;
                                    break;
                                }
                                if (q->kind != K_REAL)
                                    continue;
                                if (ends_block(q)) {
                                    ok = false;
                                    break;
                                }
                                if (insn_mentions_reg(q, dead)) {
                                    ok = false;
                                    break;
                                }
                                if (is_fresh_write(q, chain_reg)) {
                                    terminator = q;
                                    break;
                                }
                                if (insn_mentions_reg(q, chain_reg)) {
                                    if (chain_reg == 1 &&
                                        insn_uses_cl_as_shift_count(q)) {
                                        ok = false;
                                        break;
                                    }
                                    if (nchain >= 64) {
                                        ok = false;
                                        break;
                                    }
                                    chain[nchain++] = q;
                                }
                                if (q == bend) {
                                    ok = false;
                                    break;
                                }
                            }
                            if (!ok || !terminator || nchain < 2) {
                                if (p == bend)
                                    break;
                                continue;
                            }
                            for (int c = 0; c < nchain; c++) {
                                insn_t *ci = chain[c];
                                for (int j = 0; j < ci->num_operands; j++)
                                    rewrite_operand_reg(&ci->operands[j],
                                                        chain_reg, dead);
                                ci->dirty = true;
                            }
                            ctx->stats.rebound++;
                            if (dead == 5)
                                used_rbp_in_func = true;
                            p = terminator;
                            if (p == bend)
                                break;
                        }
                    }
                }
            }
            if (bend == fn_limit || !bend->next)
                break;
            blk = bend->next;
        }
        if (used_rbp_in_func && rbp_mov) {
            rbp_mov->deleted = true;
            ctx->stats.rbp_harvested++;
        }
    }
    free(fns);
}

static insn_t *make_text_insn(const char *text) {
    insn_t *ins = new_insn();
    ins->kind = K_REAL;
    snprintf(ins->full_line, sizeof(ins->full_line), "\t%s", text);
    parse_instruction_line(ins, text);
    compute_effects(ins);
    return ins;
}

static insn_t *splice_after(ctx_t *ctx, insn_t *anchor, insn_t *fresh) {
    fresh->prev = anchor;
    fresh->next = anchor->next;
    if (anchor->next)
        anchor->next->prev = fresh;
    else
        ctx->tail = fresh;
    anchor->next = fresh;
    ctx->count++;
    return fresh;
}

static insn_t *splice_before(ctx_t *ctx, insn_t *ins, insn_t *fresh) {
    if (ins->prev)
        return splice_after(ctx, ins->prev, fresh);
    fresh->prev = NULL;
    fresh->next = ins;
    ins->prev = fresh;
    ctx->head = fresh;
    ctx->count++;
    return fresh;
}

static bool arg_setup_ok(const insn_t *ins, uint64_t stable_regs) {
    if (ins->kind != K_REAL)
        return false;
    if (ins->num_operands != 2)
        return false;
    if (ins->operands[1].kind != OP_REG)
        return false;
    if (ins->operands[1].reg_id != 7)
        return false;
    const operand_t *src = &ins->operands[0];
    bool is_mov = (strcmp(ins->base, "mov") == 0);
    bool is_lea = (strcmp(ins->base, "lea") == 0);
    if (!is_mov && !is_lea)
        return false;
    if (is_mov && src->kind == OP_IMM)
        return src->imm_known;
    if (is_mov && src->kind == OP_REG) {
        return src->reg_id >= 0 && (stable_regs & (1ULL << src->reg_id));
    }
    if (is_lea && src->kind == OP_MEM) {
        if (src->sym[0])
            return false;
        if (src->base_reg < 0)
            return false;
        if (!(stable_regs & (1ULL << src->base_reg)))
            return false;
        if (src->index_reg >= 0 && !(stable_regs & (1ULL << src->index_reg)))
            return false;
        return true;
    }
    return false;
}

static int rsp_delta_to(insn_t *ins) {
    insn_t *fn_label = NULL;
    for (insn_t *p = ins ? ins->prev : NULL; p; p = p->prev) {
        if (p->kind == K_LABEL && p->label_name[0] != '.') {
            fn_label = p;
            break;
        }
    }
    if (!fn_label)
        return INT_MIN;
    int delta = 0;
    for (insn_t *p = fn_label->next; p && p != ins; p = p->next) {
        if (p->deleted || p->kind != K_REAL)
            continue;
        if (!strcmp(p->base, "push")) {
            delta -= 8;
            continue;
        }
        if (!strcmp(p->base, "pop")) {
            delta += 8;
            continue;
        }
        if ((!strcmp(p->base, "sub") || !strcmp(p->base, "add")) &&
            p->num_operands == 2 && p->operands[0].kind == OP_IMM &&
            p->operands[0].imm_known && p->operands[1].kind == OP_REG &&
            p->operands[1].reg_id == 4) {
            long v = p->operands[0].imm_val;
            delta += (!strcmp(p->base, "sub")) ? -(int)v : (int)v;
        }
    }
    return delta;
}

static insn_t *substitute_arg_dst(const insn_t *orig, int to_reg_id) {
    insn_t *ins = new_insn();
    *ins = *orig;
    ins->next = ins->prev = NULL;
    ins->deleted = false;
    ins->dirty = true;
    ins->pre_directive = NULL;
    operand_t *dst = &ins->operands[ins->num_operands - 1];
    dst->reg_id = to_reg_id;
    const char *name =
        reg_name_for(to_reg_id, dst->reg_width ? dst->reg_width : 64);
    if (name)
        snprintf(dst->raw, sizeof(dst->raw), "%%%s", name);
    return ins;
}

static void pass_parallel_calls(ctx_t *ctx) {
    if (!ctx->do_parallel)
        return;
    int n_fns;
    fn_range_t *fns = find_functions(ctx, &n_fns);
    bool *is_pure = calloc(n_fns, sizeof(bool));
    bool *is_heavy = calloc(n_fns, sizeof(bool));
    for (int i = 0; i < n_fns; i++) {
        bool pure = true;
        bool heavy = false;
        for (insn_t *ins = fns[i].start; ins && ins != fns[i].end->next;
             ins = ins->next) {
            if (ins->deleted || ins->kind != K_REAL)
                continue;
            if (insn_writes_memory(ins)) {
                for (int j = 0; j < ins->num_operands; j++) {
                    if (ins->operands[j].kind == OP_MEM) {
                        int br = ins->operands[j].base_reg;
                        if (br == 16) {
                            pure = false;
                            break;
                        }
                        if (ins->operands[j].sym[0] != '\0' && br != 4 &&
                            br != 5) {
                            pure = false;
                            break;
                        }
                        if (br != 4 && br != 5 && br != -1) {
                            pure = false;
                            break;
                        }
                        if (br == -1 && ins->operands[j].sym[0] != '\0') {
                            pure = false;
                            break;
                        }
                    }
                }
            }
            if (!strcmp(ins->base, "call") && ins->num_operands == 1 &&
                ins->operands[0].kind == OP_LABEL &&
                !strcmp(ins->operands[0].raw, fns[i].name)) {
                heavy = true;
            }
            if (ins->base[0] == 'j' && ins->num_operands == 1 &&
                ins->operands[0].kind == OP_LABEL) {
                insn_t *tgt = find_label_insn(ctx, ins->operands[0].raw);
                if (tgt && tgt->lineno < ins->lineno)
                    heavy = true;
            }
        }
        is_pure[i] = pure;
        is_heavy[i] = heavy;
    }
    const uint64_t stable = (1ULL << 7) | (1ULL << 3) | (1ULL << 5) |
                            (1ULL << 12) | (1ULL << 13) | (1ULL << 14) |
                            (1ULL << 15);
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        if (strcmp(ins->base, "call") != 0)
            continue;
        if (ins->num_operands != 1)
            continue;
        if (ins->operands[0].kind != OP_LABEL)
            continue;
        char fn_name[OSM_MAX_RAW];
        {
            const char *src = ins->operands[0].raw;
            size_t sl = strlen(src);
            if (sl >= sizeof(fn_name))
                sl = sizeof(fn_name) - 1;
            memcpy(fn_name, src, sl);
            fn_name[sl] = '\0';
        }
        bool pure = false;
        bool heavy = false;
        for (int i = 0; i < n_fns; i++) {
            if (!strcmp(fns[i].name, fn_name)) {
                pure = is_pure[i];
                heavy = is_heavy[i];
                break;
            }
        }
        if (!pure || !heavy)
            continue;
        insn_t *arg1 = prev_real(ins);
        if (!arg1 || arg1->kind != K_REAL)
            continue;
        if (!arg_setup_ok(arg1, stable))
            continue;
        insn_t *save = next_real(ins);
        if (!save || save->kind != K_REAL)
            continue;
        if (strcmp(save->base, "mov") != 0)
            continue;
        if (save->num_operands != 2)
            continue;
        if (save->operands[0].kind != OP_REG || save->operands[0].reg_id != 0)
            continue;
        if (save->operands[1].kind != OP_REG)
            continue;
        int saved_reg = save->operands[1].reg_id;
        if (saved_reg != 3 && saved_reg != 12 && saved_reg != 13 &&
            saved_reg != 14 && saved_reg != 15)
            continue;
        insn_t *arg2 = next_real(save);
        if (!arg2 || arg2->kind != K_REAL)
            continue;
        if (!arg_setup_ok(arg2, stable))
            continue;
        {
            const operand_t *src = &arg2->operands[0];
            if (src->kind == OP_REG && src->reg_id == saved_reg)
                continue;
            if (src->kind == OP_MEM &&
                (src->base_reg == saved_reg || src->index_reg == saved_reg))
                continue;
        }
        insn_t *call2 = next_real(arg2);
        if (!call2 || call2->kind != K_REAL)
            continue;
        if (strcmp(call2->base, "call") != 0)
            continue;
        if (call2->num_operands != 1 || call2->operands[0].kind != OP_LABEL)
            continue;
        if (strcmp(call2->operands[0].raw, fn_name) != 0)
            continue;
        insn_t *combine = next_real(call2);
        if (!combine || combine->kind != K_REAL)
            continue;
        const char *cb = combine->base;
        if (strcmp(cb, "add") != 0 && strcmp(cb, "sub") != 0 &&
            strcmp(cb, "or") != 0 && strcmp(cb, "xor") != 0)
            continue;
        if (combine->num_operands != 2)
            continue;
        if (combine->operands[0].kind != OP_REG ||
            combine->operands[0].reg_id != saved_reg)
            continue;
        if (combine->operands[1].kind != OP_REG ||
            combine->operands[1].reg_id != 0)
            continue;
        const char *saved_name = reg_name_for(saved_reg, 64);
        if (!saved_name)
            continue;
        insn_t *anchor = arg1->prev;
        if (!anchor)
            continue;
        int delta_at_arg1 = rsp_delta_to(arg1);
        if (delta_at_arg1 == INT_MIN)
            continue;
        int entry_mod = ((8 + delta_at_arg1) & 15);
        int sub_amt;
        if (entry_mod == 0)
            sub_amt = 16;
        else
            sub_amt = 16 + (16 - entry_mod);
        insn_t *new_arg1 = substitute_arg_dst(arg1, 6);
        insn_t *new_arg2 = substitute_arg_dst(arg2, 2);
        arg1->deleted = true;
        ins->deleted = true;
        save->deleted = true;
        arg2->deleted = true;
        call2->deleted = true;
        char buf[256];
        anchor = splice_after(ctx, anchor, new_arg1);
        anchor = splice_after(ctx, anchor, new_arg2);
        snprintf(buf, sizeof(buf), "leaq\t%s(%%rip), %%rdi", fn_name);
        anchor = splice_after(ctx, anchor, make_text_insn(buf));
        snprintf(buf, sizeof(buf), "subq\t$%d, %%rsp", sub_amt);
        anchor = splice_after(ctx, anchor, make_text_insn(buf));
        snprintf(buf, sizeof(buf), "movq\t%%rsp, %%rcx");
        anchor = splice_after(ctx, anchor, make_text_insn(buf));
        snprintf(buf, sizeof(buf), "leaq\t8(%%rsp), %%r8");
        anchor = splice_after(ctx, anchor, make_text_insn(buf));
        snprintf(buf, sizeof(buf), "call\tosm_pair");
        anchor = splice_after(ctx, anchor, make_text_insn(buf));
        snprintf(buf, sizeof(buf), "movq\t(%%rsp), %%%s", saved_name);
        anchor = splice_after(ctx, anchor, make_text_insn(buf));
        snprintf(buf, sizeof(buf), "movq\t8(%%rsp), %%rax");
        anchor = splice_after(ctx, anchor, make_text_insn(buf));
        snprintf(buf, sizeof(buf), "addq\t$%d, %%rsp", sub_amt);
        anchor = splice_after(ctx, anchor, make_text_insn(buf));
        ctx->stats.parallelized++;
        ins = combine;
    }
    free(fns);
    free(is_pure);
    free(is_heavy);
}

static const char *jcc_to_cmov(const char *j) {
    if (!strcmp(j, "je") || !strcmp(j, "jz"))
        return "cmove";
    if (!strcmp(j, "jne") || !strcmp(j, "jnz"))
        return "cmovne";
    if (!strcmp(j, "jl"))
        return "cmovl";
    if (!strcmp(j, "jle"))
        return "cmovle";
    if (!strcmp(j, "jg"))
        return "cmovg";
    if (!strcmp(j, "jge"))
        return "cmovge";
    if (!strcmp(j, "jb") || !strcmp(j, "jc"))
        return "cmovb";
    if (!strcmp(j, "jbe"))
        return "cmovbe";
    if (!strcmp(j, "ja"))
        return "cmova";
    if (!strcmp(j, "jae") || !strcmp(j, "jnc"))
        return "cmovae";
    if (!strcmp(j, "jo"))
        return "cmovo";
    if (!strcmp(j, "jno"))
        return "cmovno";
    if (!strcmp(j, "js"))
        return "cmovs";
    if (!strcmp(j, "jns"))
        return "cmovns";
    if (!strcmp(j, "jp") || !strcmp(j, "jpe"))
        return "cmovp";
    if (!strcmp(j, "jnp") || !strcmp(j, "jpo"))
        return "cmovnp";
    return NULL;
}

static void pass_branch_to_cmov(ctx_t *ctx) {
    if (!ctx->do_cmov)
        return;
    for (insn_t *jcc = ctx->head; jcc; jcc = jcc->next) {
        if (jcc->deleted || jcc->kind != K_REAL)
            continue;
        if (jcc->base[0] != 'j')
            continue;
        if (!strcmp(jcc->base, "jmp"))
            continue;
        if (jcc->num_operands != 1 || jcc->operands[0].kind != OP_LABEL)
            continue;
        const char *cmov_base = jcc_to_cmov(jcc->base);
        if (!cmov_base)
            continue;
        const char *alt_label = jcc->operands[0].raw;
        insn_t *mov1 = next_real(jcc);
        if (!mov1 || mov1->kind != K_REAL)
            continue;
        if (strcmp(mov1->base, "mov") != 0)
            continue;
        if (mov1->num_operands != 2)
            continue;
        if (mov1->operands[1].kind != OP_REG)
            continue;
        int dst_reg = mov1->operands[1].reg_id;
        int dst_width = mov1->operands[1].reg_width;
        if (mov1->operands[0].kind != OP_REG &&
            mov1->operands[0].kind != OP_MEM)
            continue;
        insn_t *jmp = next_real(mov1);
        if (!jmp || jmp->kind != K_REAL)
            continue;
        if (strcmp(jmp->base, "jmp") != 0)
            continue;
        if (jmp->num_operands != 1 || jmp->operands[0].kind != OP_LABEL)
            continue;
        const char *end_label = jmp->operands[0].raw;
        insn_t *alt_lbl = jmp->next;
        while (alt_lbl &&
               (alt_lbl->kind == K_BLANK || alt_lbl->kind == K_COMMENT))
            alt_lbl = alt_lbl->next;
        if (!alt_lbl || alt_lbl->kind != K_LABEL)
            continue;
        if (strcmp(alt_lbl->label_name, alt_label) != 0)
            continue;
        insn_t *mov2 = next_real(alt_lbl);
        if (!mov2 || mov2->kind != K_REAL)
            continue;
        if (strcmp(mov2->base, "mov") != 0)
            continue;
        if (mov2->num_operands != 2)
            continue;
        if (mov2->operands[1].kind != OP_REG)
            continue;
        if (mov2->operands[1].reg_id != dst_reg)
            continue;
        if (mov2->operands[1].reg_width != dst_width)
            continue;
        if (mov2->operands[0].kind != OP_REG &&
            mov2->operands[0].kind != OP_MEM)
            continue;
        insn_t *end_lbl = mov2->next;
        while (end_lbl &&
               (end_lbl->kind == K_BLANK || end_lbl->kind == K_COMMENT))
            end_lbl = end_lbl->next;
        if (!end_lbl || end_lbl->kind != K_LABEL)
            continue;
        if (strcmp(end_lbl->label_name, end_label) != 0)
            continue;
        if (dst_width != 16 && dst_width != 32 && dst_width != 64)
            continue;
        const char *sfx = (dst_width == 64)   ? "q"
                          : (dst_width == 32) ? "l"
                                              : "w";
        char buf[OSM_MAX_LINE];
        snprintf(buf, sizeof(buf), "%s%s\t%s, %s", cmov_base, sfx,
                 mov2->operands[0].raw, mov1->operands[1].raw);
        insn_t *cmov_insn = make_text_insn(buf);
        splice_after(ctx, mov1, cmov_insn);
        jcc->deleted = true;
        jmp->deleted = true;
        mov2->deleted = true;
        ctx->stats.cmov_converted++;
    }
}

static void pass_rat_stall(ctx_t *ctx) {
    if (!ctx->do_rat_stall)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->kind != K_REAL || ins->deleted)
            continue;
        if (ins->num_operands == 0)
            continue;
        const operand_t *dst = &ins->operands[ins->num_operands - 1];
        if (dst->kind != OP_REG)
            continue;
        if (dst->reg_width != 8 && dst->reg_width != 16)
            continue;
        int parent_id = dst->reg_id;
        if (parent_id < 0 || parent_id > 15)
            continue;
        rw_set_t my_rw;
        compute_rw(ins, &my_rw);
        if (!(my_rw.regs_written & (1ULL << parent_id)))
            continue;
        bool found_stall = false;
        int budget = 8;
        for (insn_t *q = ins->next; q && budget > 0; q = q->next) {
            if (q->deleted)
                continue;
            if (q->kind == K_LABEL)
                break;
            if (q->kind != K_REAL)
                continue;
            budget--;
            if (ends_block(q))
                break;
            for (int j = 0; j < q->num_operands; j++) {
                const operand_t *op = &q->operands[j];
                if (op->kind == OP_REG && op->reg_id == parent_id &&
                    op->reg_width >= 32) {
                    bool is_dst = (j == q->num_operands - 1);
                    if (!is_dst) {
                        found_stall = true;
                        break;
                    }
                    const char *b = q->base;
                    if (!strcmp(b, "add") || !strcmp(b, "sub") ||
                        !strcmp(b, "and") || !strcmp(b, "or") ||
                        !strcmp(b, "xor") || !strcmp(b, "adc") ||
                        !strcmp(b, "sbb") || !strcmp(b, "inc") ||
                        !strcmp(b, "dec") || !strcmp(b, "neg") ||
                        !strcmp(b, "not")) {
                        found_stall = true;
                        break;
                    }
                }
                if (op->kind == OP_MEM &&
                    (op->base_reg == parent_id || op->index_reg == parent_id)) {
                    found_stall = true;
                    break;
                }
            }
            if (found_stall)
                break;
        }
        if (!found_stall)
            continue;
        bool parent_touched_before = false;
        for (insn_t *p = ins->prev; p; p = p->prev) {
            if (p->deleted)
                continue;
            if (p->kind == K_LABEL)
                break;
            if (p->kind != K_REAL)
                continue;
            for (int j = 0; j < p->num_operands; j++) {
                const operand_t *op = &p->operands[j];
                if (op->kind == OP_REG && op->reg_id == parent_id) {
                    parent_touched_before = true;
                    break;
                }
                if (op->kind == OP_MEM &&
                    (op->base_reg == parent_id || op->index_reg == parent_id)) {
                    parent_touched_before = true;
                    break;
                }
            }
            if (parent_touched_before)
                break;
        }
        if (parent_touched_before)
            continue;
        const char *r32 = reg_name_for(parent_id, 32);
        if (!r32)
            continue;
        char buf[64];
        snprintf(buf, sizeof(buf), "xorl\t%%%s, %%%s", r32, r32);
        insn_t *xor_insn = make_text_insn(buf);
        if (ins->prev) {
            splice_after(ctx, ins->prev, xor_insn);
        } else {
            xor_insn->prev = NULL;
            xor_insn->next = ins;
            ins->prev = xor_insn;
            ctx->head = xor_insn;
            ctx->count++;
        }
        ctx->stats.rat_stalls_fixed++;
    }
}

static bool insn_uses_avx(const insn_t *ins) {
    if (ins->kind != K_REAL)
        return false;
    const char *m = ins->mnemonic;
    if (m[0] != 'v')
        return false;
    if (!strcmp(m, "vmcall") || !strcmp(m, "vmlaunch") ||
        !strcmp(m, "vmresume") || !strcmp(m, "vmxoff") || !strcmp(m, "vmxon"))
        return false;
    return true;
}

typedef struct {
    const char **names;
    int n, cap;
} label_set_t;

static void label_set_add(label_set_t *s, const char *name) {
    if (s->n == s->cap) {
        s->cap = s->cap ? s->cap * 2 : 64;
        s->names = (const char **)realloc(s->names, s->cap * sizeof(*s->names));
    }
    s->names[s->n++] = name;
}

static bool label_set_has(const label_set_t *s, const char *name) {
    for (int i = 0; i < s->n; i++)
        if (strcmp(s->names[i], name) == 0)
            return true;
    return false;
}

static void pass_vzeroupper(ctx_t *ctx) {
    if (!ctx->do_vzeroupper)
        return;
    label_set_t labels = {0};
    for (insn_t *p = ctx->head; p; p = p->next) {
        if (p->deleted)
            continue;
        if (p->kind == K_LABEL)
            label_set_add(&labels, p->label_name);
    }
    bool avx_dirty = false;
    for (insn_t *p = ctx->head; p; p = p->next) {
        if (p->deleted)
            continue;
        if (p->kind == K_LABEL) {
            avx_dirty = false;
            continue;
        }
        if (p->kind != K_REAL)
            continue;
        if (insn_uses_avx(p)) {
            if (!strcmp(p->mnemonic, "vzeroupper") ||
                !strcmp(p->mnemonic, "vzeroall"))
                avx_dirty = false;
            else
                avx_dirty = true;
            continue;
        }
        bool is_call = !strcmp(p->base, "call");
        bool is_tail_jmp = !strcmp(p->base, "jmp");
        if ((is_call || is_tail_jmp) && p->num_operands == 1) {
            bool is_external = false;
            if (p->operands[0].kind == OP_LABEL) {
                const char *target = p->operands[0].raw;
                is_external = strstr(target, "@PLT") != NULL ||
                              !label_set_has(&labels, target);
            } else {
                is_external = true;
            }
            if (avx_dirty && is_external) {
                insn_t *vzu = make_text_insn("vzeroupper");
                if (p->prev)
                    splice_after(ctx, p->prev, vzu);
                else {
                    vzu->prev = NULL;
                    vzu->next = p;
                    p->prev = vzu;
                    ctx->head = vzu;
                    ctx->count++;
                }
                ctx->stats.vzeroupper_inserted++;
                avx_dirty = false;
            }
        }
        if (is_call)
            avx_dirty = false;
    }
    free(labels.names);
}

static void pass_dag_schedule(ctx_t *ctx) {
    if (!ctx->do_dag_schedule)
        return;
    insn_t *p = ctx->head;
    while (p) {
        while (p && (p->deleted || p->kind != K_REAL))
            p = p->next;
        if (!p)
            break;
        insn_t *blk_insns[OSM_DAG_MAX];
        int n = 0;
        insn_t *q = p;
        bool block_too_big = false;
        while (q && q->kind == K_REAL) {
            if (q->deleted) {
                q = q->next;
                continue;
            }
            if (n >= OSM_DAG_MAX) {
                block_too_big = true;
                break;
            }
            blk_insns[n++] = q;
            if (ends_block(q)) {
                q = q->next;
                break;
            }
            q = q->next;
            if (q && q->kind != K_REAL)
                break;
        }
        if (block_too_big || n < 4) {
            p = q;
            continue;
        }
        bool has_mid_unsched = false;
        for (int i = 0; i < n; i++) {
            rw_set_t r;
            compute_rw(blk_insns[i], &r);
            if (r.unschedulable && i != n - 1) {
                has_mid_unsched = true;
                break;
            }
        }
        if (has_mid_unsched) {
            p = q;
            continue;
        }
        rw_set_t last_rw;
        compute_rw(blk_insns[n - 1], &last_rw);
        int win = last_rw.unschedulable ? n - 1 : n;
        if (win < 4) {
            p = q;
            continue;
        }
        if (win == n - 1 && win >= 1 && n >= 2) {
            insn_t *last = blk_insns[n - 1];
            insn_t *prev = blk_insns[n - 2];
            if (last->base[0] == 'j' && strcmp(last->base, "jmp") != 0) {
                if (strcmp(prev->base, "cmp") == 0 ||
                    strcmp(prev->base, "test") == 0 ||
                    strcmp(prev->base, "add") == 0 ||
                    strcmp(prev->base, "sub") == 0 ||
                    strcmp(prev->base, "and") == 0 ||
                    strcmp(prev->base, "inc") == 0 ||
                    strcmp(prev->base, "dec") == 0) {
                    win--;
                }
            }
        }
        static char dep[OSM_DAG_MAX][OSM_DAG_MAX];
        static char tdep[OSM_DAG_MAX][OSM_DAG_MAX];
        memset(dep, 0, sizeof(dep));
        memset(tdep, 0, sizeof(tdep));
        rw_set_t rw[OSM_DAG_MAX];
        for (int i = 0; i < win; i++)
            compute_rw(blk_insns[i], &rw[i]);
        for (int i = 0; i < win; i++) {
            for (int j = i + 1; j < win; j++) {
                bool any = false;
                bool truedep = false;
                if (rw[i].regs_written & rw[j].regs_read) {
                    any = true;
                    truedep = true;
                }
                if (rw[i].regs_read & rw[j].regs_written) {
                    any = true;
                }
                if (rw[i].regs_written & rw[j].regs_written) {
                    any = true;
                }
                if (rw[i].flags_written & rw[j].flags_read) {
                    any = true;
                    truedep = true;
                }
                if (rw[i].flags_read & rw[j].flags_written) {
                    any = true;
                }
                if (rw[i].flags_written & rw[j].flags_written) {
                    any = true;
                }
                if (rw[i].mem_write && (rw[j].mem_read || rw[j].mem_write)) {
                    any = true;
                    if (rw[j].mem_read)
                        truedep = true;
                }
                if (rw[j].mem_write && (rw[i].mem_read || rw[i].mem_write)) {
                    any = true;
                }
                if (any) {
                    dep[i][j] = 1;
                    if (truedep)
                        tdep[i][j] = 1;
                }
            }
        }
        int height[OSM_DAG_MAX];
        for (int i = win - 1; i >= 0; i--) {
            int lat = insn_latency(blk_insns[i], rw[i].mem_read);
            int h = lat;
            for (int k = i + 1; k < win; k++) {
                if (tdep[i][k] && height[k] + lat > h)
                    h = height[k] + lat;
            }
            height[i] = h;
        }
        int pred_count[OSM_DAG_MAX];
        memset(pred_count, 0, sizeof(pred_count));
        for (int j = 0; j < win; j++) {
            for (int i = 0; i < j; i++) {
                if (dep[i][j])
                    pred_count[j]++;
            }
        }
        bool emitted[OSM_DAG_MAX];
        memset(emitted, 0, sizeof(emitted));
        int order[OSM_DAG_MAX];
        int n_emitted = 0;
        while (n_emitted < win) {
            int best = -1;
            for (int i = 0; i < win; i++) {
                if (emitted[i])
                    continue;
                if (pred_count[i] != 0)
                    continue;
                if (best < 0 || height[i] > height[best] ||
                    (height[i] == height[best] && i < best)) {
                    best = i;
                }
            }
            if (best < 0) {
                break;
            }
            order[n_emitted++] = best;
            emitted[best] = true;
            for (int k = best + 1; k < win; k++) {
                if (dep[best][k])
                    pred_count[k]--;
            }
        }
        if (n_emitted != win) {
            p = q;
            continue;
        }
        bool changed = false;
        for (int i = 0; i < win; i++) {
            if (order[i] != i) {
                changed = true;
                break;
            }
        }
        if (!changed) {
            p = q;
            continue;
        }
        insn_t *before = blk_insns[0]->prev;
        insn_t *after = (win < n) ? blk_insns[win] : (blk_insns[win - 1]->next);
        for (int i = 0; i < win; i++) {
            blk_insns[i]->prev = NULL;
            blk_insns[i]->next = NULL;
        }
        insn_t *prev = before;
        for (int i = 0; i < win; i++) {
            insn_t *ni = blk_insns[order[i]];
            ni->prev = prev;
            if (prev)
                prev->next = ni;
            else
                ctx->head = ni;
            prev = ni;
        }
        prev->next = after;
        if (after)
            after->prev = prev;
        else
            ctx->tail = prev;
        ctx->stats.dag_scheduled++;
        p = q;
    }
}

static void pass_prefetch_indexed(ctx_t *ctx) {
    if (!ctx->do_prefetch)
        return;
    for (insn_t *lbl = ctx->head; lbl; lbl = lbl->next) {
        if (lbl->kind != K_LABEL)
            continue;
        const char *name = lbl->label_name;
        insn_t *back_edge = NULL;
        for (insn_t *q = lbl->next; q; q = q->next) {
            if (q->deleted)
                continue;
            if (q->kind == K_DIRECTIVE && strstr(q->full_line, "@function"))
                break;
            if (q->kind != K_REAL)
                continue;
            if (q->base[0] != 'j')
                continue;
            for (int i = 0; i < q->num_operands; i++) {
                if (q->operands[i].kind == OP_LABEL &&
                    strcmp(q->operands[i].raw, name) == 0) {
                    back_edge = q;
                    break;
                }
            }
            if (back_edge)
                break;
        }
        if (!back_edge)
            continue;
        int body_size = 0;
        bool has_prefetch = false;
        insn_t *loads[16];
        int num_loads = 0;
        for (insn_t *q = lbl->next; q && q != back_edge; q = q->next) {
            if (q->deleted)
                continue;
            if (q->kind != K_REAL)
                continue;
            body_size++;
            if (strncmp(q->base, "prefetch", 8) == 0) {
                has_prefetch = true;
                break;
            }
            if (strcmp(q->base, "mov") != 0)
                continue;
            if (q->num_operands != 2)
                continue;
            if (q->operands[0].kind != OP_MEM)
                continue;
            if (q->operands[1].kind != OP_REG)
                continue;
            const operand_t *m = &q->operands[0];
            if (m->index_reg < 0)
                continue;
            if (m->scale < 1)
                continue;
            bool dup = false;
            for (int i = 0; i < num_loads; i++) {
                if (loads[i]->operands[0].base_reg == m->base_reg &&
                    loads[i]->operands[0].index_reg == m->index_reg) {
                    dup = true;
                    break;
                }
            }
            if (!dup && num_loads < 16)
                loads[num_loads++] = q;
        }
        if (has_prefetch || num_loads == 0 || body_size < 4 || body_size > 32)
            continue;
        const operand_t *m_first = &loads[0]->operands[0];
        int idx_reg = m_first->index_reg;
        long delta = 0;
        for (insn_t *q = lbl->next; q && q != back_edge; q = q->next) {
            if (q->deleted)
                continue;
            if (q->kind != K_REAL)
                continue;
            if (q->num_operands < 1)
                continue;
            const operand_t *dst = &q->operands[q->num_operands - 1];
            if (dst->kind != OP_REG || dst->reg_id != idx_reg)
                continue;
            if (!strcmp(q->base, "inc")) {
                delta = 1;
                break;
            }
            if (!strcmp(q->base, "dec")) {
                delta = -1;
                break;
            }
            if ((!strcmp(q->base, "add") || !strcmp(q->base, "sub")) &&
                q->num_operands == 2 && q->operands[0].kind == OP_IMM &&
                q->operands[0].imm_known) {
                long v = q->operands[0].imm_val;
                delta = !strcmp(q->base, "add") ? v : -v;
                break;
            }
            if (!strcmp(q->base, "lea") && q->num_operands == 2 &&
                q->operands[0].kind == OP_MEM &&
                q->operands[0].base_reg == idx_reg &&
                q->operands[0].index_reg < 0 && q->operands[0].sym[0] == '\0') {
                delta = q->operands[0].disp;
                break;
            }
        }
        if (delta == 0)
            continue;
        for (int i = 0; i < num_loads; i++) {
            const operand_t *m = &loads[i]->operands[0];
            int scale = m->scale;
            long byte_stride = delta * (long)scale;
            long abs_stride = byte_stride < 0 ? -byte_stride : byte_stride;
            if (abs_stride == 0 || abs_stride > 256)
                continue;
            long iters_ahead = 512 / abs_stride;
            if (iters_ahead < 4)
                iters_ahead = 4;
            long pdisp = m->disp + iters_ahead * byte_stride;
            const char *bn =
                (m->base_reg >= 0) ? reg_name_for(m->base_reg, 64) : NULL;
            const char *in = reg_name_for(idx_reg, 64);
            if (!in)
                continue;
            char buf[OSM_MAX_RAW];
            if (m->sym[0] && bn)
                snprintf(buf, sizeof(buf), "%s+%ld(%%%s,%%%s,%d)", m->sym,
                         pdisp, bn, in, scale);
            else if (m->sym[0])
                snprintf(buf, sizeof(buf), "%s+%ld(,%%%s,%d)", m->sym, pdisp,
                         in, scale);
            else if (bn)
                snprintf(buf, sizeof(buf), "%ld(%%%s,%%%s,%d)", pdisp, bn, in,
                         scale);
            else
                snprintf(buf, sizeof(buf), "%ld(,%%%s,%d)", pdisp, in, scale);
            insn_t *pf = new_insn();
            pf->kind = K_REAL;
            pf->lineno = lbl->lineno;
            snprintf(pf->mnemonic, sizeof(pf->mnemonic),
                     ctx->do_pref_nta ? "prefetchnta" : "prefetcht0");
            snprintf(pf->base, sizeof(pf->base),
                     ctx->do_pref_nta ? "prefetchnta" : "prefetcht0");
            pf->num_operands = 1;
            operand_t pop;
            memset(&pop, 0, sizeof(pop));
            pop.kind = OP_MEM;
            pop.base_reg = m->base_reg;
            pop.index_reg = idx_reg;
            pop.scale = scale;
            pop.disp = pdisp;
            pop.has_disp = (pdisp != 0);
            if (m->sym[0]) {
                size_t sl = strlen(m->sym);
                if (sl >= sizeof(pop.sym))
                    sl = sizeof(pop.sym) - 1;
                memcpy(pop.sym, m->sym, sl);
                pop.sym[sl] = '\0';
            }
            snprintf(pop.raw, sizeof(pop.raw), "%s", buf);
            pf->operands[0] = pop;
            pf->dirty = true;
            insn_t *after = lbl;
            while (after->next && (after->next->kind == K_BLANK ||
                                   after->next->kind == K_COMMENT))
                after = after->next;
            pf->prev = after;
            pf->next = after->next;
            if (after->next)
                after->next->prev = pf;
            else
                ctx->tail = pf;
            after->next = pf;
            ctx->count++;
            ctx->stats.prefetch_inserted++;
        }
    }
}

static void pass_nop_killer(ctx_t *ctx) {
    if (!ctx->do_nop_killer)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        if (!strcmp(ins->base, "nop")) {
            ins->deleted = true;
            ctx->stats.nop_killer++;
        } else if (!strcmp(ins->base, "xchg") && ins->num_operands == 2 &&
                   ins->operands[0].kind == OP_REG &&
                   ins->operands[1].kind == OP_REG &&
                   ins->operands[0].reg_id == ins->operands[1].reg_id) {
            ins->deleted = true;
            ctx->stats.nop_killer++;
        }
    }
}

static void pass_inc2add(ctx_t *ctx) {
    if (!ctx->do_inc2add)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        if (!strcmp(ins->base, "inc") || !strcmp(ins->base, "dec")) {
            if (flags_dead_from(ctx, ins->next, F_CF, 64, 0)) {
                bool is_inc = !strcmp(ins->base, "inc");
                char buf[256];
                const char *suf = ins->mnemonic + strlen(ins->base);
                snprintf(buf, sizeof(buf), "%s%s\t$1, %s",
                         is_inc ? "add" : "sub", suf, ins->operands[0].raw);
                insn_t *n = make_text_insn(buf);
                n->est_size = ins->est_size;
                if (ins->prev)
                    splice_after(ctx, ins->prev, n);
                else {
                    n->prev = NULL;
                    n->next = ins;
                    ins->prev = n;
                    ctx->head = n;
                    ctx->count++;
                }
                ins->deleted = true;
                ctx->stats.inc2add++;
            }
        }
    }
}

static void pass_dce(ctx_t *ctx) {
    if (!ctx->do_dce)
        return;
    bool changed = true;
    while (changed) {
        changed = false;
        int nfn = 0;
        fn_range_t *fns = find_functions(ctx, &nfn);
        for (int i = 0; i < nfn; i++) {
            insn_t *block_end = fns[i].end;
            while (block_end && block_end->prev &&
                   block_end->prev != fns[i].start->prev) {
                insn_t *start = block_end;
                while (start && start->prev &&
                       start->prev != fns[i].start->prev &&
                       start->kind != K_LABEL && !ends_block(start->prev)) {
                    start = start->prev;
                }
                uint64_t live_regs = ~(0ULL);
                int live_flags = 0xFF;
                for (insn_t *ins = block_end; ins && ins != start->prev;
                     ins = ins->prev) {
                    if (ins->deleted || ins->kind != K_REAL)
                        continue;
                    rw_set_t rw;
                    compute_rw(ins, &rw);
                    if (rw.unschedulable || rw.mem_write) {
                        live_regs = ~(0ULL);
                        live_flags = 0xFF;
                    } else {
                        if (rw.regs_written && !(rw.regs_written & live_regs) &&
                            !(rw.flags_written & live_flags) && !rw.mem_read) {
                            ins->deleted = true;
                            ctx->stats.dce_deleted++;
                            changed = true;
                            continue;
                        }
                        uint64_t killed_regs = 0;
                        if (strncmp(ins->base, "cmov", 4) != 0) {
                            int dst_idx = ins->num_operands - 1;
                            if (dst_idx >= 0 &&
                                ins->operands[dst_idx].kind == OP_REG) {
                                int width = ins->operands[dst_idx].reg_width;
                                if (width == 32 || width == 64 ||
                                    !strcmp(ins->base, "set")) {
                                    killed_regs = rw.regs_written;
                                }
                            } else if (rw.regs_written && !rw.mem_write &&
                                       !rw.mem_read) {
                                killed_regs = rw.regs_written;
                            }
                        }
                        live_regs &= ~killed_regs;
                        live_regs |= rw.regs_read;
                        if (!strncmp(ins->base, "cmov", 4) &&
                            ins->num_operands > 0) {
                            int dst_idx = ins->num_operands - 1;
                            if (ins->operands[dst_idx].kind == OP_REG) {
                                live_regs |=
                                    (1ULL << ins->operands[dst_idx].reg_id);
                            }
                        }
                        live_flags &= ~rw.flags_written;
                        live_flags |= rw.flags_read;
                    }
                }
                block_end = start->prev;
            }
        }
        free(fns);
    }
}

static void pass_pref_alias(ctx_t *ctx) {
    if (!ctx->do_pref_alias)
        return;
    int nfn = 0;
    fn_range_t *fns = find_functions(ctx, &nfn);
    for (int i = 0; i < nfn; i++) {
        long ip = 0;
        long last_pref_ip = -1;
        for (insn_t *ins = fns[i].start; ins && ins != fns[i].end->next;
             ins = ins->next) {
            if (ins->deleted)
                continue;
            if (ins->kind == K_REAL) {
                bool is_load = (ins->num_operands == 2 &&
                                ins->operands[0].kind == OP_MEM &&
                                ins->operands[1].kind == OP_REG &&
                                (!strcmp(ins->base, "mov") ||
                                 !strncmp(ins->base, "movz", 4) ||
                                 !strncmp(ins->base, "movs", 4) ||
                                 !strcmp(ins->base, "movsd") ||
                                 !strcmp(ins->base, "movss") ||
                                 !strncmp(ins->base, "vmov", 4)));
                if (strstr(ins->base, "prefetch") || is_load) {
                    if (last_pref_ip != -1 &&
                        (ip % 256) == (last_pref_ip % 256)) {
                        insn_t *nop = make_text_insn("nop");
                        nop->est_size = 1;
                        splice_before(ctx, ins, nop);
                        ip += 1;
                        ctx->stats.pref_alias_nops++;
                    }
                    if (strstr(ins->base, "prefetch"))
                        last_pref_ip = ip;
                }
                ip += ins->est_size;
            }
        }
    }
    free(fns);
}

static void pass_branch_separator(ctx_t *ctx) {
    if (!ctx->do_branch_sep)
        return;
    int nfn = 0;
    fn_range_t *fns = find_functions(ctx, &nfn);
    for (int i = 0; i < nfn; i++) {
        long ip = 0;
        long last_branch_ip = -16;
        for (insn_t *ins = fns[i].start; ins && ins != fns[i].end->next;
             ins = ins->next) {
            if (ins->deleted)
                continue;
            if (ins->kind == K_REAL) {
                if (ins->base[0] == 'j' || !strcmp(ins->base, "call") ||
                    !strcmp(ins->base, "ret")) {
                    if (ip - last_branch_ip < 8) {
                        int nops_needed = 8 - (ip - last_branch_ip);
                        for (int n = 0; n < nops_needed; n++) {
                            insn_t *nop = make_text_insn("nop");
                            nop->est_size = 1;
                            splice_before(ctx, ins, nop);
                            ip++;
                            ctx->stats.branch_sep_nops++;
                        }
                    }
                    last_branch_ip = ip;
                }
                ip += ins->est_size;
            }
        }
    }
    free(fns);
}

static void pass_strength_reduce(ctx_t *ctx) {
    if (!ctx->do_strength_reduce)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        if (strcmp(ins->base, "imul") != 0)
            continue;
        int imm_idx, src_idx, dst_idx;
        if (ins->num_operands == 3 && ins->operands[0].kind == OP_IMM &&
            ins->operands[0].imm_known && ins->operands[1].kind == OP_REG &&
            ins->operands[2].kind == OP_REG) {
            imm_idx = 0;
            src_idx = 1;
            dst_idx = 2;
        } else if (ins->num_operands == 2 && ins->operands[0].kind == OP_IMM &&
                   ins->operands[0].imm_known &&
                   ins->operands[1].kind == OP_REG) {
            imm_idx = 0;
            src_idx = 1;
            dst_idx = 1;
        } else {
            continue;
        }
        long c_val = ins->operands[imm_idx].imm_val;
        int src_id = ins->operands[src_idx].reg_id;
        int dst_id = ins->operands[dst_idx].reg_id;
        int w = ins->operands[dst_idx].reg_width;
        if (w != 32 && w != 64)
            continue;
        if (c_val <= 1 || c_val > 64)
            continue;
        const char *suf = (w == 64) ? "q" : "l";
        const char *sr = reg_name_for(src_id, w);
        const char *dr = reg_name_for(dst_id, w);
        if (!sr || !dr)
            continue;
        if (!flags_dead_from(ctx, ins->next, F_ARITH, 64, 0))
            continue;
        char buf1[128], buf2[128], buf3[128];
        int n_insns = 0;
        buf1[0] = buf2[0] = buf3[0] = '\0';
        switch (c_val) {
        case 2:
            snprintf(buf1, sizeof(buf1), "lea%s (%%%s,%%%s), %%%s", suf, sr, sr,
                     dr);
            n_insns = 1;
            break;
        case 3:
            snprintf(buf1, sizeof(buf1), "lea%s (%%%s,%%%s,2), %%%s", suf, sr,
                     sr, dr);
            n_insns = 1;
            break;
        case 4:
            snprintf(buf1, sizeof(buf1), "lea%s (,%%%s,4), %%%s", suf, sr, dr);
            n_insns = 1;
            break;
        case 5:
            snprintf(buf1, sizeof(buf1), "lea%s (%%%s,%%%s,4), %%%s", suf, sr,
                     sr, dr);
            n_insns = 1;
            break;
        case 8:
            snprintf(buf1, sizeof(buf1), "lea%s (,%%%s,8), %%%s", suf, sr, dr);
            n_insns = 1;
            break;
        case 9:
            snprintf(buf1, sizeof(buf1), "lea%s (%%%s,%%%s,8), %%%s", suf, sr,
                     sr, dr);
            n_insns = 1;
            break;
        case 6:
            snprintf(buf1, sizeof(buf1), "lea%s (%%%s,%%%s,2), %%%s", suf, sr,
                     sr, dr);
            snprintf(buf2, sizeof(buf2), "lea%s (%%%s,%%%s), %%%s", suf, dr, dr,
                     dr);
            n_insns = 2;
            break;
        case 7:
            snprintf(buf1, sizeof(buf1), "lea%s (,%%%s,8), %%%s", suf, sr, dr);
            snprintf(buf2, sizeof(buf2), "sub%s %%%s, %%%s", suf, sr, dr);
            n_insns = 2;
            break;
        case 10:
            snprintf(buf1, sizeof(buf1), "lea%s (%%%s,%%%s,4), %%%s", suf, sr,
                     sr, dr);
            snprintf(buf2, sizeof(buf2), "lea%s (%%%s,%%%s), %%%s", suf, dr, dr,
                     dr);
            n_insns = 2;
            break;
        case 12:
            snprintf(buf1, sizeof(buf1), "lea%s (%%%s,%%%s,2), %%%s", suf, sr,
                     sr, dr);
            snprintf(buf2, sizeof(buf2), "lea%s (,%%%s,4), %%%s", suf, dr, dr);
            n_insns = 2;
            break;
        case 15:
            snprintf(buf1, sizeof(buf1), "lea%s (%%%s,%%%s,4), %%%s", suf, sr,
                     sr, dr);
            snprintf(buf2, sizeof(buf2), "lea%s (%%%s,%%%s,2), %%%s", suf, dr,
                     dr, dr);
            n_insns = 2;
            break;
        case 16:
            snprintf(buf1, sizeof(buf1), "mov%s %%%s, %%%s", suf, sr, dr);
            snprintf(buf2, sizeof(buf2), "shl%s $4, %%%s", suf, dr);
            n_insns = 2;
            if (src_id == dst_id) {
                snprintf(buf1, sizeof(buf1), "shl%s $4, %%%s", suf, dr);
                buf2[0] = '\0';
                n_insns = 1;
            }
            break;
        case 24:
            snprintf(buf1, sizeof(buf1), "lea%s (%%%s,%%%s,2), %%%s", suf, sr,
                     sr, dr);
            snprintf(buf2, sizeof(buf2), "lea%s (,%%%s,8), %%%s", suf, dr, dr);
            n_insns = 2;
            break;
        case 25:
            snprintf(buf1, sizeof(buf1), "lea%s (%%%s,%%%s,4), %%%s", suf, sr,
                     sr, dr);
            snprintf(buf2, sizeof(buf2), "lea%s (%%%s,%%%s,4), %%%s", suf, dr,
                     dr, dr);
            n_insns = 2;
            break;
        case 32:
            snprintf(buf1, sizeof(buf1), "mov%s %%%s, %%%s", suf, sr, dr);
            snprintf(buf2, sizeof(buf2), "shl%s $5, %%%s", suf, dr);
            n_insns = 2;
            if (src_id == dst_id) {
                snprintf(buf1, sizeof(buf1), "shl%s $5, %%%s", suf, dr);
                buf2[0] = '\0';
                n_insns = 1;
            }
            break;
        case 36:
            snprintf(buf1, sizeof(buf1), "lea%s (%%%s,%%%s,8), %%%s", suf, sr,
                     sr, dr);
            snprintf(buf2, sizeof(buf2), "shl%s $2, %%%s", suf, dr);
            n_insns = 2;
            break;
        case 64:
            snprintf(buf1, sizeof(buf1), "mov%s %%%s, %%%s", suf, sr, dr);
            snprintf(buf2, sizeof(buf2), "shl%s $6, %%%s", suf, dr);
            n_insns = 2;
            if (src_id == dst_id) {
                snprintf(buf1, sizeof(buf1), "shl%s $6, %%%s", suf, dr);
                buf2[0] = '\0';
                n_insns = 1;
            }
            break;
        default:
            continue;
        }
        insn_t *anchor = ins->prev;
        if (!anchor)
            continue;
        if (buf1[0]) {
            insn_t *r1 = make_text_insn(buf1);
            anchor = splice_after(ctx, anchor, r1);
        }
        if (n_insns >= 2 && buf2[0]) {
            insn_t *r2 = make_text_insn(buf2);
            anchor = splice_after(ctx, anchor, r2);
        }
        if (n_insns >= 3 && buf3[0]) {
            insn_t *r3 = make_text_insn(buf3);
            splice_after(ctx, anchor, r3);
        }
        ins->deleted = true;
        ctx->stats.strength_reduced++;
    }
}

static void pass_dep_break(ctx_t *ctx) {
    if (!ctx->do_dep_break)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        if (!strcmp(ins->base, "sub") && ins->num_operands == 2 &&
            ins->operands[0].kind == OP_REG &&
            ins->operands[1].kind == OP_REG &&
            ins->operands[0].reg_id == ins->operands[1].reg_id &&
            ins->operands[0].reg_width == ins->operands[1].reg_width &&
            (ins->operands[0].reg_width == 32 ||
             ins->operands[0].reg_width == 64)) {
            const char *rn = reg_name_for(ins->operands[0].reg_id, 32);
            if (!rn)
                continue;
            char buf[64];
            snprintf(buf, sizeof(buf), "xorl %%%s, %%%s", rn, rn);
            insn_t *rep = make_text_insn(buf);
            splice_after(ctx, ins->prev ? ins->prev : ins, rep);
            if (!ins->prev) {
                rep->prev = NULL;
                ctx->head = rep;
            }
            ins->deleted = true;
            ctx->stats.dep_breaks++;
            continue;
        }
        if (!strcmp(ins->mnemonic, "xorpd") && ins->num_operands == 2 &&
            ins->operands[0].kind == OP_REG &&
            ins->operands[1].kind == OP_REG &&
            ins->operands[0].reg_id == ins->operands[1].reg_id) {
            const char *r = reg_name_for(ins->operands[0].reg_id, 128);
            if (r) {
                char buf[64];
                snprintf(buf, sizeof(buf), "xorps %%%s, %%%s", r, r);
                splice_before(ctx, ins, make_text_insn(buf));
                ins->deleted = true;
                ctx->stats.dep_breaks++;
            }
            continue;
        }
        if (!strcmp(ins->mnemonic, "vxorpd") && ins->num_operands == 3 &&
            ins->operands[0].kind == OP_REG &&
            ins->operands[1].kind == OP_REG &&
            ins->operands[2].kind == OP_REG &&
            ins->operands[0].reg_id == ins->operands[1].reg_id &&
            ins->operands[1].reg_id == ins->operands[2].reg_id) {
            const char *r = reg_name_for(ins->operands[0].reg_id, 128);
            if (r) {
                char buf[80];
                snprintf(buf, sizeof(buf), "vxorps %%%s, %%%s, %%%s", r, r, r);
                splice_before(ctx, ins, make_text_insn(buf));
                ins->deleted = true;
                ctx->stats.dep_breaks++;
            }
            continue;
        }
        if ((!strcmp(ins->mnemonic, "pcmpeqb") ||
             !strcmp(ins->mnemonic, "pcmpeqw")) &&
            ins->num_operands == 2 && ins->operands[0].kind == OP_REG &&
            ins->operands[1].kind == OP_REG &&
            ins->operands[0].reg_id == ins->operands[1].reg_id) {
            const char *r = reg_name_for(ins->operands[0].reg_id, 128);
            if (r) {
                char buf[64];
                snprintf(buf, sizeof(buf), "pcmpeqd %%%s, %%%s", r, r);
                splice_before(ctx, ins, make_text_insn(buf));
                ins->deleted = true;
                ctx->stats.dep_breaks++;
            }
            continue;
        }
    }
}

static void pass_movzx_fold(ctx_t *ctx) {
    if (!ctx->do_movzx_fold)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        insn_t *nxt = next_real(ins);
        if (!nxt || nxt->deleted || nxt->kind != K_REAL)
            continue;
        if (nxt->kind == K_LABEL)
            continue;
        if (ins->num_operands >= 1 && ins->suffix == 4) {
            int dst_idx = ins->num_operands - 1;
            if (ins->operands[dst_idx].kind == OP_REG &&
                ins->operands[dst_idx].reg_width == 32) {
                int rid = ins->operands[dst_idx].reg_id;
                if (!strcmp(nxt->base, "mov") && nxt->suffix == 4 &&
                    nxt->num_operands == 2 && nxt->operands[0].kind == OP_REG &&
                    nxt->operands[1].kind == OP_REG &&
                    nxt->operands[0].reg_id == rid &&
                    nxt->operands[1].reg_id == rid) {
                    if (strcmp(ins->base, "cmp") != 0 &&
                        strcmp(ins->base, "test") != 0) {
                        rw_set_t rw;
                        compute_rw(ins, &rw);
                        if (rw.regs_written & (1ULL << rid)) {
                            nxt->deleted = true;
                            ctx->stats.movzx_folded++;
                            continue;
                        }
                    }
                }
            }
        }
        if (!strncmp(ins->mnemonic, "movzb", 5) && ins->num_operands == 2 &&
            ins->operands[0].kind == OP_MEM &&
            ins->operands[1].kind == OP_REG &&
            ins->operands[1].reg_width == 32) {
            int rid = ins->operands[1].reg_id;
            if (!strncmp(nxt->mnemonic, "movzb", 5) && nxt->num_operands == 2 &&
                nxt->operands[0].kind == OP_REG &&
                nxt->operands[0].reg_id == rid &&
                nxt->operands[1].kind == OP_REG &&
                nxt->operands[1].reg_id == rid) {
                nxt->deleted = true;
                ctx->stats.movzx_folded++;
                continue;
            }
        }
        if (!strncmp(ins->mnemonic, "movzb", 5) && ins->num_operands == 2 &&
            ins->operands[1].kind == OP_REG &&
            ins->operands[1].reg_width == 32) {
            int rid = ins->operands[1].reg_id;
            if (!strcmp(nxt->base, "and") && nxt->num_operands == 2 &&
                nxt->operands[0].kind == OP_IMM && nxt->operands[0].imm_known &&
                nxt->operands[0].imm_val == 0xff &&
                nxt->operands[1].kind == OP_REG &&
                nxt->operands[1].reg_id == rid) {
                if (flags_dead_from(ctx, nxt->next, F_ARITH, 64, 0)) {
                    nxt->deleted = true;
                    ctx->stats.movzx_folded++;
                    continue;
                }
            }
        }
        if (!strncmp(ins->mnemonic, "movzw", 5) && ins->num_operands == 2 &&
            ins->operands[1].kind == OP_REG &&
            ins->operands[1].reg_width == 32) {
            int rid = ins->operands[1].reg_id;
            if (!strcmp(nxt->base, "and") && nxt->num_operands == 2 &&
                nxt->operands[0].kind == OP_IMM && nxt->operands[0].imm_known &&
                nxt->operands[0].imm_val == 0xffff &&
                nxt->operands[1].kind == OP_REG &&
                nxt->operands[1].reg_id == rid) {
                if (flags_dead_from(ctx, nxt->next, F_ARITH, 64, 0)) {
                    nxt->deleted = true;
                    ctx->stats.movzx_folded++;
                    continue;
                }
            }
        }
    }
}

static void pass_mem_fold(ctx_t *ctx) {
    if (!ctx->do_mem_fold)
        return;
    static const char *foldable[] = {"add", "sub",  "and", "or",  "xor",
                                     "cmp", "test", "adc", "sbb", NULL};
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        if (strcmp(ins->base, "mov") != 0)
            continue;
        if (ins->num_operands != 2)
            continue;
        if (ins->operands[0].kind != OP_MEM)
            continue;
        if (ins->operands[1].kind != OP_REG)
            continue;
        int tmp_id = ins->operands[1].reg_id;
        int tmp_w = ins->operands[1].reg_width;
        if (tmp_id < 0 || tmp_id > 15)
            continue;
        insn_t *use = next_real(ins);
        if (!use || use->kind != K_REAL || use->deleted)
            continue;
        if (use->kind == K_LABEL)
            continue;
        bool ok = false;
        for (const char **p = foldable; *p; p++)
            if (!strcmp(use->base, *p)) {
                ok = true;
                break;
            }
        if (!ok)
            continue;
        if (use->num_operands != 2)
            continue;
        if (use->operands[0].kind != OP_REG)
            continue;
        if (use->operands[0].reg_id != tmp_id)
            continue;
        if (use->operands[0].reg_width != tmp_w)
            continue;
        if (use->operands[1].kind != OP_REG)
            continue;
        if (use->operands[1].reg_id == tmp_id)
            continue;
        bool tmp_dead = false;
        for (insn_t *q = next_real(use); q && q->kind == K_REAL && !q->deleted;
             q = next_real(q)) {
            if (q->kind == K_LABEL)
                break;
            rw_set_t rw;
            compute_rw(q, &rw);
            if (rw.regs_read & (1ULL << tmp_id))
                break;
            if (rw.regs_written & (1ULL << tmp_id)) {
                tmp_dead = true;
                break;
            }
            if (rw.unschedulable)
                break;
        }
        if (!tmp_dead)
            continue;
        use->operands[0] = ins->operands[0];
        use->dirty = true;
        ins->deleted = true;
        ctx->stats.mem_folded++;
    }
}

static void pass_jump_thread(ctx_t *ctx) {
    if (!ctx->do_jump_thread)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        if (ins->base[0] != 'j')
            continue;
        if (ins->num_operands != 1)
            continue;
        if (ins->operands[0].kind != OP_LABEL)
            continue;
        const char *target = ins->operands[0].raw;
        bool changed = false;
        for (int depth = 0; depth < 8; depth++) {
            insn_t *lbl = find_label_insn(ctx, target);
            if (!lbl)
                break;
            insn_t *first = next_real(lbl);
            if (!first || first->kind != K_REAL)
                break;
            if (strcmp(first->base, "jmp") != 0)
                break;
            if (first->num_operands != 1)
                break;
            if (first->operands[0].kind != OP_LABEL)
                break;
            if (!strcmp(first->operands[0].raw, target))
                break;
            target = first->operands[0].raw;
            changed = true;
        }
        if (!changed)
            continue;
        snprintf(ins->operands[0].raw, sizeof(ins->operands[0].raw), "%s",
                 target);
        ins->dirty = true;
        ctx->stats.jumps_threaded++;
    }
}

static void pass_lea_load_fuse(ctx_t *ctx) {
    if (!ctx->do_lea_load_fuse)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        if (strcmp(ins->base, "lea") != 0)
            continue;
        if (ins->num_operands != 2)
            continue;
        if (ins->operands[0].kind != OP_MEM)
            continue;
        if (ins->operands[1].kind != OP_REG)
            continue;
        int tmp_id = ins->operands[1].reg_id;
        int tmp_w = ins->operands[1].reg_width;
        if (tmp_id < 0 || tmp_id > 15)
            continue;
        if (tmp_w != 64)
            continue;
        if (ins->operands[0].base_reg == tmp_id)
            continue;
        if (ins->operands[0].index_reg == tmp_id)
            continue;
        insn_t *load = next_real(ins);
        if (!load || load->kind != K_REAL || load->deleted)
            continue;
        if (load->kind == K_LABEL)
            continue;
        if (strcmp(load->base, "mov") != 0)
            continue;
        if (load->num_operands != 2)
            continue;
        if (load->operands[0].kind != OP_MEM)
            continue;
        if (load->operands[1].kind != OP_REG)
            continue;
        const operand_t *lmem = &load->operands[0];
        if (lmem->base_reg != tmp_id)
            continue;
        if (lmem->index_reg != -1)
            continue;
        if (lmem->has_disp && lmem->disp != 0)
            continue;
        if (lmem->sym[0] != '\0')
            continue;
        int dst_id = load->operands[1].reg_id;
        if (dst_id == tmp_id) {
        }
        if (dst_id != tmp_id) {
            bool tmp_dead = false;
            for (insn_t *q = next_real(load);
                 q && q->kind == K_REAL && !q->deleted; q = next_real(q)) {
                if (q->kind == K_LABEL)
                    break;
                rw_set_t rw;
                compute_rw(q, &rw);
                if (rw.regs_read & (1ULL << tmp_id))
                    break;
                if (rw.regs_written & (1ULL << tmp_id)) {
                    tmp_dead = true;
                    break;
                }
                if (rw.unschedulable)
                    break;
            }
            if (!tmp_dead)
                continue;
        }
        load->operands[0] = ins->operands[0];
        load->dirty = true;
        ins->deleted = true;
        ctx->stats.lea_load_fused++;
    }
}

static void pass_test_fold(ctx_t *ctx) {
    if (!ctx->do_test_fold)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        if (strcmp(ins->base, "test") != 0)
            continue;
        if (ins->num_operands != 2)
            continue;
        if (ins->operands[0].kind != OP_REG || ins->operands[1].kind != OP_REG)
            continue;
        if (ins->operands[0].reg_id != ins->operands[1].reg_id)
            continue;
        int rid = ins->operands[0].reg_id;
        insn_t *p = prev_real(ins);
        if (!p || p->kind != K_REAL || p->deleted)
            continue;
        if (p->kind == K_LABEL)
            continue;
        if (insn_dst_reg(p) != rid)
            continue;
        if (!(p->defs_flags & (F_ZF | F_SF)))
            continue;
        if (!strcmp(p->base, "cmp") || !strcmp(p->base, "test"))
            continue;
        ins->deleted = true;
        ctx->stats.test_folded++;
    }
}

static void pass_const_fold(ctx_t *ctx) {
    if (!ctx->do_const_fold)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        if (strcmp(ins->base, "mov") != 0)
            continue;
        if (ins->num_operands != 2)
            continue;
        if (ins->operands[0].kind != OP_IMM || !ins->operands[0].imm_known)
            continue;
        if (ins->operands[1].kind != OP_REG)
            continue;
        int rid = ins->operands[1].reg_id;
        long A = ins->operands[0].imm_val;
        insn_t *nxt = next_real(ins);
        if (!nxt || nxt->kind != K_REAL || nxt->deleted)
            continue;
        if (nxt->kind == K_LABEL)
            continue;
        if (nxt->num_operands != 2)
            continue;
        if (nxt->operands[0].kind != OP_IMM || !nxt->operands[0].imm_known)
            continue;
        if (nxt->operands[1].kind != OP_REG || nxt->operands[1].reg_id != rid)
            continue;
        long B = nxt->operands[0].imm_val;
        if (!strcmp(nxt->base, "add")) {
            if (!flags_dead_from(ctx, nxt->next, F_ARITH, 64, 0))
                continue;
            ins->operands[0].imm_val = A + B;
            snprintf(ins->operands[0].raw, sizeof(ins->operands[0].raw), "$%ld",
                     A + B);
            ins->dirty = true;
            nxt->deleted = true;
            ctx->stats.const_folded++;
        } else if (!strcmp(nxt->base, "sub")) {
            if (!flags_dead_from(ctx, nxt->next, F_ARITH, 64, 0))
                continue;
            ins->operands[0].imm_val = A - B;
            snprintf(ins->operands[0].raw, sizeof(ins->operands[0].raw), "$%ld",
                     A - B);
            ins->dirty = true;
            nxt->deleted = true;
            ctx->stats.const_folded++;
        }
    }
}

static void pass_push_pop_elim(ctx_t *ctx) {
    if (!ctx->do_push_pop_elim)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        if (strcmp(ins->base, "push") != 0)
            continue;
        if (ins->num_operands != 1 || ins->operands[0].kind != OP_REG)
            continue;
        int rid = ins->operands[0].reg_id;
        insn_t *nxt = next_real(ins);
        if (!nxt || nxt->kind != K_REAL || nxt->deleted)
            continue;
        if (nxt->kind == K_LABEL)
            continue;
        if (strcmp(nxt->base, "pop") != 0)
            continue;
        if (nxt->num_operands != 1 || nxt->operands[0].kind != OP_REG)
            continue;
        if (nxt->operands[0].reg_id != rid)
            continue;
        ins->deleted = true;
        nxt->deleted = true;
        ctx->stats.push_pop_elim++;
    }
}

static void pass_sign_ext_fold(ctx_t *ctx) {
    if (!ctx->do_sign_ext_fold)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        if (strcmp(ins->mnemonic, "cltq") != 0 &&
            strncmp(ins->mnemonic, "movslq", 6) != 0)
            continue;
        int rid;
        if (!strcmp(ins->mnemonic, "cltq")) {
            rid = 0;
        } else {
            if (ins->num_operands != 2)
                continue;
            if (ins->operands[0].kind != OP_REG ||
                ins->operands[1].kind != OP_REG)
                continue;
            if (ins->operands[0].reg_id != ins->operands[1].reg_id)
                continue;
            rid = ins->operands[1].reg_id;
        }
        insn_t *p = prev_real(ins);
        if (!p || p->kind != K_REAL || p->deleted)
            continue;
        if (p->kind == K_LABEL)
            continue;
        if (p->suffix != 4)
            continue;
        if (insn_dst_reg(p) != rid)
            continue;
        if (!strcmp(p->base, "cmp") || !strcmp(p->base, "test"))
            continue;
        if (!strcmp(p->base, "mov") && p->operands[0].kind == OP_IMM &&
            p->operands[0].imm_known && p->operands[0].imm_val >= 0 &&
            p->operands[0].imm_val < 0x80000000L) {
            ins->deleted = true;
            ctx->stats.sign_ext_folded++;
        }
    }
}

static const char *invert_jcc(const char *jcc) {
    static const struct {
        const char *a;
        const char *b;
    } inv[] = {{"je", "jne"}, {"jne", "je"}, {"jz", "jnz"}, {"jnz", "jz"},
               {"jg", "jle"}, {"jle", "jg"}, {"jge", "jl"}, {"jl", "jge"},
               {"ja", "jbe"}, {"jbe", "ja"}, {"jae", "jb"}, {"jb", "jae"},
               {"jc", "jnc"}, {"jnc", "jc"}, {"jo", "jno"}, {"jno", "jo"},
               {"js", "jns"}, {"jns", "js"}, {"jp", "jnp"}, {"jnp", "jp"},
               {NULL, NULL}};
    for (int i = 0; inv[i].a; i++)
        if (!strcmp(jcc, inv[i].a))
            return inv[i].b;
    return NULL;
}

static void pass_double_branch(ctx_t *ctx) {
    if (!ctx->do_double_branch)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        if (ins->base[0] != 'j' || !strcmp(ins->base, "jmp"))
            continue;
        if (ins->num_operands != 1 || ins->operands[0].kind != OP_LABEL)
            continue;
        const char *inv = invert_jcc(ins->base);
        if (!inv)
            continue;
        insn_t *jmp = next_real(ins);
        if (!jmp || jmp->kind != K_REAL || jmp->deleted)
            continue;
        if (strcmp(jmp->base, "jmp") != 0)
            continue;
        if (jmp->num_operands != 1 || jmp->operands[0].kind != OP_LABEL)
            continue;
        insn_t *lbl = next_real(jmp);
        if (!lbl || lbl->kind != K_LABEL)
            continue;
        if (strcmp(lbl->label_name, ins->operands[0].raw) != 0)
            continue;
        snprintf(ins->mnemonic, sizeof(ins->mnemonic), "%s", inv);
        snprintf(ins->base, sizeof(ins->base), "%s", inv);
        snprintf(ins->operands[0].raw, sizeof(ins->operands[0].raw), "%s",
                 jmp->operands[0].raw);
        ins->dirty = true;
        const insn_effect_t *eff = lookup_effect(inv);
        if (eff) {
            ins->defs_flags = eff->defs_flags;
            ins->uses_flags = eff->uses_flags;
        }
        jmp->deleted = true;
        ctx->stats.double_branch++;
    }
}

static void pass_movabs_shrink(ctx_t *ctx) {
    if (!ctx->do_movabs_shrink)
        return;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (ins->deleted || ins->kind != K_REAL)
            continue;
        if (strcmp(ins->base, "movabs") != 0 &&
            strcmp(ins->base, "movabsq") != 0)
            continue;
        if (ins->num_operands != 2)
            continue;
        if (ins->operands[0].kind != OP_IMM || !ins->operands[0].imm_known)
            continue;
        if (ins->operands[1].kind != OP_REG)
            continue;
        long v = ins->operands[0].imm_val;
        if (v >= -2147483648L && v <= 2147483647L) {
            snprintf(ins->mnemonic, sizeof(ins->mnemonic), "movq");
            snprintf(ins->base, sizeof(ins->base), "mov");
            ins->suffix = 8;
            ins->dirty = true;
            ctx->stats.movabs_shrunk++;
        }
    }
}

static int run_passes(ctx_t *ctx) {
    int total = 0;
    for (int round = 0; round < ctx->max_passes; round++) {
        stats_t b = ctx->stats;
        pass_inc2add(ctx);
        pass_dce(ctx);
        pass_nop_killer(ctx);
        pass_kill_self_mov(ctx);
        pass_zee(ctx);
        pass_add2inc(ctx);
        pass_addadd(ctx);
        pass_redtest(ctx);
        pass_lea_simplify(ctx);
        pass_missdisp(ctx);
        pass_stlf(ctx);
        pass_redmov(ctx);
        pass_uop_compress(ctx);
        pass_strength_reduce(ctx);
        pass_dep_break(ctx);
        pass_movzx_fold(ctx);
        pass_mem_fold(ctx);
        pass_lea_load_fuse(ctx);
        pass_test_fold(ctx);
        pass_const_fold(ctx);
        pass_push_pop_elim(ctx);
        pass_sign_ext_fold(ctx);
        pass_movabs_shrink(ctx);
        int delta =
            (ctx->stats.add2inc - b.add2inc) +
            (ctx->stats.sub2dec - b.sub2dec) + (ctx->stats.addadd - b.addadd) +
            (ctx->stats.redmov - b.redmov) + (ctx->stats.redtest - b.redtest) +
            (ctx->stats.zee - b.zee) + (ctx->stats.self_mov - b.self_mov) +
            (ctx->stats.missdisp - b.missdisp) +
            (ctx->stats.lea_simplified - b.lea_simplified) +
            (ctx->stats.uop_compressed - b.uop_compressed) +
            (ctx->stats.stlf_bypassed - b.stlf_bypassed) +
            (ctx->stats.strength_reduced - b.strength_reduced) +
            (ctx->stats.dep_breaks - b.dep_breaks) +
            (ctx->stats.movzx_folded - b.movzx_folded) +
            (ctx->stats.mem_folded - b.mem_folded) +
            (ctx->stats.lea_load_fused - b.lea_load_fused) +
            (ctx->stats.test_folded - b.test_folded) +
            (ctx->stats.const_folded - b.const_folded) +
            (ctx->stats.push_pop_elim - b.push_pop_elim) +
            (ctx->stats.sign_ext_folded - b.sign_ext_folded) +
            (ctx->stats.movabs_shrunk - b.movabs_shrunk);
        total += delta;
        ctx->stats.passes_run = round + 1;
        if (delta == 0)
            break;
    }
    pass_rebind(ctx);
    pass_frame_omit(ctx);
    pass_branch_to_cmov(ctx);
    pass_parallel_calls(ctx);
    pass_rat_stall(ctx);
    pass_vzeroupper(ctx);
    pass_tail_call(ctx);
    pass_jump_thread(ctx);
    pass_double_branch(ctx);
    pass_dag_schedule(ctx);
    pass_schedule_port(ctx);
    pass_prefetch_indexed(ctx);
    return total;
}

static fn_range_t *find_functions(ctx_t *ctx, int *out_n) {
    int cap = 64, n = 0;
    fn_range_t *out = (fn_range_t *)calloc(cap, sizeof(*out));
    if (!out) {
        perror("calloc");
        exit(2);
    }
    insn_t *ins = ctx->head;
    while (ins) {
        bool is_fn_label = false;
        if (ins->kind == K_LABEL) {
            insn_t *p = ins->prev;
            while (p && (p->kind == K_BLANK || p->kind == K_COMMENT))
                p = p->prev;
            if (p && p->kind == K_DIRECTIVE &&
                strstr(p->full_line, "@function"))
                is_fn_label = true;
        }
        if (is_fn_label) {
            if (n == cap) {
                cap *= 2;
                out = (fn_range_t *)realloc(out, cap * sizeof(*out));
                if (!out) {
                    perror("realloc");
                    exit(2);
                }
            }
            fn_range_t *fr = &out[n++];
            memset(fr, 0, sizeof(*fr));
            fr->start = ins;
            snprintf(fr->name, sizeof(fr->name), "%s", ins->label_name);
            insn_t *q = ins->next;
            insn_t *last = ins;
            while (q) {
                if (q->kind == K_DIRECTIVE && strstr(q->full_line, ".size")) {
                    last = q;
                    break;
                }
                if (q->kind == K_LABEL) {
                    insn_t *qp = q->prev;
                    while (qp && (qp->kind == K_BLANK || qp->kind == K_COMMENT))
                        qp = qp->prev;
                    if (qp && qp->kind == K_DIRECTIVE &&
                        strstr(qp->full_line, "@function")) {
                        last = q->prev ? q->prev : q;
                        break;
                    }
                }
                last = q;
                q = q->next;
            }
            fr->end = last;
            ins = fr->end->next;
            continue;
        }
        ins = ins->next;
    }
    *out_n = n;
    return out;
}

static int est_size_heuristic(const insn_t *ins) {
    if (ins->kind != K_REAL)
        return 0;
    const char *b = ins->base;
    int bytes = 4;
    if (strcmp(b, "nop") == 0)
        bytes = 1;
    else if (strcmp(b, "ret") == 0)
        bytes = 1;
    else if (strcmp(b, "call") == 0)
        bytes = 5;
    else if (strcmp(b, "jmp") == 0)
        bytes = 5;
    else if (b[0] == 'j')
        bytes = 6;
    else if (strcmp(b, "push") == 0 || strcmp(b, "pop") == 0)
        bytes = 1;
    else if (strcmp(b, "mov") == 0 || strcmp(b, "movabs") == 0) {
        bool has_imm = false, has_mem = false;
        for (int i = 0; i < ins->num_operands; i++) {
            if (ins->operands[i].kind == OP_IMM)
                has_imm = true;
            if (ins->operands[i].kind == OP_MEM)
                has_mem = true;
        }
        bytes = 3;
        if (has_imm)
            bytes += 4;
        if (has_mem)
            bytes += 2;
    } else if (strcmp(b, "add") == 0 || strcmp(b, "sub") == 0 ||
               strcmp(b, "and") == 0 || strcmp(b, "or") == 0 ||
               strcmp(b, "xor") == 0 || strcmp(b, "cmp") == 0 ||
               strcmp(b, "test") == 0) {
        bool has_imm = false;
        for (int i = 0; i < ins->num_operands; i++)
            if (ins->operands[i].kind == OP_IMM)
                has_imm = true;
        bytes = 3 + (has_imm ? 3 : 0);
    } else if (strcmp(b, "inc") == 0 || strcmp(b, "dec") == 0)
        bytes = 3;
    else if (strcmp(b, "lea") == 0)
        bytes = 5;
    if (ins->suffix == 8)
        bytes += 1;
    if (bytes < 1)
        bytes = 1;
    if (bytes > 15)
        bytes = 15;
    return bytes;
}

static int compute_sizes_via_assembler(fn_range_t *fr) {
    static int call_counter = 0;
    int my = call_counter++;
    int cap = 1024, ni = 0;
    insn_t **insns = (insn_t **)malloc(cap * sizeof(insn_t *));
    if (!insns)
        return -1;
    for (insn_t *ins = fr->start->next;; ins = ins->next) {
        if (!ins->deleted && ins->kind == K_REAL) {
            if (ni == cap) {
                cap *= 2;
                insns = (insn_t **)realloc(insns, cap * sizeof(insn_t *));
                if (!insns)
                    return -1;
            }
            insns[ni++] = ins;
        }
        if (ins == fr->end || !ins->next)
            break;
    }
    if (ni == 0) {
        free(insns);
        return 0;
    }
    char tmp_s[64], tmp_o[64];
    snprintf(tmp_s, sizeof(tmp_s), "/tmp/osm_%d_%d.s", (int)getpid(), my);
    snprintf(tmp_o, sizeof(tmp_o), "/tmp/osm_%d_%d.o", (int)getpid(), my);
    FILE *f = fopen(tmp_s, "w");
    if (!f) {
        free(insns);
        return -1;
    }
    fprintf(f, ".text\n");
    for (int i = 0; i < ni; i++) {
        fprintf(f, "osm_lbl_%d:\n\t%s", i, insns[i]->mnemonic);
        for (int k = 0; k < insns[i]->num_operands; k++) {
            fprintf(f, "%s%s", k == 0 ? " " : ", ", insns[i]->operands[k].raw);
        }
        fprintf(f, "\n");
    }
    fprintf(f, "osm_lbl_%d:\n", ni);
    fclose(f);
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "as --64 -o %s %s 2>/dev/null", tmp_o, tmp_s);
    int rc = system(cmd);
    if (rc != 0) {
        unlink(tmp_s);
        free(insns);
        return -1;
    }
    bfd_init();
    bfd *abfd = bfd_openr(tmp_o, NULL);
    if (!abfd) {
        unlink(tmp_s);
        unlink(tmp_o);
        free(insns);
        return -1;
    }
    if (!bfd_check_format(abfd, bfd_object)) {
        bfd_close(abfd);
        unlink(tmp_s);
        unlink(tmp_o);
        free(insns);
        return -1;
    }
    long sz = bfd_get_symtab_upper_bound(abfd);
    if (sz <= 0) {
        bfd_close(abfd);
        unlink(tmp_s);
        unlink(tmp_o);
        free(insns);
        return -1;
    }
    asymbol **syms = (asymbol **)malloc(sz);
    long nsyms = bfd_canonicalize_symtab(abfd, syms);
    long *offs = (long *)calloc(ni + 1, sizeof(long));
    int *got = (int *)calloc(ni + 1, sizeof(int));
    for (long i = 0; i < nsyms; i++) {
        const char *nm = bfd_asymbol_name(syms[i]);
        if (strncmp(nm, "osm_lbl_", 8) == 0) {
            int idx = atoi(nm + 8);
            if (idx >= 0 && idx <= ni) {
                offs[idx] = (long)bfd_asymbol_value(syms[i]);
                got[idx] = 1;
            }
        }
    }
    free(syms);
    bfd_close(abfd);
    unlink(tmp_s);
    unlink(tmp_o);
    int all = 1;
    for (int i = 0; i <= ni; i++)
        if (!got[i]) {
            all = 0;
            break;
        }
    if (all) {
        for (int i = 0; i < ni; i++) {
            long s = offs[i + 1] - offs[i];
            if (s < 0)
                s = 0;
            if (s > 15)
                s = 15;
            insns[i]->est_size = (int)s;
        }
    }
    free(offs);
    free(got);
    free(insns);
    return all ? 0 : -1;
}

static void compute_sizes(ctx_t *ctx) {
    int nfn = 0;
    fn_range_t *fns = find_functions(ctx, &nfn);
    for (int i = 0; i < nfn; i++) {
        if (compute_sizes_via_assembler(&fns[i]) == 0)
            continue;
        for (insn_t *ins = fns[i].start;; ins = ins->next) {
            if (!ins->deleted && ins->kind == K_REAL && ins->est_size == 0)
                ins->est_size = est_size_heuristic(ins);
            if (ins == fns[i].end || !ins->next)
                break;
        }
    }
    for (insn_t *ins = ctx->head; ins; ins = ins->next)
        if (!ins->deleted && ins->kind == K_REAL && ins->est_size == 0)
            ins->est_size = est_size_heuristic(ins);
    free(fns);
}

static void pass_align_cmp_jcc(ctx_t *ctx) {
    int nfn = 0;
    fn_range_t *fns = find_functions(ctx, &nfn);
    for (int i = 0; i < nfn; i++) {
        long offset = 0;
        for (insn_t *ins = fns[i].start->next;; ins = ins->next) {
            if (!ins->deleted && ins->kind == K_REAL) {
                int sz =
                    ins->est_size > 0 ? ins->est_size : est_size_heuristic(ins);
                bool is_cmplike = (strcmp(ins->base, "cmp") == 0 ||
                                   strcmp(ins->base, "test") == 0 ||
                                   strcmp(ins->base, "add") == 0 ||
                                   strcmp(ins->base, "sub") == 0 ||
                                   strcmp(ins->base, "and") == 0 ||
                                   strcmp(ins->base, "inc") == 0 ||
                                   strcmp(ins->base, "dec") == 0);
                if (is_cmplike) {
                    insn_t *q = next_real(ins);
                    if (q && q->kind == K_REAL && q->base[0] == 'j' &&
                        strcmp(q->base, "jmp") != 0) {
                        int jsz = q->est_size > 0 ? q->est_size
                                                  : est_size_heuristic(q);
                        long start_byte = offset;
                        long end_byte = offset + sz + jsz - 1;
                        if ((start_byte / 32) != (end_byte / 32)) {
                            if (!ins->pre_directive) {
                                ins->pre_directive = str_dup_("\t.p2align 4\n");
                                long pad = ((offset + 15) & ~15L) - offset;
                                offset += pad;
                                ctx->stats.aligned_cmp_jcc++;
                            }
                        }
                    }
                }
                offset += sz;
            }
            if (ins == fns[i].end || !ins->next)
                break;
        }
    }
    free(fns);
}

static void pass_align_loops(ctx_t *ctx) {
    for (insn_t *lbl = ctx->head; lbl; lbl = lbl->next) {
        if (lbl->kind != K_LABEL)
            continue;
        const char *name = lbl->label_name;
        bool is_loop = false;
        for (insn_t *q = lbl->next; q; q = q->next) {
            if (q->deleted)
                continue;
            if (q->kind == K_DIRECTIVE && strstr(q->full_line, "@function"))
                break;
            if (q->kind != K_REAL)
                continue;
            if (q->base[0] != 'j')
                continue;
            for (int i = 0; i < q->num_operands; i++) {
                if (q->operands[i].kind == OP_LABEL &&
                    strcmp(q->operands[i].raw, name) == 0) {
                    is_loop = true;
                    break;
                }
            }
            if (is_loop)
                break;
        }
        if (!is_loop)
            continue;
        if (!lbl->pre_directive) {
            lbl->pre_directive = str_dup_("\t.p2align 4\n");
            ctx->stats.aligned_loops++;
        }
    }
}

static void emit_insn(FILE *out, const insn_t *ins) {
    if (ins->deleted)
        return;
    if (ins->pre_directive)
        fputs(ins->pre_directive, out);
    switch (ins->kind) {
    case K_BLANK:
    case K_COMMENT:
    case K_DIRECTIVE:
        fputs(ins->full_line, out);
        fputc('\n', out);
        return;
    case K_LABEL:
        fprintf(out, "%s:\n", ins->label_name);
        return;
    case K_REAL:
        if (!ins->dirty) {
            fputs(ins->full_line, out);
            fputc('\n', out);
            return;
        }
        fprintf(out, "\t%s", ins->mnemonic);
        for (int i = 0; i < ins->num_operands; i++) {
            fputs(i == 0 ? "\t" : ", ", out);
            fputs(ins->operands[i].raw, out);
        }
        fputc('\n', out);
        return;
    }
}

static const char OSM_RUNTIME_ASM[];

static int write_file(ctx_t *ctx, const char *path) {
    FILE *f = (strcmp(path, "-") == 0) ? stdout : fopen(path, "w");
    if (!f) {
        fprintf(stderr, "osm: cannot write '%s': %s\n", path, strerror(errno));
        return -1;
    }
    int n = 0;
    for (insn_t *ins = ctx->head; ins; ins = ins->next) {
        if (!ins->deleted && ins->kind == K_REAL)
            n++;
        emit_insn(f, ins);
    }
    ctx->stats.total_output_insns = n;
    if (ctx->stats.parallelized > 0)
        fputs(OSM_RUNTIME_ASM, f);
    if (f != stdout)
        fclose(f);
    return 0;
}

static const char OSM_RUNTIME_ASM[] =
    "\t.text\n"
    "\t.p2align 4\n"
    "\t.type\tosm_thread_main, @function\n"
    "osm_thread_main:\n"
    "\tpushq\t%rbx\n"
    "\tmovq\t%rdi, %rbx\n"
    "\tmovq\t8(%rdi), %rdi\n"
    "\tcall\t*(%rbx)\n"
    "\tmovq\t%rax, 16(%rbx)\n"
    "\txorl\t%eax, %eax\n"
    "\tpopq\t%rbx\n"
    "\tret\n"
    "\t.size\tosm_thread_main, .-osm_thread_main\n"
    "\t.p2align 4\n"
    "\t.globl\tosm_pair\n"
    "\t.type\tosm_pair, @function\n"
    "osm_pair:\n"
    "\tpushq\t%r14\n"
    "\tmovq\t%rdx, %r14\n"
    "\tpushq\t%r13\n"
    "\tmovq\t%rcx, %r13\n"
    "\tpushq\t%r12\n"
    "\tmovq\t%r8, %r12\n"
    "\tpushq\t%rbp\n"
    "\tmovq\t%rsi, %rbp\n"
    "\tpushq\t%rbx\n"
    "\tmovq\t%rdi, %rbx\n"
    "\tsubq\t$48, %rsp\n"
    "\tmovl\tosm_active(%rip), %eax\n"
    ".Losm_cas_loop:\n"
    "\tcmpl\t$7, %eax\n"
    "\tjg\t.Losm_serial\n"
    "\tleal\t1(%rax), %edx\n"
    "\tlock cmpxchgl\t%edx, osm_active(%rip)\n"
    "\tjne\t.Losm_cas_loop\n"
    "\txorl\t%esi, %esi\n"
    "\tleaq\t16(%rsp), %rcx\n"
    "\tleaq\t8(%rsp), %rdi\n"
    "\tmovq\t%rbx, 16(%rsp)\n"
    "\tleaq\tosm_thread_main(%rip), %rdx\n"
    "\tmovq\t%rbp, 24(%rsp)\n"
    "\tmovq\t$0, 32(%rsp)\n"
    "\tcall\tpthread_create@PLT\n"
    "\ttestl\t%eax, %eax\n"
    "\tje\t.Losm_joined\n"
    "\tmovq\t%rbp, %rdi\n"
    "\tcall\t*%rbx\n"
    "\tmovq\t%r14, %rdi\n"
    "\tmovq\t%rax, 0(%r13)\n"
    "\tcall\t*%rbx\n"
    "\tmovq\t%rax, (%r12)\n"
    ".Losm_dec:\n"
    "\tlock subl\t$1, osm_active(%rip)\n"
    "\tjmp\t.Losm_ret\n"
    "\t.p2align 4,,10\n"
    ".Losm_serial:\n"
    "\tmovq\t%rbp, %rdi\n"
    "\tcall\t*%rbx\n"
    "\tmovq\t%r14, %rdi\n"
    "\tmovq\t%rax, 0(%r13)\n"
    "\tcall\t*%rbx\n"
    "\tmovq\t%rax, (%r12)\n"
    ".Losm_ret:\n"
    "\taddq\t$48, %rsp\n"
    "\tpopq\t%rbx\n"
    "\tpopq\t%rbp\n"
    "\tpopq\t%r12\n"
    "\tpopq\t%r13\n"
    "\tpopq\t%r14\n"
    "\tret\n"
    "\t.p2align 4,,10\n"
    ".Losm_joined:\n"
    "\tmovq\t%r14, %rdi\n"
    "\tcall\t*%rbx\n"
    "\tmovq\t8(%rsp), %rdi\n"
    "\txorl\t%esi, %esi\n"
    "\tmovq\t%rax, (%r12)\n"
    "\tcall\tpthread_join@PLT\n"
    "\tmovq\t32(%rsp), %rax\n"
    "\tmovq\t%rax, 0(%r13)\n"
    "\tjmp\t.Losm_dec\n"
    "\t.size\tosm_pair, .-osm_pair\n"
    "\t.local\tosm_active\n"
    "\t.comm\tosm_active,4,4\n";

static const char OSM_RUNTIME_SRC[] =
    "\n"
    "#include <pthread.h>\n"
    "#include <stdatomic.h>\n"
    "#include <stddef.h>\n"
    "#define OSM_MAX_WORKERS 8\n"
    "typedef long (*osm_fn1_t)(long);\n"
    "struct osm_task { osm_fn1_t fn; long arg; long result; };\n"
    "static atomic_int osm_active = 0;\n"
    "static void *osm_thread_main(void *p) {\n"
    "    struct osm_task *t = (struct osm_task *)p;\n"
    "    t->result = t->fn(t->arg); return NULL;\n"
    "}\n"
    "void osm_pair(osm_fn1_t fn, long a, long b, long *out_a, long *out_b) {\n"
    "    int active = atomic_load_explicit(&osm_active, "
    "memory_order_relaxed);\n"
    "    int reserved = 0;\n"
    "    while (active < OSM_MAX_WORKERS) {\n"
    "        if (atomic_compare_exchange_weak_explicit(&osm_active, &active,\n"
    "                active + 1, memory_order_acq_rel, memory_order_relaxed))\n"
    "            { reserved = 1; break; }\n"
    "    }\n"
    "    if (!reserved) { *out_a = fn(a); *out_b = fn(b); return; }\n"
    "    struct osm_task task = { fn, a, 0 };\n"
    "    pthread_t tid;\n"
    "    if (pthread_create(&tid, NULL, osm_thread_main, &task) == 0) {\n"
    "        *out_b = fn(b); pthread_join(tid, NULL); *out_a = task.result;\n"
    "    } else { *out_a = fn(a); *out_b = fn(b); }\n"
    "    atomic_fetch_sub_explicit(&osm_active, 1, memory_order_acq_rel);\n"
    "}\n";

static void usage(FILE *f, const char *prog) {
    fprintf(
        f,
        "osm " OSM_VERSION " — x86_64 .s post-pass optimizer (MAO-inspired)\n"
        "\n"
        "Usage: %s INPUT.s -o OUTPUT.s [options]\n"
        "       %s INPUT.s              (writes to stdout)\n"
        "       %s -                    (read stdin, write stdout)\n"
        "\n"
        "Options:\n"
        "  -o FILE             write output to FILE  (use '-' for stdout)\n"
        "  --no-align          skip cmp/jcc and loop alignment passes\n"
        "  --no-uop-compress   skip mov$0->xor and cmp$0->test rewrites\n"
        "  --no-stlf           skip store-to-load-forwarding bypass\n"
        "  --no-frame-omit     keep dead pushq %%rbp/movq %%rsp,%%rbp "
        "prologues\n"
        "  --no-tail-call      keep call X; ret  pairs (don't convert to jmp)\n"
        "  --no-schedule       skip single-port (P0/P1) cluster breaker\n"
        "  --no-cmov           skip if/else diamond -> cmov rewriting\n"
        "  --no-rat-stall      skip partial-register stall xor-insertion\n"
        "  --no-dag-schedule   skip dependence-height list scheduler\n"
        "  --no-vzeroupper     skip AVX-SSE transition guard insertion\n"
        "  --pref-alias        inject NOPs to avoid prefetch load aliasing\n"
        "  --branch-sep        inject NOPs to separate close branches\n"
        "  --dce               run local dead code elimination\n"
        "  --inc2add           convert inc/dec to add/sub\n"
        "  --prefetch-nta      use prefetchnta instead of prefetcht0\n"
        "  --nop-killer        remove compiler-generated NOPs\n"
        "  --strength-reduce   convert imul by constant to lea/shift chains\n"
        "  --dep-break         canonicalize dependency-breaking zero idioms\n"
        "  --movzx-fold        eliminate redundant zero-extension chains\n"
        "  --mem-fold          fold load+ALU into memory-operand ALU "
        "(micro-fuse)\n"
        "  --jump-thread       thread branches past unconditional trampolines\n"
        "  --lea-load-fuse     sink LEA address computation into subsequent "
        "load\n"
        "  --prefetch          inject prefetcht0 in loops with indexed loads\n"
        "  --rebind            experimental: rebind chains to globally dead "
        "regs\n"
        "  --parallel          rewrite call/call pairs to osm_pair (link "
        "osm_runtime.o"
        ")\n"
        "  --passes N          iterate peephole driver up to N times (default "
        "4)\n"
        "  --stats             print optimization counts to stderr\n"
        "  --verbose           verbose progress\n"
        "  --emit-runtime      write osm_runtime.c to stdout and exit\n"
        "  --version           print version and exit\n"
        "  -h, --help          this message\n",
        prog, prog, prog);
}

static void tufte_progress(FILE *f, const stats_t *s) {
    int in = s->total_input_insns, out = s->total_output_insns;
    int cut = in - out;
    double pct = in > 0 ? 100.0 * cut / in : 0.0;
    fprintf(f, "  osm  %d insns \u2192 %d insns", in, out);
    if (cut > 0)
        fprintf(f, "  \033[1;32m(%+d, %.1f%% smaller)\033[0m", -cut, pct);
    else if (cut < 0)
        fprintf(f, "  \033[1;33m(%+d, larger)\033[0m", -cut);
    else
        fprintf(f, "  (no change)");
    fprintf(f, "  [%d rounds]\n", s->passes_run);
    static const struct {
        const char *label;
        size_t off;
    } fires[] = {{"rebound", offsetof(stats_t, rebound)},
                 {"dag-sched", offsetof(stats_t, dag_scheduled)},
                 {"align-loop", offsetof(stats_t, aligned_loops)},
                 {"align-fuse", offsetof(stats_t, aligned_cmp_jcc)},
                 {"branch-sep", offsetof(stats_t, branch_sep_nops)},
                 {"prefetch", offsetof(stats_t, prefetch_inserted)},
                 {"stlf-bypass", offsetof(stats_t, stlf_bypassed)},
                 {"strength", offsetof(stats_t, strength_reduced)},
                 {"dep-break", offsetof(stats_t, dep_breaks)},
                 {"movzx-fold", offsetof(stats_t, movzx_folded)},
                 {"mem-fold", offsetof(stats_t, mem_folded)},
                 {"lea-fuse", offsetof(stats_t, lea_load_fused)},
                 {"jump-thread", offsetof(stats_t, jumps_threaded)},
                 {"tail-call", offsetof(stats_t, tail_calls)},
                 {"frame-omit", offsetof(stats_t, frame_omitted)},
                 {"cmov", offsetof(stats_t, cmov_converted)},
                 {"parallel", offsetof(stats_t, parallelized)},
                 {"vzeroupper", offsetof(stats_t, vzeroupper_inserted)},
                 {"rat-stall", offsetof(stats_t, rat_stalls_fixed)},
                 {"redmov", offsetof(stats_t, redmov)},
                 {"redtest", offsetof(stats_t, redtest)},
                 {"addadd", offsetof(stats_t, addadd)},
                 {"uop-compress", offsetof(stats_t, uop_compressed)},
                 {"dce", offsetof(stats_t, dce_deleted)},
                 {"nop-kill", offsetof(stats_t, nop_killer)},
                 {"pref-alias", offsetof(stats_t, pref_alias_nops)},
                 {"inc2add", offsetof(stats_t, inc2add)},
                 {"zee", offsetof(stats_t, zee)},
                 {"self-mov", offsetof(stats_t, self_mov)},
                 {"missdisp", offsetof(stats_t, missdisp)},
                 {"add2inc", offsetof(stats_t, add2inc)},
                 {"harvest", offsetof(stats_t, rbp_harvested)},
                 {"lea-simpl", offsetof(stats_t, lea_simplified)},
                 {"st-ld-fwd", offsetof(stats_t, store_load_fwd)},
                 {"sub2cmp", offsetof(stats_t, sub_to_cmp)},
                 {"test-fold", offsetof(stats_t, test_folded)},
                 {"const-fold", offsetof(stats_t, const_folded)},
                 {"push-pop", offsetof(stats_t, push_pop_elim)},
                 {"sign-ext", offsetof(stats_t, sign_ext_folded)},
                 {"neg2sub", offsetof(stats_t, neg_to_sub)},
                 {"dbl-branch", offsetof(stats_t, double_branch)},
                 {"movabs", offsetof(stats_t, movabs_shrunk)},
                 {NULL, 0}};
    fprintf(f, "  ");
    int col = 2;
    for (int i = 0; fires[i].label; i++) {
        int v = *(int *)((const char *)s + fires[i].off);
        if (v == 0)
            continue;
        char buf[48];
        int len = snprintf(buf, sizeof(buf), "%s:%d", fires[i].label, v);
        if (col + len + 1 > 78) {
            fprintf(f, "\n  ");
            col = 2;
        }
        fprintf(f, "%s ", buf);
        col += len + 1;
    }
    fprintf(f, "\n\n");
}

static void interactive_tui(ctx_t *ctx, char **in_path_ptr,
                            char **out_path_ptr) {
    (void)ctx;
    fprintf(stderr,
            "\n  \033[1mosm\033[0m \u2014 x86_64 post-pass optimizer\n\n");
    char in_buf[1024];
    fprintf(stderr, "  input .s:  ");
    fflush(stderr);
    if (!fgets(in_buf, sizeof(in_buf), stdin))
        return;
    in_buf[strcspn(in_buf, "\n")] = 0;
    *in_path_ptr = strdup(in_buf);
    char out_buf[1024];
    fprintf(stderr, "  output .s: ");
    fflush(stderr);
    if (!fgets(out_buf, sizeof(out_buf), stdin))
        return;
    out_buf[strcspn(out_buf, "\n")] = 0;
    *out_path_ptr = strdup(out_buf);
}

int main(int argc, char **argv) {
    const char *in_path = NULL;
    const char *out_path = "-";
    bool stats = true, verbose = false;
    int max_passes = 4;
    ctx_t ctx;
    memset(&ctx, 0, sizeof(ctx));
    if (argc == 1 && isatty(fileno(stdin))) {
        char *ipath = NULL, *opath = NULL;
        interactive_tui(&ctx, &ipath, &opath);
        if (ipath && strlen(ipath) > 0)
            in_path = ipath;
        if (opath && strlen(opath) > 0)
            out_path = opath;
        for (const cli_flag_t *f = CLI_FLAGS; f->flag; f++)
            *(bool *)((char *)&ctx + f->off) = f->def;
        ctx.max_passes = 4;
        if (in_path) {
            if (read_file(&ctx, in_path) != 0)
                return 2;
            run_passes(&ctx);
            compute_sizes(&ctx);
            pass_align_cmp_jcc(&ctx);
            pass_align_loops(&ctx);
            pass_pref_alias(&ctx);
            pass_branch_separator(&ctx);
            if (write_file(&ctx, out_path) != 0)
                return 3;
            tufte_progress(stderr, &ctx.stats);
            return 0;
        }
        return 1;
    }
    for (const cli_flag_t *f = CLI_FLAGS; f->flag; f++)
        *(bool *)((char *)&ctx + f->off) = f->def;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            usage(stdout, argv[0]);
            return 0;
        }
        if (!strcmp(argv[i], "--version")) {
            printf("osm %s\n", OSM_VERSION);
            return 0;
        }
        if (!strcmp(argv[i], "--emit-runtime")) {
            fputs(OSM_RUNTIME_SRC, stdout);
            return 0;
        }
        if (!strcmp(argv[i], "-o") && i + 1 < argc) {
            out_path = argv[++i];
            continue;
        }
        if (!strcmp(argv[i], "--stats")) {
            stats = true;
            continue;
        }
        if (!strcmp(argv[i], "--verbose")) {
            verbose = true;
            continue;
        }
        if (!strcmp(argv[i], "--passes") && i + 1 < argc) {
            max_passes = atoi(argv[++i]);
            continue;
        }
        bool matched = false;
        for (const cli_flag_t *f = CLI_FLAGS; f->flag; f++) {
            if (!strcmp(argv[i], f->flag)) {
                *(bool *)((char *)&ctx + f->off) =
                    !strncmp(f->flag, "--no-", 5) ? false : true;
                matched = true;
                break;
            }
        }
        if (matched)
            continue;
        if (argv[i][0] == '-' && argv[i][1] != '\0' &&
            strcmp(argv[i], "-") != 0) {
            fprintf(stderr, "osm: unknown option '%s'\n", argv[i]);
            usage(stderr, argv[0]);
            return 1;
        }
        if (!in_path) {
            in_path = argv[i];
            continue;
        }
        fprintf(stderr, "osm: extra positional argument '%s'\n", argv[i]);
        return 1;
    }
    if (!in_path) {
        usage(stderr, argv[0]);
        return 1;
    }
    ctx.verbose = verbose;
    ctx.max_passes = max_passes > 0 ? max_passes : 4;
    if (read_file(&ctx, in_path) != 0)
        return 2;
    run_passes(&ctx);
    if (ctx.do_align) {
        compute_sizes(&ctx);
        pass_align_cmp_jcc(&ctx);
        pass_align_loops(&ctx);
    }
    if (ctx.do_pref_alias) {
        compute_sizes(&ctx);
        pass_pref_alias(&ctx);
    }
    if (ctx.do_branch_sep) {
        compute_sizes(&ctx);
        pass_branch_separator(&ctx);
    }
    if (write_file(&ctx, out_path) != 0)
        return 3;
    if (stats)
        tufte_progress(stderr, &ctx.stats);
    return 0;
}

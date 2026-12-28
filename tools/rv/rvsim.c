// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Runs one bare-metal RV32IMAFC program and counts: instructions per function,
// and the cache lines that the ESP32-P4's caches would fetch (L1 data 64 KB in
// 2 ways of 64-byte lines, L2 256 KB in 8 ways of 128-byte lines). It answers
// "is this loop shorter on the badge?" on the PC, with the badge's compiler.
// The tests for correct results are the program's own.
// A whole engine with files: tools/rv/engine.
//
// Usage: rvsim program.elf [input file, mapped at 0x20000000]
// The program ends with ecall; a7 = 1 writes a0 as a number first, a7 = 2 the
// string at a0, a7 = 6 writes the counts since the last time under the name at a0, a7 = 7 says that a0 to a1 is
// internal memory, a7 = 3 starts the counts, a7 = 4 stops them, a7 = 5 writes a picture, a7 = 0 ends.
#include <signal.h>
#include <elf.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#define RAM_BASE 0x10000000u
#define RAM_SIZE 0x06000000u
#define IN_BASE 0x20000000u

static uint8_t *ram, *in;
static uint32_t in_size;
static uint32_t x[33];
static union { uint32_t u; float f; } f[32];
static uint64_t count, mem_reads, mem_writes, l1_miss, l2_miss, fdivs, branches_taken;
static uint32_t* hist;  // one counter per half-word of RAM
static uint32_t* hist_miss;
static uint32_t* hist_code;  // lines of code that came from PSRAM
static uint64_t code_miss, l1i_miss;
static int counting;

typedef struct { uint32_t tag[8]; uint32_t age[8]; } Set;
static Set l1[512], l2[512], l1i[64];
static uint32_t tick;
static int touch(Set* sets, unsigned nsets, unsigned ways, uint32_t line) {
    Set* s = &sets[line % nsets];
    unsigned old = 0;
    for (unsigned w = 0; w < ways; ++w) {
        if (s->tag[w] == line + 1) { s->age[w] = ++tick; return 1; }
        if (s->age[w] < s->age[old]) old = w;
    }
    s->tag[old] = line + 1; s->age[old] = ++tick;
    return 0;
}
static uint32_t pc;
static uint32_t inner_from, inner_to;  // internal memory: a miss of the first cache ends there
static uint64_t inner_miss;
static inline void part_count(int what);
// ---- A heap that is checked (tools/rv/play.sh with CHECK=1) ----
// Blocks are never given out twice, and stand apart: every access outside a block, or to a freed one, is reported with
// the code addresses on the stack. It sees the 32-bit code itself, which a sanitizer on the PC does not.
#define HEAP_BASE 0x40000000u
#define HEAP_SIZE 0x70000000u
static uint8_t *heap, *state;  // of each byte: 0 never given out, 1 in use, 2 freed
static uint32_t heap_top = 64, guard_from, guard_to;
static void wrong(const char* what, uint32_t a, unsigned n);
static uint32_t heap_malloc(uint32_t n, uint32_t align) {
    if (!heap) {
        heap  = mmap(0, HEAP_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        state = mmap(0, HEAP_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    }
    if (align < 16) align = 16;
    const uint32_t p = (heap_top + 64 + align - 1) & ~(align - 1);
    if (p + n + 64 > HEAP_SIZE) { fprintf(stderr, "the checked heap is full\n"); exit(2); }
    memcpy(heap + p - 4, &n, 4);
    memset(state + p, 1, n);
    memset(heap + p, 0xa5, n);
    heap_top = p + n + 64;
    return HEAP_BASE + p;
}
static uint32_t heap_size(uint32_t a) { uint32_t n; memcpy(&n, heap + (a - HEAP_BASE) - 4, 4); return n; }
static void heap_free(uint32_t a) {
    if (!a) return;
    if (a - HEAP_BASE >= heap_top || state[a - HEAP_BASE] != 1) { if (heap_size(a)) wrong("free of what is not in use", a, 0); return; }
    memset(state + (a - HEAP_BASE), 2, heap_size(a));
}
static void* at(uint32_t a, unsigned n, int write) {
    if (a - HEAP_BASE < heap_top) {
        const uint8_t* s = state + (a - HEAP_BASE);
        if (s[0] != 1 || (write && s[n - 1] != 1)) wrong(write ? "WRITE" : "read", a, n);
        return heap + (a - HEAP_BASE);
    }
    if (write && a - guard_from < guard_to - guard_from) wrong("WRITE behind the plugin's memory", a, n);
    if (counting) {
        if (write) ++mem_writes; else ++mem_reads;
        if (!touch(l1, 512, 2, a >> 6)) {
            ++l1_miss;
            if (a - inner_from < inner_to - inner_from) ++inner_miss;
            else if (!touch(l2, 256, 8, a >> 7)) { ++l2_miss; ++hist_miss[(pc - RAM_BASE) >> 1]; part_count(1); }
        }
    }
    if (a - RAM_BASE <= RAM_SIZE - n) return ram + (a - RAM_BASE);
    if (a - IN_BASE < in_size) return in + (a - IN_BASE);
    fprintf(stderr, "bad address %08x at pc %08x\n", a, pc); exit(2);
}
// The clock that a program reads (mcycle): what the counts cost on the badge. RVSIM_COST=instruction,L1 miss,L2 miss,division
static double cost[4] = {1.3, 10, 187, 10};
static int paused;  // work of the other core
static uint64_t steps;  // before the counts start
static uint64_t cycles(void) {
    return steps + (uint64_t)(count * cost[0] + (l1_miss + l1i_miss) * cost[1] + (l2_miss + code_miss) * cost[2] + fdivs * cost[3]);
}
// RVSIM_WATCH=<address of a function in hex>: who calls it, how often, and the sum of the third argument (memset, memcpy)
static uint32_t watch;
static struct { uint32_t from; uint64_t calls, sum; } seen[4096];
static void watched(uint32_t from, uint32_t n) {
    unsigned k = 0;
    while (seen[k].from && seen[k].from != from && k < 4095) ++k;
    seen[k].from = from; ++seen[k].calls; seen[k].sum += n;
}
// RVSIM_PART=<address of a small number in hex>: the counts by its value too, for the first 4 MB (code)
#define PART_CODE (4u << 20)
static uint32_t part_at;
static uint32_t (*by_part[3])[PART_CODE / 2];
static inline void part_count(int what) {
    if (!part_at || pc - RAM_BASE >= PART_CODE) return;
    ++by_part[what][*(uint32_t*)(ram + (part_at - RAM_BASE)) & 15][(pc - RAM_BASE) >> 1];
}
static uint32_t ld(uint32_t a, int fn) {
    switch (fn) {
        case 0: return (uint32_t)(int32_t) * (int8_t*)at(a, 1, 0);
        case 1: { int16_t v; memcpy(&v, at(a, 2, 0), 2); return (uint32_t)(int32_t)v; }
        case 2: { uint32_t v; memcpy(&v, at(a, 4, 0), 4); return v; }
        case 4: return *(uint8_t*)at(a, 1, 0);
        case 5: { uint16_t v; memcpy(&v, at(a, 2, 0), 2); return v; }
    }
    fprintf(stderr, "bad load at %08x\n", pc); exit(2);
}
static void st(uint32_t a, uint32_t v, int fn) { memcpy(at(a, 1u << fn, 1), &v, 1u << fn); }
static int32_t sx(uint32_t v, int bits) { return (int32_t)(v << (32 - bits)) >> (32 - bits); }
#define B(i, h, l) (((i) >> (l)) & ((1u << ((h) - (l) + 1)) - 1))
static void bad(uint32_t i) { fprintf(stderr, "bad instruction %08x at %08x\n", i, pc); exit(2); }

static uint32_t alu(uint32_t a, uint32_t b, int fn, int alt) {
    switch (fn) {
        case 0: return alt ? a - b : a + b;
        case 1: return a << (b & 31);
        case 2: return (int32_t)a < (int32_t)b;
        case 3: return a < b;
        case 4: return a ^ b;
        case 5: return alt ? (uint32_t)((int32_t)a >> (b & 31)) : a >> (b & 31);
        case 6: return a | b;
        default: return a & b;
    }
}
static uint32_t muldiv(uint32_t a, uint32_t b, int fn) {
    const int32_t sa = (int32_t)a, sb = (int32_t)b;
    switch (fn) {
        case 0: return a * b;
        case 1: return (uint32_t)(((int64_t)sa * sb) >> 32);
        case 2: return (uint32_t)(((int64_t)sa * (uint64_t)b) >> 32);
        case 3: return (uint32_t)(((uint64_t)a * b) >> 32);
        case 4: return b == 0 ? ~0u : (a == 0x80000000u && b == ~0u) ? a : (uint32_t)(sa / sb);
        case 5: return b == 0 ? ~0u : a / b;
        case 6: return b == 0 ? a : (a == 0x80000000u && b == ~0u) ? 0 : (uint32_t)(sa % sb);
        default: return b == 0 ? a : a % b;
    }
}
static int branch(uint32_t a, uint32_t b, int fn) {
    switch (fn) {
        case 0: return a == b;
        case 1: return a != b;
        case 4: return (int32_t)a < (int32_t)b;
        case 5: return (int32_t)a >= (int32_t)b;
        case 6: return a < b;
        default: return a >= b;
    }
}
static uint32_t toint(float v, int rm, int uns) {
    double d = v;
    if (isnan(v)) return uns ? ~0u : 0x7fffffffu;
    d = rm == 1 ? trunc(d) : rm == 2 ? floor(d) : rm == 3 ? ceil(d) : rm == 4 ? round(d) : nearbyint(d);
    if (uns) return d <= 0 ? 0 : d >= 4294967295.0 ? ~0u : (uint32_t)d;
    return d <= -2147483648.0 ? 0x80000000u : d >= 2147483647.0 ? 0x7fffffffu : (uint32_t)(int32_t)d;
}
static void fop(uint32_t i) {
    const int rd = B(i, 11, 7), r1 = B(i, 19, 15), r2 = B(i, 24, 20), rm = B(i, 14, 12);
    const float a = f[r1].f, b = f[r2].f;
    switch (B(i, 31, 25)) {
        case 0x00: f[rd].f = a + b; return;
        case 0x04: f[rd].f = a - b; return;
        case 0x08: f[rd].f = a * b; return;
        case 0x0c: f[rd].f = a / b; fdivs += counting; return;
        case 0x2c: f[rd].f = sqrtf(a); fdivs += counting; return;
        case 0x10: {
            const uint32_t s = f[r2].u & 0x80000000u, v = f[r1].u;
            f[rd].u = rm == 0 ? ((v & 0x7fffffffu) | s)
                    : rm == 1 ? ((v & 0x7fffffffu) | (s ^ 0x80000000u)) : (v ^ s);
            return;
        }
        case 0x14: f[rd].f = isnan(a) ? b : isnan(b) ? a : rm ? (a > b ? a : b) : (a < b ? a : b); return;
        case 0x50: x[rd ? rd : 32] = rm == 2 ? a == b : rm == 1 ? a < b : a <= b; return;
        case 0x60: x[rd ? rd : 32] = toint(a, rm, r2); return;
        case 0x68: f[rd].f = r2 ? (float)x[r1] : (float)(int32_t)x[r1]; return;
        case 0x70:
            if (rm) bad(i);
            x[rd ? rd : 32] = f[r1].u; return;
        case 0x78: f[rd].u = x[r1]; return;
    }
    bad(i);
}

// The vector instructions: read from the disassembly (RVSIM_PIE=<objdump -d | grep esp.>), done as the ESP32-P4's
// manual says. RVSIM_SATURATE=1: results stop at the ends of the number, otherwise they wrap. The badge's chip
// stops in vmul.u16 (seen there): a program should give the same with both.
typedef union { uint8_t b[16]; uint16_t h[8]; int16_t sh[8]; uint32_t w[4]; } Vec;
static Vec q[8];
static uint32_t sar, sar_bytes;
static int saturate;
typedef struct { char name[24]; char kind[5]; int v[5]; int n; } Pie;
static Pie* pie;         // one for each half-word of RAM, or none
static uint64_t pies;
static void load_pie(const char* file) {
    static const char* const abi[32] = {"zero","ra","sp","gp","tp","t0","t1","t2","s0","s1","a0","a1","a2","a3","a4","a5",
        "a6","a7","s2","s3","s4","s5","s6","s7","s8","s9","s10","s11","t3","t4","t5","t6"};
    FILE* f = fopen(file, "r"); if (!f) return;
    pie = calloc(1 << 21, sizeof(Pie));
    char line[256];
    while (fgets(line, sizeof line, f)) {
        unsigned a, code; char name[32], ops[128] = "";
        if (sscanf(line, " %x: %x %31s %127[^\n]", &a, &code, name, ops) < 3 || strncmp(name, "esp.", 4)) continue;
        Pie* p = &pie[(a - RAM_BASE) >> 1];
        snprintf(p->name, sizeof p->name, "%s", name + 4);
        for (char* t = strtok(ops, ", \t"); t && p->n < 5; t = strtok(0, ", \t")) {
            int r = -1;
            for (int k = 0; k < 32; ++k) if (!strcmp(t, abi[k])) r = k;
            if (r >= 0) { p->kind[p->n] = 'r'; p->v[p->n++] = r; }
            else if (t[0] == 'q') { p->kind[p->n] = 'q'; p->v[p->n++] = atoi(t + 1); }
            else { p->kind[p->n] = 'i'; p->v[p->n++] = atoi(t); }
        }
    }
    fclose(f);
}
static int32_t fit(int32_t v, int lo, int hi) { return saturate ? (v < lo ? lo : v > hi ? hi : v) : v; }
static void vector(void) {
    const Pie* p = pie && pc - RAM_BASE < 1u << 22 ? &pie[(pc - RAM_BASE) >> 1] : 0;
    if (!p || !p->name[0]) { fprintf(stderr, "bad vector instruction at %08x\n", pc); exit(2); }
    const char* n = p->name; const int* v = p->v;
    pies += counting;
#define IS(s) (!strcmp(n, s))
    if (IS("movx.w.sar")) { sar = x[v[0]] & 63; return; }
    if (IS("vld.128.ip")) { memcpy(&q[v[0]], at(x[v[1]] & ~15u, 16, 0), 16); x[v[1]] += v[2]; return; }
    if (IS("vst.128.ip")) { memcpy(at(x[v[1]] & ~15u, 16, 1), &q[v[0]], 16); x[v[1]] += v[2]; return; }
    if (IS("vldbc.16.ip")) { uint16_t t; memcpy(&t, at(x[v[1]] & ~1u, 2, 0), 2); for (int k = 0; k < 8; ++k) q[v[0]].h[k] = t; x[v[1]] += v[2]; return; }
    if (IS("ldxq.32")) { memcpy(&q[v[0]].w[v[3]], at(x[v[2]] + q[v[1]].h[v[4]] * 4u, 4, 0), 4); return; }
    if (IS("movx.w.sar.bytes")) { sar_bytes = x[v[0]] & 15; return; }
    if (IS("src.q")) { uint8_t two[32]; memcpy(two, &q[v[1]], 16); memcpy(two + 16, &q[v[2]], 16); memcpy(&q[v[0]], two + sar_bytes, 16); return; }
    if (IS("zero.q")) { memset(&q[v[0]], 0, 16); return; }
    Vec r, a = q[v[0]], b = q[v[1]], c = q[p->n > 2 && p->kind[2] == 'q' ? v[2] : 0];
    if (IS("vzip.16")) { for (int k = 0; k < 4; ++k) { r.h[k * 2] = a.h[k]; r.h[k * 2 + 1] = b.h[k]; c.h[k * 2] = a.h[k + 4]; c.h[k * 2 + 1] = b.h[k + 4]; } q[v[0]] = r; q[v[1]] = c; return; }
    if (IS("vunzip.16")) { for (int k = 0; k < 4; ++k) { r.h[k] = a.h[k * 2]; r.h[k + 4] = b.h[k * 2]; c.h[k] = a.h[k * 2 + 1]; c.h[k + 4] = b.h[k * 2 + 1]; } q[v[0]] = r; q[v[1]] = c; return; }
    if (IS("vunzip.8")) { for (int k = 0; k < 8; ++k) { r.b[k] = a.b[k * 2]; r.b[k + 8] = b.b[k * 2]; c.b[k] = a.b[k * 2 + 1]; c.b[k + 8] = b.b[k * 2 + 1]; } q[v[0]] = r; q[v[1]] = c; return; }
    for (int k = 0; k < 8; ++k) {
        if (IS("vmul.u16")) { const uint32_t m = ((uint32_t)b.h[k] * c.h[k]) >> sar; r.h[k] = saturate && m > 65535 ? 65535 : m; }
        else if (IS("vmul.s16")) r.h[k] = fit(((int32_t)b.sh[k] * c.sh[k]) >> sar, -32768, 32767);
        else if (IS("vadd.u16")) r.h[k] = saturate && b.h[k] + c.h[k] > 65535 ? 65535 : b.h[k] + c.h[k];
        else if (IS("vadd.s16")) r.h[k] = fit(b.sh[k] + c.sh[k], -32768, 32767);
        else if (IS("vsub.s16")) r.h[k] = fit(b.sh[k] - c.sh[k], -32768, 32767);
        else if (IS("vsadds.s16")) r.h[k] = fit(b.sh[k] + (int16_t)x[v[2]], -32768, 32767);
        else if (IS("vmin.s16")) r.h[k] = b.sh[k] < c.sh[k] ? b.sh[k] : c.sh[k];
        else if (IS("vmax.s16")) r.h[k] = b.sh[k] > c.sh[k] ? b.sh[k] : c.sh[k];
        else if (IS("vmin.u16")) r.h[k] = b.h[k] < c.h[k] ? b.h[k] : c.h[k];
        else if (IS("vcmp.gt.u16")) r.h[k] = b.h[k] > c.h[k] ? 65535 : 0;
        else if (IS("andq")) r.h[k] = b.h[k] & c.h[k];
        else if (IS("orq")) r.h[k] = b.h[k] | c.h[k];
        else if (IS("xorq")) r.h[k] = b.h[k] ^ c.h[k];
        else if (IS("vsrd.32")) { if (k < 4) { const int s = (int32_t)(c.w[k] << 26) >> 26; r.w[k] = s < 0 ? b.w[k] << -s : b.w[k] >> s; } }
        else { fprintf(stderr, "unknown vector instruction %s at %08x\n", n, pc); exit(2); }
    }
    q[v[0]] = r;
}

static void report(void) {
    printf("instructions %llu loads %llu stores %llu L1 misses %llu L2 misses %llu fdiv %llu taken %llu L1 code %llu L2 code %llu\n",
           (unsigned long long)count, (unsigned long long)mem_reads, (unsigned long long)mem_writes,
           (unsigned long long)l1_miss, (unsigned long long)l2_miss, (unsigned long long)fdivs,
           (unsigned long long)branches_taken, (unsigned long long)l1i_miss, (unsigned long long)code_miss);
}

static void by_function(const uint8_t* elf) {
    static int done;
    if (done++) return;
    const Elf32_Ehdr* h = (const Elf32_Ehdr*)elf;
    report();
    for (int k = 0; k < h->e_shnum; ++k) {
        const Elf32_Shdr* s = (const Elf32_Shdr*)(elf + h->e_shoff) + k;
        if (s->sh_type != SHT_SYMTAB) continue;
        const char* str = (const char*)elf + ((const Elf32_Shdr*)(elf + h->e_shoff))[s->sh_link].sh_offset;
        for (uint32_t q = 0; q < s->sh_size / sizeof(Elf32_Sym); ++q) {
            const Elf32_Sym* y = (const Elf32_Sym*)(elf + s->sh_offset) + q;
            if (ELF32_ST_TYPE(y->st_info) != STT_FUNC || !y->st_size) continue;
            uint64_t t = 0, m = 0, c = 0;
            for (uint32_t a = y->st_value; a < y->st_value + y->st_size; a += 2)
                t += hist[(a - RAM_BASE) >> 1], m += hist_miss[(a - RAM_BASE) >> 1], c += hist_code[(a - RAM_BASE) >> 1];
            for (int k = 0; part_at && k < 16 && y->st_value - RAM_BASE < PART_CODE; ++k) {
                uint64_t v[3] = {0};
                for (int j = 0; j < 3; ++j)
                    for (uint32_t a = y->st_value; a < y->st_value + y->st_size; a += 2) v[j] += by_part[j][k][(a - RAM_BASE) >> 1];
                if (v[0]) printf("Q %d %llu %llu %llu %s\n", k, (unsigned long long)v[0], (unsigned long long)v[1], (unsigned long long)v[2], str + y->st_name);
            }
            if (t) printf("F %10llu %8llu %8llu %s\n", (unsigned long long)t, (unsigned long long)m, (unsigned long long)c, str + y->st_name);
        }
    }
    for (unsigned k = 0; seen[k].from; ++k)
        printf("W %08x %llu %llu\n", seen[k].from, (unsigned long long)seen[k].calls, (unsigned long long)seen[k].sum);
    FILE* o = fopen("rvsim.hist", "w");
    for (uint32_t a = 0; o && a < RAM_SIZE / 2; ++a)
        if (hist[a]) fprintf(o, "%x %u %u %u\n", RAM_BASE + a * 2, hist[a], hist_miss[a], hist_code[a]);
    if (o) fclose(o);
}

// The files of the whole engine (tools/rv/engine): picolibc's flags to the PC's
// Memory for a file's bytes or a name
static void* host(uint32_t a, uint32_t n, int write) {
    if (a - HEAP_BASE < heap_top) {
        if (n && write) at(a, 1, 1), at(a + n - 1, 1, 1);
        return heap + (a - HEAP_BASE);
    }
    return ram + (a - RAM_BASE);
}

static uint32_t engine(int n, uint32_t a, uint32_t b, uint32_t c) {
    char* p = host(a, 0, 0);
    static DIR* dirs[64];
    switch (n) {
        case 100: return open(p, (b & 3) | (b & 0x40 ? O_CREAT : 0) | (b & 0x200 ? O_TRUNC : 0) | (b & 0x400 ? O_APPEND : 0), 0644);
        case 101: return close(a);
        case 102: return read(a, host(b, c, 1), c);
        case 103: return write(a, host(b, c, 0), c);
        case 104: return lseek(a, (int32_t)b, c);
        case 105: {
            struct stat s;
            if (stat(p, &s)) return -1;
            const uint32_t v[2] = {s.st_mode, (uint32_t)s.st_size};
            memcpy(host(b, 8, 1), v, 8);
            return 0;
        }
        case 106: return remove(p);
        case 107: return mkdir(p, 0755);
        case 108:
            for (int k = 0; k < 64; ++k)
                if (!dirs[k]) return (dirs[k] = opendir(p)) ? k : -1;
            return -1;
        case 109: {
            struct dirent* e = readdir(dirs[a]);
            if (!e) return 0;
            snprintf(host(b, 1, 1), 256, "%s", e->d_name);
            return 1;
        }
        case 110: closedir(dirs[a]); dirs[a] = 0; return 0;
        case 111: return getcwd(p, 256) ? 0 : -1;
        case 115: return rename(p, host(b, 0, 0));
    }
    return -1;
}

// Where does a run stand that does not come to an end? timeout(1) sends SIGTERM: one try prints where.
static volatile sig_atomic_t asked;
static void on_term(int n) { (void)n; asked = 1; }

static void wrong(const char* what, uint32_t a, unsigned n) {
    static uint32_t seen_pc[64]; static unsigned k;
    for (unsigned j = 0; j < k; j++) if (seen_pc[j] == pc) return;
    if (k == 64) return;
    seen_pc[k++] = pc;
    uint32_t b = a - HEAP_BASE, up = 0, size = 0;  // the block before it
    if (b < heap_top) { while (up < 4096 && up < b && !state[b - up]) up++; }
    if (b < heap_top && state[b - up]) { uint32_t c = b - up; while (c && state[c] == state[b - up]) c--; size = heap_size(HEAP_BASE + c + 1); }
    fprintf(stderr, "HEAP %s of %u at %08x (state %d, %u after a block of %u) pc %08x ra %08x:", what, n, a,
            b < heap_top ? state[b] : -1, up, size, pc, x[1]);
    const uint32_t end = RAM_BASE + RAM_SIZE - 4;
    for (uint32_t t = x[2], m = 0; t < end && t < x[2] + 4096 && m < 24; t += 4) {
        uint32_t v; memcpy(&v, ram + (t - RAM_BASE), 4);
        if (v - RAM_BASE < 0x1000000 && v % 2 == 0) fprintf(stderr, " %08x", v), m++;
    }
    fprintf(stderr, "\n");
}

int main(int argc, char** argv) {
    ram = calloc(1, RAM_SIZE);
    hist = calloc(RAM_SIZE / 2, 4);
    hist_miss = calloc(RAM_SIZE / 2, 4);
    hist_code = calloc(RAM_SIZE / 2, 4);
    if (getenv("RVSIM_COST")) sscanf(getenv("RVSIM_COST"), "%lf,%lf,%lf,%lf", &cost[0], &cost[1], &cost[2], &cost[3]);
    if (getenv("RVSIM_WATCH")) watch = strtoul(getenv("RVSIM_WATCH"), 0, 16);
    if (getenv("RVSIM_PART")) {
        part_at = strtoul(getenv("RVSIM_PART"), 0, 16);
        for (int k = 0; k < 3; ++k) by_part[k] = calloc(16, sizeof *by_part[k]);
    }
    uint32_t tls = 0;
    FILE* e = fopen(argv[1], "rb");
    if (!e || !ram || !hist) return 1;
    fseek(e, 0, SEEK_END); long n = ftell(e); rewind(e);
    uint8_t* elf = malloc(n); if (fread(elf, 1, n, e) != (size_t)n) return 1;
    Elf32_Ehdr* h = (Elf32_Ehdr*)elf;
    for (int k = 0; k < h->e_phnum; ++k) {
        Elf32_Phdr* p = (Elf32_Phdr*)(elf + h->e_phoff) + k;
        if (p->p_type == PT_TLS) {  // the one thread's storage, above the stack
            tls = RAM_BASE + RAM_SIZE - 0x10000;
            memcpy(ram + (tls - RAM_BASE), elf + p->p_offset, p->p_filesz);
        }
        if (p->p_type == PT_LOAD && p->p_memsz)
            memcpy(ram + (p->p_vaddr - RAM_BASE), elf + p->p_offset, p->p_filesz);
    }
    if (argc > 2) {
        FILE* g = fopen(argv[2], "rb"); if (!g) return 1;
        fseek(g, 0, SEEK_END); in_size = ftell(g); rewind(g);
        in = malloc(in_size); if (fread(in, 1, in_size, g) != in_size) return 1;
    }
    pc = h->e_entry;
    if (getenv("RVSIM_PIE")) load_pie(getenv("RVSIM_PIE"));
    saturate = getenv("RVSIM_SATURATE") != 0;
    x[2] = tls ? tls - 16 : RAM_BASE + RAM_SIZE - 16; x[4] = tls; x[10] = IN_BASE; x[11] = in_size;
    signal(SIGTERM, on_term);
    for (;;) {
        if (asked) { fprintf(stderr, "stopped at pc %08x ra %08x sp %08x\n", pc, x[1], x[2]);
            for (int k = 0, n = 0; k < 2048 && n < 60; k++) { // what looks like return addresses
                uint32_t v; memcpy(&v, at(x[2] + 4 * k, 4, 0), 4);
                if (v - RAM_BASE < RAM_SIZE && !(v & 1)) fprintf(stderr, "%08x ", v), n++; }
            exit(3); }
        uint32_t i; memcpy(&i, ram + (pc - RAM_BASE), 4);
        uint32_t next = pc + 4;
        if (counting) {
            ++count; ++hist[(pc - RAM_BASE) >> 1];
            part_count(0);
            if (pc == watch) watched(x[1], x[12]);
            static uint32_t code_line;
            if (pc >> 6 != code_line) {
                code_line = pc >> 6;
                if (!touch(l1i, 64, 4, code_line)) {
                    ++l1i_miss;
                    if (!touch(l2, 256, 8, pc >> 7)) { ++code_miss; ++hist_code[(pc - RAM_BASE) >> 1]; part_count(2); }
                }
            }
        } else if (!paused) ++steps;
        x[0] = 0;
        if ((i & 3) != 3) {  // compressed
            i &= 0xffff; next = pc + 2;
            const int rd = B(i, 11, 7), r2 = B(i, 6, 2), c1 = 8 + B(i, 9, 7), c2 = 8 + B(i, 4, 2), fn = B(i, 15, 13);
            const int32_t imm6 = sx(B(i, 12, 12) << 5 | B(i, 6, 2), 6);
            const uint32_t lwoff = B(i, 12, 10) << 3 | B(i, 6, 6) << 2 | B(i, 5, 5) << 6;
            const int32_t joff = sx(B(i, 12, 12) << 11 | B(i, 11, 11) << 4 | B(i, 10, 9) << 8 | B(i, 8, 8) << 10 |
                                    B(i, 7, 7) << 6 | B(i, 6, 6) << 7 | B(i, 5, 3) << 1 | B(i, 2, 2) << 5, 12);
            const int32_t boff = sx(B(i, 12, 12) << 8 | B(i, 11, 10) << 3 | B(i, 6, 5) << 6 | B(i, 4, 3) << 1 | B(i, 2, 2) << 5, 9);
            switch ((i & 3) << 3 | fn) {
                case 0: x[c2] = x[2] + (B(i, 12, 11) << 4 | B(i, 10, 7) << 6 | B(i, 6, 6) << 2 | B(i, 5, 5) << 3); if (!i) bad(i); break;
                case 2: x[c2] = ld(x[c1] + lwoff, 2); break;
                case 3: f[c2].u = ld(x[c1] + lwoff, 2); break;
                case 6: st(x[c1] + lwoff, x[c2], 2); break;
                case 7: st(x[c1] + lwoff, f[c2].u, 2); break;
                case 8: x[rd] += imm6; break;
                case 9: x[1] = next; next = pc + joff; branches_taken += counting; break;
                case 10: x[rd] = imm6; break;
                case 11:
                    if (rd == 2) x[2] += sx(B(i, 12, 12) << 9 | B(i, 6, 6) << 4 | B(i, 5, 5) << 6 | B(i, 4, 3) << 7 | B(i, 2, 2) << 5, 10);
                    else x[rd] = (uint32_t)imm6 << 12;
                    break;
                case 12:
                    switch (B(i, 11, 10)) {
                        case 0: x[c1] >>= imm6 & 31; break;
                        case 1: x[c1] = (uint32_t)((int32_t)x[c1] >> (imm6 & 31)); break;
                        case 2: x[c1] &= imm6; break;
                        default:
                            switch (B(i, 6, 5)) {
                                case 0: x[c1] -= x[c2]; break;
                                case 1: x[c1] ^= x[c2]; break;
                                case 2: x[c1] |= x[c2]; break;
                                default: x[c1] &= x[c2]; break;
                            }
                    }
                    break;
                case 13: next = pc + joff; branches_taken += counting; break;
                case 14: if (!x[c1]) { next = pc + boff; branches_taken += counting; } break;
                case 15: if (x[c1]) { next = pc + boff; branches_taken += counting; } break;
                case 16: x[rd] <<= imm6 & 31; break;
                case 18: x[rd] = ld(x[2] + (B(i, 12, 12) << 5 | B(i, 6, 4) << 2 | B(i, 3, 2) << 6), 2); break;
                case 19: f[rd].u = ld(x[2] + (B(i, 12, 12) << 5 | B(i, 6, 4) << 2 | B(i, 3, 2) << 6), 2); break;
                case 20:
                    if (!B(i, 12, 12)) { if (r2) x[rd] = x[r2]; else { next = x[rd] & ~1u; branches_taken += counting; } }
                    else if (r2) x[rd] += x[r2];
                    else { const uint32_t t = x[rd] & ~1u; x[1] = next; next = t; branches_taken += counting; }
                    break;
                case 22: st(x[2] + (B(i, 12, 9) << 2 | B(i, 8, 7) << 6), x[r2], 2); break;
                case 23: st(x[2] + (B(i, 12, 9) << 2 | B(i, 8, 7) << 6), f[r2].u, 2); break;
                default: bad(i);
            }
            pc = next;
            continue;
        }
        const int rd = B(i, 11, 7), r1 = B(i, 19, 15), r2 = B(i, 24, 20), fn = B(i, 14, 12);
        const int w = rd ? rd : 32;
        const int32_t iimm = (int32_t)i >> 20;
        const int32_t simm = sx(B(i, 31, 25) << 5 | rd, 12);
        switch (i & 0x7f) {
            case 0x37: x[w] = i & 0xfffff000u; break;
            case 0x17: x[w] = pc + (i & 0xfffff000u); break;
            case 0x6f: { const int32_t o = sx(B(i, 31, 31) << 20 | B(i, 30, 21) << 1 | B(i, 20, 20) << 11 | B(i, 19, 12) << 12, 21);
                x[w] = next; next = pc + o; branches_taken += counting; break; }
            case 0x67: { const uint32_t t = (x[r1] + iimm) & ~1u; x[w] = next; next = t; branches_taken += counting; break; }
            case 0x63: if (branch(x[r1], x[r2], fn)) {
                next = pc + sx(B(i, 31, 31) << 12 | B(i, 30, 25) << 5 | B(i, 11, 8) << 1 | B(i, 7, 7) << 11, 13); branches_taken += counting; } break;
            case 0x03: x[w] = ld(x[r1] + iimm, fn); break;
            case 0x23: st(x[r1] + simm, x[r2], fn); break;
            case 0x13: x[w] = alu(x[r1], iimm, fn, fn == 5 && B(i, 30, 30)); break;
            case 0x33: x[w] = B(i, 31, 25) == 1 ? muldiv(x[r1], x[r2], fn) : alu(x[r1], x[r2], fn, B(i, 30, 30)); break;
            case 0x0f: break;
            case 0x1b: case 0x1f: case 0x3b: case 0x3f: case 0x5b: case 0x5f: case 0x7b: vector(); break;
            case 0x07: f[rd].u = ld(x[r1] + iimm, 2); break;
            case 0x27: st(x[r1] + simm, f[r2].u, 2); break;
            case 0x43: f[rd].f = fmaf(f[r1].f, f[r2].f, f[B(i, 31, 27)].f); break;
            case 0x47: f[rd].f = fmaf(f[r1].f, f[r2].f, -f[B(i, 31, 27)].f); break;
            case 0x4b: f[rd].f = fmaf(-f[r1].f, f[r2].f, f[B(i, 31, 27)].f); break;
            case 0x4f: f[rd].f = fmaf(-f[r1].f, f[r2].f, -f[B(i, 31, 27)].f); break;
            case 0x53: fop(i); break;
            case 0x2f: {  // atomics, one core
                const uint32_t a = x[r1], s = x[r2], op = B(i, 31, 27);
                if (op == 2) { x[w] = ld(a, 2); break; }
                if (op == 3) { st(a, s, 2); x[w] = 0; break; }
                const uint32_t o = ld(a, 2);
                st(a, op == 0 ? o + s : op == 1 ? s : op == 4 ? (o ^ s) : op == 8 ? (o | s) : op == 12 ? (o & s) : (bad(i), 0), 2);
                x[w] = o; break;
            }
            case 0x73:
                if (fn) { x[w] = i >> 20 == 0xb00 ? (uint32_t)cycles() : 0; break; }  // CSRs: mcycle
                switch (x[17]) {
                    case 1: printf("%d\n", (int32_t)x[10]); break;
                    case 2: printf("%s\n", (char*)at(x[10], 1, 0)); break;
                    case 3: counting = 1; break;
                    case 4: counting = 0; break;
                    case 6:  // the counts since the last time, and from here on new ones
                        printf("C %s %llu %llu %llu %llu %llu %llu\n", (char*)at(x[10], 1, 0), (unsigned long long)count,
                               (unsigned long long)l1_miss, (unsigned long long)inner_miss, (unsigned long long)l2_miss,
                               (unsigned long long)fdivs, (unsigned long long)branches_taken);
                        count = l1_miss = inner_miss = l2_miss = fdivs = branches_taken = 0;
                        break;
                    case 7: inner_from = x[10], inner_to = x[11]; break;
                    case 100: case 101: case 102: case 103: case 104: case 105: case 106: case 107: case 108: case 109: case 110: case 111:
                    case 115: x[10] = engine(x[17], x[10], x[11], x[12]); break;
                    case 116: { const int was = counting; counting = x[10]; paused = !counting && was; x[10] = was; break; }
                    case 5: {  // a0: 400x240 RGB565 pixels, to rvsim.ppm
                        FILE* g = fopen("rvsim.ppm", "wb");
                        fprintf(g, "P6\n400 240\n255\n");
                        for (uint32_t k = 0; k < 400 * 240; ++k) {
                            uint16_t v; memcpy(&v, at(x[10] + k * 2, 2, 0), 2);
                            fputc((v >> 11) * 255 / 31, g); fputc((v >> 5 & 63) * 255 / 63, g); fputc((v & 31) * 255 / 31, g);
                        }
                        fclose(g); break;
                    }
                    case 117: x[10] = heap_malloc(x[10], x[11]); break;
                    case 118: heap_free(x[10]); break;
                    case 119: x[10] = heap_size(x[10]); break;
                    case 120: guard_from = x[10], guard_to = x[11]; break;
                    case 114: counting = 0; by_function(elf); break;
                    default:
                        if (x[10] && RAM_SIZE > 0x04000000u) {  // ends with an error: the stack's code addresses
                            fprintf(stderr, "exit %d, from %08x", (int32_t)x[10], x[1]);
                            for (uint32_t a = x[2], n = 0; a < RAM_BASE + RAM_SIZE - 0x10000 && n < 40; a += 4) {
                                const uint32_t v = *(uint32_t*)(ram + (a - RAM_BASE));
                                if (v - RAM_BASE < 0x250000) fprintf(stderr, " %08x", v), ++n;
                            }
                            fprintf(stderr, "\n");
                        }
                        by_function(elf); fflush(stdout);
                        return 0;
                }
                break;
            default: bad(i);
        }
        pc = next;
    }
}

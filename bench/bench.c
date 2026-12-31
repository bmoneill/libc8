// Measures how many instructions per second libc8's interpreter core executes.
// See README.md in this directory.

#include "c8/chip8.h"
#include "c8/private/instruction.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

static C8   c8;

static void bench(const char* name, const uint16_t* p, int n) {
    double r[5];
    for (int k = 0; k < 5; k++) {
        memset(&c8, 0, sizeof c8);
        c8.tickSpeed = C8_TICK_SPEED;
        c8_load_quirks(&c8, "vmc");
        c8.pc = 0x200;
        for (int i = 0; i < n; i++) {
            c8.mem[0x200 + 2 * i] = p[i] >> 8;
            c8.mem[0x201 + 2 * i] = p[i] & 255;
        }
        long   count = 100000000;
        double start = now();
        for (long i = 0; i < count; i++) {
            int ret = c8_parse_instruction(&c8);
            if (ret < 0) {
                puts("error");
                return;
            }
            c8.pc = (c8.pc + ret) & 0xFFF;
        }
        r[k] = count / (now() - start) / 1e6;
    }
    for (int i = 0; i < 5; i++) {
        for (int j = i + 1; j < 5; j++) {
            if (r[j] < r[i]) {
                double t = r[i];
                r[i]     = r[j];
                r[j]     = t;
            }
        }
    }
    printf("%s median %.0f M/s (min %.0f max %.0f)\n", name, r[2], r[0], r[4]);
}

int main(void) {
    /* arithmetic, logic, skips, memory, call/return; loops forever */
    static const uint16_t alu[]
        = { 0x6005, 0x6103, 0x8014, 0x8015, 0x8012, 0x8013, 0x7001, 0x3000, 0xA300,
            0xF133, 0xF165, 0x2220, 0x1204, 0,      0,      0,      0x00EE };
    /* mostly drawing 8x5 sprites */
    static const uint16_t drw[] = { 0x6000, 0x6100, 0xA000, 0xD015, 0x7003, 0x7102, 0x1206 };
    bench("alu", alu, 17);
    bench("draw", drw, 7);
    return 0;
}

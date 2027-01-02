/* SPDX-License-Identifier: AGPL-3.0-only */
/* sprintf y division para tests/libc.test.mjs. Se enlaza dos veces: con lo del firmware y con lo que sustituye. */
#include "external/printf/printf.h"
#include <stdint.h>

#define U __attribute__((used))
char gOut[256], gFormat[64], gText[64];

void _putchar(char c) { (void)c; }
U int T_Format(uint32_t a, uint32_t b, uint32_t c) { return sprintf(gOut, gFormat, a, b, c); }
U int T_Limited(uint32_t size, uint32_t a) { return snprintf(gOut, size, gFormat, a); }
U uint32_t T_UDiv(uint32_t a, uint32_t b) { return a / b; }
U uint32_t T_UMod(uint32_t a, uint32_t b) { return a % b; }
U int32_t  T_SDiv(int32_t a, int32_t b) { return a / b; }
U int32_t  T_SMod(int32_t a, int32_t b) { return a % b; }
void Entry(void) { T_Format(0, 0, 0); T_Limited(0, 0); T_UDiv(1, 1); T_UMod(1, 1); T_SDiv(1, 1); T_SMod(1, 1); }

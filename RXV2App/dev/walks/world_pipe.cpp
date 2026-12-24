// world.cpp as a little helper process, for the Android scenes (android_test.sh): one line in, one line out.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include "world.h"
static void hex(const unsigned char* b, int n) { if (!n) printf("-"); for (int i = 0; i < n; ++i) printf("%02X", b[i]); }
int main() { std::string l; unsigned char out[640]; while (std::getline(std::cin, l)) { long a = 0, b = 0, c = 0; char k = 0, hx[700] = "-", hm[16] = "-";
    switch (l.empty() ? 0 : l[0]) {
        case 'I': sscanf(l.c_str(), "I %ld %ld %ld", &a, &b, &c); world_init(a, b, c); printf("ok"); break;
        case 'T': sscanf(l.c_str(), "T %ld", &a); world_to(a); printf("ok"); break;
        case 'E': sscanf(l.c_str(), "E %ld %c %ld", &a, &k, &b); world_event(a, k, b); printf("ok"); break;
        case 'M': { sscanf(l.c_str(), "M %ld %699s %ld %15s", &a, hx, &b, hm); unsigned char d[330]; int n = 0, len = 0; unsigned end = 0; if (hx[0] != '-') for (size_t i = 0; i + 1 < strlen(hx); i += 2) { char t[3] = {hx[i], hx[i + 1], 0}; d[n++] = strtol(t, 0, 16); }
            const int code = world_msp(a, d, n, b, hm[0] == '-' ? "" : hm, out, &len, &end); printf("%d %u ", code, end); hex(out, len); break; }
        case 'S': printf("%ld %u %d %d %d %d %d %d %d %d", world_age(), world_packets(), world_live_steps(), world_bank(0), world_bank(1), world_switch(0), world_switch(1), world_saves(), world_boot(0), world_boot(1)); break;
        case 'B': sscanf(l.c_str(), "B %ld %ld %ld", &a, &b, &c); hex(out, world_block(a, b, c, out)); break;
        case 'X': sscanf(l.c_str(), "X %ld %ld %ld", &a, &b, &c); world_spoil(a, b, c); printf("ok"); break;
        case 'L': for (const char* p = world_log(); *p; ++p) putchar(*p == '\n' ? '\x1f' : *p); break;
        default: printf("?"); }
    printf("\n"); fflush(stdout); } }

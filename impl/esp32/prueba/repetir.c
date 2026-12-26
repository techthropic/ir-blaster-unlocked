// SPDX-License-Identifier: GPL-3.0-or-later
// Lee por stdin lineas "RX hex" y "G4 hex" (comando Gear4 nuestro) y escribe lo que contestaria iap.c.
#include "../main/iap.h"
#include <stdio.h>
#include <string.h>
static void hex(const char *q, const uint8_t *d, size_t n) { printf("%s", q); for (size_t i = 0; i < n; i++) printf(" %02x", d[i]); puts(""); }
static void tx(const uint8_t *d, size_t n) { hex("TX", d, n); }
static void rsp(const uint8_t *d, size_t n) { hex("RSP", d, n); }
static void azar(uint8_t *d, size_t n) { memset(d, 0, n); }
int main(void)
{
    static iap_t i = {.enviar = tx, .azar = azar, .respuesta = rsp}; static char l[8192];
    iap_reiniciar(&i);
    while (fgets(l, sizeof l, stdin)) {
        uint8_t d[2048]; size_t n = 0; unsigned x; int c; char *p = l + 2;
        while (n < sizeof d && sscanf(p, " %2x%n", &x, &c) == 1) { d[n++] = x; p += c; }
        if (l[0] == 'R') iap_recibir(&i, d, n); else if (n) iap_gear4(&i, d[0], d + 1, n - 1);
    }
}

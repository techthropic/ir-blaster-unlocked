// SPDX-License-Identifier: GPL-3.0-or-later
#include "iap.h"
#include <string.h>

static void trama(iap_t *i, uint8_t cmd, uint16_t tid, const uint8_t *d, size_t n)
{
    uint8_t b[300]; size_t k = 0, L = n + 4;                // lingo, comando, transaccion (2), datos
    if (L > sizeof b - 7) return;
    b[k++] = 0xFF; b[k++] = 0x55;
    if (L < 253) b[k++] = L; else { b[k++] = 0; b[k++] = L >> 8; b[k++] = L; }
    b[k++] = 0; b[k++] = cmd; b[k++] = tid >> 8; b[k++] = tid;
    if (n) memcpy(b + k, d, n);
    k += n;
    uint8_t s = 0;
    for (size_t j = 2; j < k; j++) s += b[j];
    b[k++] = -s;
    i->enviar(b, k);
}

static void propia(iap_t *i, uint8_t cmd, const uint8_t *d, size_t n) { trama(i, cmd, ++i->tid, d, n); }

// Acusa cada token de la identificacion: AccInfo (0,2) y EAProtocol (0,4) repiten ademas su primer byte.
static void acusar_tokens(iap_t *i, uint16_t tid, const uint8_t *v, size_t n)
{
    uint8_t r[200]; size_t k = 1, p = 1;
    if (!n) return;
    r[0] = v[0];
    for (int t = 0; t < v[0]; t++) {
        if (p >= n) return;
        size_t L = v[p]; const uint8_t *x = v + p + 1;
        if (L < 2 || p + 1 + L > n || k + 5 > sizeof r) return;
        bool extra = x[0] == 0 && (x[1] == 2 || x[1] == 4) && L > 2;
        r[k++] = 3 + extra; r[k++] = x[0]; r[k++] = x[1]; r[k++] = 0;
        if (extra) r[k++] = x[2];
        p += 1 + L;
    }
    trama(i, 0x3A, tid, r, k);
}

static void paquete(iap_t *i, const uint8_t *p, size_t L)
{
    if (L < 4 || p[0]) return;                              // solo el lingo general
    uint8_t cmd = p[1]; uint16_t tid = p[2] << 8 | p[3]; const uint8_t *v = p + 4; size_t n = L - 4;
    uint8_t ack[2] = {0, cmd}, cero = 0;
    switch (cmd) {
    case 0x38: trama(i, 0x02, tid, ack, 2); break;                                  // StartIDPS
    case 0x11: { uint8_t m[2] = {1000 >> 8, 1000 & 255}; trama(i, 0x12, tid, m, 2); break; }
    case 0x4B: {                                                                    // opciones: acepta apps externas
        uint8_t o[9] = {n ? v[0] : 0}; if (n && !v[0]) o[7] = 2;
        trama(i, 0x4C, tid, o, 9); break; }
    case 0x39: acusar_tokens(i, tid, v, n); break;
    case 0x3B: trama(i, 0x3C, tid, &cero, 1); propia(i, 0x14, NULL, 0); break;      // identificado: pide el certificado
    case 0x15:
        if (n < 4 || v[2] >= v[3]) {                        // ultima seccion. 16, 17 y 19 repiten la transaccion del 14
            uint8_t reto[21]; size_t r = n && v[0] >= 2 ? 20 : 16;
            trama(i, 0x16, tid, &cero, 1);
            i->azar(reto, r); reto[r] = 1; trama(i, 0x17, tid, reto, r + 1);
        } else trama(i, 0x02, tid, ack, 2);
        break;
    case 0x18:                                              // firma del reto: se acepta sin validar y se abre la sesion
        trama(i, 0x19, tid, &cero, 1);
        if (!i->pedida) { uint8_t s[3] = {0, 1, 1}; i->pedida = true; propia(i, 0x3F, s, 3); }
        break;
    case 0x41: if (n >= 2 && v[0] == 0 && v[1] == 0x3F) i->lista = true; break;
    case 0x42: trama(i, 0x02, tid, ack, 2); if (n > 2) i->respuesta(v + 2, n - 2); break;
    }
}

void iap_reiniciar(iap_t *i) { i->n = 0; i->tid = 0x100; i->pedida = i->lista = false; }

void iap_recibir(iap_t *i, const uint8_t *d, size_t n)
{
    while (n) {
        size_t c = sizeof i->buf - i->n; if (c > n) c = n;
        memcpy(i->buf + i->n, d, c); i->n += c; d += c; n -= c;
        size_t p = 0;
        while (p < i->n) {
            uint8_t *b = i->buf + p; size_t q = i->n - p, h = 2, L;
            if (b[0] != 0x55) { p++; continue; }
            if (q < 2) break;
            L = b[1];
            if (!L) { if (q < 4) break; h = 4; L = b[2] << 8 | b[3]; }
            if (L < 2 || h + L + 1 > sizeof i->buf) { p++; continue; }
            if (q < h + L + 1) break;
            uint8_t s = 0;
            for (size_t j = 1; j < h + L + 1; j++) s += b[j];
            if (s) { p++; continue; }
            paquete(i, b + h, L); p += h + L + 1;
        }
        memmove(i->buf, i->buf + p, i->n - p); i->n -= p;
    }
}

bool iap_gear4(iap_t *i, uint8_t cmd, const uint8_t *d, size_t n)
{
    uint8_t b[240]; size_t k = 0;
    if (!i->lista || n + 7 > sizeof b) return false;
    b[k++] = 0; b[k++] = 1;                                 // sesion 1
    b[k++] = 0xAA; b[k++] = 0x55; b[k++] = n + 2; b[k++] = cmd;
    if (n) memcpy(b + k, d, n);
    k += n;
    uint8_t x = 0;
    for (size_t j = 4; j < k; j++) x ^= b[j];
    b[k++] = x;
    propia(i, 0x43, b, k);
    return true;
}

bool iap_chip(iap_t *i, uint8_t cmd, const uint8_t *d, size_t n)
{
    uint8_t b[230] = "UIB1";
    if (n + 5 > sizeof b) return false;
    b[4] = n; memcpy(b + 5, d, n);
    return iap_gear4(i, cmd, b, n + 5);
}

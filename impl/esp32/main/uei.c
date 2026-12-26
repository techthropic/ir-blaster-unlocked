// SPDX-License-Identifier: GPL-3.0-or-later
#include "uei.h"
#include <string.h>

static const char *CHIP[] = {"bien", "equipo invalido", "tipo invalido", "tecla invalida", "FDRA invalido", "sin memoria", "tiempo agotado al aprender",
    "formato invalido", "ya cargado", "voltaje bajo", "memoria de aprendizaje invalida"};

// Ninguna borra ni carga en el chip: 05, 06, 09, 0C y 22 no estan a proposito.
uei_t uei_orden(const char *o, const uint8_t *a, size_t n, uint8_t *b, size_t *largo)
{
    uint8_t *d = b + UEI_CABECERA; size_t k; uei_t r = UEI_NORMAL;
    if ((!strcmp(o, "version") || !strcmp(o, "parar")) && !n) { d[0] = 0x0B; k = 1; }      // el aparato manda un 00 antes de cada orden: eso es lo que detiene
    else if (!strcmp(o, "equipos") && !n) { d[0] = 0x11; k = 1; }
    else if (!strcmp(o, "aprender") && !n) { memcpy(d, "\x12\0\1", 3); k = 3; r = UEI_APRENDER; }
    else if (!strcmp(o, "memoria") && n == 2) { d[0] = 0x10; memcpy(d + 1, a, 2); d[3] = 0x80; k = 4; }                 // EMITE lo que guarda; no escribe
    else if (!strcmp(o, "mapa") && n == 2) { d[0] = 2; memcpy(d + 1, a, 2); k = 3; }
    else if ((!strcmp(o, "tecla") || !strcmp(o, "sigue")) && n == 3) {
        if (o[0] == 's') r = UEI_CONTINUA;
        d[0] = 1; memcpy(d + 1, a, 3); d[4] = r == UEI_CONTINUA ? 0 : 0x80; d[5] = d[6] = 0; k = 7;
    } else if (!strcmp(o, "captura") && n > 4 && n < 220 && !a[0]) { memcpy(d, "\x10\0\1\x90", 4); memcpy(d + 4, a + 1, n - 1); k = n + 3; }   // como la devuelve «aprender»
    else return UEI_NADA;
    memcpy(b, "UIB1", 4); b[4] = k; *largo = k + UEI_CABECERA;
    return r;
}

const char *uei_falla(uint8_t e)
{
    if (!(e & 0x8F)) return NULL;
    return e & 0x80 ? "chip bloqueado" : (e & 15) < 11 ? CHIP[e & 15] : "estado del chip desconocido";
}

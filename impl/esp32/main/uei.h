// SPDX-License-Identifier: GPL-3.0-or-later
// Tramas del chip infrarrojo de UEI (../../../chip-uei.md), sin nada del Gear4: sirve para otros aparatos con un chip de la misma familia. C puro.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define UEI_CABECERA 5                                      // «UIB1» y el largo. Otros aparatos usan otra cabecera o un largo de 2 bytes
typedef enum { UEI_NADA, UEI_NORMAL, UEI_APRENDER, UEI_CONTINUA } uei_t;        // mal escrita; contesta enseguida; espera un control; no contesta: se detiene con un 00

uei_t uei_orden(const char *o, const uint8_t *a, size_t n, uint8_t *b, size_t *k);     // orden y sus bytes (hasta 239) -> trama en b (240) y su largo
const char *uei_falla(uint8_t estado);                      // por que no quiso el chip; NULL = bien

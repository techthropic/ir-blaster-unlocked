// SPDX-License-Identifier: GPL-3.0-or-later
// Papel del iPhone ante el Gear4 UnityRemote: iAP1 y tramas Gear4. C puro, sin dependencias del ESP32 (ver prueba/).
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    void (*enviar)(const uint8_t *d, size_t n);             // bytes hacia el Gear4
    void (*azar)(uint8_t *d, size_t n);                     // para el reto de la autenticacion
    void (*respuesta)(const uint8_t *d, size_t n);          // trama Gear4 recibida (AA 55 ...)
    uint8_t buf[2048];
    size_t n;
    uint16_t tid;
    bool pedida, lista;                                     // sesion de datos pedida / abierta
} iap_t;

void iap_reiniciar(iap_t *i);                               // al conectar; conserva las funciones
void iap_recibir(iap_t *i, const uint8_t *d, size_t n);
bool iap_gear4(iap_t *i, uint8_t cmd, const uint8_t *d, size_t n);      // comando del aparato: 5E bateria, 07 descanso...
bool iap_chip(iap_t *i, uint8_t cmd, const uint8_t *d, size_t n);       // orden al chip IR; cmd 01, o 02 si espera un control

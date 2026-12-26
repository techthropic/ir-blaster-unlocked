// SPDX-License-Identifier: GPL-3.0-or-later
// Contrato MQTT 2 (../../contrato-mqtt.md): ordenes en JSON, una cola, resultados y estado. C puro mas cJSON; no sabe de WiFi.
#pragma once
#include "sesion.h"

#define C_COLA      8
#define C_LARGO     1023                                    // bytes de una orden; red.c ya ignora las mas largas
#define C_SECUENCIA 8                                       // teclas de una secuencia
#define C_VENCE_MAX 120000
#define C_BATERIA   3600000                                 // cada cuanto leer las pilas con la sesion abierta
#define C_PERDIDA   60000                                   // sin conexion este tiempo: «perdida»

typedef struct {
    char id[40], captura[16]; uint8_t accion, tecla, veces; uint16_t equipo; int64_t vence;
    uint16_t tope, pausa; uint8_t teclas[C_SECUENCIA], pasos;           // mantener y secuencia
    uint8_t paso; bool empezo, cancelada;                   // las de varios pasos: por cual va, si ya salio el primero y si alguien la cancelo a mitad
    uint16_t autoapagado; char nombre[21]; const char *falla;           // escribir_ajustes; 0 y vacio = no se cambia
} pedido_t;
typedef struct {
    ses_t *ses;
    void (*publicar)(const char *tema, const char *json, bool retener);
    int (*leer)(const char *nombre, uint8_t *d, size_t max);            // captura guardada: largo, o -1
    bool (*guardar)(const char *nombre, const uint8_t *d, size_t n);
    bool (*borrar)(const char *nombre);                     // de la placa; el chip del Gear4 no se toca
    void (*listar)(void (*cada)(const char *nombre, void *x), void *x);
    pedido_t cola[C_COLA]; int n;                           // cola[0] es la que corre si activa
    bool activa;
    char vistos[16][40]; int iv;                            // ultimos id aceptados: MQTT puede entregar dos veces la misma orden
    int64_t t_fuera, t_bateria;
    int64_t t_sigue;                                        // cuando sale el paso siguiente
    struct { uint16_t autoapagado; char nombre[33]; bool de_fabrica, activo; uint8_t desde, hasta; } aj;       // lo ultimo leido del aparato
    const char *firmware;                                   // version, para «estado»
    char ultimo[640];                                        // ultimo estado publicado
} con_t;

void con_mensaje(con_t *c, const char *json, size_t n, int64_t t);      // llego algo a ir/gear4/orden
void con_reloj(con_t *c, int64_t t);                        // despues de ses_reloj
void con_fin(con_t *c, int marca, bool ok, const char *error, const uint8_t *d, size_t n, int64_t t);      // la llama ses.fin
void con_conectado(con_t *c);                               // hay broker: vuelve a publicar el estado

// SPDX-License-Identifier: GPL-3.0-or-later
// Guardas de la conversacion con el Gear4: esperas, vencimientos, cola, reintentos y ahorro. C puro; el reloj (ms) lo pone quien llama.
#pragma once
#include "iap.h"

#define T_MUDO       8000                                   // conectado y sin un primer dato: se cuelga
#define T_CALLADO   15000                                   // callado a mitad del saludo. Lo mas largo medido en 32 saludos buenos: 5,2 s
#define T_SALUDO    60000                                   // el saludo entero. El mas largo medido: 24 s
#define T_ASENTAR    5000                                   // recien abierta la sesion, el chip IR no contesta
#define T_ORDEN      9000                                   // el Gear4 espera al chip 6,2 s
#define T_APRENDER  34000                                   // y 31,5 s al aprender
#define T_CANCELAR   3000                                   // tras el 04, lo que se espera a que conteste algo
#define T_CANCELADO  1500                                   // y tras su acuse, por si «aprender» tambien contesta
#define T_OCUPADO     500                                   // contesto «ocupado»: se repite la orden
#define T_COLA      30000                                   // una orden que espera conexion vence: no sale tarde
#define T_CONTINUA  10000                                   // tope de una emision continua
#define T_SOSTENER   6000                                   // tope de «sostener», desde que empieza
#define T_COLGAR     2000                                   // tras el descanso cuelga el; si no, nosotros
#define T_AHORRO    60000                                   // en modo ahorro, sin uso: a descansar
#define T_PACIENCIA 600000                                  // sin contacto: desde aqui se le llama mas espaciado
#define T_ESPACIADO 20000
#define T_LLAMAR     6000                                   // de una llamada a la siguiente. Sin pausa chocan con las del Gear4 y ahogan el WiFi

typedef enum { FUERA, SALUDO, ASENTANDO, LISTA } fase_t;
typedef struct {
    iap_t iap;
    void (*colgar)(void);
    void (*decir)(const char *linea);
    void (*fin)(int marca, bool ok, const char *error, const uint8_t *d, size_t n);     // resultado de lo pedido con ses_pedir
    fase_t fase;
    int64_t t_fase, t_dato, t_orden, t_repetir, t_vence, t_uso, t_continua, t_colgar, t_contacto, t_llamada;      // 0 = apagado
    char orden[16], cola[640];                              // en curso y en espera
    uint8_t cmd, d[240]; size_t n;                          // lo ultimo enviado, por si hay que repetirlo
    int sin_respuesta, marca, marca_cola;                   // marca: de quien es la orden; 0 = consola o propia
    uint8_t decimas;                                        // ultima bateria leida, en decimas de voltio; 0 = no se sabe
    bool continua, ahorro, descanso;                        // descanso: no se le llama hasta que haya una orden
    bool luego;                                             // descansar cuando salga lo que esta en la cola
    bool cancelando;                                        // se mando el 04 y falta que cierre «aprender»
    bool sosteniendo;                                       // «sostener» en curso, hasta que se confirme que paro
    const char *motivo;                                     // por que se detiene: «soltada», «tope» o «reemplazada»; NULL = nadie la ha detenido
    uint16_t tope; int64_t t_inicio, t_max;                 // de «sostener»: el pedido, desde cuando se intenta y hasta donde se puede prolongar
    bool emitiendo;                                         // quedo una continua sin detener: solo la apaga una respuesta buena del chip
    uint8_t despedida;                                      // lo que dijo el aviso A2 en esta conexion, mas uno; 0 = no se ha despedido
    bool cuelgo;                                            // esta conexion la corta el puente
    const char *corte; unsigned cortes;                     // por que termino la ultima sesion abierta, y cuantas van desde que arranco la placa
} ses_t;

void ses_iniciar(ses_t *s, int64_t t);
void ses_conectada(ses_t *s, int64_t t);
void ses_cerrada(ses_t *s, int64_t t);
void ses_datos(ses_t *s, const uint8_t *d, size_t n, int64_t t);
void ses_perdida(ses_t *s);                                 // no se pudo escribir en el enlace
void ses_respuesta(ses_t *s, const uint8_t *d, size_t n, int64_t t);    // la llama iap.respuesta
void ses_reloj(ses_t *s, int64_t t);                        // cada 100 ms
void ses_orden(ses_t *s, const char *linea, int64_t t);
bool ses_cancelar(ses_t *s, int64_t t);                      // detiene «aprender», en curso o en espera; false = no habia
bool ses_soltar(ses_t *s, const char *motivo, int64_t t);   // detiene «sostener»; el resultado sale por fin() cuando el Gear4 confirma. false = no habia
bool ses_prolongar(ses_t *s, uint16_t tope, int64_t t);     // corre su tope sin cortar la senal; false = no esta emitiendo, o ya se esta deteniendo
bool ses_retirar(ses_t *s, int marca);                      // saca lo que aun espera conexion, sin avisar; false = ya salio
bool ses_libre(const ses_t *s);                             // ¿puede entrar una orden sin hacer cola?
bool ses_pedir(ses_t *s, const char *linea, int marca, int64_t vence, int64_t t);      // como ses_orden, con aviso por fin()
bool ses_llamar(ses_t *s, int64_t t);                       // ¿toca llamarlo ahora?

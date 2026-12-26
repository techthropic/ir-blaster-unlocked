// SPDX-License-Identifier: GPL-3.0-or-later
// WiFi, MQTT y actualizacion por red. Nada de aqui bloquea a quien publica: todo sale por una cola.
#pragma once
#include <stdbool.h>
#include <stddef.h>

void red_iniciar(void (*mensaje)(const char *json, size_t n), void (*conectado)(void));
void red_publicar(const char *tema, const char *dato, bool retener);      // tema corto: «estado» va a ir/gear4/estado
void red_confirmar(void);                                   // antes de un reinicio a proposito: que no deshaga una version nueva que ya llego al broker
bool red_orden(const char *linea);                          // «red», «red CAMPO VALOR»; falso si no es suya

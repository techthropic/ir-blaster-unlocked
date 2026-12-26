// SPDX-License-Identifier: GPL-3.0-or-later
#include "sesion.h"
#include "uei.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *GEAR4[] = {"bien", "comando desconocido", "parametro invalido", "largo invalido", "cabecera mala", "suma mala", "en curso", "ocupado",
    "tiempo agotado", "indice fuera de rango", "no pudo guardar", "dato ausente", "sin memoria"};
static const char *AYUDA = "ordenes: bateria | descansar | conectar | modo siempre|ahorro | version | equipos | mapa EEEE | tecla EEEE TT | sigue EEEE TT | sostener EEEE TT MSMS | pulso EEEE TT MSMS | parar | "
    "aprender | cancelar | captura HEX | memoria MMMM | leer 52|54|56|59|5B|5D|5E|60|62|64 | guardar 55|57|5A|5F|61|63 DATOS";

// Lo pedido por MQTT sale marcado, para que quien usa la consola no lo tome como respuesta suya.
static const char *de(const ses_t *s) { return s->marca ? "MQTT " : ""; }

static void di(ses_t *s, const char *a, const char *b, const char *c)
{
    char l[160]; snprintf(l, sizeof l, "%s%s%s%s%s%s", de(s), a, b ? " " : "", b ? b : "", c ? ": " : "", c ? c : ""); s->decir(l);
}

static void di_hex(ses_t *s, const char *a, const uint8_t *d, size_t n)
{
    char l[600]; size_t k = snprintf(l, sizeof l, "%s%s ", de(s), a);
    for (size_t i = 0; i < n && k + 3 < sizeof l; i++) k += snprintf(l + k, sizeof l - k, "%02x", d[i]);
    s->decir(l);
}

static void bateria(ses_t *s, const char *a, uint8_t v)    // umbrales del firmware: 3,6 y 3,3 avisa, 3,0 se apaga
{
    char l[60]; snprintf(l, sizeof l, "%s%s %d.%d V: %s", *a == 'O' ? de(s) : "", a, v / 10, v % 10, v >= 36 ? "bien" : v >= 33 ? "baja" : v >= 30 ? "muy baja" : "se apaga sola");
    s->decir(l);
}

static void avisar(ses_t *s, int *marca, bool ok, const char *e, const uint8_t *d, size_t n)
{
    int m = *marca; *marca = 0;
    if (m && s->fin) s->fin(m, ok, e, d, n);
}
static void falla(ses_t *s, const char *e)
{
    di(s, "FALLO", s->orden, e); avisar(s, &s->marca, false, e, NULL, 0);
    if (s->sosteniendo) { s->sosteniendo = false; s->t_continua = 0; }                     // queda «emitiendo»: lo siguiente es «parar»
}
static void hecha(ses_t *s, const uint8_t *d, size_t n)
{
    if (n) di_hex(s, "OK datos", d, n); else di(s, "OK", s->orden, NULL);
    avisar(s, &s->marca, true, NULL, d, n);
}

// Ajustes del Gear4 que se pueden escribir, a = orden y datos. Limites mas estrechos que los suyos: 55 no revisa nada y con 5F podria dejar de
// aceptar llamadas. Solo desde la consola: el contrato MQTT no tiene como pedirlo. 50, 51 y 53 no estan a proposito.
static bool se_guarda(const uint8_t *a, size_t n)
{
    const uint8_t *v = a + 1; int w = n > 2 ? v[0] << 8 | v[1] : 0;
    switch (n ? a[0] : 0) {
    case 0x55: return n == 3 && ((w >= 3600 && w <= 64800) || w == 180);         // autoapagado, en segundos; 180 solo para probar_apagado.py
    case 0x57: return n == 4 && (v[0] == 14 || v[0] == 15);                                // valores libres: los otros 14 ya tenian algo
    case 0x5A: for (size_t i = 2; i < n; i++) if (a[i] < 32 || a[i] > 126) return false;   // nombre; largo 0 vuelve al de fabrica
               return n >= 2 && n <= 22 && v[0] == n - 2;
    case 0x5F: return n == 6 && v[0] >= 20 && v[0] <= 60 && v[1] && v[1] <= v[0] && v[2] && v[2] <= 5 && v[3] <= 5 && v[4] == 1;
    case 0x61: return n == 6 && v[0] < 2 && v[1] < 24 && v[2] < 60 && v[3] < 24 && v[4] < 24 && v[3] != v[4];
    case 0x63: return n == 2 && !v[0];                                                     // con 1 no se vuelve a conectar: solo se deja quitarlo
    }
    return false;
}

// 1 = lista en s->cmd y s->d; 0 = mal escrita. Las del chip las arma uei.c.
static int preparar(ses_t *s, const char *l)
{
    uint8_t a[240]; size_t n = 0; int c = 0; unsigned v; char o[16] = "";
    if (sscanf(l, "%15s%n", o, &c) != 1) return 0;
    const char *p = l + c;
    for (int q; n < sizeof a && sscanf(p, " %2x%n", &v, &q) == 1; p += q) a[n++] = v;
    while (*p == ' ') p++;
    if (*p) return 0;
    strcpy(s->orden, o); s->continua = false; s->cmd = 1;
    if (!strcmp(o, "bateria") && !n) { s->cmd = 0x5E; s->n = 0; return 1; }
    if (!strcmp(o, "descansar") && !n) { s->cmd = 0x07; s->n = 0; return 1; }
    if (!strcmp(o, "leer") && n == 1 && memchr("\x52\x54\x56\x59\x5B\x5D\x5E\x60\x62\x64", a[0], 10)) { s->cmd = a[0]; s->n = 0; return 1; }
    if (!strcmp(o, "guardar") && se_guarda(a, n)) { s->cmd = a[0]; memcpy(s->d, a + 1, n - 1); s->n = n - 1; return 1; }
    // Un toque. En modo 80 el chip repite la señal 3 o 4 veces y un televisor sube 3 puntos; asi sube 1 (visto con T0812, 100 ms, 2026-12-26).
    // Es la misma emision continua, por el comando 03, y el 00 que la corta lo manda el propio Gear4 a los MSMS ms (0128f, 01749).
    // El 04 no actua sobre 03 (012ac): si el chip no contesta al 00, la unica salida es colgar (ses_reloj).
    if (!strcmp(o, "pulso")) {
        int ms = n == 5 ? a[3] << 8 | a[4] : 0;
        if (ms < 10 || ms > 1000 || uei_orden("sigue", a, 3, s->d + 2, &s->n) != UEI_CONTINUA) return 0;
        s->d[0] = a[3]; s->d[1] = a[4]; s->n += 2; s->cmd = 3; return 1;
    }
    // Emision continua por el comando 02, no por el 01 de «sigue»: con el chip ocupado el Gear4 solo atiende el 04, y el 04 solo detiene lo pedido con 02
    // (01270 y 012ac del firmware). Por 01 no habria como soltarla antes de los 6,2 s. La orden del chip es la misma.
    bool sostener = !strcmp(o, "sostener"); int tope = n == 5 ? a[3] << 8 | a[4] : 0;
    if (sostener && (tope < 100 || tope > T_SOSTENER)) return 0;
    uei_t u = uei_orden(sostener ? "sigue" : o, a, sostener ? 3 : n, s->d, &s->n);
    if (sostener) s->tope = tope;
    if (u == UEI_APRENDER || sostener) s->cmd = 2;
    s->continua = u == UEI_CONTINUA;
    return u != UEI_NADA;
}

static void colgar(ses_t *s) { s->cuelgo = true; s->colgar(); }

static void mandar(ses_t *s, int64_t t)
{
    if (!iap_gear4(&s->iap, s->cmd, s->d, s->n)) { s->t_orden = 0; falla(s, "sin sesion"); return; }
    s->t_repetir = 0; s->t_uso = t; if (s->cmd == 3) s->t_orden = t + T_CANCELAR;
    if (s->cmd == 7) s->t_colgar = t + T_ORDEN;
    if (s->sosteniendo) { s->t_continua = t + s->tope; s->t_max = t + T_SOSTENER; }
}

static void empezar(ses_t *s, const char *l, int marca, int64_t t)
{
    s->marca = 0;
    if (!preparar(s, l)) { s->decir(AYUDA); return; }
    s->marca = marca; s->cancelando = false;
    s->t_continua = s->continua ? t + T_CONTINUA : 0;       // cualquier orden nueva detiene la continua
    s->t_orden = t + (s->cmd == 2 ? T_APRENDER : T_ORDEN);
    if (s->continua) s->emitiendo = true;
    s->sosteniendo = s->continua && s->cmd == 2; s->motivo = NULL; s->t_inicio = t;
    mandar(s, t);
}

static void terminar(ses_t *s, int64_t t) { s->cancelando = false; s->t_orden = s->t_repetir = 0; s->sin_respuesta = 0; s->t_uso = t; }

// Paro, o nunca empezo. «emitiendo» se deja puesto a proposito: antes de cualquier otra cosa sale un «parar», y ese si contesta el chip.
static void acabar(ses_t *s, int64_t t)
{
    terminar(s, t); s->t_continua = 0;
    di(s, "OK", s->orden, s->motivo); avisar(s, &s->marca, true, NULL, NULL, 0);
    s->sosteniendo = false;
}

static void sostenida(ses_t *s, uint8_t est, const uint8_t *r, size_t m, int64_t t)       // contesto la 02 de «sostener»
{
    const char *e = m > 1 ? uei_falla(r[1]) : NULL;
    if (est == 7 && !s->motivo) {                           // ocupado: no empezo
        s->t_continua = 0; s->t_repetir = t + T_OCUPADO;
        if (t - s->t_inicio >= T_ORDEN) { terminar(s, t); falla(s, "sin respuesta"); }
    } else if (est && est != 7 && est != 8) { terminar(s, t); falla(s, est < 13 ? GEAR4[est] : "estado desconocido"); }
    else if (!est && e && (r[1] & 0x8F) != 6) { terminar(s, t); falla(s, e); }              // 6 es lo que contesta el chip a un 04 al aprender
    else if (s->motivo) acabar(s, t);
    else if (est == 8) { terminar(s, t); falla(s, GEAR4[8]); }                             // la corto el Gear4 por su cuenta
    else s->t_orden = 0;                                    // el chip contesto y sigue: el Gear4 quedo libre y al final basta «parar»
}

void ses_iniciar(ses_t *s, int64_t t) { iap_reiniciar(&s->iap); s->fase = FUERA; s->t_contacto = t; s->t_llamada = 0; }

void ses_conectada(ses_t *s, int64_t t)
{
    iap_reiniciar(&s->iap); s->fase = SALUDO; s->t_fase = s->t_dato = s->t_contacto = t; s->t_orden = s->t_repetir = s->t_continua = s->t_colgar = 0; s->sin_respuesta = 0; s->despedida = 0; s->cuelgo = false;
}

// El Gear4 dice por que se va (A2: 01604 de su firmware). Si no lo dice y no colgamos nosotros, se perdio el enlace o se quedo sin corriente.
static void corte(ses_t *s)
{
    static const char *M[] = {"otro", "bateria", "apagado", "descanso"};
    char l[40];
    if (s->fase < ASENTANDO && !s->despedida) return;       // un saludo que no llego a nada no cuenta
    s->corte = s->despedida ? M[s->despedida <= 4 ? s->despedida - 1 : 0] : s->cuelgo ? "puente" : "sin_aviso"; s->cortes++; s->despedida = 0;
    snprintf(l, sizeof l, "AVISO corte: %s", s->corte); s->decir(l);
}

void ses_cerrada(ses_t *s, int64_t t)
{
    bool habia = s->t_orden || s->sosteniendo;
    corte(s);
    iap_reiniciar(&s->iap); s->fase = FUERA; s->t_contacto = t; s->t_orden = s->t_repetir = s->t_continua = s->t_colgar = 0; s->t_llamada = t - T_LLAMAR + 1000;
    s->cancelando = false;
    if (habia && s->cmd == 7) di(s, "OK", s->orden, NULL); else if (habia) falla(s, "se corto la conexion");
}

void ses_datos(ses_t *s, const uint8_t *d, size_t n, int64_t t)
{
    s->t_dato = t; iap_recibir(&s->iap, d, n);
    if (s->fase == SALUDO && s->iap.lista) { s->fase = ASENTANDO; s->t_fase = t; }
}

// No se sabe si se perdio la orden o un acuse: repetir podria emitir dos veces, asi que se empieza de nuevo.
void ses_perdida(ses_t *s) { if (s->fase != FUERA) { s->decir("AVISO no se pudo escribir: cuelgo y reconecto"); colgar(s); } }

void ses_respuesta(ses_t *s, const uint8_t *d, size_t n, int64_t t)
{
    if (n < 5 || d[0] != 0xAA || d[1] != 0x55) return;
    if (d[3] == 0xA1 && n >= 6) { s->decimas = d[4]; bateria(s, "AVISO bateria", d[4]); return; }
    if (d[3] == 0xA2 && n >= 6) { s->despedida = d[4] < 255 ? d[4] + 1 : 255; return; }
    if (d[3] == 0x20 && n >= 7 && s->t_orden && s->cancelando && d[4] == 4) {
        di_hex(s, "AVISO acuse de cancelar", d + 5, 1); s->t_orden = t + T_CANCELADO; return; }
    if (d[3] != 0x20 || n < 7 || !s->t_orden || d[4] != s->cmd || d[5] == 6) return;        // 6: en curso, sigue esperando
    if (s->sosteniendo) { sostenida(s, d[5], d + 6, n - 7, t); return; }
    if (d[5] == 7) { s->t_repetir = t + T_OCUPADO; if (s->cmd == 3) s->t_orden = s->t_inicio + T_ORDEN; return; }
    const uint8_t *r = d + 6; size_t m = n - 7;             // sin el XOR
    if (s->cancelando && (d[5] || m < 3 || r[1] & 0x8F)) {  // si alcanzo a aprender, sigue abajo y se entrega
        di_hex(s, "AVISO aprender contesto", d + 5, n - 6); terminar(s, t); falla(s, "cancelada"); return; }
    if (d[5] == 8 && s->continua) { terminar(s, t); return; }                              // una continua no contesta: es lo normal
    if (d[5] == 8 && s->emitiendo) { s->t_repetir = t; return; }                           // es el de la continua, no el de esta orden, que se perdio
    if (!d[5] && s->cmd < 3) s->emitiendo = s->continua;
    terminar(s, t);                                         // antes de avisar: quien pidio puede mandar otra
    if (s->cmd == 7) s->t_colgar = t + T_COLGAR;
    if (d[5]) falla(s, d[5] < 13 ? GEAR4[d[5]] : "estado desconocido");
    else if (s->cmd == 0x5E && m) { s->decimas = r[0]; bateria(s, "OK bateria", r[0]); avisar(s, &s->marca, true, NULL, r, m); }
    else if (s->cmd > 3) hecha(s, r, m);
    else if (m < 2) falla(s, "respuesta corta");
    else if (uei_falla(r[1])) falla(s, uei_falla(r[1]));
    else hecha(s, r + 1, m > 2 ? m - 1 : 0);                // desde el estado, como los archivos de capturas/ir/
}

void ses_reloj(ses_t *s, int64_t t)
{
    if (s->cola[0] && t >= s->t_vence) { s->cola[0] = 0; s->decir(s->marca_cola ? "MQTT FALLO vencida" : "FALLO vencida: el Gear4 no estuvo listo a tiempo"); avisar(s, &s->marca_cola, false, "vencida", NULL, 0); }
    if (s->luego && !s->cola[0]) { s->luego = false; s->descanso = true; }
    if (s->fase == FUERA) return;
    if (s->fase == SALUDO) {                                // dos llamadas cruzadas o un saludo a medias dejan un enlace mudo
        if (t - s->t_dato >= (s->t_dato == s->t_fase ? T_MUDO : T_CALLADO) || t - s->t_fase >= T_SALUDO) { s->decir("AVISO enlace mudo: cuelgo y reintento"); colgar(s); }
        return;
    }
    if (s->fase == ASENTANDO) {
        if (t - s->t_fase < T_ASENTAR) return;
        s->fase = LISTA; s->t_uso = t; s->decir("LISTO");
    }
    if (s->t_colgar && t >= s->t_colgar) { s->t_colgar = 0; colgar(s); return; }
    if (s->t_orden) {
        if (t >= s->t_orden) {
            if (s->sosteniendo) {                           // al colgar, el Gear4 le corta la corriente al chip (015fb): es la forma segura de parar
                s->decir("AVISO no confirmo que dejo de emitir: cuelgo"); colgar(s); return; }
            if (s->cmd == 3 && !s->t_repetir) { s->decir("AVISO el chip no contesto al corte: cuelgo"); terminar(s, t); falla(s, "sin respuesta"); colgar(s); return; }
            s->t_orden = s->t_repetir = 0;
            if (s->cancelando) { terminar(s, t); falla(s, "cancelada"); }
            else if (!s->continua) {
                falla(s, "sin respuesta");
                if (++s->sin_respuesta >= 2) { s->decir("AVISO dos seguidas sin respuesta: cuelgo y reconecto"); s->sin_respuesta = 0; colgar(s); return; }
            }
        } else if (s->t_repetir && t >= s->t_repetir) mandar(s, t);
    }
    if (s->sosteniendo && s->t_continua && t >= s->t_continua) { ses_soltar(s, "tope", t); return; }
    if (s->t_continua && t >= s->t_continua) { s->t_continua = 0; empezar(s, "parar", 0, t); return; }
    if (s->t_orden || s->t_colgar) return;                  // una a la vez
    if (s->emitiendo && !s->t_continua) { empezar(s, "parar", 0, t); return; }              // se corto, o el «parar» no llego
    if (s->cola[0]) { char l[sizeof s->cola]; strcpy(l, s->cola); s->cola[0] = 0; s->descanso = s->luego; s->luego = false; int m = s->marca_cola; s->marca_cola = 0; empezar(s, l, m, t); return; }
    if (s->t_continua) return;
    if (s->descanso || (s->ahorro && t - s->t_uso >= T_AHORRO)) { s->descanso = true; empezar(s, "descansar", 0, t); }
}

void ses_orden(ses_t *s, const char *l, int64_t t)
{
    if (!strcmp(l, "conectar")) { s->descanso = s->luego = false; s->t_contacto = t; s->decir("OK conectar"); return; }
    if (!strcmp(l, "modo siempre") || !strcmp(l, "modo ahorro")) { s->ahorro = l[5] == 'a'; s->descanso = s->luego = false; s->decir(s->ahorro ? "OK modo ahorro" : "OK modo siempre"); return; }
    if (!strcmp(l, "descansar")) {                          // al terminar lo que haya
        if (s->cola[0]) s->luego = true; else s->descanso = true;
        if (s->fase == FUERA) s->decir("OK descansar");
        return; }
    if (!strcmp(l, "cancelar")) { if (!ses_cancelar(s, t)) s->decir("FALLO cancelar: no se esta aprendiendo"); return; }
    if (!strcmp(l, "parar")) {
        if (s->cola[0]) { s->cola[0] = 0; avisar(s, &s->marca_cola, false, "cancelada", NULL, 0); }
        if (ses_soltar(s, "soltada", t)) { s->decir("OK parar"); return; }
        if (s->fase != LISTA || s->t_colgar) { s->decir(s->emitiendo ? "EN ESPERA de conexion" : "OK parar"); return; }
        if (s->t_orden && !s->continua) { s->decir("FALLO ocupado"); return; }
        empezar(s, l, 0, t); return;
    }
    ses_pedir(s, l, 0, t + T_COLA + (s->t_orden && s->cmd == 2 ? T_APRENDER : 0), t);
}

bool ses_cancelar(ses_t *s, int64_t t)
{
    if (!strcmp(s->cola, "aprender")) { s->cola[0] = 0; s->decir("OK cancelar"); avisar(s, &s->marca_cola, false, "cancelada", NULL, 0); return true; }
    if (!s->t_orden || s->cmd != 2 || s->continua) return false;
    if (s->cancelando) return true;
    s->cancelando = true; s->t_repetir = 0; s->t_orden = t + T_CANCELAR;                    // s->cmd sigue en 2: la que se cierra es «aprender»
    if (!iap_gear4(&s->iap, 4, s->d, 0)) { terminar(s, t); falla(s, "sin sesion"); }
    return true;
}

bool ses_soltar(ses_t *s, const char *motivo, int64_t t)
{
    if (!s->sosteniendo) return false;
    if (s->motivo) return true;                             // ya se esta deteniendo
    s->motivo = motivo;
    if (!s->t_orden || s->t_repetir) { acabar(s, t); return true; }                         // el Gear4 esta libre, o la rechazo por ocupado
    s->t_continua = 0; s->t_orden = t + T_CANCELAR;
    if (!iap_gear4(&s->iap, 4, s->d, 0)) colgar(s);
    return true;
}

bool ses_prolongar(ses_t *s, uint16_t tope, int64_t t)
{
    if (!s->sosteniendo || s->motivo || !s->t_continua) return false;
    s->t_continua = t + tope < s->t_max ? t + tope : s->t_max;
    return true;
}

bool ses_retirar(ses_t *s, int marca)
{
    if (!s->cola[0] || s->marca_cola != marca) return false;
    s->cola[0] = 0; s->marca_cola = 0;
    return true;
}

bool ses_libre(const ses_t *s) { return !s->cola[0] && !s->t_orden && !s->t_continua; }

bool ses_pedir(ses_t *s, const char *l, int marca, int64_t vence, int64_t t)
{
    ses_t *p = malloc(sizeof *p);                           // se valida antes de aceptarla
    if (!p) { s->decir("FALLO sin memoria"); return false; }
    int ok = preparar(p, l); free(p);
    if (!ok || strlen(l) >= sizeof s->cola) { s->decir(AYUDA); return false; }
    if (s->cola[0]) { s->decir("FALLO ocupado"); return false; }
    if (!s->sosteniendo && s->t_continua && s->continua) s->t_orden = 0;      // la que llega reemplaza a la continua
    strcpy(s->cola, l); s->t_vence = vence; s->marca_cola = marca;
    ses_soltar(s, "reemplazada", t);
    if (s->fase != LISTA) s->decir("EN ESPERA de conexion");
    if (s->fase == FUERA) { s->t_contacto = t; s->t_llamada = 0; }
    return true;
}

bool ses_llamar(ses_t *s, int64_t t)
{
    if (s->fase != FUERA || (s->descanso && !s->cola[0] && !s->emitiendo)) return false;
    if (t - s->t_llamada < (t - s->t_contacto >= T_PACIENCIA ? T_ESPACIADO : T_LLAMAR)) return false;
    s->t_llamada = t;
    return true;
}

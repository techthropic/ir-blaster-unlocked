// SPDX-License-Identifier: GPL-3.0-or-later
#include "contrato.h"
#include "cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { EMITIR = 1, EMITIR_CAPTURA, APRENDER, MANTENER, SECUENCIA, LEER_AJUSTES, ESCRIBIR_AJUSTES };
#define PULSO_MS 100                                        // lo que dura un toque: menos que dos tramas de Samsung (108 ms cada una); de Sony (45 ms) caben las 3 que pide
#ifndef MANTENER_VISTO
#define MANTENER_VISTO 1                                    // el chip confirma el corte del 04 (2026-12-26). En 0 no se anuncia
#endif
#define ANUNCIO_MANTENER_1 "\"mantener\",\"soltar\","
#define ANUNCIO_MANTENER_0 ""
#define PEGAR(a, b) a##b
#define ANUNCIO(v) PEGAR(ANUNCIO_MANTENER_, v)
#define ANUNCIO_MANTENER ANUNCIO(MANTENER_VISTO)
#define CAPACIDADES "[\"emitir\",\"emitir_captura\",\"aprender\",\"cancelar\",\"guardar_captura\",\"leer_captura\",\"borrar_captura\"," \
    ANUNCIO_MANTENER "\"secuencia\",\"leer_ajustes\",\"escribir_ajustes\"]"
enum { M_PEDIDO = 1, M_BATERIA };

static const struct { const char *n; uint8_t t; } TECLAS[] = {                         // chip-uei.md
    {"power", 0x01}, {"encender", 0x02}, {"apagar", 0x03}, {"canal+", 0x04}, {"canal-", 0x05}, {"vol+", 0x06}, {"vol-", 0x07}, {"silencio", 0x08},
    {"1", 0x09}, {"2", 0x0A}, {"3", 0x0B}, {"4", 0x0C}, {"5", 0x0D}, {"6", 0x0E}, {"7", 0x0F}, {"8", 0x10}, {"9", 0x11}, {"0", 0x12}, {"entrada", 0x16},
    {"menu", 0x21}, {"guia", 0x23}, {"salir", 0x24}, {"atras", 0x25}, {"arriba", 0x26}, {"abajo", 0x27}, {"izquierda", 0x28}, {"derecha", 0x29}, {"ok", 0x2A},
    {"info", 0x2E}, {"hdmi1", 0x49}, {"hdmi2", 0x4A}, {"hdmi3", 0x4B}, {"hdmi4", 0x4C}};

static const char *texto(const cJSON *j, const char *k) { const char *s = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(j, k)); return s ? s : ""; }

static bool hex(const char *s, size_t largo, unsigned *v)
{
    if (strlen(s) != largo || strspn(s, "0123456789ABCDEFabcdef") != largo) return false;
    *v = strtoul(s, NULL, 16);
    return true;
}

static bool leer_tecla(const char *s, uint8_t *t)
{
    unsigned v;
    for (size_t i = 0; i < sizeof TECLAS / sizeof *TECLAS; i++) if (!strcmp(s, TECLAS[i].n)) { *t = TECLAS[i].t; return true; }
    if (!hex(s, 2, &v)) return false;
    *t = v;
    return true;
}

static bool leer_equipo(const char *s, uint16_t *e)         // «T0812», como en las listas publicas, o «032C», como lo pide el chip
{
    static const char L[] = "TCNSVYRMADH"; static const char BAJO[] = "01234677" "89A", ALTO[] = "BCDE" "-" "5FFF--"; unsigned v;
    const char *p = *s ? strchr(L, *s) : NULL;
    if (p && strlen(s) == 5 && strspn(s + 1, "0123456789") == 4) {
        v = atoi(s + 1); char t = v < 4096 ? BAJO[p - L] : ALTO[p - L];
        if (t == '-') return false;
        *e = (t <= '9' ? t - '0' : t - 'A' + 10) << 12 | (v & 0xFFF);
        return true;
    }
    if (!hex(s, 4, &v)) return false;
    *e = v;
    return true;
}

static bool nombre_valido(const char *s) { size_t n = strlen(s); return n && n < 16 && strspn(s, "abcdefghijklmnopqrstuvwxyz0123456789-") == n; }     // 15: tope de una clave NVS

// Con el control lejos o de lado, el Gear4 pierde el comienzo de la primera marca: el codigo llega bien y ningun equipo lo obedece.
// Se nota en que esa marca es mas corta que las demas. El ruido del final es normal. Formato: chip-uei.md, «Datos de una captura».
static bool incompleta(const uint8_t *d, size_t n)
{
    if (n < 8 || d[0]) return true;
    size_t p = d[6], k = 7 + 4 * p; uint16_t m[16]; int veces[16] = {0}, usual = 0;
    if (!p || p > 16 || n <= k + 1 || d[k] < 2 || n < k + 1 + (d[k] + 1) / 2) return true;
    #define INDICE(i) (d[k + 1 + (i) / 2] >> ((i) % 2 ? 0 : 4) & 15)
    for (size_t i = 0; i < p; i++) m[i] = d[7 + 4 * i] << 8 | d[8 + 4 * i];
    for (int i = 0; i < d[k]; i++) { if (INDICE(i) >= p) return true; veces[INDICE(i)]++; }
    for (size_t i = 0; i < p; i++) if (veces[i] > veces[usual]) usual = i;
    return m[INDICE(0)] * 10 < m[usual] * 7;
}

static void resultado_v2(con_t *c, const char *id, bool ok, const char *error, const char *fin, int paso, const char *captura, const uint8_t *d, size_t n)
{
    cJSON *j = cJSON_CreateObject();
    if (*id) cJSON_AddStringToObject(j, "id", id); else cJSON_AddNullToObject(j, "id");
    cJSON_AddBoolToObject(j, "ok", ok);
    if (error) cJSON_AddStringToObject(j, "error", error);
    if (fin) cJSON_AddStringToObject(j, "fin", fin);
    if (paso >= 0) cJSON_AddNumberToObject(j, "paso", paso);
    if (captura && *captura) cJSON_AddStringToObject(j, "captura", captura);
    if (n && n < 220) { char h[441]; for (size_t i = 0; i < n; i++) sprintf(h + 2 * i, "%02x", d[i]); cJSON_AddStringToObject(j, "datos", h); }
    char *s = cJSON_PrintUnformatted(j);
    if (s) c->publicar("resultado", s, false);
    cJSON_free(s); cJSON_Delete(j);
}

static void resultado(con_t *c, const char *id, bool ok, const char *error, const char *captura, const uint8_t *d, size_t n) { resultado_v2(c, id, ok, error, NULL, -1, captura, d, n); }

static void nombre(const char *n, void *j) { cJSON_AddItemToArray(j, cJSON_CreateString(n)); }
static void capturas(con_t *c)                              // retenido: HA siempre sabe que hay en la placa
{
    cJSON *j = cJSON_CreateArray(); c->listar(nombre, j);
    char *s = cJSON_PrintUnformatted(j); if (s) c->publicar("capturas", s, true);
    cJSON_free(s); cJSON_Delete(j);
}

static void sacar(con_t *c, int i) { memmove(c->cola + i, c->cola + i + 1, (--c->n - i) * sizeof *c->cola); }

static void cerrar(con_t *c, int i, bool ok, const char *error, const char *fin)            // saca la orden i y contesta
{
    pedido_t p = c->cola[i];
    if (!i) { c->activa = false; c->t_sigue = 0; }
    sacar(c, i); resultado_v2(c, p.id, ok, error, fin, !ok && p.accion == SECUENCIA ? p.paso : -1, NULL, NULL, 0);
}

static bool visto(const con_t *c, const char *id) { for (int i = 0; i < 16; i++) if (!strcmp(c->vistos[i], id)) return true; return false; }
static void anotar(con_t *c, const char *id) { strcpy(c->vistos[c->iv++ % 16], id); }
static bool entre(const cJSON *v, double a, double b) { return cJSON_IsNumber(v) && v->valuedouble >= a && v->valuedouble <= b; }

static const char *leer_mantener(con_t *c, const cJSON *j, pedido_t *p)
{
    const cJSON *t = cJSON_GetObjectItemCaseSensitive(j, "tope_ms"); uint8_t d[220]; const char *cap = texto(j, "captura");
    p->accion = MANTENER;
    if (!entre(t, 100, T_SOSTENER)) return "tope_ms obligatorio, de 100 a 6000";
    p->tope = t->valuedouble;
    if (!cJSON_GetObjectItemCaseSensitive(j, "captura")) return !leer_equipo(texto(j, "equipo"), &p->equipo) ? "equipo: como T0812 o 032C" : !leer_tecla(texto(j, "tecla"), &p->tecla) ? "tecla desconocida" : NULL;
    if (cJSON_GetObjectItemCaseSensitive(j, "equipo") || cJSON_GetObjectItemCaseSensitive(j, "tecla")) return "equipo y tecla, o captura: no los dos";
    if (!nombre_valido(cap)) return "captura: 1 a 15 letras minusculas, numeros o guiones";
    return c->leer(cap, d, sizeof d) < 5 ? "no existe esa captura" : "captura no se puede mantener";      // la orden 10 del chip no se ha visto en modo continuo
}

static const char *leer_secuencia(const cJSON *j, pedido_t *p)
{
    const cJSON *q = cJSON_GetObjectItemCaseSensitive(j, "teclas"), *w = cJSON_GetObjectItemCaseSensitive(j, "pausa_ms"), *x; int n = cJSON_GetArraySize(q);
    p->accion = SECUENCIA;
    if (!leer_equipo(texto(j, "equipo"), &p->equipo)) return "equipo: como T0812 o 032C";
    if (!cJSON_IsArray(q) || n < 1 || n > C_SECUENCIA) return "teclas: una lista de 1 a 8";
    cJSON_ArrayForEach(x, q) if (!cJSON_IsString(x) || !leer_tecla(x->valuestring, &p->teclas[p->pasos++])) return "tecla desconocida";
    if (!entre(w, 100, 2000)) return "pausa_ms obligatorio, de 100 a 2000";
    p->pausa = w->valuedouble;
    return NULL;
}

static const char *leer_nuevos(const cJSON *j, pedido_t *p)            // todo se valida antes de escribir el primero
{
    const cJSON *x;
    p->accion = ESCRIBIR_AJUSTES;
    cJSON_ArrayForEach(x, j) {
        const char *k = x->string;
        if (!strcmp(k, "id") || !strcmp(k, "accion") || !strcmp(k, "vence_ms")) continue;
        if (!strcmp(k, "perfil")) return "perfil: solo lectura";
        if (!strcmp(k, "horario")) return "horario: solo lectura";
        if (!strcmp(k, "autoapagado_min")) {
            if (!entre(x, 120, 1080) || x->valuedouble != (int)x->valuedouble || p->autoapagado) return "autoapagado_min: entero de 120 a 1080";
            p->autoapagado = x->valuedouble;
        } else if (!strcmp(k, "nombre")) {
            const char *s = cJSON_IsString(x) ? x->valuestring : ""; size_t n = strlen(s);
            for (size_t i = 0; i < n; i++) if (s[i] < 32 || s[i] > 126) n = 0;
            if (!n || n >= sizeof p->nombre || *p->nombre) return "nombre: 1 a 20 caracteres ASCII imprimibles";
            strcpy(p->nombre, s);
        } else return "ajuste desconocido";
    }
    return p->autoapagado || *p->nombre ? NULL : "ningun ajuste que escribir";
}

// Llego otra orden, o empezo una «mantener» que ya tenia otras detras: la misma tecla corre el tope sin cortar la senal; cualquier otra la detiene.
static void relevo(con_t *c, int64_t t)
{
    while (c->activa && c->n > 1 && c->cola[0].accion == MANTENER && c->ses->sosteniendo) {
        const pedido_t *a = c->cola, *b = a + 1; char id[40];
        if (b->accion != MANTENER || b->equipo != a->equipo || b->tecla != a->tecla) { ses_soltar(c->ses, "reemplazada", t); return; }
        if (!ses_prolongar(c->ses, b->tope, t)) return;     // ya se detiene, o el Gear4 aun no la toma: esperara su turno
        strcpy(id, a->id); sacar(c, 0); resultado_v2(c, id, true, NULL, "renovada", -1, NULL, NULL, 0);
    }
}

static void soltar(con_t *c, const char *id, int64_t t)
{
    for (int i = c->n - 1; i >= c->activa; i--) if (c->cola[i].accion == MANTENER) cerrar(c, i, true, NULL, "soltada");
    resultado(c, id, true, NULL, NULL, NULL, 0);
    if (!c->activa || c->cola[0].accion != MANTENER || ses_soltar(c->ses, "soltada", t)) return;         // su resultado sale por con_fin
    if (ses_retirar(c->ses, M_PEDIDO)) cerrar(c, 0, true, NULL, "soltada");
}

void con_mensaje(con_t *c, const char *json, size_t n, int64_t t)
{
    if (n > C_LARGO) return;
    pedido_t p = {.veces = 1}; const char *error = NULL; cJSON *j = cJSON_ParseWithLength(json, n);
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(j, "vence_ms"), *r = cJSON_GetObjectItemCaseSensitive(j, "veces");
    const char *a = texto(j, "accion"), *cap = texto(j, "captura");
    snprintf(p.id, sizeof p.id, "%s", texto(j, "id"));
    if (!cJSON_IsObject(j)) error = "no es JSON";
    else if (!*p.id || strlen(texto(j, "id")) >= sizeof p.id) error = "falta id, o es muy largo";
    else if (!strcmp(a, "guardar_captura")) {               // no pasa por el Gear4: se resuelve aqui
        uint8_t d[220]; size_t k = 0; unsigned b; const char *h = texto(j, "datos"); size_t l = strlen(h);
        if (!nombre_valido(cap)) error = "captura: 1 a 15 letras minusculas, numeros o guiones";
        else if (l < 10 || l % 2 || l / 2 >= sizeof d || strspn(h, "0123456789abcdefABCDEF") != l || h[0] != '0' || h[1] != '0') error = "datos invalidos";
        else { for (; k < l / 2; k++) { char x[3] = {h[2 * k], h[2 * k + 1], 0}; hex(x, 2, &b); d[k] = b; } if (!c->guardar(cap, d, k)) error = "no se pudo guardar"; }
        resultado(c, p.id, !error, error, error ? NULL : cap, NULL, 0); if (!error) capturas(c);
        cJSON_Delete(j); return;
    }
    else if (!strcmp(a, "leer_captura") || !strcmp(a, "borrar_captura")) {
        uint8_t d[220]; int k = nombre_valido(cap) ? c->leer(cap, d, sizeof d) : -1; bool borra = a[0] == 'b';
        if (k < 0) error = "no existe esa captura"; else if (borra && !c->borrar(cap)) error = "no se pudo borrar";
        resultado(c, p.id, !error, error, error ? NULL : cap, d, error || borra ? 0 : k); if (!error && borra) capturas(c);
        cJSON_Delete(j); return;
    }
    else if (!strcmp(a, "cancelar")) {                      // no espera turno: detiene «aprender» y «secuencia», en curso o en cola
        bool habia = false;
        for (int i = c->n - 1; i >= c->activa; i--) if (c->cola[i].accion == APRENDER || c->cola[i].accion == SECUENCIA) { cerrar(c, i, false, "cancelada", NULL); habia = true; }
        if (c->activa && c->cola[0].accion == APRENDER) habia |= ses_cancelar(c->ses, t);       // su resultado sale por con_fin
        if (c->activa && c->cola[0].accion == SECUENCIA) {  // la tecla que ya salio termina, y con ella la secuencia
            habia = c->cola[0].cancelada = true; if (ses_retirar(c->ses, M_PEDIDO)) cerrar(c, 0, false, "cancelada", NULL); }
        resultado(c, p.id, habia, habia ? NULL : "no se esta aprendiendo", NULL, NULL, 0);
        cJSON_Delete(j); return;
    }
    else if (!strcmp(a, "soltar")) {                        // tampoco espera turno
        if (!visto(c, p.id)) { anotar(c, p.id); soltar(c, p.id, t); }
        cJSON_Delete(j); return;
    }
    else if (!v && !strcmp(a, "leer_ajustes")) p.accion = LEER_AJUSTES;                     // a estas dos el contrato no les exige «vence_ms»
    else if (!v && !strcmp(a, "escribir_ajustes")) error = leer_nuevos(j, &p);
    else if (!cJSON_IsNumber(v) || v->valuedouble < 100 || v->valuedouble > C_VENCE_MAX) error = "vence_ms obligatorio, de 100 a 120000";
    else if (r && (!cJSON_IsNumber(r) || r->valuedouble < 1 || r->valuedouble > 20)) error = "veces: de 1 a 20";
    else if (!strcmp(a, "emitir")) {
        p.accion = EMITIR;
        if (!leer_equipo(texto(j, "equipo"), &p.equipo)) error = "equipo: como T0812 o 032C";
        else if (!leer_tecla(texto(j, "tecla"), &p.tecla)) error = "tecla desconocida";
    } else if (!strcmp(a, "emitir_captura") || !strcmp(a, "aprender")) {
        uint8_t d[220]; p.accion = a[0] == 'e' ? EMITIR_CAPTURA : APRENDER;
        if (!nombre_valido(cap)) error = "captura: 1 a 15 letras minusculas, numeros o guiones";
        else if (p.accion == EMITIR_CAPTURA && c->leer(cap, d, sizeof d) < 5) error = "no existe esa captura";
        else strcpy(p.captura, cap);
    }
    else if (!strcmp(a, "mantener")) error = leer_mantener(c, j, &p);
    else if (!strcmp(a, "secuencia")) error = leer_secuencia(j, &p);
    else if (!strcmp(a, "leer_ajustes")) p.accion = LEER_AJUSTES;
    else if (!strcmp(a, "escribir_ajustes")) error = leer_nuevos(j, &p);
    else error = "accion desconocida";
    if (!error && visto(c, p.id)) { cJSON_Delete(j); return; }     // repetida: ni se emite ni se contesta otra vez
    if (!error && c->n == C_COLA) error = "cola llena";
    if (error) resultado(c, p.id, false, error, NULL, NULL, 0);
    else {
        if (r && p.accion != APRENDER) p.veces = r->valuedouble;
        p.vence = t + (v ? (int64_t)v->valuedouble : T_COLA); c->cola[c->n++] = p; anotar(c, p.id); relevo(c, t);
    }
    cJSON_Delete(j);
}

static void terminar(con_t *c, bool ok, const char *error, const char *captura, const uint8_t *d, size_t n)
{
    char id[40]; strcpy(id, c->cola[0].id); c->activa = false; sacar(c, 0);
    resultado(c, id, ok, error, captura, d, n);
}

// Las de varios pasos: el siguiente sale a los «ms», y en medio no entra otra orden. Ya empezo: no vence por esperar.
static void sigue(con_t *c, int ms, int64_t t) { c->activa = false; c->t_sigue = t + ms; c->cola[0].empezo = true; c->cola[0].vence = t + ms + T_ORDEN; }

// Pasos de los ajustes: escribir 55 y 5A, y leer 56, 5B, 60 y 62.
enum { P_AUTOAPAGADO, P_NOMBRE, P_LEER };
static const char *LEER[] = {"leer 56", "leer 5B", "leer 60", "leer 62"};

static void publicar_ajustes(con_t *c)
{
    cJSON *j = cJSON_CreateObject(), *h;
    cJSON_AddNumberToObject(j, "autoapagado_min", c->aj.autoapagado / 60); cJSON_AddStringToObject(j, "nombre", c->aj.nombre);
    cJSON_AddStringToObject(j, "perfil", c->aj.de_fabrica ? "de_fabrica" : "personalizado"); h = cJSON_AddObjectToObject(j, "horario");
    cJSON_AddBoolToObject(h, "activo", c->aj.activo); cJSON_AddNumberToObject(h, "desde", c->aj.desde); cJSON_AddNumberToObject(h, "hasta", c->aj.hasta);
    char *s = cJSON_PrintUnformatted(j); if (s) c->publicar("ajustes", s, true);
    cJSON_free(s); cJSON_Delete(j);
}

static bool anotar_ajuste(con_t *c, int i, const uint8_t *d, size_t n)
{
    switch (i) {
    case 0: if (n < 2) return false; c->aj.autoapagado = d[0] << 8 | d[1]; return true;     // segundos
    case 1: if (!n || d[0] >= n) return false;
        size_t k = 0;                                       // largo y texto; el largo que devuelve cuenta un cero final
        for (; k < d[0] && k < sizeof c->aj.nombre - 1 && d[k + 1]; k++) c->aj.nombre[k] = d[k + 1] >= 32 && d[k + 1] < 127 ? d[k + 1] : '?';
        c->aj.nombre[k] = 0; return true;
    case 2: if (n < 5) return false; c->aj.de_fabrica = !memcmp(d, "\x28\x12\1\2", 4) && d[4] < 2; return true;     // el ultimo no cambia el ritmo
    default: if (n < 5) return false; c->aj.activo = d[0]; c->aj.desde = d[3]; c->aj.hasta = d[4]; return true;
    }
}

static void fin_ajuste(con_t *c, bool ok, const char *error, const uint8_t *d, size_t n, int64_t t)
{
    pedido_t *p = c->cola;
    if (!ok && (p->paso >= P_LEER || c->ses->fase == FUERA)) { cerrar(c, 0, false, error, NULL); return; }
    if (p->paso < P_LEER) {                                 // si no lo quiso, no escribe mas; igual relee, para publicar lo que hay
        if (!ok) p->falla = p->paso == P_NOMBRE ? "nombre: el Gear4 no lo guardo" : "autoapagado_min: el Gear4 no lo guardo";
        p->paso = ok && p->paso == P_AUTOAPAGADO && *p->nombre ? P_NOMBRE : P_LEER;
    } else if (!anotar_ajuste(c, p->paso - P_LEER, d, n)) { cerrar(c, 0, false, "el Gear4 contesto algo inesperado", NULL); return; }
    else if (++p->paso == P_LEER + 4) {
        publicar_ajustes(c);
        if (!p->falla && p->autoapagado && c->aj.autoapagado != p->autoapagado * 60) p->falla = "autoapagado_min: el Gear4 no lo guardo";
        if (!p->falla && *p->nombre && strcmp(c->aj.nombre, p->nombre)) p->falla = "nombre: el Gear4 no lo guardo";
        cerrar(c, 0, !p->falla, p->falla, NULL); return;
    }
    sigue(c, 0, t);
}

void con_fin(con_t *c, int marca, bool ok, const char *error, const uint8_t *d, size_t n, int64_t t)
{
    if (marca != M_PEDIDO || !c->activa) return;
    pedido_t *p = c->cola;
    if (ok && p->accion == APRENDER) {
        char nom[16]; strcpy(nom, p->captura);
        if (incompleta(d, n)) terminar(c, false, "senal incompleta: acerca el control, de frente, y repite", NULL, d, n);
        else if (n > 219) terminar(c, false, "codigo muy largo: no se puede emitir", NULL, NULL, 0);
        else if (!c->guardar(nom, d, n)) terminar(c, false, "aprendio, pero no se pudo guardar", NULL, d, n);
        else { terminar(c, true, NULL, nom, d, n); capturas(c); }
    } else if (p->accion == MANTENER) cerrar(c, 0, ok, error, ok ? c->ses->motivo : c->ses->sosteniendo && c->ses->fase == FUERA ? "cortada" : NULL);
    else if (p->accion == LEER_AJUSTES || p->accion == ESCRIBIR_AJUSTES) fin_ajuste(c, ok, error, d, n, t);
    else if (p->accion == SECUENCIA) {
        if (!ok) cerrar(c, 0, false, error, NULL);
        else if (++p->paso == p->pasos) cerrar(c, 0, true, NULL, NULL);
        else if (p->cancelada) cerrar(c, 0, false, "cancelada", NULL);
        else sigue(c, p->pausa, t);
    } else if (ok && --p->veces) { c->activa = false; if (p->vence < t + T_ORDEN) p->vence = t + T_ORDEN; }      // ya empezo: termina las repeticiones
    else terminar(c, ok, error, NULL, NULL, 0);
}

static void lanzar(con_t *c, int64_t t)
{
    pedido_t *p = c->cola; char l[460];
    if (p->accion == EMITIR) snprintf(l, sizeof l, "pulso %04X %02X %04X", p->equipo, p->tecla, PULSO_MS);
    else if (p->accion == APRENDER) strcpy(l, "aprender");
    else if (p->accion == MANTENER) snprintf(l, sizeof l, "sostener %04X %02X %04X", p->equipo, p->tecla, p->tope);
    else if (p->accion == SECUENCIA) snprintf(l, sizeof l, "pulso %04X %02X %04X", p->equipo, p->teclas[p->paso], PULSO_MS);
    else if (p->accion == LEER_AJUSTES || p->accion == ESCRIBIR_AJUSTES) {
        if (!p->empezo) p->paso = p->autoapagado ? P_AUTOAPAGADO : *p->nombre ? P_NOMBRE : P_LEER;
        if (p->paso >= P_LEER) strcpy(l, LEER[p->paso - P_LEER]);
        else if (p->paso == P_AUTOAPAGADO) snprintf(l, sizeof l, "guardar 55 %04X", p->autoapagado * 60);
        else { size_t k = sprintf(l, "guardar 5A %02X", (unsigned)strlen(p->nombre)); for (char *q = p->nombre; *q; q++) k += sprintf(l + k, "%02X", *q); }
    }
    else {
        uint8_t d[220]; int n = c->leer(p->captura, d, sizeof d); size_t k = sprintf(l, "captura ");
        if (n < 5) { terminar(c, false, "no existe esa captura", NULL, NULL, 0); return; }
        for (int i = 0; i < n; i++) k += sprintf(l + k, "%02x", d[i]);
    }
    c->activa = true;
    if (!ses_pedir(c->ses, l, M_PEDIDO, p->vence, t)) cerrar(c, 0, false, "no se pudo pedir", NULL);
}

static void estado(con_t *c, int64_t t)
{
    ses_t *s = c->ses; char l[sizeof c->ultimo], v[12] = "null", k[60] = "null";
    if (s->fase != FUERA) c->t_fuera = 0; else if (!c->t_fuera) c->t_fuera = t;
    const char *f = s->fase == LISTA && !s->descanso ? "lista" : s->descanso ? "descanso" : s->fase == FUERA && t - c->t_fuera >= C_PERDIDA ? "perdida" : "conectando";
    if (s->decimas) snprintf(v, sizeof v, "%d.%d", s->decimas / 10, s->decimas % 10);
    if (s->corte) snprintf(k, sizeof k, "{\"motivo\":\"%s\",\"numero\":%u}", s->corte, s->cortes);
    const char *o = s->sosteniendo ? "\"manteniendo\"" : c->n && c->cola[0].accion == SECUENCIA && (c->cola[0].empezo || (c->activa && s->t_orden)) ? "\"secuencia\"" :
        s->t_orden && s->cmd == 2 ? "\"aprendiendo\"" : "null";
    snprintf(l, sizeof l, "{\"sesion\":\"%s\",\"bateria_v\":%s,\"contrato\":2,\"firmware\":\"%.31s\",\"aparato\":\"Gear4 UnityRemote\",\"ocupado\":%s,\"ultimo_corte\":%s,\"capacidades\":" CAPACIDADES ",\"max_mantener_ms\":%d}",
        f, v, c->firmware ? c->firmware : "", o, k, T_SOSTENER);
    if (strcmp(l, c->ultimo)) { strcpy(c->ultimo, l); c->publicar("estado", l, true); }
}

void con_reloj(con_t *c, int64_t t)
{
    for (int i = c->activa; i < c->n; i++)
        if (t >= c->cola[i].vence) cerrar(c, i--, false, "vencida", NULL);
    if (c->n && c->cola[0].empezo && c->ses->fase != LISTA && (!c->activa || ses_retirar(c->ses, M_PEDIDO))) cerrar(c, 0, false, "se corto la conexion", NULL);       // entre dos pasos
    relevo(c, t);
    if (c->n && !c->activa && t >= c->t_sigue && ses_libre(c->ses)) lanzar(c, t);
    else if (!c->n && c->ses->fase == LISTA && !c->ses->descanso && ses_libre(c->ses) && (!c->t_bateria || t - c->t_bateria >= C_BATERIA)) {
        c->t_bateria = t; ses_pedir(c->ses, "bateria", M_BATERIA, t + T_COLA, t); }
    estado(c, t);
}

void con_conectado(con_t *c) { c->publicar("disponible", "online", true); capturas(c); c->ultimo[0] = 0; }

// SPDX-License-Identifier: GPL-3.0-or-later
// El contrato MQTT con un Gear4 de mentira y un reloj falso. Compilar y correr: ver correr.sh
#include "cJSON.h"
#include "../main/contrato.h"
#include <stdio.h>
#include <string.h>
static ses_t s; static con_t c; static int64_t t; static char pub[20000]; static int enviadas, malas; static uint8_t ult[300]; static size_t nult;
static uint8_t cap[220]; static int ncap; static char nomcap[16];
static void enviar(const uint8_t *d, size_t n) { if (d[4] == 0x43) { enviadas++; memcpy(ult, d + 9, n - 10); nult = n - 10; } }
static void azar(uint8_t *d, size_t n) { memset(d, 7, n); }
static void colgar(void) { ses_cerrada(&s, t); }
static void decir(const char *l) { (void)l; }
static void rsp(const uint8_t *d, size_t n) { ses_respuesta(&s, d, n, t); }
static void fin(int m, bool ok, const char *e, const uint8_t *d, size_t n) { con_fin(&c, m, ok, e, d, n, t); }
static void publicar(const char *tema, const char *j, bool r) { size_t k = strlen(pub); snprintf(pub + k, sizeof pub - k, "%s%s %s\n", tema, r ? "*" : "", j); }
static int leer(const char *n, uint8_t *d, size_t m) { if (!ncap || strcmp(n, nomcap) || (size_t)ncap > m) return -1; memcpy(d, cap, ncap); return ncap; }
static bool guardar(const char *n, const uint8_t *d, size_t k) { strcpy(nomcap, n); memcpy(cap, d, k); ncap = k; return true; }
static bool borrar(const char *n) { (void)n; ncap = 0; return true; }
static void listar(void (*cada)(const char *, void *), void *x) { if (ncap) cada(nomcap, x); }
static void rx(uint8_t cmd, const void *d, size_t n)
{
    uint8_t b[300] = {0x55, n + 4, 0, cmd, 1, 1}; memcpy(b + 6, d, n); uint8_t x = 0;
    for (size_t i = 1; i < n + 6; i++) x += b[i];
    b[n + 6] = -x; ses_datos(&s, b, n + 7, t);
}
static void contesta(uint8_t cmd, uint8_t est, const void *d, size_t n)
{
    uint8_t b[300] = {0, 1, 0xAA, 0x55, n + 4, 0x20, cmd, est}; memcpy(b + 8, d, n); uint8_t x = 0;
    for (size_t i = 4; i < n + 8; i++) x ^= b[i];
    b[n + 8] = x; rx(0x42, b, n + 9);
}
static void pasa(int ms) { for (int i = 0; i < ms; i += 100) { t += 100; ses_reloj(&s, t); con_reloj(&c, t); } }
static void conecta(void) { ses_conectada(&s, t); rx(0x38, "", 0); rx(0x39, "\1\3\0\0\1", 5); rx(0x3B, "\0", 1); rx(0x15, "\2\0\0\0", 4); rx(0x18, "firma", 5); rx(0x41, "\0\x3f", 2); }
static void nueva(void)
{
    memset(&s, 0, sizeof s); memset(&c, 0, sizeof c); ncap = enviadas = 0; pub[0] = 0; t = 1000000;
    s.iap.enviar = enviar; s.iap.azar = azar; s.iap.respuesta = rsp; s.colgar = colgar; s.decir = decir; s.fin = fin; ses_iniciar(&s, t);
    c.ses = &s; c.publicar = publicar; c.leer = leer; c.guardar = guardar; c.borrar = borrar; c.listar = listar;
}
static void lista(void) { nueva(); conecta(); pasa(5200); contesta(0x5E, 0, "\x28", 1); pasa(100); pub[0] = 0; enviadas = 0; }
static void m(const char *j) { con_mensaje(&c, j, strlen(j), t); }
// Dos capturas de controles Samsung: silencio, limpia, e inicio, con la primera marca cortada (el televisor no la obedecio)
static const uint8_t BUENA[] = {0, 0x00, 0x00, 0x01, 0x39, 0x00, 0xd2, 0x08, 0x00, 0x90, 0xff, 0x6f, 0x01, 0x20, 0x5f, 0xa3, 0x08, 0xd1, 0x08, 0xd8, 0x01, 0x20, 0x03, 0x4a, 0x00, 0x90, 0x01, 0xe8, 0x01, 0x20, 0x01, 0x14, 0x00, 0x90, 0x01, 0x5b, 0x00, 0x90, 0x00, 0xd0, 0x2a, 0x23, 0x33, 0x55, 0x55, 0x53, 0x33, 0x55, 0x55, 0x53, 0x33, 0x35, 0x55, 0x55, 0x55, 0x53, 0x33, 0x31, 0x47, 0x60, 0x47, 0x60};
static const uint8_t CORTADA[] = {0, 0x00, 0x00, 0x01, 0x33, 0x00, 0xd2, 0x07, 0x01, 0x20, 0x5f, 0xa2, 0x00, 0x76, 0x11, 0x33, 0x01, 0x20, 0x03, 0x4a, 0x00, 0x90, 0x01, 0xe9, 0x01, 0x20, 0x01, 0x14, 0x00, 0x90, 0x01, 0x5b, 0x00, 0x90, 0x00, 0xd1, 0x26, 0x12, 0x22, 0x44, 0x44, 0x42, 0x22, 0x44, 0x44, 0x42, 0x44, 0x22, 0x22, 0x44, 0x22, 0x44, 0x44, 0x20, 0x36, 0x51};
static void ok_ir(void) { contesta(ult[3], 0, "\1\0", 2); }
#define V(que, x) do { bool ok_ = (x); malas += !ok_; printf("%s  %s\n", ok_ ? "bien" : "MAL ", que); if (!ok_) printf("      publicado: %s", pub); } while (0)
#define P(x) (strstr(pub, x) != NULL)
static int cuenta(const char *x) { int k = 0; for (char *p = pub; (p = strstr(p, x)); p++) k++; return k; }
int main(void)
{
    nueva(); con_conectado(&c); pasa(200); V("al conectar: disponible retenido y estado conectando", P("disponible* online") && P("estado* {\"sesion\":\"conectando\",\"bateria_v\":null,\"contrato\":2,"));
    pasa(61000); V("un minuto sin Gear4: perdida", P("\"perdida\""));
    conecta(); pasa(5200); V("al quedar lista lee la bateria", P("\"lista\"") && enviadas == 1); contesta(0x5E, 0, "\x28", 1); pasa(100); V("y publica 4.0 V", P("\"bateria_v\":4.0"));
    pub[0] = 0; pasa(5000); V("sin cambios no repite el estado", !pub[0]);
    V("sin cortes: ultimo_corte null", strstr(c.ultimo, "\"ultimo_corte\":null,"));
    for (int i = 1; i < 3; i++) { ses_cerrada(&s, t); pasa(200); char q[80]; sprintf(q, "\"ultimo_corte\":{\"motivo\":\"sin_aviso\",\"numero\":%d}", i); V("un corte se publica, y el numero distingue dos iguales", P(q) && P("max_mantener_ms\":6000}")); conecta(); pasa(5200); }
    { cJSON *j = cJSON_Parse(c.ultimo); V("el estado sigue siendo JSON valido", j != NULL); cJSON_Delete(j); }

    lista(); m("{\"id\":\"a\",\"accion\":\"emitir\",\"equipo\":\"T0812\",\"tecla\":\"vol+\",\"vence_ms\":5000}"); pasa(200);
    V("emitir: sale una orden y aun no hay resultado", enviadas == 1 && !P("resultado")); ok_ir(); V("resultado ok con su id", P("resultado {\"id\":\"a\",\"ok\":true}"));
    lista(); m("{\"id\":\"a\",\"accion\":\"emitir\",\"equipo\":\"032C\",\"tecla\":\"06\",\"vence_ms\":5000,\"veces\":3}");
    for (int i = 0; i < 3; i++) { pasa(200); ok_ir(); }
    pasa(500); V("veces 3: tres emisiones, un resultado", enviadas == 3 && cuenta("resultado") == 1);
    lista(); for (int i = 0; i < 9; i++) { char q[120]; sprintf(q, "{\"id\":\"q%d\",\"accion\":\"emitir\",\"equipo\":\"T0812\",\"tecla\":\"vol+\",\"vence_ms\":90000}", i); m(q); }
    V("la novena no cabe", cuenta("cola llena") == 1); for (int i = 0; i < 8; i++) { pasa(200); ok_ir(); } pasa(200); V("las ocho salen de a una y en orden", enviadas == 8 && cuenta("\"ok\":true") == 8);

    lista(); for (int i = 0; i < 2; i++) { m("{\"id\":\"d\",\"accion\":\"emitir\",\"equipo\":\"T0812\",\"tecla\":\"power\",\"vence_ms\":5000}"); pasa(200); if (!i) ok_ir(); } pasa(500); V("id repetido: se emite y se contesta una sola vez", enviadas == 1 && cuenta("resultado") == 1);

    nueva(); m("{\"id\":\"v\",\"accion\":\"emitir\",\"equipo\":\"T0812\",\"tecla\":\"vol+\",\"vence_ms\":3000}"); pasa(3300); V("sin Gear4 vence a su hora", cuenta("vencida") == 1 && !enviadas);
    conecta(); pasa(6000); V("y no sale tarde", !P("\"ok\":true") && enviadas == 1);          // la unica es la de la bateria
    lista(); m("{\"id\":\"x\",\"accion\":\"emitir\",\"equipo\":\"T0812\",\"tecla\":\"vol+\",\"vence_ms\":3000}"); pasa(200); ses_cerrada(&s, t); V("se corta a media orden: falla con id", P("\"id\":\"x\",\"ok\":false") && cuenta("resultado") == 1);
    lista(); m("{\"id\":\"x\",\"accion\":\"emitir\",\"equipo\":\"T0812\",\"tecla\":\"vol+\",\"vence_ms\":3000}"); pasa(200); pasa(9200); V("Gear4 callado: un solo resultado, sin respuesta", P("sin respuesta") && cuenta("resultado") == 1);

    lista(); m("{\"id\":\"l\",\"accion\":\"aprender\",\"captura\":\"tv-power\",\"vence_ms\":60000}"); pasa(200); contesta(2, 0, BUENA, sizeof BUENA);
    V("aprender guarda y lo dice", P("\"ok\":true,\"captura\":\"tv-power\"") && ncap == sizeof BUENA - 1 && P("\"datos\":\"000001"));
    enviadas = 0; m("{\"id\":\"e\",\"accion\":\"emitir_captura\",\"captura\":\"tv-power\",\"vence_ms\":5000}"); pasa(200); V("y se puede emitir", enviadas == 1); ok_ir();
    m("{\"id\":\"e2\",\"accion\":\"emitir_captura\",\"captura\":\"otra\",\"vence_ms\":5000}"); V("captura que no existe", P("no existe esa captura"));
    lista(); m("{\"id\":\"l\",\"accion\":\"aprender\",\"captura\":\"mala\",\"vence_ms\":60000}"); pasa(200); contesta(2, 0, CORTADA, sizeof CORTADA); V("captura con el comienzo cortado: la rechaza y no la guarda", P("senal incompleta") && P("\"ok\":false") && !ncap);
    for (size_t i = 1; i < sizeof BUENA; i++) { lista(); m("{\"id\":\"l\",\"accion\":\"aprender\",\"captura\":\"mala\",\"vence_ms\":60000}"); pasa(200); contesta(2, 0, BUENA, i); malas += ncap != 0; }
    V("captura truncada en cualquier punto: no se guarda", !ncap);
    lista(); m("{\"id\":\"g\",\"accion\":\"guardar_captura\",\"captura\":\"tv-vol\",\"datos\":\"0000014e00ff\"}"); V("guardar_captura con datos", P("\"ok\":true,\"captura\":\"tv-vol\"") && ncap == 6 && !enviadas);
    m("{\"id\":\"g\",\"accion\":\"guardar_captura\",\"captura\":\"../x\",\"datos\":\"0000014e00ff\"}"); V("nombre peligroso rechazado", P("captura: 1 a 15"));

    V("al guardar se publica la lista, retenida", P("capturas* [\"tv-vol\"]"));
    pub[0] = 0; m("{\"id\":\"r\",\"accion\":\"leer_captura\",\"captura\":\"tv-vol\"}"); V("leer_captura devuelve los datos", P("\"datos\":\"0000014e00ff\""));
    pub[0] = 0; m("{\"id\":\"b\",\"accion\":\"borrar_captura\",\"captura\":\"otra\"}"); V("borrar una que no existe falla y no borra nada", P("no existe") && ncap);
    pub[0] = 0; m("{\"id\":\"b\",\"accion\":\"borrar_captura\",\"captura\":\"tv-vol\"}"); V("borrar_captura borra y actualiza la lista, sin hablarle al Gear4", P("\"ok\":true") && P("capturas* []") && !ncap && !enviadas);

    lista(); m("{\"id\":\"x\",\"accion\":\"cancelar\"}"); V("cancelar sin aprender: lo dice", P("\"id\":\"x\",\"ok\":false") && P("no se esta aprendiendo") && !enviadas);
    lista(); m("{\"id\":\"l\",\"accion\":\"aprender\",\"captura\":\"nueva\",\"vence_ms\":60000}"); pasa(2000); m("{\"id\":\"l2\",\"accion\":\"aprender\",\"captura\":\"nueva\",\"vence_ms\":60000}"); m("{\"id\":\"x\",\"accion\":\"cancelar\"}"); V("cancelar: contesta y saca la que esperaba", P("\"id\":\"x\",\"ok\":true") && P("\"id\":\"l2\",\"ok\":false") && ult[3] == 4);
    contesta(4, 0, "", 0); pasa(1600); V("la que corria termina una sola vez, sin guardar", cuenta("\"id\":\"l\"") == 1 && P("\"error\":\"cancelada\"") && !P("nueva\"") && !c.n && !c.activa);
    nueva(); m("{\"id\":\"l\",\"accion\":\"aprender\",\"captura\":\"nueva\",\"vence_ms\":60000}"); pasa(500); m("{\"id\":\"x\",\"accion\":\"cancelar\"}"); V("tambien si aun no hay conexion", P("\"id\":\"l\",\"ok\":false") && P("\"id\":\"x\",\"ok\":true") && !c.n);
    // --- version 2
    #define MANTENER(id, x) m("{\"id\":\"" id "\",\"accion\":\"mantener\",\"equipo\":\"T0812\",\"vence_ms\":5000," x "}")
    #define VOLMAS "\"tecla\":\"vol+\",\"tope_ms\":2000"
    #define SOLTAR(id) m("{\"id\":\"" id "\",\"accion\":\"soltar\"}")
    #define PARO contesta(2, 0, "\1\6", 2)
    c.firmware = "v9"; con_conectado(&c); pasa(100); V("mantener y soltar se anuncian", P("\"soltar\"") && P("\"mantener\"") && P("\"secuencia\"")); V("estado: lo nuevo", P("\"contrato\":2,\"firmware\":\"v9\",\"aparato\":\"Gear4 UnityRemote\",\"ocupado\":null,\"ultimo_corte\":null,\"capacidades\":[\"emitir\"") && P("\"max_mantener_ms\":6000}"));
    lista(); MANTENER("m", VOLMAS); pasa(200); V("mantener: sale continua y se publica", enviadas == 1 && ult[3] == 2 && ult[13] == 0 && P("\"ocupado\":\"manteniendo\"") && !P("resultado")); pasa(2000); V("al tope manda el 04; aun sin resultado", ult[3] == 4 && !P("resultado"));
    PARO; V("el resultado llega cuando paro", P("resultado {\"id\":\"m\",\"ok\":true,\"fin\":\"tope\"}")); pub[0] = 0; pasa(200); ok_ir(); pasa(200); V("y queda libre", P("\"ocupado\":null") && !c.n && ses_libre(&s) && !s.emitiendo);
    lista(); MANTENER("m", VOLMAS); pasa(300); SOLTAR("x"); V("soltar: contesta ya y manda el 04", P("resultado {\"id\":\"x\",\"ok\":true}") && ult[3] == 4 && !P("\"m\"")); PARO; V("mantener termina soltada", P("{\"id\":\"m\",\"ok\":true,\"fin\":\"soltada\"}"));
    lista(); SOLTAR("x"); V("soltar sin nada: bien, y no manda nada", P("{\"id\":\"x\",\"ok\":true}") && !enviadas); pub[0] = 0; SOLTAR("x"); V("id repetido: se ignora", !pub[0]);
    nueva(); MANTENER("m", VOLMAS); m("{\"id\":\"a\",\"accion\":\"emitir\",\"equipo\":\"T0812\",\"tecla\":\"vol+\",\"vence_ms\":9000}"); pasa(300); SOLTAR("x"); V("soltar antes de que empiece: no saldra", P("{\"id\":\"m\",\"ok\":true,\"fin\":\"soltada\"}") && c.n == 1 && !s.cola[0]); pub[0] = 0; conecta(); pasa(5300); V("y la otra si", enviadas == 1 && ult[3] == 3 && ult[14] == 6);
    lista(); m("{\"id\":\"a\",\"accion\":\"emitir\",\"equipo\":\"T0812\",\"tecla\":\"ok\",\"vence_ms\":9000}"); pasa(200); MANTENER("m", VOLMAS); SOLTAR("x"); V("soltar saca la que espera turno y no toca la que corre", cuenta("soltada") == 1 && c.n == 1 && c.activa); ok_ir(); V("que termina bien", P("{\"id\":\"a\",\"ok\":true}"));
    lista(); MANTENER("m1", VOLMAS); pasa(1800); MANTENER("m2", VOLMAS); V("renovar: la anterior termina en ese momento, sin cortar", P("{\"id\":\"m1\",\"ok\":true,\"fin\":\"renovada\"}") && enviadas == 1); pasa(1800); V("y corre el tope", enviadas == 1); pasa(300); PARO; V("hasta el nuevo", P("{\"id\":\"m2\",\"ok\":true,\"fin\":\"tope\"}") && cuenta("resultado") == 2);
    lista(); MANTENER("m0", VOLMAS); for (int i = 1; i < 4; i++) { char q[200]; pasa(1700); sprintf(q, "{\"id\":\"m%d\",\"accion\":\"mantener\",\"equipo\":\"032C\",\"tecla\":\"06\",\"tope_ms\":2000,\"vence_ms\":900}", i); m(q); } V("renovada tres veces", cuenta("renovada") == 3 && enviadas == 1); pasa(700); V("a los 5,8 s sigue", enviadas == 1); pasa(400); V("y a los 6 se detiene, aunque el tope pedia mas", ult[3] == 4); MANTENER("m9", VOLMAS); PARO; V("renovar cuando ya se detenia: termina la vieja por tope", P("{\"id\":\"m3\",\"ok\":true,\"fin\":\"tope\"}") && !P("m9")); pasa(100); ok_ir(); pasa(200); V("y la nueva empieza de cero", ult[3] == 2 && s.sosteniendo && !P("m9"));
    lista(); MANTENER("m", VOLMAS); pasa(300); MANTENER("n", "\"tecla\":\"vol-\",\"tope_ms\":500"); V("otra tecla la detiene", ult[3] == 4); PARO; pasa(100); ok_ir(); pasa(200); V("reemplazada, y sale la otra", P("{\"id\":\"m\",\"ok\":true,\"fin\":\"reemplazada\"}") && ult[3] == 2 && ult[12] == 7);
    lista(); MANTENER("m", VOLMAS); pasa(300); m("{\"id\":\"g\",\"accion\":\"guardar_captura\",\"captura\":\"tv\",\"datos\":\"0000014e00ff\"}"); m("{\"id\":\"c\",\"accion\":\"cancelar\"}"); V("lo que no usa el chip no la detiene", enviadas == 1 && P("\"id\":\"c\",\"ok\":false"));
    m("{\"id\":\"k\",\"accion\":\"mantener\",\"captura\":\"tv\",\"tope_ms\":500,\"vence_ms\":500}"); V("una captura no se puede mantener", P("\"id\":\"k\",\"ok\":false,\"error\":\"captura no se puede mantener\"") && enviadas == 1);
    lista(); MANTENER("m", VOLMAS); pasa(300); ses_cerrada(&s, t); V("sesion perdida manteniendo: cortada", P("{\"id\":\"m\",\"ok\":false,\"error\":\"se corto la conexion\",\"fin\":\"cortada\"}") && !c.n); conecta(); pasa(5200); V("y al volver, lo primero es parar", ult[3] == 1 && ult[9] == 0x0B);
    lista(); MANTENER("m", VOLMAS); pasa(300); SOLTAR("x"); pasa(3200); V("nadie confirma que paro: cuelga y lo dice", P("\"fin\":\"cortada\"") && s.fase == FUERA && s.emitiendo);
    lista(); MANTENER("m", VOLMAS); pasa(200); contesta(2, 0, "\1\1", 2); V("el chip no la quiere: falla sin «fin»", P("{\"id\":\"m\",\"ok\":false,\"error\":\"equipo invalido\"}"));
    nueva(); MANTENER("m", VOLMAS); pasa(5200); V("mantener vence si no empieza", P("{\"id\":\"m\",\"ok\":false,\"error\":\"vencida\"}") && !c.n);

    #define SECUENCIA(id) m("{\"id\":\"" id "\",\"accion\":\"secuencia\",\"equipo\":\"T0812\",\"teclas\":[\"1\",\"2\",\"ok\"],\"pausa_ms\":500,\"vence_ms\":5000}")
    #define CANCELAR m("{\"id\":\"c\",\"accion\":\"cancelar\"}")
    lista(); m("{\"id\":\"a\",\"accion\":\"emitir\",\"equipo\":\"T0812\",\"tecla\":\"vol+\",\"veces\":2,\"vence_ms\":9000}"); pasa(200); V("un toque: comando 03 con 100 ms", ult[3] == 3 && ult[4] == 0 && ult[5] == 100 && ult[14] == 6); ok_ir(); pasa(200); V("veces 2: otro igual", enviadas == 2 && !P("resultado")); ok_ir(); V("y un resultado", P("{\"id\":\"a\",\"ok\":true}"));
    lista(); SECUENCIA("s"); m("{\"id\":\"a\",\"accion\":\"emitir\",\"equipo\":\"T0812\",\"tecla\":\"menu\",\"vence_ms\":9000}"); pasa(200); V("secuencia: sale la primera", enviadas == 1 && ult[14] == 9 && P("\"ocupado\":\"secuencia\"")); ok_ir(); pasa(400); V("respeta la pausa", enviadas == 1); pasa(200); V("y sigue ella, no la otra", enviadas == 2 && ult[14] == 0x0A); ok_ir(); V("sin resultado aun", !P("resultado")); pasa(600); V("la tercera", ult[14] == 0x2A); ok_ir(); V("un solo resultado", P("resultado {\"id\":\"s\",\"ok\":true}") && cuenta("resultado") == 1); pasa(200); V("y despues la que esperaba", ult[14] == 0x21);
    lista(); SECUENCIA("s"); pasa(200); ok_ir(); pasa(600); contesta(3, 0, "\1\3", 2); V("falla la segunda: paso 1 y no sigue", P("{\"id\":\"s\",\"ok\":false,\"error\":\"tecla invalida\",\"paso\":1}")); pasa(3000); V("de verdad", enviadas == 2);
    lista(); SECUENCIA("s"); pasa(200); ses_cerrada(&s, t); V("corte con una tecla en el aire", P("\"error\":\"se corto la conexion\",\"paso\":0}")); conecta(); pasa(6000); V("y no la retoma", enviadas == 1 && !c.n);
    lista(); SECUENCIA("s"); pasa(200); ok_ir(); pasa(200); ses_cerrada(&s, t); pasa(100); V("corte en la pausa", P("\"error\":\"se corto la conexion\",\"paso\":1}") && !c.n); conecta(); pasa(7000); V("tampoco la retoma", ult[12] != 0x0A);
    lista(); SECUENCIA("s"); pasa(200); ok_ir(); pasa(500); s.fase = ASENTANDO; s.t_fase = t; V("corte justo al lanzar", c.activa && s.cola[0]); pasa(100); V("no la deja esperando la reconexion", P("\"paso\":1}") && !s.cola[0] && !c.n);
    lista(); SECUENCIA("s"); SECUENCIA("s2"); pasa(200); CANCELAR; V("cancelar con una tecla en el aire: espera a que termine", P("\"id\":\"c\",\"ok\":true") && P("{\"id\":\"s2\",\"ok\":false,\"error\":\"cancelada\",\"paso\":0}") && !P("\"id\":\"s\"")); ok_ir(); V("y no sigue", P("{\"id\":\"s\",\"ok\":false,\"error\":\"cancelada\",\"paso\":1}")); pasa(2000); V("no sale otra", enviadas == 1 && !c.n);
    lista(); SECUENCIA("s"); pasa(200); ok_ir(); pasa(200); CANCELAR; V("cancelar en la pausa: de inmediato", P("{\"id\":\"s\",\"ok\":false,\"error\":\"cancelada\",\"paso\":1}") && !c.n); pub[0] = 0; m("{\"id\":\"a\",\"accion\":\"emitir\",\"equipo\":\"T0812\",\"tecla\":\"menu\",\"vence_ms\":9000}"); pasa(200); V("y la siguiente no hereda la pausa", enviadas == 2 && ult[14] == 0x21);
    nueva(); SECUENCIA("s"); pasa(300); CANCELAR; V("cancelar sin conexion", P("\"error\":\"cancelada\"") && P("\"id\":\"c\",\"ok\":true") && !c.n && !s.cola[0]);

    #define LEE(a, d) pasa(200); malas += ult[3] != a; contesta(a, 0, d, sizeof d - 1)
    #define TODO(seg) LEE(0x56, seg); LEE(0x5B, "\x0cUnityRemote\0"); LEE(0x60, "\x28\x12\1\2\1"); LEE(0x62, "\0\5\0\0\0")
    lista(); m("{\"id\":\"l\",\"accion\":\"leer_ajustes\"}"); TODO("\xFD\x20"); V("leer_ajustes", P("ajustes* {\"autoapagado_min\":1080,\"nombre\":\"UnityRemote\",\"perfil\":\"de_fabrica\",\"horario\":{\"activo\":false,\"desde\":0,\"hasta\":0}}\nresultado {\"id\":\"l\",\"ok\":true}") && enviadas == 4);
    lista(); m("{\"id\":\"l\",\"accion\":\"leer_ajustes\",\"vence_ms\":2000}"); LEE(0x56, "\x1c\x20"); LEE(0x5B, "\x02n\xf1"); LEE(0x60, "\x29\x12\1\2\1"); LEE(0x62, "\1\5\0\x14\6"); V("con otros valores", P("\"autoapagado_min\":120,\"nombre\":\"n?\",\"perfil\":\"personalizado\",\"horario\":{\"activo\":true,\"desde\":20,\"hasta\":6}"));
    lista(); m("{\"id\":\"l\",\"accion\":\"leer_ajustes\"}"); LEE(0x56, "\x1c\x20"); LEE(0x5B, "\x09n"); V("respuesta rara: falla y no publica", P("algo inesperado") && !P("ajustes*"));
    lista(); m("{\"id\":\"l\",\"accion\":\"leer_ajustes\"}"); LEE(0x56, "\x1c\x20"); ses_cerrada(&s, t); pasa(200); V("corte al leerlos: falla y no publica", P("\"id\":\"l\",\"ok\":false,\"error\":\"se corto la conexion\"") && !P("ajustes*") && !c.n);
    lista(); m("{\"id\":\"w\",\"accion\":\"escribir_ajustes\",\"autoapagado_min\":1080,\"nombre\":\"UnityRemote\"}"); pasa(200); V("escribe 55 en segundos", ult[2] == 4 && ult[3] == 0x55 && ult[4] == 0xFD && ult[5] == 0x20); contesta(0x55, 0, "", 0); pasa(200); V("y 5A con su largo", ult[3] == 0x5A && ult[4] == 11 && !memcmp(ult + 5, "UnityRemote", 11)); contesta(0x5A, 0, "", 0); TODO("\xFD\x20"); V("relee, publica y contesta bien", P("ajustes*") && P("{\"id\":\"w\",\"ok\":true}") && enviadas == 6);
    lista(); m("{\"id\":\"w\",\"accion\":\"escribir_ajustes\",\"autoapagado_min\":300}"); pasa(200); contesta(0x55, 0, "", 0); TODO("\x1c\x20"); V("releido distinto: falla con el campo, y publica lo que hay", P("\"ok\":false,\"error\":\"autoapagado_min: ") && P("\"autoapagado_min\":120") && enviadas == 5);
    lista(); m("{\"id\":\"w\",\"accion\":\"escribir_ajustes\",\"nombre\":\"Estudio\"}"); pasa(200); V("solo el nombre", ult[3] == 0x5A); contesta(0x5A, 0, "", 0); TODO("\x1c\x20"); V("nombre releido distinto", P("\"error\":\"nombre: "));
    lista(); m("{\"id\":\"w\",\"accion\":\"escribir_ajustes\",\"autoapagado_min\":300,\"nombre\":\"Estudio\"}"); pasa(200); contesta(0x55, 10, "", 0); pasa(200); V("si no quiso el primero, no escribe el segundo", ult[3] == 0x56); TODO("\x1c\x20"); V("y falla con el campo", P("\"error\":\"autoapagado_min: ") && enviadas == 5);
    static const char *NO[] = {"", ",\"autoapagado_min\":119", ",\"autoapagado_min\":1081", ",\"autoapagado_min\":0", ",\"autoapagado_min\":200.5", ",\"autoapagado_min\":\"200\"", ",\"autoapagado_min\":true", ",\"autoapagado_min\":null", ",\"nombre\":\"\"", ",\"nombre\":\"123456789012345678901\"",
        ",\"nombre\":\"a\\n\"", ",\"nombre\":\"\xc3\xb1\"", ",\"nombre\":7", ",\"nombre\":\"bien\",\"autoapagado_min\":5", ",\"nombre\":\"bien\",\"perfil\":\"de_fabrica\"", ",\"horario\":{\"activo\":true}", ",\"nombre\":\"bien\",\"reconexion\":1", ",\"nombre\":\"bien\",\"63\":1", ",\"autoapagado_min\":200,\"autoapagado_min\":300"};
    lista(); int nn = sizeof NO / sizeof *NO; for (int i = 0; i < nn; i++) { char q[200]; snprintf(q, sizeof q, "{\"id\":\"n%d\",\"accion\":\"escribir_ajustes\"%s}", i, NO[i]); m(q); } pasa(500); V("ajustes malos, desconocidos o de solo lectura: ninguno escribe nada", cuenta("\"ok\":false") == nn && !enviadas && !c.n);

    lista(); static char larga[1100]; for (int n = 1023; n < 1025; n++) { int h = sprintf(larga, "{\"id\":\"L%d\",\"accion\":\"soltar\",\"x\":\"", n); memset(larga + h, 'x', n - h - 2); strcpy(larga + n - 2, "\"}"); malas += strlen(larga) != (size_t)n; m(larga); } V("1023 bytes se atiende; 1024 se ignora", P("\"L1023\"") && !P("L1024") && cuenta("resultado") == 1);

    static const char *MALOS2[] = {"\"mantener\",\"equipo\":\"T0812\",\"tecla\":\"vol+\"", "\"mantener\",\"equipo\":\"T0812\",\"tecla\":\"vol+\",\"tope_ms\":\"500\"", "\"mantener\",\"equipo\":\"T0812\",\"tecla\":\"vol+\",\"tope_ms\":99", "\"mantener\",\"equipo\":\"T0812\",\"tecla\":\"vol+\",\"tope_ms\":6001",
        "\"mantener\",\"equipo\":812,\"tecla\":\"vol+\",\"tope_ms\":500", "\"mantener\",\"equipo\":\"T0812\",\"tecla\":[],\"tope_ms\":500", "\"mantener\",\"captura\":null,\"tope_ms\":500", "\"mantener\",\"captura\":\"nada\",\"tope_ms\":500", "\"mantener\",\"captura\":\"x\",\"equipo\":\"T0812\",\"tope_ms\":500", "\"mantener\",\"tope_ms\":500",
        "\"secuencia\",\"equipo\":\"T0812\",\"pausa_ms\":100", "\"secuencia\",\"equipo\":\"T0812\",\"teclas\":[],\"pausa_ms\":100", "\"secuencia\",\"equipo\":\"T0812\",\"teclas\":\"1\",\"pausa_ms\":100", "\"secuencia\",\"equipo\":\"T0812\",\"teclas\":{\"a\":\"1\"},\"pausa_ms\":100", "\"secuencia\",\"equipo\":\"T0812\",\"teclas\":[\"1\",2],\"pausa_ms\":100",
        "\"secuencia\",\"equipo\":\"T0812\",\"teclas\":[\"1\",\"1\",\"1\",\"1\",\"1\",\"1\",\"1\",\"1\",\"1\"],\"pausa_ms\":100", "\"secuencia\",\"equipo\":\"T0812\",\"teclas\":[\"1\"],\"pausa_ms\":99", "\"secuencia\",\"equipo\":\"T0812\",\"teclas\":[\"1\"],\"pausa_ms\":2001", "\"secuencia\",\"equipo\":\"T0812\",\"teclas\":[\"1\"]", "\"secuencia\",\"teclas\":[\"1\"],\"pausa_ms\":100", "[\"mantener\"]"};
    lista(); int k2 = sizeof MALOS2 / sizeof *MALOS2; for (int i = 0; i < k2; i++) { char q[300]; snprintf(q, sizeof q, "{\"id\":\"b%d\",\"vence_ms\":500,\"accion\":%s}", i, MALOS2[i]); m(q); } m("{\"id\":\"b\",\"accion\":\"mantener\",\"equipo\":\"T0812\",\"tecla\":\"vol+\",\"tope_ms\":500}"); m("{\"id\":\"b\",\"accion\":\"leer_ajustes\",\"vence_ms\":\"x\"}");
    pasa(500); V("mantener y secuencia mal escritas: ninguna sale", cuenta("\"ok\":false") == k2 + 2 && !enviadas && !c.n);

    static const char *MALOS[] = {"", "x", "[]", "null", "{", "{\"id\":5}", "{\"id\":\"a\"}", "{\"id\":\"a\",\"accion\":\"emitir\",\"equipo\":\"T0812\",\"tecla\":\"vol+\"}",
        "{\"id\":\"a\",\"accion\":\"emitir\",\"equipo\":\"T9999\",\"tecla\":\"vol+\",\"vence_ms\":1e99}", "{\"id\":\"a\",\"accion\":\"emitir\",\"equipo\":\"\",\"tecla\":\"vol+\",\"vence_ms\":500}",
        "{\"id\":\"a\",\"accion\":\"emitir\",\"equipo\":7,\"tecla\":null,\"vence_ms\":500}", "{\"id\":\"a\",\"accion\":\"emitir\",\"equipo\":\"T0812\",\"tecla\":\"zz\",\"vence_ms\":500}",
        "{\"id\":\"a\",\"accion\":\"emitir\",\"equipo\":\"T0812\",\"tecla\":\"vol+\",\"vence_ms\":500,\"veces\":-1}", "{\"id\":\"a\",\"accion\":\"borrar\",\"vence_ms\":500}",
        "{\"id\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\",\"accion\":\"emitir\",\"vence_ms\":500}"};
    lista(); int k = sizeof MALOS / sizeof *MALOS; for (int i = 0; i < k; i++) m(MALOS[i]);
    pasa(500); V("mensajes malos: cada uno falla y ninguno llega al Gear4", cuenta("\"ok\":false") == k && !enviadas && !c.n);
    printf("%d mal\n", malas); return malas != 0;
}

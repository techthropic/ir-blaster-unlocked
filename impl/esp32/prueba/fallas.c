// SPDX-License-Identifier: GPL-3.0-or-later
// Un Gear4 de mentira y un reloj falso: comprueba cada guarda de sesion.c. Compilar y correr: ver correr.sh
#include "../main/sesion.h"
#include <stdio.h>
#include <string.h>
static ses_t s; static int64_t t; static char dicho[16000]; static int colgadas, enviadas, malas; static uint8_t ult[300]; static size_t nult;
static void enviar(const uint8_t *d, size_t n) { if (d[4] == 0x43) { enviadas++; memcpy(ult, d + 9, n - 10); nult = n - 10; } }
static void azar(uint8_t *d, size_t n) { memset(d, 7, n); }
static void colgar(void) { colgadas++; ses_cerrada(&s, t); }
static void decir(const char *l) { strcat(dicho, l); strcat(dicho, "\n"); }
static void rsp(const uint8_t *d, size_t n) { ses_respuesta(&s, d, n, t); }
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
static void pasa(int ms) { for (int i = 0; i < ms; i += 100) { t += 100; ses_reloj(&s, t); } }
static void saludo(void) { rx(0x38, "", 0); rx(0x39, "\1\3\0\0\1", 5); rx(0x3B, "\0", 1); rx(0x15, "\2\0\0\0", 4); rx(0x18, "firma", 5); rx(0x41, "\0\x3f", 2); }
static void nueva(void) { memset(&s, 0, sizeof s); s.iap.enviar = enviar; s.iap.azar = azar; s.iap.respuesta = rsp; s.colgar = colgar; s.decir = decir; t = 1000000; ses_iniciar(&s, t); dicho[0] = 0; colgadas = enviadas = 0; }
static void lista(void) { nueva(); ses_conectada(&s, t); saludo(); pasa(5100); dicho[0] = 0; }
#define V(que, c) do { bool ok_ = (c); malas += !ok_; printf("%s  %s\n", ok_ ? "bien" : "MAL ", que); if (!ok_) printf("      dicho: %s", dicho); } while (0)
#define DICE(x) (strstr(dicho, x) != NULL)
int main(void)
{
    nueva(); ses_orden(&s, "bateria", t); ses_conectada(&s, t); saludo(); pasa(4800); V("recien abierta no manda nada en 5 s", enviadas == 0);
    pasa(400); V("y despues sale la orden que esperaba", enviadas == 1 && ult[5 - 2] == 0x5E); contesta(0x5E, 0, "\x28", 1); V("bateria en voltios", DICE("OK bateria 4.0 V: bien"));
    nueva(); ses_conectada(&s, t); pasa(7800); V("enlace mudo: espera 8 s", !colgadas); pasa(400); V("y cuelga", colgadas == 1 && ses_llamar(&s, t + 1000));
    nueva(); ses_conectada(&s, t); pasa(100); rx(0x38, "", 0); pasa(14800); V("saludo a medias: aguanta 15 s", !colgadas); pasa(300); V("y cuelga tambien", colgadas == 1);
    lista(); ses_orden(&s, "tecla 0000 08", t); pasa(100); V("trama de emitir correcta", nult == 17 && !memcmp(ult, "\xAA\x55\x0E\x01UIB1\x07\x01\0\0\x08\x80\0\0\xEE", 17));
    contesta(1, 6, "", 0); V("«en curso» no termina la orden", !DICE("OK")); contesta(1, 0, "\1\0", 2); V("termina con la respuesta final", DICE("OK tecla"));
    lista(); ses_orden(&s, "tecla 0001 08", t); pasa(100); contesta(1, 0, "\1\1", 2); V("error del chip explicado", DICE("FALLO tecla: equipo invalido"));
    lista(); ses_orden(&s, "version", t); pasa(100); contesta(1, 7, "", 0); pasa(600); V("ocupado: repite sola", enviadas == 2);
    lista(); ses_orden(&s, "version", t); pasa(9200); V("sin respuesta: vence a los 9 s", DICE("sin respuesta") && !colgadas); ses_orden(&s, "version", t); pasa(9200); V("dos seguidas: cuelga y reconecta", colgadas == 1);
    lista(); ses_orden(&s, "aprender", t); pasa(33000); V("aprender espera 34 s, por el comando 02", !DICE("FALLO") && ult[3] == 2); contesta(2, 0, "\3\0\1\2", 4); V("devuelve lo aprendido", DICE("OK datos 000102"));
    lista(); ses_orden(&s, "version", t); pasa(100); ses_orden(&s, "bateria", t); ses_orden(&s, "equipos", t); V("una en curso, una en espera, la tercera no", enviadas == 1 && DICE("FALLO ocupado"));
    contesta(1, 0, "\1\0", 2); pasa(100); V("la segunda sale al terminar la primera", enviadas == 2);
    lista(); ses_orden(&s, "version", t); pasa(100); ses_cerrada(&s, t); V("corte con una orden a medias: avisa", DICE("se corto")); V("y vuelve a llamar", ses_llamar(&s, t + 1000));
    nueva(); ses_orden(&s, "tecla 0000 08", t); pasa(30100); ses_conectada(&s, t); saludo(); pasa(6000); V("una orden vencida no sale tarde", DICE("vencida") && !enviadas);
    lista(); ses_orden(&s, "sigue 0000 08", t); pasa(6000); contesta(1, 8, "", 0); V("continua: el aviso 8 no es falla", !DICE("FALLO")); pasa(4200); V("y se detiene sola a los 10 s", enviadas == 2 && ult[9] == 0x0B);
    lista(); ses_orden(&s, "sigue 0000 08", t); pasa(1000); ses_orden(&s, "parar", t); V("parar es inmediato", enviadas == 2 && ult[9] == 0x0B); contesta(1, 0, "\1\0", 2); pasa(12000); V("y no se repite", enviadas == 2);
    lista(); ses_orden(&s, "sigue 0000 08", t); pasa(1000); ses_orden(&s, "parar", t); contesta(1, 7, "", 0); pasa(4000); contesta(1, 8, "", 0); pasa(200); V("parar antes de los 6 s: el 8 es de la continua y se repite", ult[9] == 0x0B && !DICE("FALLO") && s.t_orden); contesta(1, 0, "\1\0", 2); int e1 = enviadas; pasa(12000); V("hasta que contesta bien", !s.emitiendo && enviadas == e1);
    lista(); ses_orden(&s, "sigue 0000 08", t); pasa(1000); ses_orden(&s, "parar", t); pasa(9300); V("parar sin respuesta: insiste", enviadas == 3 && ult[9] == 0x0B); pasa(9300); V("y luego reconecta", colgadas == 1 && ses_llamar(&s, t + 1000));
    lista(); ses_orden(&s, "sigue 0000 08", t); pasa(1000); ses_cerrada(&s, t); ses_orden(&s, "descansar", t); V("corte durante la continua: lo llama aun en descanso", ses_llamar(&s, t + 1000)); ses_conectada(&s, t); saludo(); pasa(5200); V("y lo primero es parar", ult[9] == 0x0B); contesta(1, 0, "\1\0", 2); pasa(200); V("despues descansa", ult[3] == 7);
    lista(); ses_orden(&s, "sigue 0000 08", t); pasa(1000); ses_orden(&s, "bateria", t); pasa(200); contesta(0x5E, 0, "\x28", 1); pasa(200); V("la bateria no apaga una continua: se manda parar", ult[9] == 0x0B);
    lista(); ses_orden(&s, "bateria", t); ses_orden(&s, "descansar", t); pasa(200); V("descansar con algo en cola: primero la cola", ult[3] == 0x5E); contesta(0x5E, 0, "\x28", 1); pasa(200); V("y luego descansa", ult[3] == 7);
    nueva(); ses_conectada(&s, t); for (int i = 0; i < 61; i++) { rx(0x38, "", 0); pasa(1000); } V("saludo que nunca termina: cuelga al minuto", colgadas == 1);
    lista(); ses_orden(&s, "version", t); pasa(100); ses_perdida(&s); V("escritura perdida: cuelga y avisa, no repite", colgadas == 1 && DICE("se corto") && enviadas == 1);
    lista(); pasa(300000); V("modo siempre: no descansa solo", !enviadas && !colgadas);
    lista(); ses_orden(&s, "descansar", t); pasa(100); V("descansar manda 07", ult[3] == 7); contesta(7, 0, "", 0); pasa(2200); V("cuelga si el no cuelga", colgadas == 1); V("en descanso no se le llama", !ses_llamar(&s, t + 90000));
    ses_conectada(&s, t); saludo(); enviadas = 0; pasa(5200); V("si llama en descanso, se le vuelve a dormir", enviadas == 1 && ult[3] == 7);
    ses_cerrada(&s, t); ses_orden(&s, "bateria", t); V("una orden lo despierta de inmediato", ses_llamar(&s, t)); ses_conectada(&s, t); saludo(); pasa(5200); V("y sale en vez del 07", ult[3] == 0x5E);
    lista(); ses_orden(&s, "modo ahorro", t); pasa(60200); V("modo ahorro: descansa tras 60 s sin uso", ult[3] == 7 && s.descanso);
    lista(); ses_orden(&s, "modo ahorro", t); pasa(50000); ses_orden(&s, "version", t); pasa(100); contesta(1, 0, "\1\0", 2); pasa(50000); V("y usarlo reinicia la cuenta", ult[3] == 1);
    nueva(); int c = 0; for (int i = 0; i < 6000; i++) { t += 100; c += ses_llamar(&s, t); } V("10 min llamando cada 6 s", c >= 98 && c <= 101); c = 0; for (int i = 0; i < 6000; i++) { t += 100; c += ses_llamar(&s, t); } V("despues, cada 20 s", c >= 28 && c <= 32);
    lista(); ses_orden(&s, "cancelar", t); V("cancelar sin aprender no manda nada", !enviadas && DICE("no se esta aprendiendo"));
    lista(); ses_orden(&s, "bateria", t); pasa(100); ses_orden(&s, "cancelar", t); V("ni corta otra orden", enviadas == 1 && DICE("no se esta"));
    lista(); ses_orden(&s, "aprender", t); pasa(2000); ses_orden(&s, "cancelar", t); V("cancelar manda el 04 solo", enviadas == 2 && nult == 5 && ult[2] == 2 && ult[3] == 4); ses_orden(&s, "cancelar", t); V("y una sola vez", enviadas == 2);
    contesta(4, 0, "", 0); pasa(1600); V("contesta el 04: queda cancelada", DICE("FALLO aprender: cancelada") && ses_libre(&s) && !s.sin_respuesta);
    lista(); ses_orden(&s, "aprender", t); pasa(2000); ses_orden(&s, "cancelar", t); contesta(2, 0, "\1\6", 2); V("contesta «aprender» con error: cancelada", DICE("FALLO aprender: cancelada") && ses_libre(&s));
    lista(); ses_orden(&s, "aprender", t); pasa(2000); ses_orden(&s, "cancelar", t); contesta(2, 0, "\3\0\1\2", 4); V("si alcanzo a aprender, se entrega", DICE("OK datos 000102"));
    lista(); ses_orden(&s, "aprender", t); pasa(2000); ses_orden(&s, "cancelar", t); pasa(3200); V("nadie contesta: 3 s y libre, sin colgar", DICE("cancelada") && ses_libre(&s) && !colgadas); ses_orden(&s, "aprender", t); pasa(5000); V("y aprender otra vez espera completo", s.t_orden && !s.cancelando);
    lista(); ses_orden(&s, "bateria", t); ses_orden(&s, "aprender", t); pasa(100); ses_orden(&s, "aprender", t); ses_orden(&s, "cancelar", t); V("cancela tambien la que espera turno", DICE("OK cancelar") && !s.cola[0]);
    lista(); ses_orden(&s, "memoria 0020", t); pasa(200); V("memoria emite la guardada", nult == 14 && !memcmp(ult + 4, "UIB1\4\x10\0\x20\x80", 9));
    // Por que se corto: el aviso A2 del Gear4
    #define DESPIDE(x) do { uint8_t b[] = {0, 1, 0xAA, 0x55, 4, 0xA2, x, 0}; b[7] = 4 ^ 0xA2 ^ x; rx(0x42, b, 8); } while (0)
    #define CORTE(m, k) (s.corte && !strcmp(s.corte, m) && s.cortes == k)
    lista(); V("sin cortes todavia, no hay motivo", !s.corte && !s.cortes); DESPIDE(2); V("el aviso solo no cuenta como corte", !s.cortes); ses_cerrada(&s, t); V("boton: apagado", CORTE("apagado", 1) && DICE("AVISO corte: apagado"));
    ses_cerrada(&s, t); V("cerrar dos veces cuenta una", s.cortes == 1);
    ses_conectada(&s, t); ses_cerrada(&s, t); V("una llamada que no llego a sesion no lo tapa", CORTE("apagado", 1));
    ses_conectada(&s, t); saludo(); pasa(5100); ses_cerrada(&s, t); V("sin despedida: sin_aviso, y no hereda el anterior", CORTE("sin_aviso", 2));
    lista(); DESPIDE(1); ses_cerrada(&s, t); V("pilas: bateria", CORTE("bateria", 1)); lista(); DESPIDE(3); ses_cerrada(&s, t); V("descanso", CORTE("descanso", 1));
    lista(); DESPIDE(0); ses_cerrada(&s, t); V("motivo 0: otro", CORTE("otro", 1)); lista(); DESPIDE(0xFF); ses_cerrada(&s, t); V("motivo desconocido: otro", CORTE("otro", 1));
    lista(); ses_perdida(&s); V("si cuelga el puente, lo dice", CORTE("puente", 1));
    // «sostener»: emision continua por 02, que el 04 si detiene
    #define SOSTENER ses_orden(&s, "sostener 032C 06 07D0", t)
    lista(); SOSTENER; pasa(200); V("sostener: orden 01 del chip en modo 00, por el comando 02", nult == 17 && ult[3] == 2 && !memcmp(ult + 4, "UIB1\7\1\x03\x2c\6\0\0\0", 12) && s.emitiendo); contesta(2, 6, "", 0); pasa(1700); V("y no se detiene antes del tope", enviadas == 1);
    pasa(300); V("al tope manda el 04 solo", enviadas == 2 && ult[3] == 4 && nult == 5 && !DICE("OK sostener")); contesta(2, 0, "\1\6", 2); V("y cuando contesta, termino por tope", DICE("OK sostener: tope") && !s.sosteniendo); pasa(100); V("despues manda «parar», por si acaso", enviadas == 3 && ult[3] == 1 && ult[9] == 0x0B); contesta(1, 0, "\1\0", 2); pasa(12000); V("y se queda quieto", enviadas == 3 && !s.emitiendo && ses_libre(&s));
    lista(); SOSTENER; pasa(300); ses_soltar(&s, "soltada", t); V("soltar manda el 04 de inmediato", enviadas == 2 && ult[3] == 4); ses_soltar(&s, "tope", t); V("una sola vez, y vale el primer motivo", enviadas == 2 && !strcmp(s.motivo, "soltada")); pasa(3100); V("si nadie contesta en 3 s, cuelga: eso le corta la corriente al chip", colgadas == 1 && DICE("no confirmo") && !s.sosteniendo && s.emitiendo); V("y lo vuelve a llamar", ses_llamar(&s, t + 1000)); ses_conectada(&s, t); saludo(); pasa(5200); V("para mandarle «parar» primero", ult[3] == 1 && ult[9] == 0x0B);
    lista(); SOSTENER; pasa(200); contesta(2, 7, "", 0); int e2 = enviadas; pasa(400); V("ocupado: no cuenta como empezada", enviadas == e2 && !s.t_continua); pasa(200); V("y repite", enviadas == e2 + 1 && ult[3] == 2); pasa(1800); V("con el tope desde ahi", ult[3] == 2 && s.sosteniendo); pasa(300); V("y se detiene", ult[3] == 4);
    lista(); SOSTENER; pasa(100); for (int i = 0; i < 25 && s.sosteniendo; i++) { pasa(600); if (ult[3] == 2) contesta(2, 7, "", 0); } V("ocupado sin fin: se rinde y manda parar", DICE("FALLO sostener: sin respuesta") && !s.sosteniendo && s.emitiendo);
    lista(); SOSTENER; pasa(200); contesta(2, 7, "", 0); ses_soltar(&s, "soltada", t); V("soltar con el chip ocupado: termina sin 04", DICE("OK sostener: soltada") && ult[3] == 2);
    lista(); SOSTENER; pasa(200); contesta(2, 0, "\1\1", 2); V("equipo invalido: falla", DICE("FALLO sostener: equipo invalido") && !s.sosteniendo); pasa(100); V("y manda parar igual", ult[9] == 0x0B && ult[3] == 1);
    lista(); SOSTENER; pasa(200); contesta(2, 0, "\1\0", 2); pasa(1000); V("si el chip contesta y sigue, no la da por terminada", s.sosteniendo && !DICE("OK sostener") && !ses_libre(&s)); pasa(1000); V("al tope basta «parar»", DICE("OK sostener: tope") && ult[3] == 1 && ult[9] == 0x0B);
    lista(); SOSTENER; pasa(200); contesta(2, 0, "\1\0", 2); ses_cerrada(&s, t); V("corte en ese estado: tambien falla", DICE("FALLO sostener: se corto") && s.emitiendo && !s.sosteniendo);
    lista(); SOSTENER; pasa(300); ses_orden(&s, "cancelar", t); V("cancelar no es para esto", enviadas == 1 && DICE("no se esta aprendiendo")); ses_orden(&s, "bateria", t); V("otra orden la detiene", ult[3] == 4 && !strcmp(s.motivo, "reemplazada")); contesta(2, 8, "", 0); pasa(100); V("primero parar", ult[9] == 0x0B); contesta(1, 0, "\1\0", 2); pasa(100); V("y luego la otra", ult[3] == 0x5E);
    lista(); SOSTENER; pasa(300); ses_orden(&s, "parar", t); V("parar por consola usa el 04", ult[3] == 4 && DICE("OK parar"));
    lista(); ses_orden(&s, "sostener 032C 06 1770", t); pasa(5000); V("prolongar no pasa de 6 s", ses_prolongar(&s, 6000, t)); pasa(900); V("a los 5,9 sigue", ult[3] == 2); pasa(300); V("a los 6 se detiene", ult[3] == 4 && !ses_prolongar(&s, 500, t));
    // «pulso»: la misma emision continua por 03; el corte lo hace el Gear4
    #define PULSO ses_orden(&s, "pulso 032C 06 0064", t)
    lista(); PULSO; pasa(200); V("pulso: comando 03, plazo y la orden 01 en modo 00", nult == 19 && ult[3] == 3 && !memcmp(ult + 4, "\0\x64UIB1\7\1\x03\x2c\6\0\0\0", 14)); contesta(3, 6, "", 0); V("«en curso» no la termina", s.t_orden && !DICE("pulso"));
    contesta(3, 0, "\1\0", 2); V("cuando contesta, termino", DICE("OK pulso") || DICE("OK datos 00")); V("sin mandar nada mas", ses_libre(&s) && !colgadas && enviadas == 1);
    lista(); PULSO; pasa(200); contesta(3, 0, "\1\3", 2); V("tecla invalida: falla", DICE("FALLO pulso: tecla invalida") && ses_libre(&s));
    lista(); PULSO; pasa(100); for (int i = 0; i < 45 && s.t_orden; i++) { pasa(300); if (s.t_orden && !s.t_repetir) contesta(3, 7, "", 0); } V("ocupado sin fin: falla sin colgar", DICE("FALLO pulso: sin respuesta") && !colgadas);
    lista(); PULSO; pasa(200); contesta(3, 7, "", 0); pasa(600); V("ocupado: la repite", enviadas == 2 && ult[3] == 3);
    lista(); PULSO; pasa(2800); V("sin respuesta: espera 3 s", !colgadas); pasa(400); V("y cuelga, que le corta la corriente al chip", colgadas == 1 && DICE("FALLO pulso: sin respuesta"));
    const char *no[] = {"pulso 032C 06", "pulso 032C 06 0009", "pulso 032C 06 03E9", "pulso 032C 06 0064 00", "pulso", "sostener 032C 06", "sostener 032C 06 0063", "sostener 032C 06 1771", "sostener 032C 06 07D0 00", "sostener", "cargar 00", "leer 50", "leer 55", "leer 7A", "leer 5F", "tecla 0000", "mapa 0", "captura 01020304050607", "guardar", "guardar 50", "guardar 51 01 2C", "guardar 55", "guardar 55 00 00", "guardar 55 0E 0F", "guardar 55 00 B3", "guardar 55 00 B5", "guardar 55 FD 21", "guardar 55 FF FF", "guardar 55 1C 20 00", "guardar 57 00 00 01", "guardar 57 10 00 01", "guardar 5A 03 41 42", "guardar 5A 01 07", "guardar 5F 28 12 01 02 00", "guardar 5F 00 12 01 02 01", "guardar 5F 28 29 01 02 01", "guardar 61 00 18 00 01 02", "guardar 61 01 01 3C 01 02", "guardar 61 00 00 00 05 05", "guardar 63 01", "guardar 63 02", "memorizar 0020", "memoria 20", "guardar 7A 00", "bateria x", "borrar", ""};
    lista(); for (size_t i = 0; i < sizeof no / sizeof *no; i++) { ses_orden(&s, no[i], t); pasa(200); } V("ninguna orden prohibida o mal escrita sale", !enviadas);
    lista(); ses_orden(&s, "guardar 55 38 40", t); pasa(200); V("guardar: orden y datos tal cual", ult[2] == 4 && ult[3] == 0x55 && ult[4] == 0x38 && ult[5] == 0x40); contesta(0x55, 0, "", 0); V("y avisa que quedo", DICE("OK guardar"));
    lista(); ses_orden(&s, "guardar 5A 03 41 42 43", t); pasa(200); V("guardar un nombre", ult[3] == 0x5A && ult[4] == 3 && ult[7] == 0x43); contesta(0x5A, 10, "", 0); V("y si no pudo, lo dice", DICE("no pudo guardar"));
    lista(); ses_orden(&s, "guardar 55 FD 20", t); pasa(200); V("18 h es el tope", ult[3] == 0x55 && ult[4] == 0xFD); lista(); ses_orden(&s, "guardar 5F 28 12 01 02 01", t); pasa(200); V("los valores de hoy se aceptan", ult[3] == 0x5F); lista(); ses_orden(&s, "guardar 63 00", t); pasa(200); V("63 solo para quitarlo", ult[3] == 0x63 && !ult[4]);
    lista(); uint8_t av[] = {0, 1, 0xAA, 0x55, 3, 0xA1, 0x20, 3 ^ 0xA1 ^ 0x20}; rx(0x42, av, 8); V("aviso de pilas bajas", DICE("AVISO bateria 3.2 V: muy baja"));
    lista(); ses_pedir(&s, "version", 5, t + 9000, t); pasa(200); contesta(1, 0, "\1\0", 2); V("lo pedido por MQTT sale marcado en la consola", !strncmp(dicho, "MQTT OK", 7)); dicho[0] = 0; ses_orden(&s, "version", t); pasa(200); contesta(1, 0, "\1\0", 2); V("y lo de la consola no", !strncmp(dicho, "OK", 2));
    printf("%d mal\n", malas); return malas > 0;
}

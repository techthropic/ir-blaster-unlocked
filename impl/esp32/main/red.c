// SPDX-License-Identifier: GPL-3.0-or-later
#include "red.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "mqtt_client.h"
#include "nvs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAIZ "ir/gear4/"
#define SIN_RED 600                                         // s sin MQTT con red configurada: reinicia
static const char *T = "red";
static const char *CAMPOS[] = {"ssid", "wifi", "mqtt", "usuario", "clave", "ota"};      // en la NVS; «mqtt» es la uri, «ota» la clave para actualizar
enum { SSID, WIFI, MQTT, USUARIO, CLAVE, OTA, N };
static char v[N][65];
typedef struct { char *dato; char tema[16]; bool retener; } sale_t;
static QueueHandle_t cola;
static esp_mqtt_client_handle_t cli;
static volatile bool en_linea, por_confirmar;
static bool con_ip;
static esp_ip4_addr_t ip;
static void (*al_mensaje)(const char *, size_t);
static void (*al_conectar)(void);

void red_publicar(const char *tema, const char *dato, bool retener)
{
    if (!en_linea) return;                                  // sin broker no se guarda nada: al volver se publica el estado del momento
    sale_t s = {.dato = strdup(dato), .retener = retener};
    if (!s.dato) return;
    snprintf(s.tema, sizeof s.tema, "%s", tema);
    if (xQueueSend(cola, &s, 0) != pdTRUE) { free(s.dato); ESP_LOGW(T, "cola llena: se pierde un %s", tema); }
}

void red_confirmar(void)
{
    if (!por_confirmar || !(en_linea || (con_ip && !*v[MQTT]))) return;
    por_confirmar = false; esp_ota_mark_app_valid_cancel_rollback(); ESP_LOGI(T, "version nueva confirmada");
}

static void publicador(void *x)
{
    for (;;) {
        sale_t s; char t[32];
        if (xQueueReceive(cola, &s, pdMS_TO_TICKS(1000)) == pdTRUE) {
            snprintf(t, sizeof t, RAIZ "%s", s.tema);
            if (en_linea) esp_mqtt_client_publish(cli, t, s.dato, 0, 1, s.retener);
            free(s.dato);
        }
        static int64_t bien; int64_t a = esp_timer_get_time() / 1000000;
        if (en_linea || !*v[MQTT]) bien = a;
        if (a - bien > SIN_RED) { ESP_LOGE(T, "%d s sin broker: reinicio", SIN_RED); if (por_confirmar) esp_ota_mark_app_invalid_rollback_and_reboot(); esp_restart(); }
        if (a > 60) red_confirmar();
    }
}

static void mqtt(void *x, esp_event_base_t b, int32_t id, void *d)
{
    esp_mqtt_event_handle_t e = d; static char m[1024]; static bool sirve;
    switch (id) {
    case MQTT_EVENT_CONNECTED:
        en_linea = true; ESP_LOGI(T, "MQTT conectado");
        esp_mqtt_client_subscribe_single(cli, RAIZ "orden", 1); al_conectar(); break;
    case MQTT_EVENT_DISCONNECTED: if (en_linea) ESP_LOGW(T, "MQTT desconectado"); en_linea = false; break;
    case MQTT_EVENT_DATA:                                   // puede llegar en pedazos; una orden retenida se ignora: seria vieja
        if (!e->current_data_offset) sirve = !e->retain && e->total_data_len < (int)sizeof m;
        if (!sirve) { if (!e->current_data_offset) ESP_LOGW(T, "orden retenida o muy larga: ignorada"); break; }
        memcpy(m + e->current_data_offset, e->data, e->data_len);
        if (e->current_data_offset + e->data_len == e->total_data_len) al_mensaje(m, e->total_data_len);
        break;
    default: break;
    }
}

static esp_err_t actualizar(httpd_req_t *r)                 // curl -H "X-Clave: ..." --data-binary @build/gear4_puente.bin http://IP/ota
{
    char c[65] = "", *b; esp_ota_handle_t o; const esp_partition_t *p = esp_ota_get_next_update_partition(NULL); int falta = r->content_len, n, dif = 0;
    httpd_req_get_hdr_value_str(r, "X-Clave", c, sizeof c);
    for (size_t i = 0; i < sizeof c; i++) dif |= c[i] ^ v[OTA][i];
    if (!*v[OTA] || dif) { vTaskDelay(pdMS_TO_TICKS(1000)); return httpd_resp_send_err(r, HTTPD_401_UNAUTHORIZED, "clave"); }
    if (!p || falta < 100000 || falta > (int)p->size) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "tamano");
    if (!(b = malloc(4096))) return httpd_resp_send_500(r);
    esp_err_t e = esp_ota_begin(p, OTA_WITH_SEQUENTIAL_WRITES, &o);
    if (e != ESP_OK) { free(b); return httpd_resp_send_err(r, HTTPD_500_INTERNAL_SERVER_ERROR, esp_err_to_name(e)); }
    while (falta && e == ESP_OK) {
        n = httpd_req_recv(r, b, falta < 4096 ? falta : 4096);
        if (n <= 0) e = ESP_ERR_TIMEOUT; else { e = esp_ota_write(o, b, n); falta -= n; }
    }
    free(b);
    if (e != ESP_OK) esp_ota_abort(o); else if ((e = esp_ota_end(o)) == ESP_OK) e = esp_ota_set_boot_partition(p);
    if (e != ESP_OK) return httpd_resp_send_err(r, HTTPD_500_INTERNAL_SERVER_ERROR, esp_err_to_name(e));
    httpd_resp_sendstr(r, "OK, reinicio\n"); ESP_LOGI(T, "version nueva recibida: reinicio"); vTaskDelay(pdMS_TO_TICKS(500)); esp_restart();
    return ESP_OK;
}

static void wifi(void *x, esp_event_base_t b, int32_t id, void *d)
{
    static bool primera = true;
    if (b == WIFI_EVENT && id == WIFI_EVENT_STA_START) esp_wifi_connect();
    else if (b == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(T, "sin WiFi (motivo %d)", ((wifi_event_sta_disconnected_t *)d)->reason);
        con_ip = false; vTaskDelay(pdMS_TO_TICKS(2000)); esp_wifi_connect();       // esta tarea es solo de eventos de red
    } else if (b == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip = ((ip_event_got_ip_t *)d)->ip_info.ip; con_ip = true; ESP_LOGI(T, "WiFi con " IPSTR, IP2STR(&ip));
        if (!primera) return;
        primera = false;
        if (cli) esp_mqtt_client_start(cli);                // desde aqui se reconecta solo
        httpd_handle_t s; httpd_config_t c = HTTPD_DEFAULT_CONFIG(); c.stack_size = 6144; c.recv_wait_timeout = 15;
        httpd_uri_t u = {.uri = "/ota", .method = HTTP_POST, .handler = actualizar};
        if (*v[OTA] && httpd_start(&s, &c) == ESP_OK) httpd_register_uri_handler(s, &u);
    }
}

void red_iniciar(void (*mensaje)(const char *, size_t), void (*conectado)(void))
{
    nvs_handle_t h; esp_ota_img_states_t e;
    al_mensaje = mensaje; al_conectar = conectado; cola = xQueueCreate(24, sizeof(sale_t));
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &e) == ESP_OK) por_confirmar = e == ESP_OTA_IMG_PENDING_VERIFY;
    if (nvs_open("red", NVS_READONLY, &h) == ESP_OK) {
        for (int i = 0; i < N; i++) { size_t n = sizeof v[i]; if (nvs_get_str(h, CAMPOS[i], v[i], &n) != ESP_OK) v[i][0] = 0; }
        nvs_close(h); }
    if (!*v[SSID]) { ESP_LOGW(T, "sin WiFi configurado: solo consola"); return; }
    ESP_ERROR_CHECK(esp_netif_init()); ESP_ERROR_CHECK(esp_event_loop_create_default()); esp_netif_set_hostname(esp_netif_create_default_wifi_sta(), "gear4-puente");
    wifi_init_config_t c = WIFI_INIT_CONFIG_DEFAULT(); ESP_ERROR_CHECK(esp_wifi_init(&c)); esp_wifi_set_storage(WIFI_STORAGE_RAM);
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi, NULL); esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi, NULL);
    wifi_config_t w = {0}; memcpy(w.sta.ssid, v[SSID], strnlen(v[SSID], 32)); memcpy(w.sta.password, v[WIFI], strnlen(v[WIFI], 64));
    w.sta.scan_method = WIFI_ALL_CHANNEL_SCAN; w.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    if (*v[MQTT]) {
        esp_mqtt_client_config_t m = {.broker.address.uri = v[MQTT], .credentials.client_id = "gear4-puente",
            .credentials.username = *v[USUARIO] ? v[USUARIO] : NULL, .credentials.authentication.password = *v[CLAVE] ? v[CLAVE] : NULL,
            .session.disable_clean_session = false, .session.keepalive = 30,       // limpia: el broker no guarda ordenes para despues
             .session.last_will = {.topic = RAIZ "disponible", .msg = "offline", .qos = 1, .retain = 1}, .network.reconnect_timeout_ms = 5000};
        cli = esp_mqtt_client_init(&m); if (cli) esp_mqtt_client_register_event(cli, ESP_EVENT_ANY_ID, mqtt, NULL);
    }
    xTaskCreate(publicador, "publicador", 4096, NULL, 3, NULL);
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA)); ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &w)); ESP_ERROR_CHECK(esp_wifi_start());
}

bool red_orden(const char *l)
{
    if (!strcmp(l, "red")) {                                // nunca muestra claves
        wifi_ap_record_t a = {0}; if (con_ip) esp_wifi_sta_get_ap_info(&a);
        printf("RED wifi %s, ip " IPSTR ", senal %d dBm, mqtt %s, version %s en %s, libre %u, minimo %u\n", !*v[SSID] ? "sin configurar" : con_ip ? "conectado" : "buscando", IP2STR(&ip), a.rssi,
               !*v[MQTT] ? "sin configurar" : en_linea ? "conectado" : "desconectado", esp_app_get_description()->version, esp_ota_get_running_partition()->label,
               (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
        return true;
    }
    if (strncmp(l, "red ", 4)) return false;
    for (int i = 0; i < N; i++) {
        size_t k = strlen(CAMPOS[i]); nvs_handle_t h;
        if (strncmp(l + 4, CAMPOS[i], k) || (l[4 + k] && l[4 + k] != ' ')) continue;
        const char *x = l[4 + k] ? l + 5 + k : "";          // sin valor, lo borra
        if (strlen(x) >= sizeof v[i] || nvs_open("red", NVS_READWRITE, &h) != ESP_OK) break;
        esp_err_t e = nvs_set_str(h, CAMPOS[i], x); if (e == ESP_OK) e = nvs_commit(h);
        nvs_close(h); printf("%s red %s (vale desde el proximo arranque)\n", e == ESP_OK ? "OK" : "FALLO", CAMPOS[i]);
        return true;
    }
    puts("FALLO red: ssid | wifi | mqtt | usuario | clave | ota, y el valor, hasta 64 letras");
    return true;
}

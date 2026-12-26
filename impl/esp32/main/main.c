// SPDX-License-Identifier: GPL-3.0-or-later
// Puente ESP32 (original, con Bluetooth clasico) <-> Gear4 UnityRemote. Ordenes por MQTT (contrato.c, red.c) y por la consola USB, 115200.
#include "contrato.h"
#include "red.h"
#include "driver/uart.h"
#include "esp_app_desc.h"
#include "esp_bt.h"
#include "esp_bt_device.h"
#include "esp_bt_main.h"
#include "esp_gap_bt_api.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_sdp_api.h"
#include "esp_spp_api.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include <stdio.h>
#include <string.h>

#define CANAL 12                                            // el nuestro, publicado por SDP; el del Gear4 es el 1
static const char *T = "gear4";
static ses_t ses;                                           // guardas y conversacion: sesion.c
static con_t cto;                                           // ordenes por MQTT: contrato.c
static SemaphoreHandle_t mx;                                // lo comparten el Bluetooth, el reloj y la consola
static uint32_t con;                                        // conexion RFCOMM, 0 = ninguna
static bool conocido, buscando;
static uint32_t la_llamada;                                 // su conexion
static int64_t llamando;                                    // desde cuando hay una llamada nuestra en curso, 0 = no hay
static esp_bd_addr_t gear4;
// Si los dos se llaman en el mismo instante quedan dos enlaces y Bluedroid (5.5.6) olvida uno sin cerrarlo («got conn_comp in bad state»).
// El controlador lo mantiene y rechaza toda llamada con «Conn Exists», para siempre. No hay funcion para cerrarlo: se reinicia la placa.
// Se reconoce porque una llamada de verdad siempre da un aviso ACL, conteste o no el Gear4, y una rechazada asi no da ninguno.
#define FANTASMA 3                                          // llamadas seguidas sin aviso
static bool aviso = true;                                         // hubo aviso ACL desde la ultima llamada
static int sin_aviso;

static int64_t ahora(void) { return esp_timer_get_time() / 1000 + 1; }
static void decir(const char *l) { puts(l); }
static void azar(uint8_t *d, size_t n) { esp_fill_random(d, n); }
static void respuesta(const uint8_t *d, size_t n) { ses_respuesta(&ses, d, n, ahora()); }
static void colgar(void) { uint32_t h = con; con = 0; ses.cuelgo = true; ses_cerrada(&ses, ahora()); if (h) esp_spp_disconnect(h); }
static void enviar(const uint8_t *d, size_t n) { if (con && esp_spp_write(con, n, (uint8_t *)d) != ESP_OK) ESP_LOGE(T, "no se pudo enviar"); }

static void fin(int m, bool ok, const char *e, const uint8_t *d, size_t n) { con_fin(&cto, m, ok, e, d, n, ahora()); }
static void mensaje(const char *j, size_t n) { xSemaphoreTake(mx, portMAX_DELAY); con_mensaje(&cto, j, n, ahora()); xSemaphoreGive(mx); }
static void hay_broker(void) { xSemaphoreTake(mx, portMAX_DELAY); con_conectado(&cto); xSemaphoreGive(mx); }

static int leer_captura(const char *k, uint8_t *d, size_t max)
{
    nvs_handle_t h; size_t n = max;
    if (nvs_open_from_partition("capturas", "ir", NVS_READONLY, &h) != ESP_OK) return -1;
    esp_err_t e = nvs_get_blob(h, k, d, &n); nvs_close(h);
    return e == ESP_OK ? (int)n : -1;
}

static bool guardar_captura(const char *k, const uint8_t *d, size_t n)
{
    nvs_handle_t h;
    if (nvs_open_from_partition("capturas", "ir", NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t e = nvs_set_blob(h, k, d, n); if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h); return e == ESP_OK;
}

static bool borrar_captura(const char *k)
{
    nvs_handle_t h;
    if (nvs_open_from_partition("capturas", "ir", NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t e = nvs_erase_key(h, k); if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h); return e == ESP_OK;
}

static void listar_capturas(void (*cada)(const char *, void *), void *x)
{
    nvs_iterator_t i = NULL; nvs_entry_info_t f;
    for (esp_err_t e = nvs_entry_find("capturas", "ir", NVS_TYPE_BLOB, &i); e == ESP_OK; e = nvs_entry_next(&i)) { nvs_entry_info(i, &f); cada(f.key, x); }
    nvs_release_iterator(i);
}

static void guardar(void)
{
    nvs_handle_t h; uint8_t a = ses.ahorro;
    if (nvs_open("gear4", NVS_READWRITE, &h) != ESP_OK) return;
    if (conocido) nvs_set_blob(h, "mac", gear4, 6); else nvs_erase_key(h, "mac");
    nvs_set_u8(h, "ahorro", a); nvs_commit(h); nvs_close(h);
}

static void abierta(uint32_t h, const uint8_t *mac, const char *quien)
{
    if (con || !conocido || memcmp(mac, gear4, 6)) { ESP_LOGW(T, "conexion de mas (%s): la cierro", quien); esp_spp_disconnect(h); return; }
    con = h; aviso = true; sin_aviso = 0; ses_conectada(&ses, ahora()); ESP_LOGI(T, "CONECTADO (llamo %s)", quien);
}

static void spp(esp_spp_cb_event_t e, esp_spp_cb_param_t *p)
{
    xSemaphoreTake(mx, portMAX_DELAY);
    switch (e) {
    case ESP_SPP_INIT_EVT: {
        esp_spp_start_srv_cfg_t c = {.local_scn = CANAL, .create_spp_record = false, .sec_mask = ESP_SPP_SEC_AUTHENTICATE,
                                     .role = ESP_SPP_ROLE_SLAVE, .name = "Wireless iAP"};
        esp_spp_start_srv_with_cfg(&c); break; }
    case ESP_SPP_START_EVT: {                               // el servicio que el Gear4 busca en un iPhone: 00000000-deca-fade-deca-deafdecacafe
        static const uint8_t u[16] = {0xfe, 0xca, 0xca, 0xde, 0xaf, 0xde, 0xca, 0xde, 0xde, 0xfa, 0xca, 0xde, 0, 0, 0, 0};
        esp_bluetooth_sdp_record_t r = {0};
        if (p->start.status) { ESP_LOGE(T, "sin servidor RFCOMM: %d", p->start.status); break; }
        r.hdr.type = ESP_SDP_TYPE_RAW; r.hdr.uuid.len = ESP_UUID_LEN_128; memcpy(r.hdr.uuid.uuid.uuid128, u, 16);
        r.hdr.service_name = "Wireless iAP"; r.hdr.service_name_length = sizeof "Wireless iAP";
        r.hdr.rfcomm_channel_number = p->start.scn; r.hdr.l2cap_psm = -1; r.hdr.profile_version = -1;
        ESP_ERROR_CHECK(esp_sdp_create_record(&r)); break; }
    case ESP_SPP_OPEN_EVT:
        llamando = 0;
        if (p->open.status == ESP_SPP_NO_RESOURCE) { ESP_LOGE(T, "Bluetooth sin conexiones libres: reinicio"); esp_restart(); }       // Bluedroid puede perder ranuras
        if (p->open.status == ESP_SPP_SUCCESS) abierta(p->open.handle, p->open.rem_bda, "el ESP32");
        break;
    case ESP_SPP_SRV_OPEN_EVT:
        if (p->srv_open.status == ESP_SPP_SUCCESS) abierta(p->srv_open.handle, p->srv_open.rem_bda, "el Gear4");
        break;
    case ESP_SPP_CL_INIT_EVT: la_llamada = p->cl_init.handle; if (p->cl_init.status) llamando = 0; break;
    case ESP_SPP_WRITE_EVT: if (p->write.status && con && p->write.handle == con) ses_perdida(&ses); break;
    case ESP_SPP_CLOSE_EVT:
        if (p->close.handle == la_llamada) llamando = 0;
        if (con && p->close.handle == con) { con = 0; ses_cerrada(&ses, ahora()); ESP_LOGI(T, "desconectado"); }
        break;
    case ESP_SPP_DATA_IND_EVT:
        if (con && p->data_ind.handle == con) ses_datos(&ses, p->data_ind.data, p->data_ind.len, ahora());
        break;
    default: break;
    }
    xSemaphoreGive(mx);
}

static void sdp(esp_sdp_cb_event_t e, esp_sdp_cb_param_t *p)
{
    if (e == ESP_SDP_INIT_EVT) {
        esp_spp_cfg_t c = {.mode = ESP_SPP_MODE_CB, .enable_l2cap_ertm = false};
        ESP_ERROR_CHECK(esp_spp_enhanced_init(&c));
    } else if (e == ESP_SDP_CREATE_RECORD_COMP_EVT) {
        ESP_LOGI(T, "servicio de iPhone publicado: estado %d", p->create_record.status);
        esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);
    }
}

static void gap(esp_bt_gap_cb_event_t e, esp_bt_gap_cb_param_t *p)
{
    switch (e) {
    case ESP_BT_GAP_DISC_RES_EVT:                           // solo mientras buscamos: un aparato que se llame UnityRemote
        for (int i = 0; buscando && i < p->disc_res.num_prop; i++) {
            esp_bt_gap_dev_prop_t *q = &p->disc_res.prop[i]; const uint8_t *s = NULL; uint8_t n = 0;
            if (q->type == ESP_BT_GAP_DEV_PROP_BDNAME) { s = q->val; n = q->len; }
            else if (q->type == ESP_BT_GAP_DEV_PROP_EIR) {
                s = esp_bt_gap_resolve_eir_data(q->val, ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME, &n);
                if (!s) s = esp_bt_gap_resolve_eir_data(q->val, ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME, &n);
            }
            if (s && n >= 10 && !memcmp(s, "UnityRemote", n < 11 ? n : 11)) {
                xSemaphoreTake(mx, portMAX_DELAY); if (con) colgar();
                memcpy(gear4, p->disc_res.bda, 6); conocido = true; buscando = false; guardar(); xSemaphoreGive(mx); esp_bt_gap_cancel_discovery();
                ESP_LOGI(T, "encontrado; lo llamo para emparejar");
            }
        }
        break;
    case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:
        if (p->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STOPPED && buscando) { buscando = false; ESP_LOGW(T, "no aparecio: el Gear4 debe parpadear lento. Tambien vale «emparejar» con su direccion"); }
        break;
    case ESP_BT_GAP_AUTH_CMPL_EVT:
        if (p->auth_cmpl.stat == ESP_BT_STATUS_SUCCESS) ESP_LOGI(T, "emparejado");
        else ESP_LOGW(T, "no emparejo (%d): si se repite, «emparejar» con el Gear4 parpadeando lento", p->auth_cmpl.stat);
        break;
    case ESP_BT_GAP_ACL_CONN_CMPL_STAT_EVT: xSemaphoreTake(mx, portMAX_DELAY); aviso = true; sin_aviso = 0; xSemaphoreGive(mx); break;
    case ESP_BT_GAP_MODE_CHG_EVT: ESP_LOGD(T, "enlace: modo %d, intervalo %d", p->mode_chg.mode, p->mode_chg.interval); break;   // 2 = sniff, lo pide el Gear4 para ahorrar
    case ESP_BT_GAP_CFM_REQ_EVT: esp_bt_gap_ssp_confirm_reply(p->cfm_req.bda, conocido && !memcmp(p->cfm_req.bda, gear4, 6)); break;
    default: break;
    }
}

// El Gear4 llama por su cuenta, pero en las pausas entre intentos solo contesta: por eso tambien se le llama.
static void reloj(void *x)
{
    esp_task_wdt_add(NULL);                                 // toma mx en cada vuelta: si algo se traba, la placa se reinicia
    for (;; vTaskDelay(pdMS_TO_TICKS(100))) {
        esp_task_wdt_reset();
        xSemaphoreTake(mx, portMAX_DELAY);
        int64_t t = ahora();
        ses_reloj(&ses, t); con_reloj(&cto, t);
        if (llamando && t - llamando > 15000) llamando = 0;
        if (!con && !llamando && conocido && !buscando && ses_llamar(&ses, t)) {
            if (!aviso && ++sin_aviso > FANTASMA) { ESP_LOGE(T, "enlace fantasma: reinicio"); red_confirmar(); esp_restart(); }
            aviso = false; llamando = t;
            if (esp_spp_connect(ESP_SPP_SEC_AUTHENTICATE, ESP_SPP_ROLE_MASTER, 1, gear4) != ESP_OK) llamando = 0;
        }
        xSemaphoreGive(mx);
    }
}

static void orden(char *l)
{
    static const char *F[] = {"desconectado", "saludando", "esperando al chip", "listo"};
    unsigned m[6]; int c = 0;
    if (!*l || red_orden(l)) return;
    if (!strcmp(l, "estado")) printf("ESTADO %s, %s, modo %s%s\n", conocido ? "emparejado" : "sin emparejar", F[ses.fase], ses.ahorro ? "ahorro" : "siempre", ses.descanso ? ", en descanso" : "");
    else if (!strcmp(l, "olvidar")) { esp_bt_gap_remove_bond_device(gear4); conocido = false; guardar(); if (con) colgar(); puts("OK olvidar"); }
    else if (!strcmp(l, "emparejar")) { buscando = true; esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, 24, 0); puts("BUSCANDO 30 s"); }
    else if (sscanf(l, "emparejar %2x:%2x:%2x:%2x:%2x:%2x%n", m, m + 1, m + 2, m + 3, m + 4, m + 5, &c) == 6 && !l[c]) {
        if (con) colgar();
        for (int i = 0; i < 6; i++) gear4[i] = m[i];
        esp_bt_gap_remove_bond_device(gear4); conocido = true; guardar(); ses_orden(&ses, "conectar", ahora());
    } else {
        ses_orden(&ses, l, ahora());
        if (!strncmp(l, "modo ", 5)) guardar();
    }
}

void app_main(void)
{
    esp_err_t r = nvs_flash_init();
    if (r == ESP_ERR_NVS_NO_FREE_PAGES || r == ESP_ERR_NVS_NEW_VERSION_FOUND) { nvs_flash_erase(); r = nvs_flash_init(); }
    ESP_ERROR_CHECK(r);
    mx = xSemaphoreCreateMutex();
    ses.iap.enviar = enviar; ses.iap.azar = azar; ses.iap.respuesta = respuesta; ses.colgar = colgar; ses.decir = decir; ses.fin = fin; ses_iniciar(&ses, ahora());
    cto.ses = &ses; cto.publicar = red_publicar; cto.leer = leer_captura; cto.guardar = guardar_captura; cto.borrar = borrar_captura; cto.listar = listar_capturas; cto.firmware = esp_app_get_description()->version;
    if (nvs_flash_init_partition("capturas") != ESP_OK) ESP_LOGE(T, "sin particion de capturas: no se podra guardar lo aprendido");
    nvs_handle_t h; size_t n = 6; uint8_t a = 0;
    if (nvs_open("gear4", NVS_READONLY, &h) == ESP_OK) {
        conocido = nvs_get_blob(h, "mac", gear4, &n) == ESP_OK && n == 6; nvs_get_u8(h, "ahorro", &a); ses.ahorro = a; nvs_close(h); }

    esp_bt_controller_config_t c = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_BLE));
    ESP_ERROR_CHECK(esp_bt_controller_init(&c));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT));
    esp_bluedroid_config_t b = BT_BLUEDROID_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bluedroid_init_with_cfg(&b));
    ESP_ERROR_CHECK(esp_bluedroid_enable());
    ESP_ERROR_CHECK(esp_bt_gap_register_callback(gap));
    esp_bt_io_cap_t io = ESP_BT_IO_CAP_NONE; esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &io, sizeof io);
    esp_bt_gap_set_page_timeout(0x1400);                    // 3,2 s; el Gear4 escucha cada 1,28 s
    esp_bt_gap_set_device_name("Gear4 puente");
    ESP_ERROR_CHECK(esp_spp_register_callback(spp));
    ESP_ERROR_CHECK(esp_sdp_register_callback(sdp));
    ESP_ERROR_CHECK(esp_sdp_init());
    xTaskCreate(reloj, "reloj", 8192, NULL, 4, NULL);
    red_iniciar(mensaje, hay_broker);

    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 1024, 0, 0, NULL, 0));
    static char l[640]; size_t k = 0; uint8_t x; bool larga = false;
    for (;;) {
        if (uart_read_bytes(UART_NUM_0, &x, 1, portMAX_DELAY) != 1) continue;
        if (x != '\n' && x != '\r') { if (k < sizeof l - 1) l[k++] = x; else larga = true; continue; }
        if (larga) { larga = false; k = 0; puts("FALLO linea muy larga: no se ejecuta"); continue; }
        l[k] = 0; k = 0;
        xSemaphoreTake(mx, portMAX_DELAY); orden(l); xSemaphoreGive(mx);
    }
}

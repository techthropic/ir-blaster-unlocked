# Puente ESP32 para el Gear4 UnityRemote

Hace de iPhone ante el Gear4 desde un **ESP32 original** (WROOM-32). Los 8266 no tienen Bluetooth, y los S3, C3 y C6 no traen el clásico.
Recibe órdenes por MQTT y por la consola USB (115200). Estado y lo que falta: `../../preguntas-abiertas.md`. Protocolo: `../../protocolo.md` y `../../chip-uei.md`.

| Archivo | Qué hace |
|---|---|
| `main/iap.c` | iAP1 y tramas Gear4. C puro, sin nada del ESP32: sirve para otras placas |
| `main/uei.c` | órdenes del chip infrarrojo, sin nada del Gear4: para otros aparatos con un chip de UEI. También C puro |
| `main/sesion.c` | guardas: esperas, vencimientos, cola de una orden, reintentos, descanso y modo ahorro. También C puro |
| `main/main.c` | Bluetooth (Bluedroid: SDP y RFCOMM) y consola |
| `consola.py` | manda órdenes desde el PC (necesita `pyserial`) |
| `main/contrato.c` | el contrato MQTT 2 (`../contrato-mqtt.md`): órdenes en JSON, cola, resultados y estado; C puro más cJSON |
| `main/red.c` | WiFi, MQTT y actualización por red |
| `configurar.py` | carga la red y el broker desde `red.env` (fuera de git), sin mostrarlos |
| `prueba/mqtt_vivo.py` | el contrato contra el puente real, por MQTT |
| `prueba/correr.sh` | pruebas en el PC con un Gear4 simulado y fallas provocadas |
| `prueba/en_vivo.py` | ritmo, descanso, corte y ahorro contra el Gear4 real, sin emitir |
| `prueba/tandas.py` | **emite** volumen + y − por tandas, para probar códigos frente a un televisor |
| `prueba/repetir.py` | repite conversaciones grabadas por el cliente de Linux y exige respuestas idénticas |

```bash
idf.py build && idf.py -p /dev/ttyUSB0 flash     # ESP-IDF 5.5
python3 consola.py -s 60 emparejar               # antes: boton del Gear4 5 s, hasta que parpadee lento. ⚠ A los 15 s borra su configuracion
python3 consola.py estado bateria "tecla 0000 08"
python3 consola.py "leer 56" "guardar 55 FD 20"     # ajustes del Gear4, solo por USB. Lee antes: `../../exploracion/plan-escrituras.md`
```

Las órdenes son las mismas del cliente de Linux, sin ninguna que borre o cargue; cualquier texto desconocido muestra la lista. `captura` recibe
el archivo de `capturas/ir/` tal cual, y `aprender` lo devuelve en ese formato.

- `modo siempre`: conexión abierta, responde al instante. `modo ahorro`: descansa a los 60 s sin uso; la siguiente orden lo despierta.
- Una orden que espera conexión vence a los 30 s, para que no salga tarde. Una emisión continua (`sigue`) se detiene a los 10 s.
- `sostener EEEE TT MSMS`: la que usa `mantener`, con el tope en milisegundos y en hexadecimal (`07D0` = 2 s; de 100 ms a 6 s). `parar` la detiene.

Medido el 2026-12-25: 0,28 s por consulta; 9,5 a 10,6 s para despertarlo y contestar; 31 s para volver tras cortarle la corriente al ESP32 a media
consulta (el Gear4 tarda unos 20 s en notar el corte).

## Un toque y la emisión continua: `pulso`, `sostener` y `sigue`

Las tres mandan la misma orden al chip (`01` en modo `00`); cambia el comando del Gear4 que la lleva.

| | Comando | Para detenerla |
|---|---|---|
| `sigue` | `01` | hasta los 6,2 s el Gear4 contesta «ocupado» a todo menos a `04` (`01270`), y `04` no actúa sobre `01` (`012ac`): soltar antes no tendría efecto |
| `pulso` | `03` | el propio Gear4 le manda el `00` al chip al cumplirse el plazo, sin depender del Bluetooth ✅ |
| `sostener` | `02` | `04` le manda el `00` al chip de inmediato, como al cancelar un aprendizaje ✅. El Gear4 la cortaría solo a los 31,5 s; la placa, a los 6 |

El resultado sale cuando el Gear4 contesta la `02`; después va un `parar`, por si acaso. Si en 3 s no contesta, la placa cuelga: al salir de la sesión el Gear4 apaga el chip
(`015fb`). ✅ El chip contesta al `00` en los dos casos (2026-12-26); por MQTT, 0,24 s desde `soltar`. El LED no se ha visto con cámara. `MANTENER_VISTO` a 0 en `contrato.c` deja de anunciarla.

**`emitir` y `secuencia` usan `pulso` con 100 ms** (`PULSO_MS`), no `tecla`. Con `tecla` (modo `80`) el chip repite la señal: 5 toques de `T0812` volumen + subían 15 puntos; con `pulso`, 5.
❓ Solo visto con ese código. Si un aparato no obedece un toque, compara `pulso` y `tecla` por consola (`prueba/pulsos.py`; con MS en 0 manda `tecla`).

## WiFi y MQTT

`configurar.py` guarda la configuración en la placa; el binario no lleva claves. `red` muestra el estado. Sin `mqtt`, trabaja solo por consola.

**Manda [`../contrato-mqtt.md`](../contrato-mqtt.md)**, con el tópico base `ir/gear4`. Para probar una integración sin el aparato: [el simulador](https://github.com/techthropic/ir-blaster-unlocked-homeassistant/tree/main/simulador). Aquí, ejemplos y lo propio de esta placa.
Órdenes a `orden`, sin retener (una retenida se ignora):

```json
{"id": "a1", "accion": "emitir", "equipo": "T0812", "tecla": "vol+", "veces": 1, "vence_ms": 5000}
{"id": "a2", "accion": "aprender", "captura": "tv-power", "vence_ms": 60000}
{"id": "a3", "accion": "cancelar"}
{"id": "a5", "accion": "emitir_captura", "captura": "tv-power", "vence_ms": 5000}
{"id": "a4", "accion": "guardar_captura", "captura": "tv-vol", "datos": "0000…"}
{"id": "b1", "accion": "mantener", "equipo": "T0812", "tecla": "vol+", "tope_ms": 2000, "vence_ms": 3000}
{"id": "b2", "accion": "soltar"}
{"id": "b3", "accion": "secuencia", "equipo": "T0812", "teclas": ["1", "0", "ok"], "pausa_ms": 300, "vence_ms": 5000}
{"id": "b4", "accion": "leer_ajustes"}
{"id": "b5", "accion": "escribir_ajustes", "autoapagado_min": 1080, "nombre": "UnityRemote"}
```

- `mantener` no acepta capturas: `captura no se puede mantener`. `tope_ms` y `pausa_ms` son obligatorios.
- Una `mantener` soltada antes de empezar contesta `"ok": true, "fin": "soltada"`, aunque no haya emitido nada.
- Si la que falla es una `secuencia` ya aceptada, siempre trae `paso`, también al vencer o cancelarla. Un corte entre dos teclas la termina: no sigue al reconectar.
- `leer_ajustes` y `escribir_ajustes` aceptan `vence_ms`; sin él, vencen a los 30 s. Escriben con `55` y `5A` y siempre releen `56`, `5B`, `60` y `62`. El último byte de `60` no cuenta para `perfil`.
- Por MQTT no hay cómo escribir otro ajuste del Gear4.

- `leer_captura` y `borrar_captura`: `id`, `accion` y `captura`. Actúan sobre la placa; el chip del Gear4 no se toca. No llevan `vence_ms`, igual que `guardar_captura`.
- `capturas`, retenido: lista de los nombres guardados, al conectar y con cada cambio. Un nombre repetido se sobrescribe; si aprender falla, queda la anterior.
- Tamaño máximo de una captura: 219 bytes. Caben unas 180 de ese tamaño, o unas 400 como las de Samsung (calculado, sin llenar). Llena, guardar falla.
- `equipo`: `T0812`, como en las listas públicas, o `032C`. `tecla`: nombre o número (lista en `contrato.c`). `captura`: hasta 15 minúsculas, números o guiones.
- `cancelar` no lleva `vence_ms` ni espera turno: detiene los `aprender` y las `secuencia`, el que corre y los que esperan. Salen dos resultados: el de `cancelar` y el del `aprender`, con `"error": "cancelada"`. Por USB, `cancelar`; pruebas en vivo, `prueba/probar_cancelar.py` y `prueba/cancelar_mqtt.py`. Las de ajustes: `prueba/ajustes_mqtt.py`, que no emite.
- `resultado`: `{"id", "ok", "error", "captura", "datos"}`, uno por orden. `datos` solo viene al aprender. Si la señal llegó con el comienzo cortado, falla y no la guarda. `ok` dice que el chip la aceptó, no que el equipo obedeció.
- `disponible` (`online`/`offline`), `estado`, `capturas` y `ajustes`, retenidos. `ajustes` solo sale después de una orden de ajustes. `bateria_v` es `null` hasta la primera lectura.
- `id`: uno distinto por orden. Si llega repetido entre los últimos 16 aceptados, se ignora sin contestar: MQTT puede entregar dos veces.
- La sesión MQTT es limpia: lo enviado con la placa desconectada se pierde, no sale después.
- Caben 8 órdenes. La que vence antes de salir falla y no se emite.

Actualizar por red (la clave es `ota` en `red.env`; el archivo del encabezado evita que se vea en la lista de procesos):

```bash
printf 'header = "X-Clave: %s"' "$(grep ^ota= red.env | cut -d= -f2)" | curl -K - --data-binary @build/gear4_puente.bin http://IP/ota
```

La versión nueva se confirma al minuto con broker (o con WiFi, si no hay broker configurado). Si se reinicia antes, vuelve la anterior.
Sin broker durante 10 minutos, la placa se reinicia.

`prueba/ver_estado.py [SEGUNDOS]` muestra con la hora lo que publica el puente, incluido `ultimo_corte`. Solo escucha.

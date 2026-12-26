# IR Blaster Unlocked

Español · **[English](README.md)**

![Home Assistant le habla por MQTT a un ESP32, que le habla por Bluetooth al aparato viejo, que emite infrarrojo hacia el televisor. También se maneja directo desde un PC con Linux](docs/how-it-works-es.png)

**Aparatos infrarrojos huérfanos, otra vez en uso.** Muchos controles universales y accesorios de celular llevan un chip infrarrojo de Universal Electronics (UEI). Cuando la app del fabricante desaparece, el
aparato queda de adorno aunque el chip esté perfecto. Este proyecto documenta cómo hablarle a ese chip y trae un puente que lo lleva a MQTT y a Home Assistant: sin nube y sin la app original.

> **Este proyecto tiene dos partes. Lo más probable es que quieras las dos.**
> 1. **Este repo**: el puente (programa para ESP32), el idioma del chip y la lista de aparatos.
> 2. **[ir-blaster-unlocked-homeassistant](https://github.com/techthropic/ir-blaster-unlocked-homeassistant)**: la integración de Home Assistant y la tarjeta con el control remoto.
>
> Se entienden por el [contrato MQTT 2](impl/contrato-mqtt.md). El puente 0.1 funciona con la integración 0.1. ¿Usas un asistente de IA? Dale [AGENTS.md](AGENTS.md).

## ¿Es lo que buscas?

- Tienes un **Gear4 UnityRemote** (también escrito *Gear4 Unity Remote* o *Gear 4 Unity Remote*, modelo PG467), el control remoto universal Bluetooth de 2010 para iPhone, iPod touch y iPad, y **su app ya no está disponible**. Con esto vuelve a funcionar sin la app y sin un iPhone.
- Tienes un celular, una tableta o un control con emisor infrarrojo de **Universal Electronics (UEI)**, o que usa su programa **QuickSet**, y quieres saber cómo se maneja el chip.
- Quieres **aprender y emitir códigos infrarrojos por MQTT** o desde Home Assistant con ese aparato.

No tiene relación con *Unity Remote*, la app del motor de videojuegos Unity.

**Dos formas de usarlo:**

| | Con un ESP32 | Desde un PC con Linux |
|---|---|---|
| Para qué | dejarlo fijo en la casa | probar, aprender botones y estudiar el chip |
| Se maneja desde | Home Assistant o cualquier cliente MQTT | la terminal |
| Necesita | una placa ESP32 y un broker MQTT | Bluetooth en el PC |
| Empieza en | [Instalar con un ESP32](#instalar-con-un-esp32-gear4) | [Usar desde Linux](#usar-desde-linux-gear4) |

**Estado: beta.** Una persona, un aparato, pocos días de uso. Sin relación con Gear4, Universal Electronics, Sony ni las demás marcas que se nombran, ni aval de ellas; los nombres solo identifican aparatos.

## Aparatos

| Aparato | Estado | Notas |
|---|---|---|
| **Gear4 UnityRemote PG467**, hardware 1.3.1, firmware 0.25.0 | ✅ **Probado**: emite, aprende, 660 códigos de fábrica | Bluetooth a infrarrojo, 2010. El programa de este repo es para él |
| Gear4 UnityRemote, hardware x.x.2 | ❓ Hace falta probar | Su firmware espera otra cabecera (`BC AC 0D`) |
| Sony Xperia Tablet Z | ❓ Hace falta probar | Chip de UEI en un puerto serie, cabecera `40 41 42 43` |
| LeEco Le Pro 3 | ❓ Hace falta probar | Chip de UEI que emite y aprende, según quien lo estudió; necesita root |
| LG Optimus Vu II | ❓ Hace falta probar | UEI anunció que lleva su microcontrolador infrarrojo |
| Huawei Mate 9 | ❓ Hace falta probar | UEI anunció «firmware infrarrojo» suyo; no dice qué chip |
| LeEco Le 2 y Le Max 2 · LG G2, G3 y V20 · otros Sony Xperia | ❓ Solo indicios | Usan el programa QuickSet de UEI; falta saber qué chip llevan |

**Hoy el programa solo maneja el Gear4.** Para los demás tienes la documentación y un módulo en C portable (`impl/esp32/main/uei.c`); el transporte habría que escribirlo.
Los televisores que obedecieron son dos Samsung; los códigos de otras marcas los declara el chip, pero no se han probado.

### ¿Lo probaste con otro aparato? Cuéntalo

**Esté o no en la lista, si te funcionó, [repórtalo](https://github.com/techthropic/ir-blaster-unlocked/issues/new?template=device-report.md)** y lo sumamos a la tabla: así crece el número de aparatos resucitados. Si no funcionó, también sirve: le
ahorra el intento a otra persona. [aparatos-parecidos.md](aparatos-parecidos.md) explica cómo reconocer el chip sin riesgo y de dónde sale cada fila.

## Qué hace

![Un Gear4 UnityRemote al lado de la placa ESP32 que lo maneja](docs/gear4-esp32.jpg)

*El Gear4 UnityRemote de 2010 y la placa ESP32 que reemplaza a su app.*

- Emite una tecla por su código (`T0812`, volumen +), la mantiene o manda una secuencia, por MQTT.
- Aprende un botón de otro control, lo guarda en el ESP32 y lo repite.
- Se encarga de la reconexión, el ahorro y las pilas del Gear4.
- Dice por qué se cortó la conexión: botón, pilas, descanso o sin aviso.
- Se actualiza por red.

![La tarjeta del control remoto en Home Assistant](https://raw.githubusercontent.com/techthropic/ir-blaster-unlocked-homeassistant/main/docs/looks-es.png)

*Con esto terminas: la tarjeta de la [otra parte](https://github.com/techthropic/ir-blaster-unlocked-homeassistant).*

## Instalar con un ESP32 (Gear4)

Necesitas el Gear4, un **ESP32 original** (WROOM-32, 4 MB; los S3, C3 y C6 no traen Bluetooth clásico), [ESP-IDF 5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32/get-started/) y un broker MQTT.
Ponle pilas nuevas: por debajo de 3,0 V en total el Gear4 se apaga y parece dañado.

```bash
git clone https://github.com/techthropic/ir-blaster-unlocked && cd ir-blaster-unlocked/impl/esp32
# antes, carga ESP-IDF en esta terminal:  . ~/esp/esp-idf/export.sh
idf.py build && idf.py -p /dev/ttyUSB0 flash     # borra lo que tuviera el ESP32
cp red.env.ejemplo red.env                       # WiFi, broker y clave para actualizar; no lo subas a git
pip install pyserial && python3 configurar.py    # los guarda en la placa
python3 consola.py -r -s 15                      # la reinicia para que los use; mira cómo se conecta
```

Los programas corren en Linux y macOS y usan `/dev/ttyUSB0`; para otro puerto agrega `-p PUERTO`. Si Linux no te deja abrirlo, agrégate al grupo `dialout`.

Empareja: mantén el botón del Gear4 unos **5 segundos**, hasta que parpadee lento, y corre `python3 consola.py -s 60 emparejar`.
⚠ **Suelta al ver el parpadeo lento. Cerca de los 15 segundos borra toda su configuración.**

Prueba con `python3 consola.py bateria` y luego, frente a un televisor Samsung, `python3 consola.py "pulso 032C 06 0064"` (volumen +). Sigue con la
[parte de Home Assistant](https://github.com/techthropic/ir-blaster-unlocked-homeassistant), con `ir/gear4` como tópico base. Más en [impl/esp32/README.md](impl/esp32/README.md).

## Usar desde Linux (Gear4)

Sin ESP32 ni broker: el PC le habla al Gear4 por Bluetooth. Es una herramienta de terminal; **la tarjeta de Home Assistant necesita el ESP32**. Usa uno a la vez: apaga el ESP32 antes.

```bash
sudo apt install bluez python3-dbus python3-gi     # Debian y Ubuntu
cp env.ejemplo .env                                # las dos direcciones Bluetooth
cd exploracion
python3 gear4_ctl.py bateria                       # la primera vez, también empareja
python3 gear4_ctl.py tecla T0812 vol+              # un toque; también «mantener» y «secuencia»
python3 gear4_ctl.py aprender mi-boton             # aprende un botón de otro control
python3 gear4_ctl.py emitir mi-boton               # y lo repite
```

Para emparejar, mantén el botón 5 segundos, hasta el parpadeo lento, y suelta. No subas `.env` a git. La dirección del Gear4 aparece con `bluetoothctl scan on` mientras parpadea lento; la del PC, con `bluetoothctl list`. Lo que solo hace el ESP32: MQTT, quedarse conectado siempre y cambiar ajustes del Gear4.
**La sesión, aprender y emitir se usaron con el aparato real. `tecla`, `mantener`, `secuencia` y cancelar son nuevas en Linux: pasan las pruebas simuladas, pero falta probarlas con el aparato.**

## Cuidado con el chip

- **Nunca le mandes las órdenes `06`, `09` ni `0C`**: borran. **`05` y `22`** escriben. Nadie tiene copia de lo que hay adentro. El programa no las ofrece.
- En el Gear4, evita `05` (lo apaga y solo vuelve con el botón), `7A` (corta la conexión) y `50` (lo deja de fábrica).
- El infrarrojo no confirma nada: «aceptada» quiere decir que el puente la emitió, no que el televisor obedeció.
- Mantén privado tu broker: quien pueda publicar en él puede oprimir tus botones.

## Marcas: por qué no está la lista y cómo hacer la tuya

El chip conoce **660 códigos de equipos** ([equipos-de-fabrica.tsv](equipos-de-fabrica.tsv)), pero no de qué marca son. Esa lista sale de cruzar 29 listas y manuales públicos.
**No va incluida**: varios de esos documentos prohíben expresamente su reproducción, y no encontramos una lista equivalente con una licencia compatible con la de aquí. Publicamos nuestro programa, que baja
las listas públicas a tu computador y arma la tabla. Revisa que el uso de esos documentos esté permitido donde vives.

```bash
sudo apt install poppler-utils                   # pdftotext
python3 -I exploracion/armar_marcas.py --bajar   # baja las listas y escribe marcas.tsv
```

Con el tiempo, algunos enlaces pueden dejar de servir: el programa avisa y sigue con los demás. Después, desde el repo de Home Assistant clonado al lado de este, corre `python3 actualizar_datos.py` para sumar las marcas a la integración.
Sin ellas todo funciona igual: el asistente prueba códigos por tipo de equipo. Fuentes y método: [marcas.md](marcas.md).

## Documentos

| | |
|---|---|
| [chip-uei.md](chip-uei.md) | órdenes, respuestas y formato de captura del chip. Sirve más allá del Gear4 |
| [protocolo.md](protocolo.md) | el Gear4: Bluetooth, iAP1 de Apple y sus propios comandos |
| [impl/contrato-mqtt.md](impl/contrato-mqtt.md) | qué debe cumplir un puente para funcionar con la tarjeta |
| [preguntas-abiertas.md](preguntas-abiertas.md) | lo que todavía no sabemos |
| [exploracion/](exploracion/README.md) | el cliente de Linux, herramientas de estudio y [lo que no funcionó](exploracion/lo-que-no-funciono.md) |

## Quién lo hace

**Techthropic** es un canal documental sobre cómo la tecnología transforma la cultura, el poder y la vida diaria, y sobre qué pasa cuando las máquinas que compramos dejan de obedecernos. Revivir un
aparato que su fabricante abandonó es esa misma historia en pequeño. Si te sirvió, pasa por el canal:

**[YouTube](https://www.youtube.com/@Techthropic)** · [Instagram](https://www.instagram.com/techthropic) · [TikTok](https://www.tiktok.com/@techthropic) · [X](https://x.com/techthropic)

## Licencia y créditos

GPL-3.0-or-later. Hecho con Claude (Anthropic) como asistente de programación. Gracias a Shane Francis ([lib_sony_ir](https://github.com/BuzzBumbleBee/lib_sony_ir)), cuyo trabajo dio la pista de UEI, y a la comunidad JP1 de
hifi-remote. La tabla de instrucciones de `exploracion/xapdis.py` sigue a [SamL98/xap2](https://github.com/SamL98/xap2). Las apps y los manuales no se incluyen, solo se enlazan.

**El firmware original del Gear4 tampoco va**: es de sus dueños y no tenemos permiso para repartirlo. Si tienes uno, `exploracion/dfu_leer.py` saca tu propia copia por USB, solo leyendo, y
[firmware-inspeccion.md](exploracion/firmware-inspeccion.md) explica lo que encontramos adentro. Volver a cargarlo no se ha probado.

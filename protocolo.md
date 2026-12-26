# Gear4 UnityRemote — protocolo

Español · **[English](gear4-bluetooth-protocol.md)**

**Fuente que manda:** el dispositivo en vivo y luego el código. Contrastado contra el dispositivo el 2026-12-25.

Cómo se obtuvo: SDP y saludo iAP en vivo desde Linux (`exploracion/iap_saludo.py`). La app no se consiguió: los comandos salen del firmware y los del chip IR, de una app de su fabricante.

## Transporte

Bluetooth clásico (3.0, chip CSR), no BLE. Anuncia `UnityRemote`. Un solo servicio SDP: `Wireless iAP`, UUID
`00000000-deca-fade-deca-deafdecacaff`, RFCOMM canal 1. Empareja sin código. El manual dice: hasta 8 equipos
emparejados, uno conectado a la vez, y se reconecta solo al último.

**Ya emparejado, llama él**: busca en el equipo el servicio de los iPhone, UUID `00000000-deca-fade-deca-deafdecacafe`, y se conecta. El PC tiene
que publicar ese servicio y conservar la clave (`Bonded: yes`). **También se le puede llamar** a su canal 1, pero solo cuando está disponible (abajo).

## Conexión, ahorro y batería

Estados del firmware (variable `0x404`, cambio en `01644`). Verificado el 2026-12-25 salvo donde dice 📖 (leído).

| Estado | Qué hace |
|---|---|
| 2 | apagado: radio muda. Duerme a los 30 s 📖. **Solo despierta con el botón** (o por el horario de `61` 📖) |
| 3 | emparejando, 300 s (`51`) 📖 |
| 4 | **disponible: acepta que le llamen**. 20 s después de cada intento fallido 📖; 10 min tras `07` 📖 |
| 5 | pausa entre intentos: no contesta |
| 6 | llamando al último equipo |
| 7 / 8 | conectado / con sesión de datos |

- **Ciclo de reconexión**: llama; si falla espera, y cada espera es 1 s más larga hasta 19; luego 22, 23, 26, 27… hasta 39, y vuelve a 18 (`5F`, `0095c`) 📖. ⚠ El 40 no es un tope: la vuelta solo ocurre si la cuenta
  cae justo en él. Con 41 se la salta y la espera sigue creciendo. Se reinicia al
  abrir una sesión. A las 2 h de fábrica sin conexión se apaga (`55`) 📖; en esta unidad, 18 h (`FD 20`) desde el 2026-12-25.
- ⚠ **Un PC emparejado sin el servicio publicado le hace perder los intentos**: contesta la llamada, el Gear4 no encuentra el servicio, cuelga y
  alarga la pausa. Esa era la «reconexión lenta»; escuchar más seguido en el PC no ayudó.
- **Lo que funciona: publicar el servicio y llamarlo a la vez** (`iap_saludo.py --ambos`). Si las dos llamadas se cruzan, se corta: reintentar.
- **Descanso (`07`)**: cuelga, no llama y queda disponible (probado a los 200 s; el firmware dice 10 min y luego vuelve al ciclo 📖).
- **Con la conexión abierta el enlace se duerme solo** (sniff: 12,5, 25, 40 y 70 ms) y despierta al mandarle algo. Con pilas a 2,6 V se quedaba
  mudo, y se evitaba con `hcitool lp MAC RSWITCH`; con pilas buenas no hace falta (probado con 28 s de silencio).

**Batería**: `5E` contesta el voltaje de las tres pilas en décimas (`28` = 40 = 4,0 V, `1A` = 2,6 V). El aviso `A1` trae el mismo dato, y solo
llega cuando está baja. Umbrales (`00401`) 📖: 3,6 V, 3,3 V y **3,0 V, donde se apaga**. Coincide con las caídas a 2,6 V.

## Sesión

iAP1 de Apple. Trama: `[FF] 55 | largo | lingo | comando | id de transacción (2) | datos | checksum`; el checksum hace
que la suma desde `largo` dé 0 módulo 256. El Gear4 omite el `FF` inicial. Habla primero, apenas se abre el canal:

| Paso | Gear4 manda (lingo 0) | Se le responde |
|---|---|---|
| 1 | `38` StartIDPS | `02` ACK, estado 0 |
| 2 | `39` SetFIDTokenValues (identificación) | `3A` con acuse de cada token |
| 3 | `3B` EndIDPS, estado 0 | `3C` IDPSStatus 0 |
| 4 | `15` certificado de accesorio, 8 secciones, tras pedirlo con `14` | `02` ACK por sección; `16` estado 0 al final |
| 5 | `18` firma (128 bytes), 0,36 s después del reto `17` (20 bytes + `01`) | `19` estado 0 |
| 6 | `41` estado 0, tras `3F` (sesión 1, protocolo 1) | nada: la sesión queda abierta |
| 7 | `42` datos de la sesión | `02` ACK; lo nuestro va por `43`, y él lo acusa con `41` |

⚠ **La autenticación no se puede saltar.** Sin el `19` no llega a su estado `0x74`: acepta abrir la sesión, pero no contesta datos.
No hace falta validar el certificado ni la firma, solo aceptarlos. **`16`, `17` y `19` repiten el id de transacción del `14`**; con uno
nuevo los descarta en silencio (filtro en `0671c`).

Identificación recibida: nombre `UnityRemote`, fabricante `Gear4`, modelo `PG467`, firmware `0.25.0`
(`00.19.00` hex), hardware `1.3.1`, protocolo de app **`com.gear4.unityremote`** (índice 1), prefijo de app
`BE8VB59LH6`, número de serie (omitido).

## Mensajes y comandos de Gear4

**Verificado contra el aparato (2026-12-25): la trama, su XOR, la respuesta, `01`, `02`, `07`, `5D`, `5E`, las lecturas de ajustes y los avisos `A0` y `A1`**, dentro de la sesión iAP
`com.gear4.unityremote`. ⚠ **Todo lo demás sale de leer `vm.app` (firmware 0.25.0) y está sin probar.** Direcciones: palabras dentro
del código, las de `exploracion/xapdis.py`.

Trama en los dos sentidos: `AA 55 | LEN | CMD | datos | XOR`. `LEN` cuenta CMD + datos + XOR (total - 3). El XOR cubre desde `LEN`
hasta el último dato, sin `AA 55` (`01225`). Despachador: `01235`, tabla en la constante `0x74EE`.

Respuesta: `AA 55 | LEN | 20 | CMD | estado | datos | XOR` (`013b8`).

Estados: 0 bien · 1 comando desconocido · 2 parámetro inválido · 3 largo inválido · 4 cabecera mala · 5 XOR malo · 6 «recibido, en
curso»: llega a los 250 ms si el chip IR no ha contestado; el resultado final viene en otra respuesta · 8 tiempo agotado (los dos, verificados) · 7 ocupado · 9 índice fuera de rango · A no pudo
guardar · B dato ausente · C sin memoria · D (solo con `06`).

| CMD | Datos | Qué hace | Tipo |
|---|---|---|---|
| 01 | trama del chip IR | la pasa tal cual al chip IR, espera hasta 6,2 s | IR, **verificado** |
| 02 | trama del chip IR | igual, espera hasta 31,5 s: el de aprender | IR, **verificado** |
| 03 | tiempo en ms (2, < 31.500) + trama | igual, con esa espera; al cumplirse le manda el `00` al chip (`0178b`): ✅ con la orden `01` en modo `00` y 100 ms: un toque de una sola señal (2026-12-26). `04` no la detiene | IR, **verificado** |
| 04 | nada | cancela lo pedido con `02`: le manda el `00` al chip. Es la única que se acepta con el chip ocupado (`01270`). No contesta ella: contesta la `02`, en 0,1 s, con estado del chip `06` (tiempo agotado) ✅ | IR |
| 05 | nada | ⚠ **apaga el Gear4** y borra el horario (`012b8`) 📖: solo vuelve con el botón. Antes decía aquí que reiniciaba el chip: era falso | **no usar** |
| 06 | 1 byte | solo contesta estado D | ? |
| 07 | nada | **descanso**: cuelga y queda disponible 10 min sin llamar | **verificado** |
| 50 | nada | **vuelve a valores de fábrica** y cambia de estado | **no usar** |
| 51 / 52 | 2 bytes | guarda / lee los segundos en modo de emparejar (`01 2C` = 300) | config; `52` **verificado** |
| 53 / 54 | 2 bytes | guarda / lee los segundos disponible antes de apagarse si no estaba reconectando (`00 1E` = 30) | config; `54` **verificado** |
| 55 / 56 | 2 bytes | guarda / lee el autoapagado sin conexión, en segundos. ⚠ Solo actúa en el estado 5; con el último byte de `5F` en 1, que venza ahí depende del instante 📖 (`exploracion/firmware-inspeccion.md`); con 180 s y 280 s sin conexión no se apagó, ni con 64800 s y 25 min ✅  (`1C 20` = 7200, de fábrica). Multiplica por 1000 sin signo (`015b9`): el máximo es `FF FF`, 18 h 12 min, y `0` sería apagarse enseguida 📖 | config; **los dos verificados** (guarda y se relee; el efecto no se ha visto) |
| 57 / 58 / 59 | índice + 2 / índice / nada | guarda / lee uno / lee los 16 valores libres, de 2 bytes. `57 0F 12 34` cambió solo ese y se devolvió a cero ✅ | config |
| 5A / 5B | largo + texto / nada | guarda / lee el nombre Bluetooth | config |
| 5C | nada | lee 2 bytes de la clave persistente `0x25A` | lectura |
| **5D** | nada | **versiones**: firmware (`00 19 00` = 0.25.0), hardware (`01 03 01` = 1.3.1), 8 bytes del chip IR | lectura, **verificado** |
| 5E | nada | **voltaje de las pilas**, en décimas de voltio | lectura, **verificado** |
| 5F / 60 | 5 bytes | guarda / lee el ciclo de reconexión: pausa máxima, umbral, paso, paso tras el umbral, y si queda disponible entre intentos (`28 12 01 02 01`) | config; **los dos verificados** (guarda y se relee) |
| 61 / 62 | activo, hora, minuto, 2 horas más | guarda / lee el horario de encendido y apagado («Auto-Connect Time» del manual): hora actual y horas de inicio y fin. Apagado en esta unidad | config; **los dos verificados** (guarda y se relee; el efecto no se ha visto) |
| 63 / 64 | 0 o 1 | guarda / lee si al perder la conexión reintenta sin pausas (`006e3`). ⚠ **Déjalo en 0**: con 1 no volvió a conectarse con el ESP32 ✅ | config; **los dos verificados** |
| 7A | nada | lee la clave `0x1BE`, hasta 10 palabras. Según `csr.h` de BlueZ es la velocidad del UART (baud = valor / 0,004096), no el número de serie. `vm.app` no fija la velocidad en ningún sitio | **no usar**: sin respuesta y el Gear4 cortó la conexión (una prueba) |

Avisos espontáneos, misma trama: `A0` versiones (al abrir la sesión, mismos datos que `5D`), `A1` la batería, si está baja, `A2` motivo de la despedida (no visto; el puente lo publica como `ultimo_corte` y `gear4_ctl.py` lo muestra) 📖 `01604`: `01` batería baja, `02` apagado, `03` descanso.

Los 8 bytes del chip IR son **dos versiones de 4 caracteres** (`017bf` las copia por separado de la respuesta a la orden `0B`); en esta
unidad las dos valen lo mismo. No es un número de serie.

### Chip IR

El chip de radio le habla por UART y no interpreta el IR. Antes de cada orden manda un `00` (despertar). Hay dos familias de trama, y **no se
detecta cuál es: la elige el tercer número de la versión de hardware** (`00b16` lo lee de la configuración, `0181e` decide):

| Hardware | Trama | Pedir versión |
|---|---|---|
| x.x.**1** (esta unidad, 1.3.1) | `UIB1` (`55 49 42 31`), largo de 1 byte, orden, datos | `55 49 42 31 01 0B` |
| x.x.**2** | `BC AC 0D`, largo de 2 bytes, orden, datos | `BC AC 0D 00 01 0B` |

Los comandos Gear4 `01`/`02`/`03` llevan **la trama del chip completa, con cabecera** (`016da`), y la respuesta del chip llega cruda, desde su
byte de largo, dentro de la respuesta `20` (`000d2`):

    → AA 55 0E 01 | 55 49 42 31 07 | 01 00 00 08 80 00 00 | EE     emitir T0000, tecla 08
    ← AA 55 04 20 01 06 23                                          recibido, en curso
    ← AA 55 06 20 01 00 | 01 00 | 26                                el chip: largo 1, estado 0

**Órdenes, estados, teclas y formato de las capturas: `chip-uei.md`.** Es el protocolo de UEI, común a otros aparatos.

- **Aprender va por `02`** (espera hasta 31,5 s); por `01` se agota a los 6 s. Lo demás, por `01`.
- Una emisión continua no contesta: a los 6 s el Gear4 avisa estado `8`, y la orden siguiente la detiene.
- Recién abierta la sesión el chip no contesta: hay que esperar unos 4 s (visto una vez sin respuesta).
- Mientras espera, el Gear4 contesta `7` (ocupado) a otra orden para el chip.

`vm.app` trae tres tramas más, de la familia `BC AC 0D`: `00 02 | 0A 00` (la manda por un evento interno), y `00 07 | 01 01 73 0B 00 00 00` y
`00 07 | 01 01 73 0E 80 00 00`, en ramas sin uso: emitir las teclas 3 y 6 del equipo `T0371`, que en esta unidad no existe.

## USB

`22a2:0002`: adaptador Bluetooth HCI estándar (interfaces 0 y 1, `btusb`) más DFU (interfaz 2). El descriptor DFU
declara lectura y escritura, transferencia de 1023 bytes. La lectura funciona; la escritura no se ha probado. En modo DFU queda una
sola interfaz con el mismo `22a2:0002` y protocolo 0, y `dfu-util` 0.11 no la reconoce: se usa `exploracion/dfu_leer.py`.

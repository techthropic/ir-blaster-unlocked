# Plan para las órdenes que escriben

Preparado el 2026-12-25, durante el barrido. **Probadas y devueltas: `55`** (ensayo con 7200 y luego 14400 y 64800, releídos), `57`, `5A`, `5F`, `61` y `63`. Las del chip que escriben no se han mandado. Cada orden pide permiso del dueño, una a la vez.
Límites 📖 leídos en `vm.app` (firmware 0.25.0) con `xapver.py`; la dirección va entre paréntesis.

**No hay documentación pública de estas órdenes**: ni del Gear4 ni del chip de UEI por serie (fuentes al final). Lo que sigue sale del firmware y
de la app QuickSet, así que el aparato es quien confirma.

## Método, igual para todas

1. Leer y guardar el valor de hoy. 2. **Ensayo: escribir ese mismo valor** (el firmware lo compara y, si es igual, no toca la memoria en `51`, `53`,
`55` y `5F`). 3. Escribir uno distinto y seguro. 4. Volver a leer. 5. Ver el efecto por otro canal. 6. Restaurar y leer.

## Ajustes del Gear4, de menor a mayor riesgo

| Orden | Valor de hoy | Qué acepta el firmware 📖 | Prueba propuesta | Cuidado |
|---|---|---|---|---|
| `57` valor libre | 0 a 13 con algo, 14 y 15 en cero | índice 0 a 15 y 2 bytes (`00eb9`) | escribir en uno que esté en cero y devolverlo | leer los 16 antes: no se sabe quién los usa |
| `55` autoapagado | `1C 20` = 7200 s | **cualquier valor, sin revisar rango** (`00def`) | 4 h (`38 40`) | nunca `0` ni valores cortos: se apagaría enseguida, y apagado solo despierta con el botón. Tope 18 h 12 min; no hay «nunca» |
| `5F` reconexión | `28 12 01 02 01` | máximo ≥ umbral y ≥ paso, o máximo 0; último byte 0 o 1 (`00f7a`) | ✅ máximo de 40 a 41 y de vuelta (`prueba/probar_ritmo.py`); que cambie las pausas de verdad, sin medir | dejar el último en `1`: es el que lo deja disponible entre intentos |
| `63` reintentar sin pausas | `0` | 0 o 1 (`010e8`) | 1, cortar el enlace y medir | ⚠ **No activarlo.** Con 1 no se reconectó en 6 min: el Gear4 y el ESP32 se llaman a la vez, el enlace de radio abre y el canal se cierra (motivo 19), y la placa se reinicia por enlace fantasma. Apagar y encender con el botón no bastó. Se recuperó reiniciando la placa en silencio (`descansar`), dejando que él abriera el radio, y llamándolo un minuto y medio después: entró al tercer intento (`prueba/volver_a_cero.py` y `conectar`). La placa ya solo acepta `63 00` |
| `5A` nombre | `UnityRemote` | largo + texto, 1 a 31 letras; con 32 o más el nombre queda vacío; largo 0 borra el propio y vuelve al de fábrica (`0112c`, `01a6a`) | un nombre corto y luego largo 0 | ✅ `Gear4 Prueba` puesto, conservado tras reconectar, y `5A 00` devolvió `UnityRemote` (`prueba/probar_nombre.py`). El ESP32 llama por dirección, no por nombre |
| `61` horario | apagado | horas 0 a 23, minuto 0 a 59, inicio distinto de fin **aunque se mande apagado** (`0102b`) | **no con el botón: apagarlo así, o con la orden `05`, desactiva el horario.** Autoapagado de 60 s y ESP32 apagado: primero sin horario (debe quedar mudo), luego con una hora dentro del horario (`01 14 1E 14 15`; debe volver a los 30 s). Quitar con `00 00 00 00 01` | no se ve que lo guarde en memoria permanente: se perdería al cambiar pilas ❓. Lleva la cuenta con un reloj de 1 h |
| `51`, `53` | `01 2C`, `00 1E` | cualquiera, sin revisar (`00d6b`, `00dad`) | solo el ensayo con el mismo valor | sin utilidad para nosotros |

Quedan fuera: `50` (de fábrica: borra los emparejamientos) y `7A`.

## Órdenes del chip infrarrojo

| Orden | Forma 📖 (`com.uei.driver.x`) | Riesgo |
|---|---|---|
| `05` aprender en una memoria | 2 bytes de memoria; la app espera 5 s | ocupa memoria y puede pisar otra |
| `10` con memoria y sin datos | emite lo guardado | ninguno: sirve para verificar `05` |
| `06` borrar una memoria | 2 bytes | borra solo esa, según el nombre ❓ |
| `22` cargar equipo | equipo (2) + datos; si contesta «ya cargado» la app lo da por bueno, y con «sin memoria» borra 3 equipos poco usados y repite | hay que tener datos válidos |
| `0C` borrar equipo | equipo (2) | no se ha visto si toca los de fábrica: **solo uno que hayamos cargado** |
| `09` borrado general | `01` todo · `02` lo aprendido · `03` lo cargado y lo aprendido | ⚠ no se sabe si `01` alcanza la biblioteca de fábrica, y no hay copia. **Recomendación: no probar `01`** |

**Detenido el 2026-12-25**: `10` con memoria y sin datos contesta «formato inválido» en las siete memorias probadas, así que no se puede saber cuál está libre ni verificar
lo que haga `05`. Escribir así sería a ciegas: `05`, `06`, `09`, `0C` y `22` quedan leídas y sin probar.

Orden que se había propuesto: `05` en una memoria alta → `10` la emite → `06` la borra → `10` debe fallar. Esa cadena se prueba sin nada de terceros. Antes,
**emitir cada memoria** para saber cuáles están ocupadas, si es que el chip las distingue.

### `22`: de dónde sacar los datos

- `S2097.bin` de la app QuickSet y su colección van cifrados y son de UEI. No se usan ni se descifran.
- Los controles One For All guardan sus equipos en un formato que la comunidad JP1 documenta: tipo y bits altos del número · resto del número ·
  protocolo · tabla de dígitos · 4 bytes de grupos de teclas · datos fijos (0 a 4) · un código por tecla. **Que este chip acepte ese formato es una
  hipótesis**; la rechaza el estado `7` («formato inválido»).
- No hace falta para usar el Gear4: aprender y construir capturas ya cubre cualquier equipo.

## Televisores Samsung

`T0812` y `T2051` traen las teclas `02` (encender) y `03` (apagar), y `49` a `4C` (HDMI 1 a 4). ✅ Con `T0812`, los dos televisores obedecen
`02` (fija: repetida, siguen encendidos), `03`, `49`, `4A` y `4B`; `4C` no hace nada (2026-12-25). Si en otro modelo no sirven, estos códigos
coinciden en las páginas citadas y se construyen con `ir_uei.py --samsung`:

| | | | |
|---|---|---|---|
| Encender `E0E09966` | Apagar `E0E019E6` | Alternar `E0E040BF` | Fuente `E0E0807F` |
| HDMI 1 `E0E09768` | HDMI 2 `E0E07D82` | HDMI 3 `E0E043BC` | HDMI 4 `E0E0A35C` |

La entrada «TV» no se usa: dos páginas dan códigos distintos. Ninguna habla de los Tizen recientes.

## Enlace fantasma del ESP32

Confirmado en el código: `l2c_link_hci_conn_comp` (`l2c_link.c`), si llega un segundo aviso de conexión con éxito y el enlace no estaba «conectando»,
anota `conn_comp in bad state` y vuelve **sin guardar el identificador**. Nadie puede cerrar ese enlace después. Está igual en 5.5.6 (la nuestra),
5.5.1 y `master`. No se halló un reporte del caso en Bluetooth clásico; los parecidos son de BLE y siguen abiertos
([PR 19576](https://github.com/espressif/esp-idf/pull/19576), [issue 19764](https://github.com/espressif/esp-idf/issues/19764)). Arreglo posible: cortar
de verdad, por HCI, el identificador que sobra. Mientras tanto se queda el reinicio.

## Fuentes

- JP1: [What and Why](https://hifi-remote.com/files/help/The%20WHAT%20and%20WHY%20of%20JP1.htm) (sección 5.5, formato), [manual de RemoteMaster](https://hifi-remote.com/wiki/index.php/Remote_Master_Manual).
- Samsung: [Tasmota](https://tasmota.github.io/docs/Codes-for-IR-Remotes/), [foro de Arduino](https://forum.arduino.cc/t/samsung-and-lg-tv-ir-codes/1145086),
  [foro de HA](https://community.home-assistant.io/t/ir-remote-transmitter-discrete-codes-for-samsung-lcd-on-off/215925), [EthernetIRSender](https://github.com/aiolos/EthernetIRSender/blob/master/samsung%20tv.txt).
- Chip de UEI en celulares, sin órdenes: [android-ir-blaster, issue 6](https://github.com/iodn/android-ir-blaster/issues/6),
  [QuickSetSDKProofOfConcept](https://github.com/johnzweng/QuickSetSDKProofOfConcept). Los hilos de XDA contestan 403; se podrían leer con Chrome.

## Pistas del firmware (2026-12-25, leídas; sin probar salvo donde se diga)

Tablas de saltos: las constantes empiezan en `0x7400` y cada salto es relativo a la instrucción que sigue al `brxl`.

- **Qué lo apaga: sin explicar.** Leí que en el estado 4 un plazo de `53` (30 s) lo apagaría cuando la pausa entre llamadas lo superara, entre 8 y 20 min.
  **Refutado** ✅: con el ESP32 apagado 25 min (y antes 11 y 4,7) siguió encendido y se reconectó en 20 a 40 s. No hay motivo para tocar `53`. No se ha probado una
  ausencia de horas.
- **Cancelar un aprendizaje**: `04` ✅ (2 de 2, en 0,1 s; el chip sigue bien). Con `03` y un plazo corto, sin probar: ya no hace falta.
- **Horario**: `61` se borra al apagar con el botón (`01996`), con la orden `05` (`012c1`) y al arrancar (`014a5`). `07` no lo toca.
- **Botón** (tabla `0x7459`): soltarlo tras 0,1 s enciende o apaga; a los 5 s, emparejar; a los **20 s** borra los emparejamientos (`003f0`), y solo si estaba apagado (`019bb`). El
  manual dice 15 s: se respeta el menor.
- **Valores libres (`57`)** ✅ escribe y se lee de vuelta (`prueba/probar_libre.py`): el firmware solo los guarda y los devuelve, no los usa. Los 14 ocupados tienen la misma forma: segundo byte de `80` a `83`, primero `00`, `01` o `11`.
  ❓ Podría ser el estado de 14 equipos (encendido, silencio) que recordaba la app.
- **Descanso (`07`)**: 600 s, en una clave aparte (`0x40a`, clave 9) que ninguna orden cambia. Los 20 s tras cada intento están en `0x409` (clave 8), igual.
- **`0A 00`** y las teclas de `T0371` solo existen para el hardware x.x.2.
- **Órdenes del chip**: el Gear4 no revisa ni filtra lo que va al chip. De `05`, `06`, `09`, `0C` y `22` no hay ninguna pista aquí: decide el chip.

## Segunda lectura del firmware (2026-12-25, agente independiente)

**Comprobado después en el código:**

- **`05` apaga el aparato.** Ver `protocolo.md`.
- **El chip infrarrojo se apaga solo tras 20 s sin uso** (`01814` arma 20.000 ms, `00247` → `018b2`). ❓ Si lo aprendido vive en su RAM, se pierde ahí. Las siete memorias que
  dieron «formato inválido» se consultaron sin haber aprendido nada antes, así que esa prueba no descarta que las memorias existan.
- **Autoapagado (`55`)**: al vencer (`0195d`) borra la marca del ciclo y solo apaga si está en el estado 5; si no, no vuelve a intentarlo por su cuenta. La cuenta empieza en el
  primer intento de llamada (`015a3`). Explica que con 180 s no se apagara: la pausa aún era corta. Con 18 h, si se apaga o se queda disponible depende del instante ❓.
- **`63` en 1**: rellama sin pausa durante 5 min (`015bf`); después, un fallo lo lleva a «disponible» y no a otra pausa (`006f9`). Solo acepta llamadas en los estados 3 y 4
  (`0069c`), por eso cerraba el canal mientras él llamaba.
- **`7A`** lee la velocidad del UART y declara un byte más de los que reservó (`011f3`). ❓ Eso explicaría el corte. No se repite.
- **UART del chip a 19200 baudios**: el volcado trae `0x01BE` = `0x004F` (`0x98406`), 79 / 0,004096 ≈ 19287. ❓ Falta medirlo.
- **`50`** borra emparejamientos, valores libres y `51`/`53`/`55` (`011cb`); no toca `5F`, el nombre ni `63`.

**Dicho por el agente, sin comprobar:** no hay modos de prueba ni órdenes fuera de `01`-`07`, `50`-`64` y `7A`; `07` con un solo equipo emparejado lo deja sin escucha 10 min
(`01558`); la emisión continua se cortaría sola a los 6,2 s; una respuesta del chip de más de 248 bytes desborda el largo; solo hay iAP, sin SPP ni HID; el volcado no trae
dirección Bluetooth ni número de serie. Autoapagado predecible: `5F` terminado en 0.

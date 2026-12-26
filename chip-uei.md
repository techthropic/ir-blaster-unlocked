# Chip infrarrojo de UEI (Universal Electronics) — protocolo serie

Español · **[English](uei-ir-chip.md)**

El chip IR del Gear4 UnityRemote habla el protocolo «QuickSet» de UEI. Escrito aparte porque sirve para otros aparatos con chips de la misma casa.
Verificado el 2026-12-25 en un PG467 (hardware 1.3.1), a través de su Bluetooth: el UART no se ha tocado directamente.

**Qué tan seguro es cada dato.** ✅ probado en el aparato · 📖 leído en código ajeno (fuentes abajo), sin probar aquí · ❓ deducción.

## Trama

`cabecera | largo | orden | datos`, sin suma de control. El largo cuenta orden + datos. Antes de cada orden va un `00` que despierta al chip y
también detiene una emisión continua (el firmware del Gear4 lo manda solo).

| Cabecera | Largo | Dónde |
|---|---|---|
| `55 49 42 31` (`UIB1`) | 1 byte | ✅ Gear4 con hardware x.x.1 |
| `BC AC 0D` | 2 bytes | 📖 Gear4 con hardware x.x.2 (`vm.app`) |
| `40 41 42 43` | 2 bytes | 📖 app QuickSet por puerto serie; Sony Xperia Tablet Z (la cabecera se manda aparte, con pausa) |
| `4A 53 50 56` | 2 bytes | 📖 app QuickSet, tercer intento al pedir la versión |
| `4D 69 6E 69` (`Mini`) | 2 bytes | 📖 app QuickSet, valor inicial |

UART a 19200 baudios en la app y en la Tablet Z 📖; en el Gear4 no se ha medido. La app espera 20 ms después del `00`.

Respuesta: `largo (1) | estado | datos`. El largo cuenta estado + datos.

## Órdenes

| Orden | Datos | Qué hace | |
|---|---|---|---|
| `01` | equipo (2), tecla, modo, `00 00` | emitir una tecla. Modo `80`: un disparo de varias tramas (un televisor sube 3 puntos de volumen), contesta al terminar. Modo `00`: emite sin parar hasta un `00`, y ahí contesta estado `0` | ✅ |
| `02` | equipo (2) | lista las teclas del equipo, 1 byte cada una | ✅ |
| `03` | equipo (2) | devuelve 2 bytes de sentido desconocido: `03 2C` con `0000`; `03 2A` con `0001` y `0173`, que no existen | ✅ ❓ |
| `04` | equipo (2) | devuelve 2 bytes de sentido desconocido | 📖 |
| `05` | memoria (2) | aprender en una memoria del chip. **Escribe**. Sin probar: no hay cómo saber antes qué memoria está libre (abajo) | 📖 ❓ |
| `06` | memoria (2) | ⚠ borra una memoria aprendida | 📖 ❓ |
| `09` | `01` / `02` / `03` | ⚠ **borra** todo / lo aprendido / lo cargado y lo aprendido | 📖 |
| `0A` | 1 byte | devuelve 2 bytes de sentido desconocido | 📖 |
| `0B` | ninguno | versión: dos textos de 4 caracteres | ✅ |
| `0C` | equipo (2) | ⚠ borra un equipo cargado | 📖 |
| `10` | memoria (2), modo, datos | emitir los datos de una captura (abajo) | ✅ |
| `11` | ninguno | lista los equipos cargados con `22` (no los de fábrica): cantidad y 2 bytes por equipo | ✅ (vacía) |
| `12` | memoria (2) | aprender y devolver los datos: espera a que se presione un control | ✅ |
| `22` | equipo (2), datos | cargar los códigos de un equipo. **Escribe** | 📖 |

La app no usa `03`, `04`, `05`, `06`, `0A`, `10` ni `12`: están en la clase pero nadie las llama, así que sus nombres salen de la forma y de
`lib_sony_ir`. **`12` se tomó primero por una lectura y no lo es.** No se sabe si además escribe la memoria que se le nombra.

**Emitir una memoria no funciona en el Gear4** ✅ (2026-12-25): `10 | memoria | 80`, la forma de la app sin datos, contesta estado `7` (formato inválido) en `0001`, que es
la que se nombra al aprender, y en `0000`, `0002`, `0003`, `0010`, `0020` y `00FF`. No distingue vacías de ocupadas. ❓ El Gear4 le corta la corriente al chip
tras 20 s sin uso, así que se repitió 1 s después de aprender «silencio» con `12 00 01` (captura correcta, `E0E0F00F`):
otra vez `7`, y a los 5 s también. ❓ `12` devuelve los datos y no los deja disponibles en esa memoria; no se descarta que `10` necesite otra forma.

Estado, 4 bits bajos 📖 (✅ `0` y `1`): `0` bien · `1` equipo inválido · `2` tipo inválido · `3` tecla inválida · `4` FDRA inválido · `5` sin memoria ·
`6` tiempo agotado al aprender · `7` formato inválido · `8` ya estaba cargado · `9` voltaje bajo · `A` memoria de aprendizaje inválida.
El bit `80` significa «bloqueado».

## Equipos y teclas

Equipo = 4 bits de tipo + 12 de número en hexadecimal: `0173` es `T0371`. 📖

| Tipo | Letra | Tipo | Letra |
|---|---|---|---|
| `0` | T, TV | `6` | Y, DVD |
| `1` | C, cable o IPTV | `7` | R y M, audio |
| `2` | N, accesorio de video | `8` | A, amplificador |
| `3` | S, satélite | `9` | D, CD |
| `4` | V, VCR | `A` | H, control del hogar |

Las letras A y D se corrigieron al cruzar con listas públicas: 24 de los 28 equipos `D` son reproductores de CD (`marcas.md`). La app QuickSet las nombra distinto.

Los números desde 4096 restan 4096 y usan otro tipo: `B` TV, `C` cable, `D` accesorio, `E` satélite, `5` DVD, `F` audio y CD.

## Dónde están los códigos

✅ **El chip trae una biblioteca de fábrica.** Con `02` contestan, entre los televisores 0 a 255: `T0000`, `T0150`, `T0156`, `T0171`, `T0178` y `T0250`, cada
uno con sus teclas. **`11` no la muestra**: solo lista lo cargado después con `22`. La lista completa la saca `exploracion/barrer_equipos.py` y queda en
`equipos-de-fabrica.tsv`: ✅ 660 equipos, preguntados los 65.536 números (2026-12-26). Este chip no tiene los tipos `B` a `F`: a sus 20.480
números el chip contesta `2`, «tipo inválido». El `5` existe, pero vacío.

Los números son los de los controles universales de UEI (One For All), que la comunidad JP1 documenta: `T0000` es Sony
([tabla](https://hifi-remote.com/sony/Sony_efctable.htm)) y `T0250`, Panasonic
([ejemplo](https://hifi-remote.com/wiki/index.php/The_WHAT_and_WHY_of_JP1)). El nombre de la marca no está en el chip: sale de cruzar
el número con listas públicas (`marcas.md`, `marcas.tsv`).

✅ **Samsung: `T0812` (`032C`) y `T2051` (`0803`)**, volumen + y −, obedecidos por los dos televisores de la casa (2026-12-25, emitidos desde el ESP32).
`E0E09E61` abre el menú de inicio (construido, 2026-12-25).

Hay tres lugares, y así se reparten:

| Dónde | Qué guarda | Cómo se usa |
|---|---|---|
| Chip, de fábrica | códigos de los equipos más comunes ❓ | `01` con el número y la tecla. Nada que subir |
| Chip, cargados | equipos que no vienen de fábrica | `22` los sube **una vez** y quedan; `11` los lista; `0C` los borra |
| Teléfono (e internet) | el mapa marca → números, y los datos de los equipos que hay que subir | la app elige y sube |

En la app QuickSet 📖: al usar un equipo consulta `11`; si no está, saca sus datos de la colección (`QSgetCodesetBinary`) y los manda con `22`. Si el chip
contesta «sin memoria», borra los que no se usan y repite; si contesta «ya cargado», sigue. La colección va dentro de la app en varios archivos, y
además puede consultar un servidor de UEI (`QSonline…`).

❓ La app de Gear4 haría lo mismo: The Register y TidBITS hablan de una base de cientos de marcas dentro de la app, y el equipo de los ejemplos del
firmware (`T0371`) no viene en el chip. No se pudo comprobar sin la app.

**Los datos que se suben van cifrados, o eso parece**: `S2097.bin`, el único equipo suelto de la app QuickSet (satélite 2097, 196 bytes), es
indistinguible de datos al azar, igual que la colección. Su aviso de licencia prohíbe redistribuirla. **No hace falta tocarla**: para un equipo que no
esté en el chip basta aprender sus teclas o construirlas desde bases abiertas (abajo).

Nombres de tecla según la app 📖 (los que tiene `T0000`; la lista completa, hasta `F4`, está en `com.uei.control.core.ao`):

| | |
|---|---|
| Encendido | `01` Power · `02` On · `03` Off |
| Canal y volumen | `04` Canal + · `05` Canal − · `06` Volumen + · `07` Volumen − · `08` Silencio · `15` Último canal |
| Números | `09` a `11` = 1 a 9 · `12` = 0 · `13` Enter · `14` +100 |
| Entradas | `16` Entrada · `17` Externa · `3E` a `47` Entrada 1 a 10 · `49` a `4C` HDMI 1 a 4 |
| Menús | `21` Menú · `23` Guía · `24` Salir · `25` Atrás · `26` a `29` arriba, abajo, izquierda, derecha · `2A` OK · `2B` Página + · `2C` Página − · `2E` Info |
| Imagen y sonido | `2F` Formato · `30` SAP · `31` Surround · `35` a `3D` PIP |

## Datos de una captura

Lo que devuelve `12`, después del largo de la respuesta. ✅ con un control Samsung; las unidades se dedujeron de sus tiempos conocidos.

| Bytes | Qué es |
|---|---|
| 1 | estado |
| 2 | `00 01` (¿la memoria pedida?) |
| 1 | largo de lo que sigue |
| 2 | periodo de la portadora, en 1/8 µs |
| 1 | cantidad de pares |
| 4 × pares | marca (2) y espacio (2), en unidades de 2 µs |
| 1 | cantidad de índices |
| resto | índices de 4 bits: el orden en que se emiten los pares |

**Para emitirla**: orden `10`, datos `00 01 | 90 |` y la captura sin su byte de estado. ✅ El televisor obedeció las tres veces.
`lib_sony_ir` usa modo `10` y manda un `00` después.

Ejemplo, silencio de Samsung (`E0E0F00F`, 38,1 kHz, cabecera 4514/4528 µs, bits de 576/1684 y 576/552 µs):

    00 00 01 39 00 d2 08
    00 90 ff 6f  01 20 5f a3  08 d1 08 d8  01 20 03 4a  00 90 01 e8  01 20 01 14  00 90 01 5b  00 90 00 d0
    2a 23 33 55 55 53 33 55 55 53 33 35 55 55 55 53 33 31 47 60 47 60

`exploracion/ir_uei.py` la decodifica. **También construye tramas sin tener el control** (`ir_uei.py --samsung E0E0E01F SALIDA.hex`). ✅ El
televisor obedeció volumen + y − construidos así (2026-12-25). Bases abiertas de donde sacar códigos: Flipper-IRDB, `irdb` de probonopd y LIRC.

## Aparatos y apps hermanas

| Qué | Relación | Dónde |
|---|---|---|
| **UEI QuickSet Services SDK** 1.2.41 (2016-11-16), `com.uei.quicksetsdk` | app de la propia UEI, de donde sale la tabla de órdenes | APKPure. SHA-256 `a54cebaf1a34c3f7799a648529879aecf89e7397a16625626783b08c3386a236`, certificado `CN=DPG, O=Universal Electronics Inc.` |
| Variantes del QuickSet en celulares LG y LeEco (`com.uei.quicksetsdk.letv`) | sin descargar. Según XDA, en los LG incluye el control del chip | hilo de XDA 2860631 |
| **`lib_sony_ir`** (Shane Francis, 2013, LGPL 3) | biblioteca en C para la Xperia Tablet Z, `/dev/ttyHSL2`. Su README dice que el chip es de UEI. De ahí sale el uso de `12` y `10` | `github.com/BuzzBumbleBee/lib_sony_ir` |
| **`SonyOpenIR`** | app de Android sobre esa biblioteca, rama `cm-10.1`, commit `dc81ca7` | `github.com/BuzzBumbleBee/android_packages_apps_SonyOpenIR` |
| Hilo de la Tablet Z en XDA | contexto del proyecto; no trae órdenes | hilo 2334396 |

Diferencia sin resolver: `lib_sony_ir` llama `11` a la versión, y en el Gear4 y la app es `0B` (`11` lista equipos).

### Dónde mirar dentro de la app QuickSet

El código está ofuscado, pero los mensajes de registro no.

| Clase | Qué tiene |
|---|---|
| `com.uei.driver.x` | controlador serie: tramas, órdenes, estados |
| `com.uei.driver.SerialDataComm` | puerto serie, 19200 por defecto |
| `com.uei.driver.k`, `l` y `com.uei.protocol.*` | familia más nueva (Bluetooth LE y otras): largo de 2 bytes, orden, datos y XOR; órdenes desde `50` y `80`. No es la del Gear4 |
| `com.uei.protocol.q` | chips que conoce: MAXQ610, 612, 613, 61C, 61H y 622, HCS08RC16/32/60 y otros. ❓ El del Gear4 puede ser uno |
| `com.uei.control.core.p` | codificación del equipo |
| `com.uei.control.core.ao` | nombres de las teclas |
| `com.uei.quickset.QSNativeLib` | biblioteca nativa: `QSgetCodesetBinary` devuelve los datos de un equipo, que serían los que carga `22` |
| `assets/qs_dac*`, `p5_dac*`, `dac8` | la colección de códigos, cifrada; la cabecera de `dac8` dice «UEI_Core_WW_database» (los `.mp3` no son audio) |

La app y sus códigos son de UEI: se enlazan, no se redistribuyen.

## Sin resolver

Las preguntas viven en `preguntas-abiertas.md`.

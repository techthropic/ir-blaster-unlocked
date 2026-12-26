> **Qué es esto.** Informe de un agente (Claude Fable, 2026-12-25) que leyó una copia del firmware, sin tocar el aparato. Se conserva casi como lo entregó, porque sirve de mapa.
> **No todo está comprobado**: lo revisado después contra el código está en `plan-escrituras.md`, «Segunda lectura del firmware». El aparato en vivo manda sobre lo que diga aquí.
> Las correcciones a otros documentos que propone la tabla ya se aplicaron en parte; ante una diferencia, vale `protocolo.md`.

# Inspección estática del firmware del Gear4 PG467 (`vm.app` 0.25.0 y volcado DFU)

Solo lectura: no toqué el aparato ni el repo. Scripts: `xapfunciones.py` desensambla por función y resuelve las tablas de saltos; `xapvariables.py` da referencias cruzadas de variables.

Marcas: **[C]** se ve en el código · **[D]** deducción · **[?]** no se sabe. Direcciones en palabras de `vm.app`, como `xapver.py`.

## Lo que cambia algo

1. **La orden `05` apaga el Gear4; no «reinicia la comunicación con el chip».** [C] `012b8`: apaga el chip, desactiva el horario (`012c1`) y llama a `0bdd(3)`, que da 3 destellos, pasa al estado 9, cuelga y termina en el estado 2. Después solo vuelve con el botón. `protocolo.md` la presenta como inofensiva.
2. **El autoapagado (`55`) sí actúa, pero con `5F` terminado en 1 su resultado depende del instante en que vence.** Esto explica las tres pruebas en que no se apagó (detalle en la pregunta 2).
3. **`63`=1 no es solo «sin pausas»: tras 5 min de llamadas seguidas, o tras un solo intento fallido si el corte fue limpio, queda 30 s disponible y se apaga.** Mientras llama rechaza las llamadas entrantes. [C] `006e3`-`006fd`, `00750`, `015b0`.
4. **El chip IR se apaga o se reinicia por la línea PIO 10 tras 20 s sin uso y tras cada tiempo agotado.** [C] `0181a`, `00247`, `018b2`, `00136`. Lo que el chip guarde solo en RAM no sobrevive 20 s.
5. **`7A` lee la velocidad del UART y tiene un defecto que explica el corte.** [C] `011e5` lee la clave `0x1BE` y reserva n bytes, pero declara n+1 (`011f3`-`011fa`). [D] La copia de la respuesta se sale del bloque, la máquina virtual entra en pánico y reinicia; al arrancar queda en el estado 2 (apagado).
6. **El UART del chip va a 19200 baudios.** [D] El volcado DFU trae una tabla de claves por defecto con `0x01BE = 0x004F` (79 / 0,004096 ≈ 19287).
7. **El «máximo» de `5F` no es un tope: es el punto donde la pausa vuelve al umbral, y solo si se alcanza exacto.** [C] `0095c`-`0098b`. Con 40 las pausas son 0 a 19, luego 22, 23, 26, 27, 30, 31, 34, 35, 38, 39 y de vuelta a 18. Con 41 o 42 nunca coincide y la pausa crece hasta 255 s. La prueba con 41 no dejó daño porque se devolvió a 40.
8. **`07` con un solo equipo emparejado deja al Gear4 sin escucha durante los 10 min.** [C] `01558`-`0156b`. Hoy hay al menos dos (PC y ESP32) [D]; si algún día queda solo el ESP32, `descansar` lo vuelve inalcanzable.
9. **El aviso `A2` es la despedida con motivo.** [C] `01604`, `0162a`: 1 batería baja, 2 apagado (`05`, `50`, botón), 3 descanso (`07`), 0 la entrada alterna de 2 s. El ESP32 puede saber por qué colgó.

## Correcciones a los documentos

| Archivo | Qué dice | Qué muestra el código |
|---|---|---|
| `protocolo.md`, orden `05` | reinicia la comunicación con el chip | apaga el aparato y borra el horario [C] `012b8` |
| `protocolo.md`, estados | 5 = pausa, no contesta | Con `5F`[4]=1 el estado 5 solo llega cuando la pausa supera 20 s (clave 8), tras 20 s en el 4 (`0028b`), y no cambia la escucha [C]; seguiría contestando [D]. Con `5F`[4]=0 va de 6 a 5 con la escucha apagada. Faltan: 1 arranque, 9 colgando por orden, A y B (entrada alterna) |
| `protocolo.md`, orden `55` | solo cuenta en el estado 5 y con `5F`[4]=1 no se entra | Sí se entra. La cuenta arranca al primer intento de llamada (`015a3`) y se cancela al conectar (`015cd`, `00b08`) |
| `protocolo.md`, ciclo | crece de a 1 hasta 18 y de a 2 hasta 40 | Ver punto 7 |
| `protocolo.md`, orden `50` | vuelve a valores de fábrica | Borra emparejamientos (`003f0` → `029f7`), los 16 valores libres y `51`/`53`/`55` (`011cb`), cuelga y se apaga. No toca `5F`, el nombre, `63` ni las claves 8 y 9 [C] |
| `protocolo.md`, orden `7A` | sin respuesta, motivo desconocido | Ver punto 5 |
| `protocolo.md`, orden `5C` | clave `0x25A` | [D, de memoria de `csr.h`, sin copia local] Es `MODULE_DESIGN`. El número de serie del saludo sale de `0x259` (`MODULE_ID`) en 10 dígitos decimales [C] `007de`-`00814` |
| `protocolo.md`, sniff | 12,5, 25, 40 y 70 ms | La tabla (`0x74A7`, 9 escalones) sigue: 125, 251, 375 y 500 ms tras 20 s, 40 s, 10 min [C]. Supervisión de enlace `0x4500` ≈ 11 s [D] `00b35` |
| `protocolo.md` y `chip-uei.md`, emisión continua | «la orden siguiente la detiene» | A los 6,2 s el firmware manda estado 8 y apaga el chip (`00243` → `00136` → `0189b`): se detendría sola [D] |
| `plan-escrituras.md` y bitácora | `07` borra el horario (`012c1`/`012bc`) | Esa dirección es de `05`. `07` (`012d5`) no lo toca. Lo borran `05`, el botón corto estando encendido (`0199c`) y el arranque (`014a2`) [C] |
| `plan-escrituras.md` y las advertencias del aparato | botón 15 o 20 s borra toda la configuración | 20 s, solo apagado, y borra **solo los emparejamientos** [C] `019bb` → `003f0` |
| `plan-escrituras.md`, `63` | los dos se llaman a la vez | Además, en el estado 6 solo se aceptan llamadas en los estados 3 y 4 (`0069c`): por eso el canal se cerraba [C] |
| `chip-uei.md`, UART | sin medir en el Gear4 | 19200 [D] |
| `preguntas-abiertas.md`, pregunta 8 | ¿basta conectarse para reiniciar la cuenta? | Sí: conectado no corre ninguna cuenta [C] |

Confirmado tal cual [C]: trama y XOR (`01225`), despachador y tabla `0x74EE`, estados de respuesta, `01` 6,2 s y `02` 31,5 s, `03` con plazo < 31.500, `04` (solo cancela un `02`), `06` → D, `57` sin uso interno (clave 6 solo en `00eb9`, `00ee3`, `00f2b`, `011cb`), claves 8 (20 s) y 9 (600 s) sin orden que las cambie, horario solo en RAM con reloj de 1 h y corte al octavo paso por la hora de inicio, elección de trama por el tercer número de hardware, las dos versiones de 4 caracteres, umbrales de batería, UUID y un solo registro SDP.

## Respuestas

**1. Inventario.** Órdenes: `01`-`07`, `50`-`64`, `7A`; no hay más (tabla de 0x7B entradas, el resto → estado 1). No encontré modo de prueba, de fábrica ni de depuración, ni salida por UART distinta del chip [C].

- Mensajes internos, tarea principal: `300` fin de emparejar · `301` fin de «disponible» · `303`/`306` dormir (30 s y 300 s) · `305` autoapagado · `307`-`30E` secuencia del chip · `30F`/`310` horario. `302`, `304` y `311` nunca se envían.
- Tarea iAP: `1000` «en curso» a 250 ms · `1002` pausa · `1003` reintento a 10 s si el iPhone avisó hibernación · `1004` 35 s para identificarse.
- Botón (tabla `0x7459`, `01938`): 30 ms luz fija; soltar entre 0,1 y 5 s enciende o apaga; a los 5 s cambia el LED; soltar entre 5,1 y 20 s empareja; 20 s sostenido estando apagado borra emparejamientos.
- Segunda entrada (PIO `0x10` frente a `0x8000`), 2 s: cuelga y llama `trap 0x33(0)` (estados B y A). [?] Hipótesis débil: detección de USB y paso a modo HCI/DFU.
- LED (`0x7440`): fija 5 s, 3 destellos, 8 destellos, parpadeo lento.
- iAP sin documentar: atiende `00`, `23` (cambio de estado del iPhone), `4A`, `4C`; envía `4B` y, si no hay IDPS, `13`. Coprocesador de Apple por I2C en `0x22` (`05f5d`) [C].
- Funciones sin llamador: `003f8` (borra la clave 0x10 y los emparejamientos), `00a98`, `00bd4`.

**2. Autoapagado.** [C] El `305` se arma al entrar al estado 6 si no había ciclo (`015a3`), con `55`×1000 ms. Al vencer (`0195d`) borra la marca de ciclo y la pausa pendiente, y **solo apaga si está en el estado 5**. Con `5F`[4]=1 [D]:

| Dónde vence | Qué pasa |
|---|---|
| Estado 5 | se apaga ya |
| Estado 4 con pausa ≥ 22 s, primeros 20 s | se apaga al cumplirse los 20 s |
| Estado 6 (llamando) | falla la llamada, 30 s disponible (`53`), se apaga |
| Estado 4 con pausa < 20 s | **queda disponible para siempre, sin llamar ni apagarse** |

- Con 180 s las pausas aún son menores de 20 s: cayó en la última fila, o seguía ciclando. Coincide con «contestó a los 3 s». Con 64800 s nunca venció.
- A las 18 h, con llamadas de unos 5 s (supuesto), se apagaría cerca de 9 de cada 10 veces.
- Con `5F`[4]=0 (el valor por defecto del código, `01459`) el apagado es determinista.
- Con `55`=0 se apaga unos 30 s después del primer intento fallido.

**Horario** [C] `00c17`, `00c72`, `00bf8`: dentro de la ventana y fuera de sesión llama al último equipo, también desde el estado 2, porque con horario activo no entra al sueño profundo. Se evalúa al llegar la hora de inicio y 30 s después de cada entrada al estado 2. No apaga al terminar. Con ventanas que cruzan medianoche falla antes de las 0 h (`00c4c`).

**3. `63`.** Enciende el bit 8 de `0x405` (clave 0xB). Si el corte llega con motivo `0A` (pérdida de enlace [D]) arma 5 min y rellama sin pausa ni estado 4; después, o tras cualquier otro corte, un fallo lleva a 30 s disponible y apagado. Encender con el botón repite lo mismo: un intento, 30 s y se apaga.

**4. Chip.**
- Tramas propias [C]: versión `0B` al arrancar (`0181e`), `00` de despertar 20 ms antes de cada orden (`01715`), `00` de cancelación (`0178b`). `0A 00` y `T0371` son código muerto. Nada al aprender ni al restaurar.
- No filtra ni interpreta: de la respuesta solo usa el primer byte como largo y reenvía todo lo acumulado (`000d2`). De `05`, `06`, `09`, `0C` y `22` no sabe nada. Sí trata `01` y `10` como órdenes que se detienen con `00` (`00220`, `017a4`), resto de una versión anterior [D].
- Tamaños [D]: petición, trama Gear4 de hasta 258 bytes, o sea orden + datos del chip ≤ 248 con `UIB1`. Respuesta, más de 248 bytes desborda `LEN`. Si el UART no acepta la escritura, se pierde sin aviso (`016c4`).
- Despertar: 5 + 5 + 290 ms en hardware x.x.1 (`018d3`-`01923`).

**5. Claves PS de usuario** [C]: 0 nombre · 1 `51`/`55`/`53` (300, 7200, 30) · 2 versión de hardware (solo lectura) · 6 valores libres · 7 `5F` (`28 12 01 02 00`) · 8 · 9 · 0xB `63` · 0x19-0x1B protocolo y prefijo de app · 0x29-0x31 emparejamientos. Del chip: `0x108`, `0x1BE`, `0x259`, `0x25A`, `0x35B` (PIN fijo), `0x39F` [?].

**6. Cadenas y perfiles.** Solo `UnityRemote`, `Gear4`, `PG467`, `Wireless iAP`. Sin SPP, HID ni otros. Clase `0x240428` (audio HiFi) [C] `000ae`, igual que en los `btmon` de `capturas/`: herencia de un módulo de parlante [D].

**7. Volcado DFU.** Cabecera, pila CSR (`CSRbcfw1`, unos 620 KB) y sistema de archivos con solo `vm.app`. Al final de la pila, en `0x983F0`, una tabla de 9 claves por defecto: `MAX_ACLS`=4, `MAX_SCOS`=1, `0x1BE`=`0x4F`, las tres de protocolo, un índice de emparejados, la de usuario 44 (22 palabras, nadie la lee [?]) y `0x4BC`=0 [?]. No trae dirección Bluetooth ni número de serie. La pila menciona `fonts.app` y BCSP, sin uso.

## Pruebas posibles

| Prueba | Escribe | Riesgo y vuelta atrás |
|---|---|---|
| Emisión continua con cámara: ¿se apaga sola a los 6,2 s? | no | ninguno |
| Latencia tras más de 20 s sin uso frente a menos (unos 0,3 s más) | no | ninguno |
| Ver `A2 03` al mandar `07` | no | ninguno |
| `05`: estado 0, `A2 02`, 3 destellos, apagado | borra el horario en RAM | hay que encender con el botón |
| Autoapagado determinista: `5F`[4]=0 y `55`=120, ESP32 callado | claves 7 y 1 | botón y restaurar; entretanto no acepta llamadas entre intentos |
| Horario: lo anterior más `61 01 0A 00 0A 0C`; debe apagarse y rellamar solo a los 30 s | RAM | si falla, botón; quitar con `00 00 00 00 01` |

Una prueba de memoria del chip (`05` y luego `10`) tendría que caber en 20 s o mantenerlo despierto con `0B`; si no, mide persistencia tras un reinicio.

## Revisado y sin revisar

- Leído entero: `00000`-`01cc0` (programa de Gear4).
- Por partes: biblioteca iAP (`05ad8`-`06d68`) y lista de emparejados (`027cf`-`02c2e`).
- Sin revisar: resto de la biblioteca de conexión, LED y ADC por dentro, la pila nativa, firmas, y `quicksetsdk` y `lib_sony_ir`.
- Los números de trap los identifiqué por uso (malloc, PsStore, MessageSendLater y similares); `0x32`, `0x33`, `0x8F` y `0x93` quedan sin identificar.
- No sé por qué el chip tardó unos 4 s al abrir sesión.
- Los dos silencios largos: hipótesis, un pánico de la VM o un corte con motivo distinto de 0 y `0A`, que deja la reconexión pendiente de un aviso (`00763`, `0015a`).

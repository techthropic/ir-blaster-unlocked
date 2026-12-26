# Qué hacía la app de Gear4, y cómo replicarlo

Para decidir qué reconstruir. Fuentes: guía de usuario v0.3 (42 páginas, secciones entre paréntesis), manual de la caja y reseñas de 2010-2011:
[TidBITS](https://tidbits.com/2011/01/13/unityremote-turns-ios-device-into-universal-remote/),
[Engadget](https://www.engadget.com/2011-07-13-unityremote-another-ios-universal-remote-worth-checking-out.html),
[The Register](https://www.theregister.com/2010/12/01/review_gadget_gear4_unityremote/). La app no se consiguió.

**Reparto**: el aparato solo emite, aprende y administra su enlace. Equipos, pantallas, acciones y favoritos vivían en el iPhone. Se ve en el
firmware: no tiene ningún comando para guardarlos. Lo único parecido son 16 valores libres (`57`-`59`), que no se sabe para qué se usaban.

**Cómo se veía**: 22 pantallas de la guía y otras de reseñas, en `exploracion/app-original.md`.

## Equipos

| Función | Detalle | Para replicarla |
|---|---|---|
| Agregar por marca y tipo (4.5.2) | lista de marcas con buscador; luego el tipo (TV, cable, DVD, Blu-ray, CD…) | ✅ `marcas.tsv` y `teclas.tsv` (`marcas.md`) |
| Hallar el código (5.2) | manda «encender» 1,5 s con cada código candidato hasta que respondas «sí» | ✅ `01` continuo o repetido |
| Cambiar de código (4.5.1) | si algunas teclas no sirven | ✅ |
| Marca no listada (6) | equipo vacío, con todas las teclas aprendidas | ✅ `12` |
| Aprender una tecla | nueva, o en reemplazo de una del código | ✅ `12`; se guarda en la placa ESP32; se puede cancelar a la mitad |
| Duración del encendido | ajustable: los Panasonic piden un encendido largo | ✅ `01` continuo y parar con `00` |
| Tecla «continua» | mantener presionado repite | ✅ igual |
| Nombre, ícono y color | por equipo y por tecla | interfaz |

## Acciones (las macros)

Una acción, como «Ver TV», tiene en orden (4.6):

1. **Equipos**: a cada uno se le dice si debe quedar **encendido o apagado**. El orden se puede cambiar.
2. **Espera** entre el encendido y lo demás (en una pantalla: ninguna, 1, 2 o 3 s); los televisores tardan en arrancar.
3. **Entrada del monitor**, con uno de tres métodos, y un canal fijo si hace falta.
4. **Pasos**: teclas sueltas a cualquier equipo («reproducir», un canal).
5. **Su propia pantalla**, que mezcla equipos: el volumen va al televisor y los canales al decodificador. Cada equipo, con su color.

Vienen plantillas (Ver TV, Ver película, Escuchar música o radio) y se pueden crear desde cero.

**Métodos para cambiar de entrada:**

| Método | Cómo | Fiabilidad |
|---|---|---|
| Automático | el televisor cambia solo | buena |
| Directo | tecla propia de cada entrada (HDMI 1…), aunque el control original no la traiga | la mejor |
| Contado | presiona «entrada» N veces y **recuerda** en cuál va | se pierde si alguien usa otro control |

**El problema de fondo**: el infrarrojo no contesta. La app *recordaba* si cada equipo estaba encendido, en silencio y en qué entrada. Cuando se
equivocaba, un asistente preguntaba qué falló y lo corregía. TidBITS se queja justo de eso: a veces perdía la cuenta. Remedios: teclas de encender y
apagar separadas (`02` y `03`), o que otro sistema diga el estado real (el televisor por red, el consumo de un enchufe).

## Pantallas

- Cuadrícula de 9 botones por página, varias páginas, editable (3.6).
- Paneles: teclado numérico con la tecla «delimitador» de algunos televisores, joystick de menús, gestos y hasta 9 favoritos.
- **Favoritos**: un canal es una secuencia de dígitos con su delimitador.
- **Arriba** `power`, o `on` y `off` si el equipo tiene teclas separadas (en la lista de equipos abre un menú: todos, o un interruptor por equipo); **abajo** `help`.
- **Gestos**: deslizar a los cuatro lados, toque y doble toque, para usarlo sin mirar.

## Aparato

| Función | Para replicarla |
|---|---|
| Batería | ✅ `5E` |
| Autoapagado a las 2 h sin conexión («Auto-Off», en minutos) | ✅ `56` lee y `55` escribe (hoy, 18 h). No se le ha visto apagarse: según el firmware, a veces se queda encendido |
| Perfiles de reconexión: relajado, neutral, agresivo y personalizado | ✅ `60` lee y `5F` escribe. Hoy, el de fábrica; no hace falta tocarlo |
| «Usar conectable»: que otro iPhone lo tome | ✅ último valor de `60` |
| Desconectar | ✅ `07` |
| Encendido y apagado por horario («Auto-Connect Time») | `61` y `62` ✅ se guardan; no se ha visto que enciendan o apaguen |
| Nombre Bluetooth | ✅ `5A` escribe y `5B` lee |
| Hasta 8 teléfonos, uno a la vez; compartir la configuración por WiFi local | con un servidor en casa, todos usan el mismo |

Pilas: Gear4 le dijo a The Register que duraban 4 o 5 meses.

## Quejas de entonces, para no repetirlas

- Solo botones: sin estado real de los equipos, las acciones se desordenaban.
- La espera del primer toque tras un rato sin uso (3.1). Aquí se mide en segundos y se evita manteniendo la conexión.
- Un iPhone a la vez y con la app abierta.

## Qué haría falta

1. **En el aparato, nada**: emitir, aprender, repetir y mantener presionado ya funcionan desde el PC y desde el ESP32.
2. ✅ El puente con ESP32 (`impl/esp32/`) lo hace. Falta un cliente limpio para Linux; hoy hay un prototipo en `exploracion/`.
3. Los códigos: los que trae el chip (`equipos-de-fabrica.tsv`), los aprendidos, y los construidos a partir de bases abiertas.
4. Acciones, horarios, pantallas y estado: es lo que ya hace Home Assistant (guiones, escenas, tableros, control remoto). No hay que reescribirlo.

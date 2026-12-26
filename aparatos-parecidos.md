# Si no tienes un Gear4, pero sí algo parecido

Español · **[English](similar-devices.md)**

Quedan pocos Gear4. Lo que sirve a más gente es lo de adentro: **un chip infrarrojo de Universal Electronics (UEI) que se maneja por puerto serie**. Esta guía dice qué
aparatos hablan algo parecido, cómo reconocerlos y qué parte de este trabajo se puede aprovechar.

✅ probado aquí · 📖 leído en código o documentos ajenos, sin probar · ❓ deducción.

## Qué parte es del Gear4 y qué parte es del chip

| Capa | Dónde está | ¿Sirve en otro aparato? |
|---|---|---|
| Panel e integración de Home Assistant | [ir-blaster-unlocked-homeassistant](https://github.com/techthropic/ir-blaster-unlocked-homeassistant) | sí, con cualquier puente que cumpla el contrato |
| Contrato MQTT | `impl/contrato-mqtt.md`, y [el simulador](https://github.com/techthropic/ir-blaster-unlocked-homeassistant/tree/main/simulador) para probar sin aparato | sí |
| Órdenes del chip | `chip-uei.md` | sí, si el chip es de la familia; puede cambiar la cabecera y el largo |
| Códigos por marca y nombres de teclas | `marcas.md`, `marcas.tsv`, `teclas.tsv` | los números son de UEI y se repiten entre sus productos; qué trae cada chip, no |
| Bluetooth e iAP de Apple | `protocolo.md` | solo en el Gear4, o como ejemplo para otro accesorio de iPhone de la época |

## La app Android que enseñó el idioma del chip

**UEI QuickSet Services SDK**, paquete `com.uei.quicksetsdk`, versión 1.2.41 (2016-11-16). Es de la propia UEI y viene en celulares con infrarrojo. De ella salió 📖 la tabla de
órdenes, que después se comprobó en el Gear4 ✅ donde `chip-uei.md` lo dice.

- **No se ha usado con el Gear4**: maneja chips conectados al celular por dentro, no por Bluetooth. Lo que coincide es el idioma.
- Está en APKPure. SHA-256 `a54cebaf1a34c3f7799a648529879aecf89e7397a16625626783b08c3386a236`. Compara la huella antes de fiarte de la copia.
- Es de UEI, con sus códigos cifrados y un aviso que prohíbe redistribuirlos: aquí se enlaza y se explica qué clase mirar, no se copia.
- Dónde mirar: `chip-uei.md`, «Dónde mirar dentro de la app QuickSet». Hay variantes en celulares LG y LeEco, sin revisar.

## Aparatos conocidos

| Aparato | Qué se sabe | Qué faltaría |
|---|---|---|
| **Gear4 UnityRemote PG467** | ✅ todo lo de esta carpeta. Cabecera `UIB1`, largo de 1 byte | |
| **Gear4 con hardware x.x.2** | 📖 su firmware prevé otra cabecera, `BC AC 0D`, y largo de 2 bytes | alguien que tenga uno: la orden `5D` da la versión |
| **Sony Xperia Tablet Z** | 📖 chip de UEI en `/dev/ttyHSL2`, 19200 baudios, cabecera `40 41 42 43`; se enciende escribiendo en `/sys/devices/platform/ir_remote_control/enable` | probar las órdenes que sus proyectos no usan: `02` lista teclas, `01` emite por número, `11` lista cargados |
| **LeEco Le Pro 3** (LEX720, LEX727) | 📖 quien lo estudió dice que lleva un chip de UEI independiente, que emite y aprende. Lo maneja el servicio `com.uei.control.Service`, del paquete `com.uei.quicksetsdk.letv`, y se enciende por `/sys/remote/enable` ([fuente](https://github.com/johnzweng/QuickSetSDKProofOfConcept)) | root; hallar el puerto y la cabecera |
| **LG Optimus Vu II** | 📖 UEI anunció que «Q Remote» usa su microcontrolador infrarrojo ([fuente](https://universalelectronicsinc.gcs-web.com/node/8741), leída solo en el resumen del buscador) | lo mismo |
| **Huawei Mate 9** | 📖 UEI anunció que usa su «firmware infrarrojo» y QuickSet ([fuente](https://www.rcrwireless.com/?p=152468)). No nombra un chip | saber si el chip es de UEI |
| **LeEco Le 2** (X526) y **Le Max 2** (X820) | ❓ el arreglo hecho para el Le Pro 3 les sirvió a otros usuarios ([fuente](https://github.com/johnzweng/XposedLePro3Infrared)) | lo mismo que en el Le Pro 3 |
| **LG G2, G3 y V20** | ❓ hay reportes en foros de que su infrarrojo pasa por un servicio de UEI; en el V20, `com.uei.lg.quicksetsdk.irblaster` | saber qué chip traen |
| **Otros LG Optimus y Sony Xperia con infrarrojo** | ❓ UEI dice que usan QuickSet, sin dar modelos ni chip | todo |

«Usa QuickSet» **no prueba** que el chip sea de esta familia: QuickSet también es solo un programa y una base de códigos. La app de UEI conoce varias familias; las más nuevas usan otro idioma, con XOR 📖.

**Buscados sin encontrar relación con UEI** (2026-12-26, búsqueda corta): Griffin Beacon, VooMote, Logitech Harmony Link y L5 Remote. No quiere decir que no la tengan.

**¿Probaste alguno, de esta lista o de fuera de ella?** [Repórtalo](https://github.com/techthropic/ir-blaster-unlocked/issues/new?template=device-report.md), funcione o no: los que funcionen pasan a la tabla de probados.

Proyectos libres de la Tablet Z, de Shane Francis (2013): [lib_sony_ir](https://github.com/BuzzBumbleBee/lib_sony_ir), biblioteca en C, LGPL 3 según su texto, y
[SonyOpenIR](https://github.com/BuzzBumbleBee/android_packages_apps_SonyOpenIR), la app que la usa. De ahí salió 📖 cómo aprender (`12`) y volver a emitir (`10`), y funcionó ✅.
A ellos les sirve lo que aquí se agregó: la tabla de órdenes, los estados y el formato de una captura.

## ¿Mi aparato tiene un chip de esta familia?

1. **Pistas por fuera**: controles universales, accesorios de celular o parlantes con una lista de «códigos» de 4 dígitos por marca. Si Samsung es `0812` o `2051`, y Sony `0000`,
   la numeración es la de UEI. No garantiza que el chip hable por puerto serie.
2. **Pistas por dentro**: el texto `UIB1`, `QuickSet` o `UEI` en su firmware o su app.
3. **Preguntar la versión**, que no escribe nada: un `00` para despertarlo, 20 ms, y la orden `0B`. Con cabecera `UIB1` son los bytes `55 49 42 31 01 0B`; con `40 41 42 43`,
   `40 41 42 43 00 01 0B` ❓. Contesta largo, estado `00` y dos textos de 4 caracteres. Mide primero el voltaje del puerto: 5 V pueden dañar un chip de 3,3 V.
4. **Luego `11` y `02`**, que tampoco escriben: lo cargado, y las teclas de un equipo.

⚠ **No mandes `06`, `09`, `0C`, `05` ni `22`** mientras exploras: borran o escriben. No sabemos si `09` alcanza la biblioteca de fábrica, y nadie tiene copia.

## Cómo sumar otro aparato

1. Copia lo del chip y cambia la cabecera y el largo. En la placa, el módulo del chip (`impl/esp32/main/uei.c`) no sabe nada del Gear4.
2. Escribe lo que haga de transporte: puerto serie, Bluetooth u otro.
3. Cumple `impl/contrato-mqtt.md` y anuncia en `capacidades` solo lo que probaste. El panel se adapta.
4. Documenta como aquí: qué probaste, qué leíste y qué no funcionó.

# Lo que no funcionó

Los caminos equivocados también ahorran tiempo. Lo vigente está en [protocolo.md](../protocolo.md) y [chip-uei.md](../chip-uei.md).

## Conectar con el Gear4

- **Saltarse la autenticación de iAP**: no contesta nada útil. También falla responder `17` con un identificador de transacción nuevo: hay que repetir el del `14`.
- **Esperar a que llame, sin publicar el servicio de los iPhone**: contesta, no lo encuentra, cuelga y alarga la pausa. Parecía «reconexión lenta»; escuchar más seguido no ayudó.
- **Culpar al ahorro de energía del enlace** (sniff) por los silencios: eran las pilas. Con 2,6 V falla de formas que parecen errores de protocolo.
- **`7A` parecía una lectura**: hizo que cortara la conexión.
- **`63` en 1, para reconectar sin pausas**: dejó de reconectar. El Gear4 y el ESP32 se llaman a la vez y se estorban. Se deja en 0.
- **Llamar casi sin pausa desde el ESP32**: con llamadas cruzadas, Bluedroid 5.5.6 olvida un enlace y toda llamada da `Conn Exists`. Se rodea llamando cada 6 s y reiniciando la placa si ocurre.

## Hablarle al chip

- **Emitir equipos sacados de ejemplos del firmware**: daba estado `01`. Se creyó que el formato estaba mal; estaba bien, el equipo no existía.
- **Tomar `03` por «listar teclas»**, como dice `lib_sony_ir`: contesta casi lo mismo para equipos que no existen. La que lista es `02`.
- **Creer que solo había un equipo, porque `11` contesta vacío**: `11` lista lo cargado, no lo de fábrica. Barrer con `02` mostró 660.
- **Reintentar los tipos `B` a `F` en el barrido**: no fallaba el enlace, el chip decía «tipo inválido».
- **Emitir una memoria aprendida por su número**: «formato inválido». La captura se guarda afuera y se vuelve a mandar completa.
- **Buscar documentación** por `UIB1` o `BC AC 0D`: nada. La pista fue el README de `lib_sony_ir`, que nombra a UEI, y de ahí su app para Android.

## Emitir y aprender

- **Un toque con el modo `80`**: el chip repite la señal, y 5 toques de volumen subían 15 puntos. Con el comando `03` y corte a los 100 ms, 5 toques son 5 puntos.
- **Mirar con la cámara de un celular si emite un toque**: es demasiado corto. En modo continuo sí se ve.
- **Aprender con el control mal puesto**: a veces llega el código bien y el comienzo cortado. La placa ahora rechaza esas capturas. Funcionó a 3 cm, de frente.

## Ajustes y apagado

- **El autoapagado no se vio actuar** en pruebas de 5, 11 y 25 minutos sin conexión, aunque el valor se guarda y se vuelve a leer.
- **El horario no se puede probar apagándolo con el botón**: eso mismo lo borra.

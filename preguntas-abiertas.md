# Preguntas abiertas

Lo que falta saber del Gear4 y de su chip. Los números son los que citan los demás documentos.

1. ¿Cuánto duran las pilas en cada modo (conectado, en descanso, buscando)?
2. ¿Qué chip hay bajo la etiqueta `YX-X1`? Habla el protocolo de UEI. Candidatos: los MAXQ61x de Maxim o los HCS08 que nombra la app de UEI. Se resuelve con una foto de la marca.
3. ¿Encienden los cinco LED infrarrojos? En la cámara de un celular solo se vio uno.
5. ¿Acepta códigos de la app QuickSet, cargados con `22`? Escribe en el chip.
6. ¿`12` escribe la memoria que se le nombra? Todo indica que no: emitirla da «formato inválido».
7. ¿Qué otros protocolos se pueden construir desde el código? Samsung funciona; faltan NEC, Sony y RC5.
8. ¿Conectarse basta para reiniciar la cuenta del autoapagado?
9. ¿El horario (`61`) lo enciende estando apagado?
10. ¿Cortar la sesión con una consulta a medias lo cuelga? Pasó una vez.
12. Órdenes del chip que escriben (`05`, `06`, `09`, `0C`, `22`): **sin probar a propósito**. No hay copia de lo que borrarían.
16. Defecto de Bluedroid con llamadas cruzadas: queda un enlace sin dueño. Rodeado en `impl/esp32/main/main.c` (`FANTASMA`); falta reportarlo a Espressif.
17. ¿La orden `03`, con plazo de hasta 31,5 s, alarga una emisión continua?

Y la más útil: **¿qué otros aparatos responden?** Ver [aparatos-parecidos.md](aparatos-parecidos.md).

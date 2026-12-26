# Exploración

- **`gear4_ctl.py`: el que se usa.** `abrir`, `aprender NOMBRE`, `emitir NOMBRE`, `tecla T0812 vol+`, `mantener T0812 vol+ 1000`, `secuencia T0812 1 2`, `bateria`, `descansar`, `orden "..."`, `cerrar`. Las capturas quedan en `../capturas/ir/`.
- `gear4_ordenes.py`: arma las órdenes; es la copia en Python de lo que hace el ESP32, y si cambia uno cambia el otro. `prueba_ordenes.py`: las compara y prueba la sesión contra un Gear4 simulado, sin Bluetooth.
- `ir_uei.py`: decodifica una captura del chip IR (portadora, tiempos y código si es Samsung); con `--samsung` construye una sin el control.
- `barrer_equipos.py TIPOS`: lista los equipos de fábrica del chip en `../equipos-de-fabrica.tsv`. Solo lee; se puede reanudar.
- `rectificar.py`: repite el barrido completo desde cero en dos pasadas, lo compara con la lista vieja y vuelve a preguntar lo que no coincide. No cambia la lista; deja `../capturas/rectificacion.json`. Corrido el 2026-12-26: 660 equipos, 0 dudas.
- `armar_marcas.py`: cruza los códigos del chip con listas públicas y arma `../marcas.tsv` y `../teclas.tsv` (`../marcas.md`). Con `--bajar`, trae las listas.
- `gear4_sesion.sh`: lo llama `gear4_ctl.py`. Empareja si falta la clave y corre `iap_saludo.py`.
  Lee las direcciones de `../.env` (ver `../env.ejemplo`).
- `iap_saludo.py`: hace de iPhone: identificación, autenticación y sesión de datos. Registra todo en `../capturas/` (fuera de git: incluye el número
  de serie). Necesita `python3-dbus` y `python3-gi`.
- `llamar.py`: llama al Gear4 una y otra vez y muestra cuándo contesta. Diagnóstico.
- `lo-que-no-funciono.md`: los caminos que fallaron y por qué.
- `plan-escrituras.md`: qué acepta cada orden que escribe, en qué orden probarlas y con qué riesgo.
- `app-original.md`: imágenes de la app de iPhone y iPad, y videos.
- `material.md`: índice de fotos y manuales, que viven fuera de git.
- `dfu_leer.py`: copia el firmware por USB, solo lectura. `extraer_vmapp.py`: saca de esa copia el programa de Gear4.
- `xapdis.py`: desensambla `vm.app` (XAP2). `xapfun.py`: mapa de funciones, llamadas y constantes. `xapver.py INICIO FIN`: un tramo. La tabla de instrucciones sale de
  `github.com/SamL98/xap2` (copia en `terceros/xap2-ghidra`).
- La app de UEI se decompila con jadx.

# Marcas de los equipos de fábrica

El chip dice qué códigos trae y qué teclas tienen, pero no de qué marca son. `marcas.tsv` lo saca de listas públicas de controles
universales de UEI, y `teclas.tsv` pone nombre a cada tecla. Los dos archivos los hace el mismo programa:

```
python3 -I exploracion/armar_marcas.py                 # rehace los dos archivos y muestra la cobertura
python3 -I exploracion/armar_marcas.py --bajar         # baja antes las listas que falten
python3 -I exploracion/armar_marcas.py --muestra 24    # filas al azar, con la lista y la página de donde salieron
python3 -I exploracion/armar_marcas.py --concordancia  # ¿usan todas las listas la misma numeración?
python3 -I exploracion/armar_marcas.py --descartes     # textos quitados por no ser una marca
```

Hay que volver a correrlo cada vez que cambie `equipos-de-fabrica.tsv`: solo quedan los códigos que estén ahí.

## Columnas

- `marcas.tsv`: `marca`, `tipo` (tv, cable, satelite, dvd, audio, vcr, cd, otros), `codigo`, `fuentes` y `confianza`.
  `otros` son los accesorios de video (`N`) y el control del hogar (`H`).
- `confianza` es `varias` cuando coinciden dos o más editores, y `una` cuando es uno solo.
- `teclas.tsv`: `codigo` (hexadecimal), `nombre` y `estado`. `confirmada` quiere decir que se vio funcionar en los dos televisores
  Samsung de la casa el 2026-12-25. `4c` (HDMI 4) no hizo nada en ellos.

## Cobertura (2026-12-26, con los 660 equipos del barrido completo)

6254 filas, 2238 marcas. 640 equipos quedan con al menos una marca y 20 sin ninguna.

| Letra | Equipos | Con marca | Con varias fuentes | Sin marca |
|---|---|---|---|---|
| T, televisor | 205 | 204 | 192 | 1 |
| Y, DVD | 151 | 151 | 137 | 0 |
| R/M, audio | 132 | 130 | 122 | 2 |
| N, accesorio de video | 52 | 47 | 15 | 5 |
| V, VCR | 36 | 35 | 34 | 1 |
| D, CD | 28 | 26 | 16 | 2 |
| S, satélite | 24 | 24 | 24 | 0 |
| C, cable | 13 | 12 | 8 | 1 |
| A, amplificador | 13 | 10 | 3 | 3 |
| H, control del hogar | 6 | 1 | 0 | 5 |
| **Total** | **660** | **640** | **551** | **20** |

Sin marca: `T2445`, `C2301`, `N1370` a `N1373`, `N1673`, `V0740`, `R/M1846`, `R/M1988`, `A1837`, `A1879`, `A2463`,
`D0256`, `D1087`, `H0184`, `H1232`, `H1239`, `H1597` y `H2267`.

2970 filas (1203 nombres) son operadores de cable, casi todos pequeños y de Estados Unidos, que solo trae la lista de Insignia. Un asistente
puede esconderlas: `fuentes` = `insignia` y `tipo` = `cable` u `otros`.

## Las numeraciones

**De 5 a 4 dígitos.** El primer dígito dice el modo y los otros cuatro son el número del equipo: `10812` es `T0812`. **Ese primer dígito cambia
según el control**, así que el programa lo guarda por lista:

| Listas | 0 | 1 | 2 | 3 | 4 | 7 |
|---|---|---|---|---|---|---|
| One For All, Comcast, DirecTV, Insignia, Vizio | cable, satélite y accesorios | TV | VCR y DVD | audio (y CD en Vizio) | | |
| Onkyo RC-737M | cable y satélite | TV | VCR | DVD | MD y casete | CD |
| AT&T U-verse | | TV | audio | | | |

**El número no se repite dentro de una familia.** El modo junta varios tipos (cable, satélite y accesorios; VCR y DVD; audio y
amplificadores), y entre los equipos del chip no hay dos con el mismo número en la misma familia. Por eso basta la familia para saber la
letra. El programa avisa si con la lista final aparece un choque.

**Cómo se comprobó.** Para cada lista se midió cuántos de sus códigos repite otro editor para la misma marca, y cuántos coincidirían si las
marcas se barajaran. Las norteamericanas repiten entre 81 y 100 % (barajadas, 4 a 16 %), salvo las dos de Insignia (71 y 58 %) y la de cable de
hifi-remote (47 %). Las europeas de One For All, 26 a 37 % (barajadas, 3 a 8 %). Un porcentaje bajo con las barajadas muy por debajo quiere decir
que la lista trae códigos que las otras no tienen, no que use otra numeración.

⚠ **La letra `D` del chip es CD, no «hogar».** 24 de los 28 equipos `D` están en las secciones de reproductores de CD, que solo tienen
49 códigos en total: `D0000` es Sony, `D0157` Philips y `D0029` Technics. La letra `A` sale en las secciones de amplificadores y receptores, y
ninguno de sus 13 números en las de CD. La app QuickSet las nombra distinto; `chip-uei.md` ya está corregido.

## Fuentes

Todas se bajaron el 2026-12-25 a `terceros/listas-uei/` (fuera de git). `descargas.tsv`, ahí mismo, tiene la URL y el SHA-256 de cada una; las
URL de las que se usan están también al comienzo del programa. `HR` = `https://www.hifi-remote.com/files/manuals/`.

| Identificador | Listas | Cuenta como |
|---|---|---|
| `one-for-all` | `HR` + URC-3940, 7955, 7962, 6440, 7140, 2981, 3661, 8350, 8305, 9960 y TC-1580-codes | UEI |
| `audiovox` | `HR` + OARI06G (One For All en Norteamérica, 2010) | UEI |
| `cable-uei` | `HR` + URC-1067v3 (Comcast), URC-62440, URC-2025; [Atlas M1056](https://letsrev.com/wp-content/uploads/2022/02/Atlas_OCAP_M1056.pdf) | UEI |
| `onkyo` | `HR` + RC737M-codes (2009) | propia |
| `directv` | `HR` + DirecTV-RC65 (2004); [guía de 2016](https://images.thdstatic.com/catalog/pdfImages/2d/2d6ef557-be00-4b52-9593-256d514472d3.pdf) | propia |
| `att` | `HR` + ATT-S30-S1A (U-verse) | propia |
| `insignia` | `HR` + Insignia_NS-RMT415 e Insignia_NS-RMT5D21-English (Best Buy) | propia |
| `vizio` | `HR` + Vizio_VUR8 | propia |
| `radioshack` | `HR` + 15-2133 y 15-2138-codes | propia |
| `jp1` | tablas de [hifi-remote](https://hifi-remote.com/codes.shtml): `codes-tv`, `codes-cbl`, `codes-vcr`, `codes-amp` | solo si no están UEI ni Radio Shack, de donde salen |

«Independiente» aquí quiere decir **otro editor y otro control**. Todas parten, en el fondo, de la base de UEI: que coincidan descarta un error de
lectura o de imprenta, no uno de la propia UEI.

Descartadas:

| Lista | Motivo |
|---|---|
| Bose (`Bose-codes.pdf`) | parece UEI, pero solo 9 % coincide: usa un número propio por marca |
| Onkyo 2022, Yamaha RAV252, UR S2, Easy Clicker, Vizio (guía de códigos) | otra numeración |
| Outlaw Audio y Radio Shack 15-2142 | numeración de UEI, pero el programa no separa bien sus secciones |
| Atlas-1056, OARUSB04G, URC-2135 y URC-625000 de hifi-remote | imágenes sin texto |
| URC-8820N | faltan los nombres de marca en el texto del PDF |
| pcguide.com, codesforuniversalremotes.com y similares | recopilaciones; solo se vieron en la búsqueda, no se abrieron |

Los demás archivos bajados no se usan ni se evaluaron a fondo: casi todos son de editores que ya están.

## Método

1. El programa saca cada palabra con su posición (`pdftotext -bbox`), arma renglones y columnas, y une cada marca con los códigos a su derecha y
   con los renglones que la continúan.
2. La familia sale del primer dígito, o del título de sección en las listas de 4 dígitos. Las secciones de combinados (TV/VCR, TV/DVD) de las
   listas de 4 dígitos no se usan, porque no dicen con qué modo va el código.
3. Quita lo que no es una marca (instrucciones, títulos, modelos, números sueltos) y los nombres cortados, y une los partidos en dos renglones.
4. Junta las grafías que solo cambian en mayúsculas, espacios o signos («Harman/Kardon» y «HARMAN KARDON»). No une «Penney» con «JC Penney».

Comprobado el 2026-12-25: `T0812` y `T2051` salen como Samsung, `T0000` como Sony y `T0250` como Panasonic, todos con varias fuentes. Se
revisaron 98 filas al azar contra el texto de su lista, 24 de ellas entre las de una sola fuente y ninguna de las que solo trae Insignia: el código
era correcto en las 98, y en una el nombre estaba cortado («California Audio» por «California Audio Labs»).

## Dudas

- ❓ Que una lista ponga un código a una marca no asegura que sirva para todos sus modelos. Con la mayoría hay que probar varios.
- ❓ `hr-Vizio_VUR8` usa el 3 para audio y para CD; el programa elige según lo que haya en el chip.
- Quedan algunos nombres cortados que ninguna regla distingue de una marca corta. Los más probables están entre los de una sola fuente.
- Las secciones de grabadores digitales (PVR) mezclan equipos de satélite y de disco. La del Atlas no se usa por eso.

## ¿Se pueden redistribuir?

Hechos, no un dictamen legal:

- **No apareció una base ya estructurada de códigos UEI con licencia compatible con GPL 3.0.** Se buscó en la web y en los repositorios de GitHub
  (no dentro del código, que pide iniciar sesión).
- `hifiremote/deviceupgrades` (GitHub) tiene archivos de equipos para RemoteMaster hechos por usuarios, no una lista de marcas. No tiene archivo de
  licencia.
- `probonopd/irdb` tiene señales, no códigos UEI. Su `LICENSE.md` es propio y pone condiciones (avisar al proyecto, incluir una nota, entregar hasta tres
  unidades si las piden). `ofsgit/MultiRM99-ID-Joker-CodeList` es de otro control y no tiene licencia.
- La wiki de hifi-remote declara Creative Commons BY-SA y enlaza la 3.0
  ([página](https://hifi-remote.com/wiki/index.php/JP1_Remotes_Wiki:Copyrights)). Las tablas `codes-*.shtml` están fuera de la wiki y no
  dicen licencia. Creative Commons solo declaró compatible con GPL 3.0 la BY-SA 4.0.
- Los manuales tienen derechos reservados. Atlas («No part of this publication may be reproduced…», © 2006 UEI), OARI06G (© 2010 UEI), URC-9960 (© 2003 UEI) y
  DirecTV (© 2004 DIRECTV, © 2016 AT&T) prohíben la reproducción de forma expresa. Onkyo (© 2009) y Best Buy (© 2018 y 2022) dicen «All rights
  reserved». En los demás no se encontró un aviso en el texto, lo que no equivale a un permiso.
- `marcas.tsv` no copia ninguna lista: es el cruce de 29 archivos, limitado a los códigos del chip. Cada fila es un dato (marca y número), pero
  todas vienen de listas con derechos, y las 2970 filas de operadores salen de una sola. Algunos países protegen además la inversión en
  una base de datos aunque sus datos sueltos no tengan derechos.
- **Decidido (2026-12-26): ni los PDF ni `marcas.tsv` se publican.** Va el programa, y cada quien arma la lista con `--bajar`.
- Los nombres de `teclas.tsv` son traducciones cortas de los que trae la app QuickSet de UEI.

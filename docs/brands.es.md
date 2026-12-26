# Marcas: por qué no está la lista y cómo hacer la tuya

Español · **[English](brands.md)**

El chip conoce **660 códigos de equipos** ([equipos-de-fabrica.tsv](../equipos-de-fabrica.tsv)), pero no de qué marca son. Esa lista sale de cruzar 29 listas y manuales públicos.
**No va incluida**: varios de esos documentos prohíben expresamente su reproducción, y no encontramos una lista equivalente con una licencia compatible con la de aquí. Publicamos nuestro programa, que baja
las listas públicas a tu computador y arma la tabla. Revisa que el uso de esos documentos esté permitido donde vives.

Córrelo desde la raíz de este repo:

```bash
sudo apt install poppler-utils                   # pdftotext
python3 -I exploracion/armar_marcas.py --bajar   # baja las listas y escribe marcas.tsv
```

Con el tiempo, algunos enlaces pueden dejar de servir: el programa avisa y sigue con los demás. Después, desde el repo de Home Assistant clonado al lado de este, corre `python3 actualizar_datos.py` para sumar las marcas a la integración.
Sin ellas todo funciona igual: el asistente prueba códigos por tipo de equipo. Fuentes y método: [marcas.md](../marcas.md).

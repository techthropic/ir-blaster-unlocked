# Brands: why the list is missing, and how to build yours

**[Español](brands.es.md)** · English

The chip knows **660 device codes** ([equipos-de-fabrica.tsv](../equipos-de-fabrica.tsv)) but not their brand names. The brand-to-code list comes from crossing 29 public lists and manuals.
**It is not included**: several of those documents expressly forbid reproduction, and we found no equivalent list under a license compatible with this one. What we publish is our own program, which downloads the
public lists to your computer and builds the table for you. Check that your use of those documents is allowed where you live.

Run it from the root of this repo:

```bash
sudo apt install poppler-utils                   # pdftotext
python3 -I exploracion/armar_marcas.py --bajar   # downloads the lists and writes marcas.tsv
```

Some of those links may die with time: the program warns and goes on with the rest. Then, from the Home Assistant repo cloned next to this one, run `python3 actualizar_datos.py` to add the brands to the integration.
Without them everything still works: the wizard tries codes by device type. Sources and method: [marcas.md](../marcas.md) (Spanish).

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Arma marcas.tsv y teclas.tsv: qué marca usa cada equipo de fábrica del chip UEI.

Lee equipos-de-fabrica.tsv y las listas de códigos guardadas en
terceros/listas-uei/ (fuera de git), y solo deja los códigos que el chip trae.
El método, las fuentes y las dudas están en marcas.md.

    python3 -I exploracion/armar_marcas.py              # rehace marcas.tsv y teclas.tsv
    python3 -I exploracion/armar_marcas.py --bajar      # baja las listas que falten
    python3 -I exploracion/armar_marcas.py --muestra 24 # filas al azar con su página de origen
    python3 -I exploracion/armar_marcas.py --concordancia  # ¿usan las listas la misma numeración?
    python3 -I exploracion/armar_marcas.py --descartes  # lo que las reglas quitaron por no ser una marca
    python3 -I exploracion/armar_marcas.py --lee hr-TC-1580-codes   # todo lo leído de una lista

Solo usa la biblioteca estándar y `pdftotext` (poppler-utils).
"""
import argparse
import collections
import hashlib
import html
import random
import re
import subprocess
import sys
import unicodedata
import urllib.request
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
LISTAS = RAIZ / "terceros" / "listas-uei"
HR = "https://www.hifi-remote.com/files/manuals/"

# Las fuentes se agrupan por quien publica la lista: dos manuales del mismo grupo NO son independientes.
# archivo: (grupo, url, opciones). Opciones:
#   cinco     códigos de 5 dígitos: qué familia indica el primero en ESE control (cambia entre modelos)
#   centrado  la marca va centrada en altura frente a sus códigos (tabla de Onkyo)
#   alto      (mín, máx) de la letra de los títulos de sección, en puntos
#   girada    el texto está girado 90 grados
#   desde     primera página con listas
FUENTES = {
    "hr-RC737M-codes": ("onkyo", HR + "RC737M-codes.pdf", dict(cinco="0S 1T 2V 3V 4A 7C", centrado=1)),
    "hr-URC-3940": ("one-for-all", HR + "URC-3940.pdf", dict(cinco="0S 1T 2V 3A")),
    "hr-URC-7955": ("one-for-all", HR + "URC-7955.pdf", dict(alto=(12, 16), desde=151)),
    "hr-URC-7962": ("one-for-all", HR + "URC-7962.pdf", dict(alto=(17, 21), desde=180)),
    "hr-URC-6440": ("one-for-all", HR + "URC-6440.pdf", dict(alto=(17, 21), desde=19)),
    "hr-URC-7140": ("one-for-all", HR + "URC-7140.pdf", dict(alto=(17, 21), desde=92)),
    "hr-URC-2981": ("one-for-all", HR + "URC-2981.pdf", dict(alto=(17, 28), desde=67)),
    "hr-URC-3661": ("one-for-all", HR + "URC-3661.pdf", dict(alto=(7, 9), desde=72)),
    "hr-URC-8350": ("one-for-all", HR + "URC-8350.pdf", dict(cinco="0S 1T 2V 3A", desde=132)),
    "hr-URC-8305": ("one-for-all", HR + "URC-8305.pdf", dict(alto=(47.5, 50), desde=262)),
    "hr-TC-1580-codes": ("one-for-all", HR + "TC-1580-codes.pdf", dict(alto=(9, 12))),
    "hr-OARI06G": ("audiovox", HR + "OARI06G.pdf", dict(alto=(6.5, 9), desde=65, girada=1)),
    "hr-URC-1067v3": ("cable-uei", HR + "URC-1067v3.pdf", dict(cinco="0S 1T 2V 3A")),
    "hr-URC-62440": ("cable-uei", HR + "URC-62440.pdf", dict(alto=(8, 30))),
    "hr-URC-2025": ("cable-uei", HR + "URC-2025.pdf", dict(alto=(6, 30))),
    "atlas-m1056": ("cable-uei", "https://letsrev.com/wp-content/uploads/2022/02/Atlas_OCAP_M1056.pdf",
                    dict(alto=(9, 14), desde=52, titulo="^Setup Codes for")),
    "hr-ATT-S30-S1A": ("att", HR + "ATT-S30-S1A.pdf", dict(cinco="1T 2A")),
    "directv-thd": ("directv", "https://images.thdstatic.com/catalog/pdfImages/2d/"
                    "2d6ef557-be00-4b52-9593-256d514472d3.pdf", dict(cinco="0S 1T 2V 3A")),
    "hr-DirecTV-RC65": ("directv", HR + "DirecTV-RC65.pdf", dict(cinco="0S 1T 2V 3A")),
    "insignia-rmt415": ("insignia", HR + "Insignia_NS-RMT415.pdf", dict(cinco="0S 1T 2V 3A")),
    "hr-Insignia_NS-RMT5D21-English": ("insignia", HR + "Insignia_NS-RMT5D21-English.pdf",
                                      dict(alto=(6, 9), desde=23)),
    "hr-Vizio_VUR8": ("vizio", HR + "Vizio_VUR8.pdf", dict(cinco="0S 1T 2V 3AC", desde=9)),
    "hr-URC-9960": ("one-for-all", HR + "URC-9960.pdf", dict(alto=(9, 11), desde=24, titulo="^Setup Codes for")),
    "hr-15-2138-codes": ("radioshack", HR + "15-2138-codes.pdf", dict(alto=(10, 13), titulo="^Setup Codes for")),
    "hr-15-2133": ("radioshack", HR + "15-2133.pdf", dict(alto=(9, 12), desde=44, titulo="^Setup Codes for")),
    "jp1-codes-tv": ("jp1", "https://hifi-remote.com/codes-tv.shtml", {}),
    "jp1-codes-cbl": ("jp1", "https://hifi-remote.com/codes-cbl.shtml", {}),
    "jp1-codes-vcr": ("jp1", "https://hifi-remote.com/codes-vcr.shtml", {}),
    "jp1-codes-amp": ("jp1", "https://hifi-remote.com/codes-amp.shtml", {}),
}
# Cuenta como una sola fuente lo que editó la propia UEI: One For All, su licencia en Norteamérica (Audiovox) y los
# controles de cable con «© Universal Electronics». Las tablas de hifi-remote salen, según su página, de manuales
# de One For All y Radio Shack, así que solo suman cuando no está ninguno de los dos.
DE_UEI = {"one-for-all", "audiovox", "cable-uei"}


def independientes(grupos):
    grupos = {"uei" if g in DE_UEI else g for g in grupos}
    return grupos - {"jp1"} if grupos & {"uei", "radioshack"} else grupos


# Familias: dentro de cada una el número no se repite entre los equipos del chip (se comprueba al correr).
FAMILIA = {"T": "T", "C": "S", "S": "S", "N": "S", "V": "V", "Y": "V", "R/M": "A", "A": "A", "D": "C", "H": "H", "M/A": "AC"}
TIPO = {"T": "tv", "C": "cable", "S": "satelite", "N": "otros", "V": "vcr", "Y": "dvd", "R/M": "audio",
        "A": "audio", "D": "cd", "H": "otros", "M/A": "audio"}

# Títulos de sección → familia. None = sección que no se usa (el modo es ambiguo o no es de estos equipos).
TITULOS = [
    (r"cable/dvr/pvr", "S"),
    (r"^setup codes for dvr/pvr", None),
    (r"dvr/pvr systems", None),
    (r"(tv|television)s? ?/ ?(dvd|vcr)|tv/vcr|combos?\b", None),
    
    (r"dvd|blu|vcr|video - (vcr|dvd)|magn|dvr|pvr|video recorder", "V"),
    (r"stb|s ?at\b|satellite|cbl|cable|vac\b|media$|stream|video ?accessor|set.top", "S"),
    (r"\bcd\b", "C"),
    (r"home ?automation", "H"),
    (r"audio|amp|tuner|receiver|stereo|dat\b|\bmd\b|sound", "A"),
    (r"laser|misc|phono|home|light|therm", None),
    (r"\btvs?\b|television", "T"),
]
TITULO = re.compile(
    r"^(setup codes? for .+|c[oó]d(es|igos): .+|.+ device codes.*|.+ code list|"
    r"tv|tvs|tv / .+|tvs / .+|stb|s ?at|sat dvb-t|cbl|vac|vcr|vcrs|vcrs / .+|dvd ?\*?|dvd / .+|amp|amp hi-?fi|tuner|cd|misc|laser|"
    r"dat|pvr|media|stream|blu ?/ ?dvd|audio|audio (amplifier|receiver|accessories) ?/|video accessories ?/|"
    r"cable ?/ ?c.ble|cable-satellite|(cable converter|cd player|dvd player|satellite receiver|receivers?.*|home automation|video accessorie|"
    r"laser ?disc.*|tuner.*|amplifier.*|tv/vcr combo)s?|satellite ?/.*)$", re.I)
VERBOSO = False
CODIGO = re.compile(r"^\.*\(?(\d{4,5}(?:[,.]\d{4,5})*)\)?[,.;*]*$")


def baja(nombre, url):
    destino = LISTAS / (nombre + (".html" if url.endswith("shtml") else ".pdf"))
    if destino.exists():
        return destino
    LISTAS.mkdir(parents=True, exist_ok=True)
    pedido = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
    datos = urllib.request.urlopen(pedido, timeout=120).read()
    destino.write_bytes(datos)
    from datetime import date
    with open(LISTAS / "descargas.tsv", "a") as f:
        f.write(f"{destino.name}\t{url}\t{date.today()}\t{hashlib.sha256(datos).hexdigest()}\n")
    return destino


def paginas(pdf, girada):
    texto = subprocess.run(["pdftotext", "-bbox", str(pdf), "-"], capture_output=True, text=True, check=True).stdout
    for pagina in re.findall(r"<page.*?</page>", texto, re.S):
        palabras = []
        for m in re.finditer(r'xMin="([\d.-]+)" yMin="([\d.-]+)" xMax="([\d.-]+)" yMax="([\d.-]+)">(.*?)</word>', pagina):
            a, b, c, d = map(float, m.groups()[:4])
            if girada:
                a, b, c, d = 5000 - d, a, 5000 - b, c
            palabras.append((a, b, c, d, unicodedata.normalize("NFKC", html.unescape(m[5]))))
        yield palabras


class Trozo:
    """Texto seguido dentro de un renglón: una marca, un grupo de códigos, un título o las dos primeras."""

    def __init__(self, palabras):
        self.x, self.y = palabras[0][0], min(p[1] for p in palabras)
        self.x2, self.y2 = palabras[-1][2], max(p[3] for p in palabras)
        self.alto = self.y2 - self.y
        self.medio = (self.y + self.y2) / 2
        self.texto = " ".join(p[4] for p in palabras)
        self.codigos = []
        self.coma = self.texto.rstrip().endswith(",")


def trozos(palabras):
    """Agrupa palabras en renglones y los corta en los huecos y donde una marca pasa a códigos."""
    renglones = []
    for p in sorted(palabras, key=lambda p: ((p[1] + p[3]) / 2, p[0])):
        medio, alto = (p[1] + p[3]) / 2, p[3] - p[1]
        for r in reversed(renglones[-8:]):
            if abs(r[0] - medio) < 0.3 * min(alto, r[1]) and max(alto, r[1]) < 1.8 * min(alto, r[1]):
                r[2].append(p)
                break
        else:
            renglones.append((medio, alto, [p]))
    salida = []
    for _, alto, ps in renglones:
        ps.sort()
        # «Marca......0123» llega como una sola palabra
        partidas = []
        for p in ps:
            m = re.match(r"^(.*?[^\d.])\.{3,}(\d{4,5},?)$", p[4])
            if m:
                partidas += [(p[0], p[1], p[0] + 1, p[3], m[1]), (p[2] - 1, p[1], p[2], p[3], m[2])]
            elif not re.fullmatch(r"[.\s]+", p[4]):
                partidas.append(p[:4] + (re.sub(r"^\.{3,}|\.{3,}$", "", p[4]),))
        if not partidas:
            continue
        grupo, grupos = [partidas[0]], []
        for p in partidas[1:]:
            es, era = bool(CODIGO.match(p[4])), bool(CODIGO.match(grupo[-1][4]))
            if p[0] - grupo[-1][2] > (1.5 if es and era else 0.9) * alto or es != era:
                grupos.append(grupo)
                grupo = [p]
            else:
                grupo.append(p)
        grupos.append(grupo)
        fila = []
        for g in grupos:
            t = Trozo(g)
            t.codigos = [c for p in g if CODIGO.match(p[4]) for c in re.split("[,.]", CODIGO.match(p[4])[1])]
            fila.append(t)
        salida.append(fila)
    return salida


def arregla_titulo(texto):
    """Las versalitas de Radio Shack llegan partidas: «S ETUP C ODES F OR CD P LAYERS»."""
    junto = re.sub(r"\s", "", texto).lower()
    if junto.startswith("setupcodesfor"):
        return "Setup Codes for " + re.sub(r"(cd|tvs?|laserdisc|satellite)(?=[a-z])", r"\1 ", junto[13:])
    return texto.strip()


def familia_de_titulo(texto):
    for patron, fam in TITULOS:
        if re.search(patron, texto, re.I):
            return fam
    return None


def lee_pdf(nombre, op):
    """Devuelve (marca, familia, número, página) de una lista en PDF."""
    leidos = []
    familia = None
    cinco = {x[0]: x[1:] for x in op.get("cinco", "").split()}
    ancho = 5 if cinco else 4
    for n, palabras in enumerate(paginas(LISTAS / (nombre + ".pdf"), op.get("girada")), 1):
        if n < op.get("desde", 1):
            continue
        filas = trozos(palabras)
        todos = [t for f in filas for t in f]
        titulos = []
        if not cinco:
            for f in filas:
                for i, t in enumerate(f):
                    texto = arregla_titulo(t.texto)
                    if not t.codigos and op["alto"][0] <= t.alto <= op["alto"][1] and TITULO.match(texto) \
                            and re.search(op.get("titulo", ""), texto, re.I):
                        # una marca que se llama igual que un título tiene códigos a su derecha
                        u = f[i + 1] if i + 1 < len(f) else None
                        if not (u and u.codigos and u.x - t.x2 < 12 * t.alto):
                            t.texto = texto
                            titulos.append(t)
        filas_c = []
        if op.get("centrado"):
            filas_c = lee_centrado(todos)
        else:
            filas_c = lee_alineado(filas, titulos, ancho)
        if cinco:
            for marca, codigos, _ in filas_c:
                for c in codigos:
                    for fam in cinco.get(c[0], "") if len(c) == 5 else "":
                        leidos.append((marca, fam, c[1:], n))
            continue
        if VERBOSO:
            print(nombre, n, [(int(t.x), int(t.y), t.texto, familia_de_titulo(t.texto)) for t in titulos], file=sys.stderr)
        # orden de lectura: por columnas, y un título que ocupa todo el ancho abre bloque nuevo
        columnas = []
        for _, _, t in sorted(filas_c, key=lambda r: r[2].x):
            if not columnas or t.x - columnas[-1] > 8 * t.alto:
                columnas.append(t.x)
        def columna(x):
            return max([i for i, c in enumerate(columnas) if c <= x + 1] or [0])
        cortes = [t for t in titulos if not any(abs(r[2].medio - t.medio) < t.alto * 0.7 for r in filas_c)
                  and all(familia_de_titulo(u.texto) == familia_de_titulo(t.texto)
                          for u in titulos if abs(u.medio - t.medio) < t.alto)]
        cortes = [t for t in cortes if ancho_completo(t, filas_c)]
        def clave(t):
            return (sum(c.medio < t.medio for c in cortes), columna(t.x), t.medio)
        eventos = [((sum(c.medio < t.medio for c in cortes) + 1, -1, 0) if t in cortes else clave(t), 0, t) for t in titulos]
        eventos += [(clave(r[2]), 1, r) for r in filas_c]
        for _, clase, e in sorted(eventos, key=lambda e: (e[0], e[1])):
            if clase == 0:
                familia = familia_de_titulo(e.texto)
            elif familia:
                leidos += [(e[0], familia, c, n) for c in e[1] if len(c) == 4]
    return leidos


def ancho_completo(t, filas):
    """¿Hay listas en otra columna, por encima y por debajo del título? Entonces el título es solo de su columna."""
    otras = [r[2] for r in filas if abs(r[2].x - t.x) > 20 * r[2].alto]
    arriba = min((t.medio - r.medio for r in otras if r.medio < t.medio), default=999)
    abajo = min((r.medio - t.medio for r in otras if r.medio > t.medio), default=999)
    return arriba + abajo > 3 * max([r.alto for r in otras], default=0)


def lee_alineado(filas, titulos, ancho):
    """Marca y códigos en el mismo renglón; los renglones siguientes sin marca continúan la anterior."""
    salida, previos, sueltos = [], [], []
    for f in filas:
        for i, t in enumerate(f):
            if t in titulos:
                continue
            utiles = [c for c in t.codigos if len(c) == ancho]
            if not t.codigos:
                if not (i + 1 < len(f) and f[i + 1].codigos):
                    sueltos.append(t)
                continue
            marca = None
            if i and not f[i - 1].codigos and f[i - 1] not in titulos and t.x - f[i - 1].x2 < 60 * t.alto:
                marca = f[i - 1]
            if marca is not None:
                nombre = marca.texto
                fila = [nombre, utiles, marca]
                salida.append(fila)
                previos.append((t, fila))
            else:
                cerca = [(t.medio - p.medio, k) for k, (p, _) in enumerate(previos)
                         if 0 < t.medio - p.medio < 2.3 * t.alto and (abs(t.x - p.x) < 1.5 * t.alto or abs(t.x2 - p.x2) < 0.6 * t.alto)]
                if cerca:
                    fila = previos[min(cerca)[1]][1]
                    fila[1] += utiles
                    previos.append((t, fila))
    # nombres partidos en dos renglones: el trozo suelto va con el renglón más cercano; si hay sangría, con el de encima
    def pegado(arriba, abajo):
        return (-1 < abajo.x - arriba.x < 0.9 * abajo.alto and abs(arriba.alto - abajo.alto) < 1
                and 0 < abajo.medio - arriba.medio < 1.35 * abajo.alto + 1)
    arriba, abajo = {}, {}
    for s in sueltos:
        encima = min((f for f in salida if pegado(f[2], s)), key=lambda f: s.medio - f[2].medio, default=None)
        debajo = min((f for f in salida if pegado(s, f[2])), key=lambda f: f[2].medio - s.medio, default=None)
        if debajo and (debajo[2].x - s.x > 1.2 or not encima
                       or debajo[2].medio - s.medio <= 1.05 * (s.medio - encima[2].medio) and s.x - encima[2].x < 1.2):
            arriba[id(debajo)] = s.texto
        elif encima:
            abajo[id(encima)] = s.texto
    for f in salida:
        if id(f) not in arriba:
            con_sangria = [g for g in salida if g is not f and pegado(g[2], f[2]) and f[2].x - g[2].x > 1.2]
            if con_sangria:
                arriba[id(f)] = con_sangria[0][0]
    res = []
    for f in salida:
        nombre = f[0]
        if id(f) in arriba:
            nombre = arriba[id(f)] + "\t" + nombre
        elif id(f) in abajo:
            nombre += "\n" + abajo[id(f)]
        res.append((nombre, f[1], f[2]))
    return res


def lee_centrado(todos):
    """Celdas con la marca a media altura. Una celda termina en el renglón que no acaba en coma."""
    codigos = sorted((t for t in todos if t.codigos), key=lambda t: (round(t.x / 40), t.medio))
    marcas = [t for t in todos if not t.codigos]
    salida, celda = [], []
    for i, t in enumerate(codigos):
        celda.append(t)
        sigue = codigos[i + 1] if i + 1 < len(codigos) else None
        if t.coma and sigue and abs(sigue.x - t.x) < 15 and 0 < sigue.medio - t.medio < 2.2 * t.alto:
            continue
        medio = (celda[0].medio + celda[-1].medio) / 2
        cerca = [m for m in marcas if 0 < celda[0].x - m.x < 130 and abs(m.medio - medio) < 0.45 * t.alto]
        if cerca and not t.coma:
            m = max(cerca, key=lambda m: m.x)
            salida.append((m.texto, [c for u in celda for c in u.codigos], m))
        celda = []
    return salida


def lee_html(nombre):
    texto = (LISTAS / (nombre + ".html")).read_text(errors="replace")
    fam = {"TV": "T", "CBL": "S", "CABLE": "S", "SAT": "S", "V/A": "S", "VCR": "V", "DVD": "V", "AMP": "A", "CD": "C",
           "AUDIO": "A", "HOME": "H"}
    for linea in re.sub(r"<[^>]*>", " ", texto).split("\n"):
        m = re.match(r"\s*(TV|CBL|CABLE|SAT|V/A|VCR|DVD|AMP|CD|HOME)\s+(\S.*?)\s+((?:\d{4}[, ]*)+)\s*$", html.unescape(linea))
        if m:
            for c in re.findall(r"\d{4}", m[3]):
                yield m[2], fam[m[1]], c, 0


# trozos de un nombre partido que no se pudo unir: no dicen de quién es el código
GENERICAS = set("""industries electronics technology technologies electronique solutions system systems vision star electric atlanta sound audio digital
services receivers cooperative network fiber telecommunications telephone company communications scientific experience example
television video cable satellite home world show media kardon packard commercial""".split()) | {"telephone company", "telephone cooperative"}


# segundo renglón de un título de sección
ROTULOS = {"converters", "amplifiers", "receivers", "computers", "amp/tuners", "controlled by the tv", "controlled by the vcr",
           "controlled by dvd", "and vcr code"}


def es_marca(nombre):
    """Descarta trozos de instrucciones y listas de modelos que cayeron al lado de un número."""
    if not re.search(r"[^\W\d_]", nombre) or len(nombre) > 50 or len(nombre.split()) > 6:
        return False
    if re.search(r"\d{3}\w*,|[a-z]\d{4}$|^[A-Z]+\d+[A-Z]? [A-Z]|/$|^.$|, ?and |[a-z]{3}\. |page \d|\bmodo?\b|\bcodes?\b|\bremote control\b|^Setup for|^Example|[A-Z]{3,}\d\w*, |[()]", nombre):
        return False
    if nombre.lower() in GENERICAS | ROTULOS or TITULO.match(nombre):
        return False
    # en minúscula solo empiezan nombres como iLive, jWin, e:max o de Graaf
    return not nombre[0].islower() or bool(re.match(r"[a-z]{1,4}[A-Z:\d-]|de [A-Z]", nombre))


DESCARTES = collections.Counter()  # (nombre, familia, número) que no es marca → en cuántos sitios salió


CORTADAS = []


def une_partidos(datos):
    """Un nombre en dos renglones llega como «A\\tB» (códigos en el segundo) o «A\\nB» (en el primero).

    Se unen si el conjunto ya sale entero en otra parte, o si el trozo que tiene los códigos no es una marca
    por su cuenta. Así «Balanced Audio / Technology» se une y «Naim / New Acoustic» no.
    """
    veces = collections.Counter()
    for filas in datos.values():
        veces.update({clave_marca(limpia(r[0])) for r in filas if not re.search(r"[\n\t]", r[0])})
    for n, filas in datos.items():
        nuevas = []
        for m, *resto in filas:
            if re.search(r"[\n\t]", m):
                a, sep, b = re.split(r"([\n\t])", m)[:3]
                if a.endswith("-") and b[:1].islower():
                    junto = limpia(a[:-1] + b)
                else:
                    junto = limpia(a + ("" if a.endswith(("/", "-")) else " ") + b)
                propio = limpia(a if sep == "\n" else b)
                abierto = a.endswith(("&", "/", "-", " of"))
                es_propia = veces[clave_marca(propio)] and propio.lower() not in GENERICAS and not abierto
                m = propio if (es_propia or b.endswith("/") or TITULO.match(a) or a.lower() in ROTULOS) \
                    and not veces[clave_marca(junto)] else junto
            m = re.split(r"(?: HD)? models?\b| \(most", limpia(m))[0]
            if es_marca(m):
                nuevas.append((m, *resto))
            else:
                DESCARTES[(m, *resto[:2])] += 1
        datos[n] = nuevas
    return datos


def limpia(marca):
    marca = re.sub(r"\.{2,}", " ", marca)
    marca = re.sub(r"[\s.,:*•|]+$", "", re.sub(r"^[\s.,:*•|]+", "", marca))
    return re.sub(r"\s+", " ", marca).replace("’", "'")


def clave_marca(marca):
    """Une «Harman/Kardon» y «HARMAN KARDON», no marcas distintas: solo quita signos, espacios y mayúsculas."""
    return re.sub(r"[^\w+@&]", "", marca.casefold())


def lee_todo(solo=None):
    datos = {}
    for nombre, (grupo, url, op) in FUENTES.items():
        if solo and nombre != solo:
            continue
        es_html = url.endswith("shtml")
        if not (LISTAS / (nombre + (".html" if es_html else ".pdf"))).exists():
            print(f"falta {nombre}: corre con --bajar", file=sys.stderr)
            continue
        crudo = lee_html(nombre) if es_html else lee_pdf(nombre, op)
        datos[nombre] = list(crudo)
    return une_partidos(datos)


def lee_chip():
    chip, repetidos = {}, []
    for linea in (RAIZ / "equipos-de-fabrica.tsv").read_text().splitlines()[1:]:
        if not linea.strip():
            continue
        codigo = linea.split("\t")[1]
        letra, numero = codigo[:-4], codigo[-4:]
        for f in FAMILIA[letra]:
            if chip.get((f, numero), codigo) != codigo:
                repetidos.append((chip[(f, numero)], codigo))
            chip[(f, numero)] = codigo
    return chip, repetidos


def arma(datos, chip):
    marcas = collections.defaultdict(lambda: collections.defaultdict(set))
    formas = collections.defaultdict(collections.Counter)
    for nombre, filas in datos.items():
        for marca, fam, numero, pagina in filas:
            k = clave_marca(marca)
            formas[k][marca] += 1
            if (fam, numero) in chip:
                marcas[(k, chip[fam, numero])][FUENTES[nombre][0]].add((nombre, pagina, marca))
    def forma(k):
        # la más usada, y a igualdad la que mezcla mayúsculas y minúsculas
        return max(formas[k].items(), key=lambda f: (f[1] * (1 if f[0].isupper() and len(f[0]) > 4 else 3), f[0]))[0]
    # «General» C0476 en una sola lista, cuando «General Instrument» C0476 sale en varias: es el mismo nombre cortado
    grupos = collections.defaultdict(set)
    for (k, _), g in marcas.items():
        grupos[k] |= set(g)
    largas = collections.defaultdict(list)
    for (k, c), g in marcas.items():
        if len(g) > 1:
            largas[c].append(k)
    cortadas = [(k, c) for (k, c) in marcas if len(grupos[k]) <= 2 and len(k) > 3 and " " not in forma(k)
                and any(k != l and " " in forma(l) and (l.startswith(k) or l.endswith(k)) for l in largas[c])]
    for k in cortadas:
        CORTADAS.append((forma(k[0]), k[1]))
        del marcas[k]
    return {(forma(k), c): g for (k, c), g in marcas.items()}


def concordancia(datos):
    """¿Usan todas las listas la misma numeración? Compara cada una con las de otros grupos, y con marcas barajadas."""
    por_grupo = collections.defaultdict(lambda: collections.defaultdict(set))
    for n, filas in datos.items():
        for m, f, c, _ in filas:
            por_grupo[FUENTES[n][0]][(clave_marca(m), f)].add(c)
    print("lista\tcódigos comparables\t% que repite otro grupo\t% con la marca barajada")
    for n, filas in datos.items():
        otros = collections.defaultdict(set)
        for g in set(por_grupo) - {FUENTES[n][0], "jp1"}:
            for k, v in por_grupo[g].items():
                otros[k] |= v
        propios = collections.defaultdict(set)
        for m, f, c, _ in filas:
            propios[(clave_marca(m), f)].add(c)
        ks = sorted(k for k in propios if k in otros)
        azar = random.Random(1)
        total = sum(len(propios[k]) for k in ks)
        si = sum(len(propios[k] & otros[k]) for k in ks)
        no = sum(len(propios[k] & otros[azar.choice([q for q in ks if q[1] == k[1]])]) for k in ks)
        print(n, total, round(100 * si / total, 1), round(100 * no / total, 1), sep="\t")


def letra(codigo):
    return codigo[:-4]




# Nombres cortos de las teclas, traducidos de com.uei.control.core.ao (app QuickSet de UEI). Clave: primer código de la tira.
TECLAS = {
    0x01: "Encendido|Encender|Apagar|Canal +|Canal −|Volumen +|Volumen −|Silencio|1|2|3|4|5|6|7|8|9|0|Enter de canal|+100"
          "|Último canal|Entrada|Externa|Reproducir|Detener|Pausa|Retroceder|Adelantar|Grabar|Saltar adelante|Saltar atrás"
          "|Volver al vivo|Menú|Menú de ajustes|Guía|Salir|Atrás|Arriba|Abajo|Izquierda|Derecha|OK|Página +|Página −"
          "|Favorito|Info|Formato de imagen|SAP (audio alterno)|Surround|Cámara lenta|Separador|Aleatorio|PIP encender"
          "|PIP apagar|PIP congelar|PIP intercambiar|PIP mover|PIP entrada|PIP canal +|PIP canal −|PIP múltiple"
          "|Entrada 1|Entrada 2|Entrada 3|Entrada 4|Entrada 5|Entrada 6|Entrada 7|Entrada 8|Entrada 9|Entrada 10"
          "|Lista de canales|HDMI 1|HDMI 2|HDMI 3|HDMI 4|Rojo|Verde|Amarillo|Azul|HDMI 5|A|B|C|D|Internet|Aplicaciones"
          "|Enlace|3D|Modo de imagen|Modo de sonido|Borrar o cancelar|En espera|Temporizador de apagado|Abrir o expulsar"
          "|Menú del grabador|Menú emergente|Menú de títulos|Salto rápido|Repetir lo último|Día +|Día −|Subtítulos"
          "|Velocidad de grabación|Grabaciones|Teletexto encender|Teletexto apagar|Teletexto retener|Teletexto mezclar"
          "|Teletexto ampliar|Hora|Teletexto actualizar|Teletexto índice|Teletexto revelar|Blanco|Morado|TV/TV digital"
          "|TV digital|TV analógica|-/-- (dos cifras)|Inicio|Interactivo|Servicios|Blu-ray|PC|Componente 1|Componente 2"
          "|Componente 3|DVI 1|DVI 2|Juego|Auxiliar 2|Auxiliar 3|Netflix|Vudu|Ayuda|Detener grabación",
    0xB0: "SD|11|12|Datos|Terrestre analógica|Terrestre digital|Satélite de difusión|Satélite de comunicaciones|Elegir sintonizador"
          + "".join(f"|Analógico {n}" for n in range(1, 13)) + "".join(f"|Digital {n}" for n in range(1, 13))
          + "".join(f"|Satélite de difusión {n}" for n in range(1, 13))
          + "".join(f"|Satélite de comunicaciones {n}" for n in range(1, 13))
          + "|Información del programa|Navegar programas|Ver grabaciones programadas|Eliminar|Girar a la derecha"
          "|Girar a la izquierda|Centrar giro|Skype|Diferir (time slip)|Radio o TV/Radio|Programa por contador|Marcar capítulo",
}
# Vistas funcionar en dos televisores Samsung de la casa el 2026-12-25. 4c (HDMI 4) no hizo nada en ellos.
CONFIRMADAS = {0x02, 0x03, 0x06, 0x07, 0x08, 0x49, 0x4A, 0x4B}


def escribe_teclas():
    with open(RAIZ / "teclas.tsv", "w") as f:
        f.write("codigo\tnombre\testado\n")
        for inicio, nombres in TECLAS.items():
            for c, nombre in enumerate(nombres.split("|"), inicio):
                f.write(f"{c:02x}\t{nombre}\t{'confirmada' if c in CONFIRMADAS else 'supuesta'}\n")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--bajar", action="store_true")
    p.add_argument("--muestra", type=int, metavar="N")
    p.add_argument("--operadores", action="store_true", help="la muestra incluye lo que solo trae Insignia")
    p.add_argument("--solo-una", action="store_true", help="la muestra sale de las filas con una sola fuente")
    p.add_argument("--semilla", type=int, default=1)
    p.add_argument("--concordancia", action="store_true")
    p.add_argument("--descartes", action="store_true")
    p.add_argument("--lee", metavar="LISTA")
    a = p.parse_args()
    if a.bajar:
        for nombre, (_, url, _) in FUENTES.items():
            try:
                baja(nombre, url)
            except OSError as e:
                print(f"AVISO: no se pudo bajar {nombre} ({e}). Sigo sin esa lista: {url}", file=sys.stderr)
    if a.lee:
        for fila in lee_todo(a.lee)[a.lee]:
            print(*fila, sep="\t")
        return
    datos = lee_todo()
    if not any(datos.values()):
        sys.exit("No hay ninguna lista: córrelo antes con --bajar. No se escribió nada.")
    if a.concordancia:
        concordancia(datos)
        return
    chip, repetidos = lee_chip()
    if repetidos:
        print("AVISO, el mismo número en dos tipos de una familia:", repetidos)
    fuera = sorted({(m, chip[f, c]) for m, f, c in DESCARTES if (f, c) in chip})
    if a.descartes:
        for d in fuera:
            print(*d, sep="\t")
        return
    filas = arma(datos, chip)
    if not a.muestra:
        print(f"quitadas por no ser marca: {len(fuera)} filas, {len({d[0] for d in fuera})} textos distintos")
        print(f"quitadas por ser un nombre cortado de otro: {len(CORTADAS)}:", *sorted(CORTADAS))
    if a.muestra:
        for (marca, codigo), g in random.Random(a.semilla).sample(
                [f for f in sorted(filas.items()) if (a.operadores or set(f[1]) != {"insignia"})
                 and not (a.solo_una and len(independientes(f[1])) > 1)], a.muestra):
            print(marca, codigo, *sorted(random.Random(a.semilla).sample(sorted(x for s in g.values() for x in s), 1)), sep="\t")
        return
    salida = []
    for (marca, codigo), g in filas.items():
        salida.append((marca, TIPO[letra(codigo)], codigo, " ".join(sorted(g)), "varias" if len(independientes(g)) > 1 else "una"))
    salida.sort(key=lambda f: (f[0].casefold(), f[2]))
    with open(RAIZ / "marcas.tsv", "w") as f:
        f.write("marca\ttipo\tcodigo\tfuentes\tconfianza\n")
        f.writelines("\t".join(x) + "\n" for x in salida)
    escribe_teclas()
    print("leído por lista:", {n: len(set(r[:3] for r in d)) for n, d in datos.items()})
    equipos = set(chip.values())
    con = collections.defaultdict(set)
    for f in salida:
        con[f[2]].add(f[4])
    print(f"{len(salida)} filas, {len({f[0] for f in salida})} marcas, {sum(f[4] == 'varias' for f in salida)} con varias fuentes")
    print("tipo\tequipos\tcon marca\tcon varias\tsin marca")
    for t in sorted(set(map(letra, equipos))):
        cs = [c for c in equipos if letra(c) == t]
        print(t, len(cs), sum(c in con for c in cs), sum("varias" in con[c] for c in cs if c in con), sum(c not in con for c in cs), sep="\t")
    print("total", len(equipos), len(con), sum("varias" in v for v in con.values()), len(equipos) - len(con), sep="\t")
    print("sin marca:", *sorted(c for c in equipos if c not in con))
    pares = {(f[0], f[2]): f for f in salida}
    for marca, codigo in [("Samsung", "T0812"), ("Samsung", "T2051"), ("Sony", "T0000"), ("Panasonic", "T0250")]:
        print("comprobación", marca, codigo, pares.get((marca, codigo), ("FALTA",))[3:])


if __name__ == "__main__":
    main()

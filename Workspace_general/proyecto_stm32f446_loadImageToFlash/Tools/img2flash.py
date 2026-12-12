#!/usr/bin/env python3
"""
img2flash.py - Imagenes -> headers C para LoadImageToFlash (W25Q128).

Genera, por imagen, Core/Inc/imagenes/img_<nombre>.h con los BYTES EXACTOS
que quedan en la Flash: RGB565 con el byte alto primero (el orden en que el
ILI9341 recibe por SPI). El cargador los graba con W25Q_UINT8, sin
intercambiar nada, y el programa principal los lee igual y se los pasa a
tft_draw_buffer(). El header trae ancho, alto, formato, largo y el CRC-32
(el de zlib.crc32) de esos bytes.

Entradas:
  - Headers viejos de Arduino (instr.h, header.h, ...): concatena los arrays
    *_FST/SND/TRD/FTH_QUARTER en orden y toma ancho y alto del comentario
    "// Image Width: W Height: H". Casos especiales:
      header.h  graba HEADER_IMAGE_BYTES_LENGTH bytes (barra de 240x33 + 5
                iconos de 28x15); avisa si el relleno que sigue no es 0xFFFF.
      mFrame.h  trae mas valores que W x H: descarta el relleno del final
                (tiene que ser un unico valor repetido).
  - PNG/JPG/BMP/WEBP nuevos, con las opciones de tamano de img2c.py:
    encajar (default, mantiene la proporcion), --cover (llena y recorta) o
    --stretch (deforma). 240x320 por defecto. Lo transparente queda negro.
    Los originales de las imagenes nuevas del mapa estan en Tools/imagenes/.

Salidas opcionales (en Tools/salida/, que no se versiona):
  --bin  img_<nombre>.bin con los bytes exactos de la Flash
  --png  img_<nombre>.png de previsualizacion (de HEADER: la barra y los 5
         iconos por separado)

Uso:
  python Tools/img2flash.py --todas [--bin] [--png]
      regenera las 10 imagenes del mapa: las 8 del sketch viejo desde
      Proyecto_arduino y las 2 nuevas (SPLASH y USERSET) desde Tools/imagenes
  python Tools/img2flash.py foto.png -n mi_foto [--cover] [-W 240 -H 320] [--bin] [--png]
  python Tools/img2flash.py viejo.h -n nombre [--bin] [--png]

Requiere Pillow solo para PNG/JPG/BMP y para --png.
"""
import argparse
import os
import re
import sys
import zlib

# Carpetas (este script vive en Workspace_general/LoadImageToFlash/Tools)
TOOLS = os.path.dirname(os.path.abspath(__file__))
PROYECTO = os.path.normpath(os.path.join(TOOLS, ".."))
REPO = os.path.normpath(os.path.join(PROYECTO, "..", ".."))
DIR_HEADERS = os.path.join(PROYECTO, "Core", "Inc", "imagenes")
DIR_SALIDA = os.path.join(TOOLS, "salida")
DIR_ORIGINALES = os.path.join(TOOLS, "imagenes")
ARDUINO = os.path.join(REPO, "Proyecto_arduino", "main", "M25Q64 Flash scripts", "LoadImageToFlash")

FORMATO_RGB565_BE = 1          # FMAP_FMT_RGB565_BE de flash_map.h
DATOS_MAX = 0x40000 - 0x1000   # FMAP_DATOS_MAX: 258048 bytes por slot

# HEADER: barra de 240x33 y 5 iconos de 28x15 (flash_map.h)
BAT_ANCHO, BAT_ALTO, BAT_CANT = 28, 15, 5
BAT_NOMBRES = ["cargando", "4_rayas", "3_rayas", "2_rayas", "1_raya"]

# --todas: (header viejo, nombre nuevo). El id de cada una esta en flash_map.h
RECETAS = [
    ("instr.h", "instr"),
    ("induc.h", "induc"),
    ("qmeter.h", "qmeter"),
    ("sig.h", "sig"),
    ("mBack.h", "mback"),
    ("mFrameEntire.h", "mframe_entire"),
    ("header.h", "header"),
    ("mFrame.h", "mframe"),
]

# --todas, imagenes nuevas: (original en Tools/imagenes, nombre nuevo, ancho,
# alto). Ya miden 240x240: se convierten sin escalar.
RECETAS_NUEVAS = [
    ("InducQGen_240x240.png", "splash", 240, 240),        # FMAP_ID_SPLASH
    ("userSettings_240x240.webp", "userset", 240, 240),   # FMAP_ID_USERSET
]

ORDEN_FRAGMENTOS = {"FST": 0, "SND": 1, "TRD": 2, "FTH": 3}


class ErrorConversion(Exception):
    pass


# ------------------------------------------------------------------ comun
def rgb565(r, g, b):
    """24 bits (8-8-8) -> 16 bits (5-6-5), por truncamiento como img2c.py"""
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def expandir565(c):
    """16 bits -> (r, g, b) de 8 bits, repitiendo los bits altos"""
    r5, g6, b5 = (c >> 11) & 0x1F, (c >> 5) & 0x3F, c & 0x1F
    return ((r5 << 3) | (r5 >> 2), (g6 << 2) | (g6 >> 4), (b5 << 3) | (b5 >> 2))


def a_bytes_be(valores):
    """valores RGB565 nativos -> bytes con el byte alto primero"""
    out = bytearray(len(valores) * 2)
    for i, v in enumerate(valores):
        out[2 * i] = (v >> 8) & 0xFF
        out[2 * i + 1] = v & 0xFF
    return bytes(out)


def de_bytes_be(datos):
    return [(datos[i] << 8) | datos[i + 1] for i in range(0, len(datos) - 1, 2)]


def crc32(datos):
    return zlib.crc32(datos) & 0xFFFFFFFF


def rel(ruta):
    """ruta relativa al repo, con '/' (para los comentarios)"""
    try:
        return os.path.relpath(ruta, REPO).replace(os.sep, "/")
    except ValueError:
        return ruta.replace(os.sep, "/")


class Imagen:
    """Lo que va a la Flash: ancho x alto de la imagen principal y los bytes"""

    def __init__(self, nombre, ancho, alto, datos, origen, notas=None):
        self.nombre = nombre
        self.ancho = ancho
        self.alto = alto
        self.datos = bytes(datos)
        self.origen = origen
        self.notas = notas or []

    @property
    def crc(self):
        return crc32(self.datos)


# ------------------------------------------------------------------ headers viejos
RE_DIM = re.compile(r"Image\s+Width:\s*(\d+)\s+Height:\s*(\d+)")
RE_ARRAY = re.compile(r"const\s+uint16_t\s+(\w+)\s*\[\s*\]\s*(?:PROGMEM\s*)?=\s*\{(.*?)\}\s*;", re.S)
RE_HEX = re.compile(r"0[xX]([0-9A-Fa-f]{1,4})\b")
RE_DEFINE = re.compile(r"^\s*#define\s+(\w+)\s+(.+?)\s*$", re.M)
RE_EXPR = re.compile(r"^[\d\s()+*/-]+$")


def evaluar_defines(texto):
    """#define con expresiones enteras simples (los de header.h)"""
    crudos = dict(RE_DEFINE.findall(texto))
    valores = {}

    def valor(nombre, profundidad=0):
        if nombre in valores:
            return valores[nombre]
        if profundidad > 10 or nombre not in crudos:
            raise ErrorConversion("no se puede evaluar #define %s" % nombre)
        expr = re.sub(r"//.*", "", crudos[nombre])
        expr = re.sub(r"[A-Za-z_]\w*", lambda m: str(valor(m.group(0), profundidad + 1)), expr)
        if not RE_EXPR.match(expr):
            raise ErrorConversion("#define %s no es una expresion entera: %s" % (nombre, expr))
        v = eval(expr.replace("/", "//"), {"__builtins__": {}}, {})  # solo digitos y + - * / ( )
        valores[nombre] = v
        return v

    return {n: valor(n) for n in crudos}


def leer_header_viejo(ruta, nombre):
    with open(ruta, encoding="utf-8", errors="replace") as f:
        texto = f.read()
    m = RE_DIM.search(texto)
    if not m:
        raise ErrorConversion("%s: falta el comentario 'Image Width: W Height: H'" % rel(ruta))
    ancho, alto = int(m.group(1)), int(m.group(2))

    arrays = RE_ARRAY.findall(texto)
    if not arrays:
        raise ErrorConversion("%s: no hay arrays 'const uint16_t ...[] = { ... };'" % rel(ruta))

    def clave(par):
        sufijo = re.search(r"_(FST|SND|TRD|FTH)_", par[1][0] + "_")
        return (sufijo is None, ORDEN_FRAGMENTOS[sufijo.group(1)] if sufijo else par[0])

    arrays = [a for _, a in sorted(enumerate(arrays), key=clave)]
    valores = []
    for _, cuerpo in arrays:
        valores.extend(int(h, 16) for h in RE_HEX.findall(cuerpo))
    notas = ["fragmentos: %s" % ", ".join("%s (%d)" % (n, len(RE_HEX.findall(c))) for n, c in arrays)]

    defines = evaluar_defines(texto) if "#define" in texto else {}
    if "HEADER_IMAGE_BYTES_LENGTH" in defines:
        # header.h: la barra y los iconos de bateria; despues, relleno
        n_bytes = defines["HEADER_IMAGE_BYTES_LENGTH"]
        iconos = defines.get("BATTERY_STATES_FRAGMENT_BYTES_LENGTH", 0)
        if iconos != BAT_ANCHO * BAT_ALTO * BAT_CANT * 2:
            raise ErrorConversion("%s: BATTERY_STATES_FRAGMENT_BYTES_LENGTH = %d, se esperaba %d"
                                  % (rel(ruta), iconos, BAT_ANCHO * BAT_ALTO * BAT_CANT * 2))
        if n_bytes % 2 or (n_bytes - iconos) % (2 * ancho):
            raise ErrorConversion("%s: HEADER_IMAGE_BYTES_LENGTH = %d no cierra con ancho %d"
                                  % (rel(ruta), n_bytes, ancho))
        n = n_bytes // 2
        if len(valores) < n:
            raise ErrorConversion("%s: trae %d valores y HEADER_IMAGE_BYTES_LENGTH pide %d"
                                  % (rel(ruta), len(valores), n))
        resto = valores[n:]
        if any(v != 0xFFFF for v in resto):
            print("AVISO %s: el relleno despues de los %d valores no es todo 0xFFFF" % (rel(ruta), n))
        alto_barra = (n_bytes - iconos) // 2 // ancho
        notas.append("comentario %dx%d (%d valores); se graban HEADER_IMAGE_BYTES_LENGTH = %d bytes: "
                     "barra %dx%d + %d iconos de %dx%d; se descartan %d valores de relleno 0xFFFF"
                     % (ancho, alto, ancho * alto, n_bytes, ancho, alto_barra, BAT_CANT, BAT_ANCHO,
                        BAT_ALTO, len(resto)))
        return Imagen(nombre, ancho, alto_barra, a_bytes_be(valores[:n]), rel(ruta), notas)

    n = ancho * alto
    if len(valores) < n:
        raise ErrorConversion("%s: trae %d valores y %dx%d necesita %d" % (rel(ruta), len(valores), ancho, alto, n))
    if len(valores) > n:
        resto = valores[n:]
        if len(set(resto)) != 1:
            raise ErrorConversion("%s: trae %d valores, %d mas que %dx%d, y no son un relleno uniforme"
                                  % (rel(ruta), len(valores), len(resto), ancho, alto))
        notas.append("trae %d valores: se descartan los %d del final, relleno 0x%04X"
                     % (len(valores), len(resto), resto[0]))
    return Imagen(nombre, ancho, alto, a_bytes_be(valores[:n]), rel(ruta), notas)


# ------------------------------------------------------------------ PNG / JPG / BMP
def _pil():
    try:
        from PIL import Image
    except ImportError:
        raise ErrorConversion("hace falta Pillow: python -m pip install pillow")
    return Image


def escalar(img, ancho, alto, modo):
    """fit (encajar) / cover / stretch, igual que img2c.py"""
    Image = _pil()
    try:
        resample = Image.Resampling.LANCZOS
    except AttributeError:  # Pillow < 9.1
        resample = Image.LANCZOS
    if modo == "stretch":
        return img.resize((ancho, alto), resample)
    if modo == "cover":
        src_ratio = img.width / img.height
        dst_ratio = ancho / alto
        if src_ratio > dst_ratio:
            nh = alto
            nw = round(nh * src_ratio)
        else:
            nw = ancho
            nh = round(nw / src_ratio)
        img = img.resize((nw, nh), resample)
        left = (nw - ancho) // 2
        top = (nh - alto) // 2
        return img.crop((left, top, left + ancho, top + alto))
    img = img.copy()
    img.thumbnail((ancho, alto), resample)
    return img


def pixeles(img):
    try:
        return list(img.get_flattened_data())  # Pillow >= 12
    except AttributeError:
        return list(img.getdata())             # Pillow < 12


def leer_imagen(ruta, nombre, ancho, alto, modo):
    Image = _pil()
    img = Image.open(ruta)
    if img.mode in ("RGBA", "LA") or (img.mode == "P" and "transparency" in img.info):
        rgba = img.convert("RGBA")
        fondo = Image.new("RGBA", rgba.size, (0, 0, 0, 255))
        img = Image.alpha_composite(fondo, rgba)
    img = escalar(img.convert("RGB"), ancho, alto, modo)
    w, h = img.size
    valores = [rgb565(r, g, b) for (r, g, b) in pixeles(img)]
    notas = ["%s a %dx%d (pedido %dx%d), RGB565 por truncamiento" % (modo, w, h, ancho, alto)]
    return Imagen(nombre, w, h, a_bytes_be(valores), rel(ruta), notas)


# ------------------------------------------------------------------ salidas
def texto_header(im, comando):
    p = "IMG_%s" % im.nombre.upper()
    guard = "%s_H" % p
    lineas = [
        "/*",
        " * img_%s.h - NO EDITAR: lo genera Tools/img2flash.py" % im.nombre,
        " *",
        " * Origen:  %s" % im.origen,
        " * Comando: %s" % comando,
    ]
    lineas += [" *          %s" % n for n in im.notas]
    lineas += [
        " *",
        " * %dx%d px, RGB565 con el byte alto primero (orden del ILI9341 por SPI)," % (im.ancho, im.alto),
        " * %d bytes. Son los bytes exactos de la Flash: se graban con W25Q_UINT8." % len(im.datos),
        " * CRC-32 (zlib.crc32) de esos bytes: 0x%08X." % im.crc,
        " * Incluir solo en imagenes.c.",
        " */",
        "",
        "#ifndef %s" % guard,
        "#define %s" % guard,
        "",
        "#include <stdint.h>",
        "",
        "#define %s_ANCHO    %du" % (p, im.ancho),
        "#define %s_ALTO     %du" % (p, im.alto),
        "#define %s_FORMATO  %du   /* FMAP_FMT_RGB565_BE */" % (p, FORMATO_RGB565_BE),
        "#define %s_BYTES    %du" % (p, len(im.datos)),
        "#define %s_CRC32    0x%08Xu" % (p, im.crc),
        "",
        "static const uint8_t img_%s_datos[%s_BYTES] = {" % (im.nombre, p),
    ]
    for i in range(0, len(im.datos), 16):
        lineas.append("  " + ",".join("0x%02X" % b for b in im.datos[i:i + 16]) + ",")
    lineas += ["};", "", "#endif /* %s */" % guard, ""]
    return "\n".join(lineas)


RE_C_DEFINE = re.compile(r"#define\s+IMG_\w+?_(ANCHO|ALTO|FORMATO|BYTES|CRC32)\s+(0x[0-9A-Fa-f]+|\d+)u")
RE_C_ARRAY = re.compile(r"static\s+const\s+uint8_t\s+\w+\[\w+\]\s*=\s*\{(.*?)\};", re.S)


def leer_header_nuevo(ruta):
    """Lee un img_<n>.h generado: (dict de los #define, bytes del array)"""
    with open(ruta, encoding="ascii") as f:
        texto = f.read()
    defs = {k: int(v, 0) for k, v in RE_C_DEFINE.findall(texto)}
    m = RE_C_ARRAY.search(texto)
    if not m:
        raise ErrorConversion("%s: no tiene el array de datos" % ruta)
    datos = bytes(int(h, 16) for h in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(1)))
    return defs, datos


def guardar_png(im, carpeta):
    Image = _pil()
    os.makedirs(carpeta, exist_ok=True)
    vals = de_bytes_be(im.datos)
    rutas = []

    def volcar(nombre, w, h, valores):
        img = Image.new("RGB", (w, h))
        img.putdata([expandir565(v) for v in valores])
        ruta = os.path.join(carpeta, nombre)
        img.save(ruta)
        rutas.append(ruta)

    n_principal = im.ancho * im.alto
    volcar("img_%s.png" % im.nombre, im.ancho, im.alto, vals[:n_principal])
    resto = vals[n_principal:]
    if im.nombre == "header" and len(resto) == BAT_ANCHO * BAT_ALTO * BAT_CANT:
        for k in range(BAT_CANT):
            n = BAT_ANCHO * BAT_ALTO
            volcar("img_header_bat%d_%s.png" % (k, BAT_NOMBRES[k]), BAT_ANCHO, BAT_ALTO, resto[k * n:(k + 1) * n])
    return rutas


def escribir(im, comando, salida_h=None, con_bin=False, con_png=False, carpeta=DIR_SALIDA):
    if len(im.datos) > DATOS_MAX:
        raise ErrorConversion("%s: %d bytes no entran en un slot (maximo %d)" % (im.nombre, len(im.datos), DATOS_MAX))
    if not re.match(r"^[a-z][a-z0-9_]*$", im.nombre):
        raise ErrorConversion("nombre '%s': usar minusculas, digitos y '_'" % im.nombre)
    salida_h = salida_h or os.path.join(DIR_HEADERS, "img_%s.h" % im.nombre)
    os.makedirs(os.path.dirname(os.path.abspath(salida_h)), exist_ok=True)
    with open(salida_h, "w", encoding="ascii", newline="\n") as f:
        f.write(texto_header(im, comando))
    extras = []
    if con_bin:
        os.makedirs(carpeta, exist_ok=True)
        ruta = os.path.join(carpeta, "img_%s.bin" % im.nombre)
        with open(ruta, "wb") as f:
            f.write(im.datos)
        extras.append(ruta)
    if con_png:
        extras += guardar_png(im, carpeta)
    print("OK -> %s  (%dx%d, %d B, CRC32 0x%08X)" % (rel(salida_h), im.ancho, im.alto, len(im.datos), im.crc))
    for n in im.notas:
        print("      %s" % n)
    for e in extras:
        print("      + %s" % rel(e))
    return salida_h


def generar_todas(con_bin=False, con_png=False, dir_headers=DIR_HEADERS, carpeta=DIR_SALIDA,
                  dir_originales=DIR_ORIGINALES):
    hechas = []
    for archivo, nombre in RECETAS:
        im = leer_header_viejo(os.path.join(ARDUINO, archivo), nombre)
        hechas.append(escribir(im, "python Tools/img2flash.py --todas",
                               os.path.join(dir_headers, "img_%s.h" % nombre), con_bin, con_png, carpeta))
    for archivo, nombre, ancho, alto in RECETAS_NUEVAS:
        im = leer_imagen(os.path.join(dir_originales, archivo), nombre, ancho, alto, "fit")
        if (im.ancho, im.alto) != (ancho, alto):
            raise ErrorConversion("%s: mide %dx%d y tiene que medir %dx%d" % (archivo, im.ancho, im.alto, ancho, alto))
        hechas.append(escribir(im, "python Tools/img2flash.py --todas",
                               os.path.join(dir_headers, "img_%s.h" % nombre), con_bin, con_png, carpeta))
    return hechas


def main(argv=None):
    ap = argparse.ArgumentParser(description="Imagen o header viejo -> header C para LoadImageToFlash")
    ap.add_argument("entrada", nargs="?", help="header viejo de Arduino (.h) o imagen (png/jpg/bmp/webp)")
    ap.add_argument("-n", "--nombre", help="nombre de los simbolos (minusculas; default: el del archivo)")
    ap.add_argument("-W", "--width", type=int, default=240, help="ancho maximo (default 240)")
    ap.add_argument("-H", "--height", type=int, default=320, help="alto maximo (default 320)")
    grupo = ap.add_mutually_exclusive_group()
    grupo.add_argument("--cover", action="store_true", help="llena WxH y recorta lo que sobra")
    grupo.add_argument("--stretch", action="store_true", help="fuerza WxH deformando")
    ap.add_argument("-o", "--salida", help="header de salida (default: Core/Inc/imagenes/img_<nombre>.h)")
    ap.add_argument("--bin", action="store_true", help="tambien Tools/salida/img_<nombre>.bin")
    ap.add_argument("--png", action="store_true", help="tambien Tools/salida/img_<nombre>.png")
    ap.add_argument("--todas", action="store_true", help="regenera las 10 imagenes del mapa")
    args = ap.parse_args(argv)

    try:
        if args.todas:
            generar_todas(args.bin, args.png)
            return 0
        if not args.entrada:
            ap.error("falta la entrada (o --todas)")
        base = os.path.splitext(os.path.basename(args.entrada))[0]
        nombre = args.nombre or re.sub(r"\W", "_", base).lower()
        comando = "python Tools/img2flash.py " + " ".join(argv if argv is not None else sys.argv[1:])
        if args.entrada.lower().endswith(".h"):
            im = leer_header_viejo(args.entrada, nombre)
        else:
            modo = "cover" if args.cover else ("stretch" if args.stretch else "fit")
            im = leer_imagen(args.entrada, nombre, args.width, args.height, modo)
        escribir(im, comando, args.salida, args.bin, args.png)
        return 0
    except (ErrorConversion, OSError) as e:
        print("ERROR: %s" % e, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())

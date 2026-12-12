#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
img2c.py - Convierte una imagen (PNG/JPG/BMP) a un array para el ILI9341.

Dos formatos de salida:

1) RGB565 (el de siempre, sin cambios):
    python img2c.py foto.jpg --cover           -> pantalla completa 240x320 (recorta si hace falta)
    python img2c.py foto.jpg                   -> encaja dentro de 240x320 manteniendo proporcion
    python img2c.py icono.png -W 64 -H 64      -> icono chico de 64x64 (encaja adentro)

   Genera img_<nombre>.h con el array RGB565 con los BYTES YA INTERCAMBIADOS
   (big-endian), listo para el DMA directo desde flash, y un tft_image_t.

2) Paleta de 8 bits (--paleta): 256 colores con dithering Floyd-Steinberg.
   La paleta se redondea a RGB565 ANTES del dithering, asi el error se
   difunde contra los colores que realmente muestra el display. Genera:
     - img_<n>_pal[256]: paleta RGB565 con los bytes en el orden del SPI
     - img_<n>_idx[W*H]: 1 byte por pixel, fila por fila
     - un descriptor tft_imagen_pal_t (ver tft_image.h)
   Opciones del modo paleta:
     --recorte x0,y0,x1,y1  recorta el original antes de escalar
     --capa                 imagen para MEZCLAR sobre un fondo (marcos,
                            brillos): si tiene alfa se premultiplica sobre
                            negro; lo casi negro queda negro exacto, que al
                            mezclar es transparente
     --roja                 agrega una paleta roja (tono 0, misma saturacion
                            y valor) para el MISMO arreglo de indices: la
                            version con foco no duplica pixeles
     --piezas               (con --capa) no guarda el negro que rodea ni el
                            interior negro de un marco: recorta la imagen a lo
                            no negro, busca el rectangulo negro de area maxima
                            y guarda las 4 piezas de alrededor (cada una
                            recortada a lo no negro) con una sola paleta;
                            cada pieza lleva su posicion (dx, dy)
     --interior             (con --piezas) guarda el interior del marco: un
                            tramo de columnas por fila, lo conectado al
                            centro del hueco mas oscuro que UMBRAL_INTERIOR
                            (el brillo de adentro incluido). Con la capa
                            TFT_CAPA_RECUADRO ese tramo queda liso y opaco.
                            La version roja usa el mismo interior
     --fondo R,G,B=RGB565   lo que esta a TOL_FONDO o menos (canal por
                            canal) del color R,G,B pasa al color RGB565
                            dado, exacto y sin dithering. Para el
                            encabezado: el gris (54,54,54) de las tiras
                            pixlr* queda en TFT_COLOR_ENC_FONDO, el color
                            con el que se pinta el resto del encabezado,
                            asi el logo y la bateria no dejan rectangulos
     -n NOMBRE, -o SALIDA   nombre de los simbolos y archivo de salida

Imagenes de la interfaz (originales en Tools/imagenes/, headers en Core/Inc/).
Desde la carpeta del proyecto (Workspace_general/proyecto_stm32f446):

    python Core/Tools/img2c.py --todas        (regenera todas)

que equivale a (una por una):

    python Core/Tools/img2c.py Tools/imagenes/pixlrGreen.png --paleta --recorte 3,2,192,32 --stretch -W 189 -H 30 --fondo 54,54,54=0x31A6 -n logo -o Core/Inc/img_logo.h
    python Core/Tools/img2c.py Tools/imagenes/pixlrGreen.png --paleta --recorte 198,5,235,28 --stretch -W 37 -H 23 --fondo 54,54,54=0x31A6 -n bat_4 -o Core/Inc/img_bat_4.h
    (y lo mismo con pixlrYellow -> bat_3, pixlrOrange -> bat_2, pixlrRed -> bat_1,
     pixlrEmpty -> bat_0 y pixlrCharging -> bat_c)
    python Core/Tools/img2c.py Tools/imagenes/menuBackground.png --paleta -n menu_fondo -o Core/Inc/img_menu_fondo.h
    python Core/Tools/img2c.py Tools/imagenes/menuFrame_original.png --paleta --capa --recorte 282,612,1688,1457 --stretch -W 234 -H 141 --piezas --interior -n menu_marco -o Core/Inc/img_menu_marco.h
    python Core/Tools/img2c.py Tools/imagenes/menuFrame_backgroundBlack.png --paleta --capa --recorte 18,66,218,185 --stretch -W 112 -H 44 --piezas --interior --roja -n caja_chica -o Core/Inc/img_caja_chica.h
    python Core/Tools/img2c.py Tools/imagenes/menuFrame_backgroundBlack.png --paleta --capa --recorte 18,66,218,185 --stretch -W 216 -H 44 --piezas --interior --roja -n caja_ancha -o Core/Inc/img_caja_ancha.h

El splash y las ilustraciones de 240x240 ya no van en la flash interna: los
graba en la W25Q128 el cargador (proyecto_stm32f446_loadImageToFlash, slots
1, 2, 3, 8 y 9) y los lee tft_img_flash.c. Los originales de las
ilustraciones viejas quedan en Tools/imagenes/ como referencia.

Origen de los originales: carpeta "SD original images" del grupo.
Las pixlr<Color>.png (240x33, de la carpeta images/resized del grupo) son el
encabezado completo con la bateria en cada estado: Green = 4 barras,
Yellow = 3, Orange = 2, Red = 1, Empty = 0 y Charging = cargando. El
recorte 3,2,192,32 es el logo con el separador (x 3..191, y 2..31) y
198,5,235,28 es la bateria (x 198..234, y 5..27); en el encabezado van
en la misma posicion relativa a la tira (tft_encabezado.h). pixlr.png (el
encabezado viejo de 863x117) queda como referencia.
282,612,1688,1457 es el
contorno del brillo del marco (alfa > 8); 18,66,218,185 es el contorno del
marco en menuFrame_backgroundBlack (luminancia > 10).

IMPORTANTE: incluir cada img_*.h generado SOLO en tft_image.c (contiene datos).
"""
import argparse
import colorsys
import os
import re
import sys

from PIL import Image, ImageChops

try:
    RESAMPLE = Image.Resampling.LANCZOS
except AttributeError:  # Pillow < 9.1
    RESAMPLE = Image.LANCZOS


def rgb565(r, g, b):
    """Convierte un pixel de 24 bits (8-8-8) al formato 16 bits (5-6-5)."""
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


# Carpeta del proyecto (este script vive en Core/Tools)
PROYECTO = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))

# Encabezado: las pixlr* son tiras de 240x33 (fondo gris 54,54,54) con el
# logo, el separador y la bateria. El logo (con el separador) sale de
# pixlrGreen; de cada una, solo la bateria. El gris del fondo queda en
# TFT_COLOR_ENC_FONDO (tft_colores.h): si cambia uno, cambiar el otro.
BATERIAS = [("Green", "4"), ("Yellow", "3"), ("Orange", "2"), ("Red", "1"), ("Empty", "0"),
            ("Charging", "c")]
FONDO_ENCABEZADO = "54,54,54=0x31A6"

RECETAS = [
    ["Tools/imagenes/pixlrGreen.png", "--paleta", "--recorte", "3,2,192,32", "--stretch",
     "-W", "189", "-H", "30", "--fondo", FONDO_ENCABEZADO, "-n", "logo"],
] + [
    ["Tools/imagenes/pixlr%s.png" % color, "--paleta", "--recorte", "198,5,235,28", "--stretch",
     "-W", "37", "-H", "23", "--fondo", FONDO_ENCABEZADO, "-n", "bat_%s" % sufijo]
    for color, sufijo in BATERIAS
] + [
    ["Tools/imagenes/menuBackground.png", "--paleta", "-n", "menu_fondo"],
    ["Tools/imagenes/menuFrame_original.png", "--paleta", "--capa", "--recorte", "282,612,1688,1457",
     "--stretch", "-W", "234", "-H", "141", "--piezas", "--interior", "-n", "menu_marco"],
    ["Tools/imagenes/menuFrame_backgroundBlack.png", "--paleta", "--capa", "--recorte", "18,66,218,185",
     "--stretch", "-W", "112", "-H", "44", "--piezas", "--interior", "--roja", "-n", "caja_chica"],
    ["Tools/imagenes/menuFrame_backgroundBlack.png", "--paleta", "--capa", "--recorte", "18,66,218,185",
     "--stretch", "-W", "216", "-H", "44", "--piezas", "--interior", "--roja", "-n", "caja_ancha"],
]

# Con --capa, todo pixel cuyo canal maximo no supere esto queda negro exacto
UMBRAL_NEGRO = 4

# Con --interior: lo conectado al centro del hueco con canal maximo menor
# que esto es el interior del marco (con 64 el relleno toma el brillo de
# adentro y no se escapa del borde en ninguno de los marcos de la interfaz)
UMBRAL_INTERIOR = 64

# Con --fondo: distancia maxima (canal por canal) al color del fondo. Las
# pixlr* tienen el fondo en (54,54,54) y algun (55,55,55) suelto; el
# borde de la bateria y el antialias del logo arrancan en (61,61,61)
TOL_FONDO = 2


def escalar(img, args):
    """fit / cover / stretch, igual que el modo RGB565"""
    if args.stretch:
        return img.resize((args.width, args.height), RESAMPLE)
    if args.cover:
        src_ratio = img.width / img.height
        dst_ratio = args.width / args.height
        if src_ratio > dst_ratio:
            nh = args.height
            nw = round(nh * src_ratio)
        else:
            nw = args.width
            nh = round(nw / src_ratio)
        img = img.resize((nw, nh), RESAMPLE)
        left = (nw - args.width) // 2
        top = (nh - args.height) // 2
        return img.crop((left, top, left + args.width, top + args.height))
    img = img.copy()
    img.thumbnail((args.width, args.height), RESAMPLE)
    return img


# ------------------------------------------------------------------ RGB565
def modo_rgb565(args):
    img = Image.open(args.input).convert("RGB")

    if args.stretch:
        # Modo "stretch": fuerza WxH exacto deformando la imagen.
        img = img.resize((args.width, args.height), RESAMPLE)
    elif args.cover:
        # Modo "cover": escala hasta llenar WxH y recorta lo que sobra, centrado.
        src_ratio = img.width / img.height
        dst_ratio = args.width / args.height
        if src_ratio > dst_ratio:
            nh = args.height
            nw = round(nh * src_ratio)
        else:
            nw = args.width
            nh = round(nw / src_ratio)
        img = img.resize((nw, nh), RESAMPLE)
        left = (nw - args.width) // 2
        top = (nh - args.height) // 2
        img = img.crop((left, top, left + args.width, top + args.height))
    else:
        # Modo "fit": encaja adentro de WxH manteniendo proporcion (puede quedar mas chica).
        img.thumbnail((args.width, args.height), RESAMPLE)

    w, h = img.size
    name = args.nombre or re.sub(r"\W", "_", os.path.splitext(os.path.basename(args.input))[0]).lower()
    try:
        pixels = list(img.get_flattened_data())  # Pillow >= 12
    except AttributeError:
        pixels = list(img.getdata())             # Pillow < 12

    words = []
    for (r, g, b) in pixels:
        c = rgb565(r, g, b)
        if not args.no_swap:
            c = ((c << 8) | (c >> 8)) & 0xFFFF  # swap de bytes -> big-endian para el ILI9341
        words.append(c)

    out = args.salida or ("img_%s.h" % name)
    guard = "_IMG_%s_H_" % name.upper()
    with open(out, "w") as f:
        f.write("/* Generado por img2c.py desde %s */\n" % os.path.basename(args.input))
        f.write("/* %dx%d px, RGB565 %s, %d bytes (%.1f KB) en flash */\n"
                % (w, h, "nativo (sin swap)" if args.no_swap else "con bytes intercambiados",
                   len(words) * 2, len(words) * 2 / 1024.0))
        f.write("/* Incluir este archivo SOLO en tft_image.c */\n\n")
        f.write("#ifndef %s\n#define %s\n\n" % (guard, guard))
        f.write('#include "tft_image.h"\n\n')
        f.write("static const uint16_t img_%s_data[%d] = {\n" % (name, w * h))
        for i in range(0, len(words), 12):
            f.write("  " + ",".join("0x%04X" % v for v in words[i:i + 12]) + ",\n")
        f.write("};\n\n")
        f.write("static const tft_image_t img_%s = { %d, %d, img_%s_data };\n\n"
                % (name, w, h, name))
        f.write("#endif /* %s */\n" % guard)

    print("OK -> %s  (%dx%d px, %.1f KB en flash)" % (out, w, h, w * h * 2 / 1024.0))


# ------------------------------------------------------------------ paleta
def a565(r, g, b):
    """RGB de 8 bits -> RGB565 nativo, redondeando al mas cercano"""
    return ((round(r * 31 / 255) << 11) | (round(g * 63 / 255) << 5) | round(b * 31 / 255))


def expandir565(c):
    """RGB565 nativo -> RGB de 8 bits (como lo muestra el display)"""
    r, g, b = (c >> 11) & 31, (c >> 5) & 63, c & 31
    return ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))


def swap16(c):
    return ((c << 8) | (c >> 8)) & 0xFFFF


def preparar_capa(img):
    """Imagen para mezclar: premultiplica por el alfa sobre negro"""
    if img.mode in ("RGBA", "LA", "PA") or "transparency" in img.info:
        r, g, b, a = img.convert("RGBA").split()
        return Image.merge("RGB", (ImageChops.multiply(r, a), ImageChops.multiply(g, a),
                                   ImageChops.multiply(b, a)))
    return img.convert("RGB")


def negro_exacto(img_rgb):
    """Lo casi negro (canal maximo <= UMBRAL_NEGRO) pasa a negro exacto"""
    r, g, b = img_rgb.split()
    maximo = ImageChops.lighter(ImageChops.lighter(r, g), b)
    mascara = maximo.point(lambda v: 255 if v > UMBRAL_NEGRO else 0)
    return Image.composite(img_rgb, Image.new("RGB", img_rgb.size, (0, 0, 0)), mascara)


def fijar_fondo(img_rgb, espec):
    """--fondo R,G,B=RGB565: lo que esta a TOL_FONDO o menos del color R,G,B
    pasa al RGB565 dado (expandido, asi el dithering no tiene error ahi).
    Devuelve (imagen, RGB565, mascara con 1 en los pixeles de fondo)."""
    try:
        gris, color = espec.split("=")
        ref = tuple(int(v) for v in gris.split(","))
        c565 = int(color, 16)
    except ValueError:
        sys.exit("--fondo: R,G,B=RGB565, por ejemplo 54,54,54=0x31A6")
    if len(ref) != 3 or not all(0 <= v <= 255 for v in ref) or not 0 <= c565 <= 0xFFFF:
        sys.exit("--fondo: R,G,B=RGB565, por ejemplo 54,54,54=0x31A6")
    img = img_rgb.copy()
    px = img.load()
    w, h = img.size
    mascara = bytearray(w * h)
    for y in range(h):
        for x in range(w):
            if max(abs(a - b) for a, b in zip(px[x, y], ref)) <= TOL_FONDO:
                px[x, y] = expandir565(c565)
                mascara[y * w + x] = 1
    return img, c565, mascara


def cuantizar(img_rgb, con_negro, fijo=None):
    """256 colores: paleta por median cut redondeada a RGB565, despues
    dithering Floyd-Steinberg contra esa paleta. Devuelve (imagen P, paleta
    RGB565 nativa de 256 entradas). Con fijo (un RGB565), la paleta lo
    tiene exacto: si el median cut no lo dio, reemplaza a la entrada mas
    parecida."""
    base = img_rgb.quantize(256, method=Image.Quantize.MEDIANCUT)
    p = base.getpalette() or []
    colores = [tuple(p[i:i + 3]) for i in range(0, min(len(p), 768) - 2, 3)]
    pal = [a565(*c) for c in colores][:256]
    pal += [0] * (256 - len(pal))
    if fijo is not None and fijo not in pal:
        ref = expandir565(fijo)
        k = min(range(256), key=lambda i: sum((a - b) ** 2 for a, b in zip(expandir565(pal[i]), ref)))
        pal[k] = fijo
    if con_negro and 0 not in pal:
        # la entrada mas oscura pasa a negro exacto (transparente al mezclar)
        k = min(range(256), key=lambda i: sum(expandir565(pal[i])))
        pal[k] = 0
    ref = Image.new("P", (1, 1))
    ref.putpalette([v for c in pal for v in expandir565(c)])
    return img_rgb.quantize(palette=ref, dither=Image.Dither.FLOYDSTEINBERG), pal


def paleta_roja(pal):
    """Mismo valor (canal maximo) y saturacion, tono rojo"""
    out = []
    for c in pal:
        r, g, b = expandir565(c)
        _, s, v = colorsys.rgb_to_hsv(r / 255.0, g / 255.0, b / 255.0)
        r2, g2, b2 = colorsys.hsv_to_rgb(0.0, s, v)
        out.append(a565(round(r2 * 255), round(g2 * 255), round(b2 * 255)))
    return out


def interior_vacio(idx, w, h, pal):
    """Rectangulo negro (canal maximo <= UMBRAL_NEGRO) de area maxima: por
    cada fila, alturas de columnas negras y mayor rectangulo del histograma
    con una pila. Devuelve (x0, y0, x1, y1) inclusive."""
    negro = [max(expandir565(c)) <= UMBRAL_NEGRO for c in pal]
    alturas = [0] * w
    mejor_area, mejor = 0, None
    for y in range(h):
        for x in range(w):
            alturas[x] = alturas[x] + 1 if negro[idx[y * w + x]] else 0
        pila = []                                  # (x de inicio, altura)
        for x in range(w + 1):
            hx = alturas[x] if x < w else 0
            inicio = x
            while pila and pila[-1][1] >= hx:
                xi, hi = pila.pop()
                if hi * (x - xi) > mejor_area:
                    mejor_area, mejor = hi * (x - xi), (xi, y - hi + 1, x - 1, y)
                inicio = xi
            pila.append((inicio, hx))
    return mejor


def contorno(idx, w, pal, x0, y0, x1, y1):
    """Contorno (inclusive) de lo no negro dentro del rectangulo; None si es todo negro"""
    negro = [max(expandir565(c)) <= UMBRAL_NEGRO for c in pal]
    xs, ys = [], []
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            if not negro[idx[y * w + x]]:
                xs.append(x)
                ys.append(y)
    return (min(xs), min(ys), max(xs), max(ys)) if xs else None


def descomponer(idx, w, h, pal):
    """Piezas (dx, dy, ancho, alto) que cubren todo lo no negro: el contorno,
    menos el rectangulo negro de area maxima de adentro (4 piezas alrededor,
    cada una recortada a lo no negro). Devuelve (piezas, hueco o None)."""
    c = contorno(idx, w, pal, 0, 0, w - 1, h - 1)
    if c is None:
        sys.exit("--piezas: la imagen es toda negra")
    x0, y0, x1, y1 = c
    sub = bytes(b for y in range(y0, y1 + 1) for b in idx[y * w + x0: y * w + x1 + 1])
    hueco = interior_vacio(sub, x1 - x0 + 1, y1 - y0 + 1, pal)
    if hueco is None:
        return [(x0, y0, x1 - x0 + 1, y1 - y0 + 1)], None
    a0, b0, a1, b1 = (hueco[0] + x0, hueco[1] + y0, hueco[2] + x0, hueco[3] + y0)
    piezas = []
    for (px0, py0, px1, py1) in ((x0, y0, x1, b0 - 1), (x0, b1 + 1, x1, y1),
                                 (x0, b0, a0 - 1, b1), (a1 + 1, b0, x1, b1)):
        if px0 > px1 or py0 > py1:
            continue
        r = contorno(idx, w, pal, px0, py0, px1, py1)
        if r is not None:
            piezas.append((r[0], r[1], r[2] - r[0] + 1, r[3] - r[1] + 1))
    return piezas, (a0, b0, a1, b1)


def interior_marco(idx, w, h, pal, hueco):
    """Interior de un marco: relleno (4 vecinos) desde el centro del hueco
    por los pixeles con canal maximo < UMBRAL_INTERIOR. Devuelve un tramo
    (x0, x1) por fila, x1 exclusivo ((0, 0): fila sin interior). Corta si
    el relleno llega al borde de la imagen (el marco no encierra el hueco)."""
    oscuro = [max(expandir565(c)) < UMBRAL_INTERIOR for c in pal]
    cx, cy = (hueco[0] + hueco[2]) // 2, (hueco[1] + hueco[3]) // 2
    visto = bytearray(w * h)
    visto[cy * w + cx] = 1
    pila = [(cx, cy)]
    while pila:
        x, y = pila.pop()
        if x in (0, w - 1) or y in (0, h - 1):
            sys.exit("--interior: el relleno llega al borde de la imagen (el marco no encierra el hueco)")
        for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            k = ny * w + nx
            if not visto[k] and oscuro[idx[k]]:
                visto[k] = 1
                pila.append((nx, ny))
    tramos = []
    for y in range(h):
        xs = [x for x in range(w) if visto[y * w + x]]
        tramos.append((xs[0], xs[-1] + 1) if xs else (0, 0))
    return tramos


def sub_indices(idx, w, x, y, pw, ph):
    return bytes(b for fila in range(y, y + ph) for b in idx[fila * w + x: fila * w + x + pw])


def modo_paleta(args):
    img = Image.open(args.input)
    if args.recorte:
        x0, y0, x1, y1 = (int(v) for v in args.recorte.split(","))
        img = img.crop((x0, y0, x1, y1))
    if args.capa:
        img = preparar_capa(img)
    else:
        if img.mode in ("RGBA", "LA", "PA"):
            a = img.convert("RGBA").getchannel("A")
            if a.getextrema()[0] < 255:
                print("AVISO: %s tiene transparencia y no se uso --capa" % args.input)
        img = img.convert("RGB")
    img = escalar(img, args)
    if args.capa:
        img = negro_exacto(img)

    fondo = None
    if args.fondo:
        if args.capa:
            sys.exit("--fondo no va con --capa (en una capa el fondo es el negro)")
        img, fondo, mascara = fijar_fondo(img, args.fondo)

    w, h = img.size
    q, pal = cuantizar(img, con_negro=args.capa, fijo=fondo)
    idx = q.tobytes()
    if fondo is not None:
        # el fondo exacto aunque el dithering de los vecinos lo haya movido
        k = pal.index(fondo)
        idx = bytes(k if m else v for v, m in zip(idx, mascara))
        q.frombytes(idx)
    roja = paleta_roja(pal) if args.roja else None
    nombre = args.nombre or re.sub(r"\W", "_", os.path.splitext(os.path.basename(args.input))[0]).lower()

    interior = None
    if args.piezas:
        if not args.capa:
            sys.exit("--piezas requiere --capa")
        lista, hueco = descomponer(idx, w, h, pal)
        piezas = [("%d" % k, dx, dy, pw, ph) for k, (dx, dy, pw, ph) in enumerate(lista)]
        nota = (("negro sin guardar: lo que rodea y el hueco x %d..%d, y %d..%d"
                 % (hueco[0], hueco[2], hueco[1], hueco[3])) if hueco else None)
        if args.interior:
            if hueco is None:
                sys.exit("--interior: el marco no tiene hueco")
            if w > 255:
                sys.exit("--interior: los tramos son de 8 bits (ancho <= 255)")
            interior = interior_marco(idx, w, h, pal, hueco)
            filas = [y for y, t in enumerate(interior) if t[1] > t[0]]
            nota += "; interior en las filas %d..%d" % (filas[0], filas[-1])
    else:
        if args.interior:
            sys.exit("--interior requiere --piezas")
        piezas = [("0", 0, 0, w, h)]
        nota = None

    out = args.salida or ("img_%s.h" % nombre)
    guard = "_IMG_%s_H_" % nombre.upper()
    n_idx = sum(pw * ph for (_, _, _, pw, ph) in piezas)
    n_pal = 512 * (2 if roja else 1)
    n_int = 2 * h if interior else 0
    comando = "python Core/Tools/img2c.py " + " ".join(
        ('"%s"' % a if " " in a else a) for a in ([os.path.relpath(args.input, PROYECTO).replace("\\", "/")]
                                                     + args.originales))
    esquina = pal[idx[0]]

    with open(out, "w", newline="\n") as f:
        f.write("/* Generado por img2c.py (modo paleta) desde %s\n" % os.path.basename(args.input))
        f.write(" * Comando (desde la carpeta del proyecto):\n *   %s\n" % comando)
        f.write(" * %dx%d px, 256 colores con dithering Floyd-Steinberg, paleta RGB565\n" % (w, h))
        f.write(" * con los bytes en el orden del SPI.%s\n" % (" Capa para mezclar: negro = transparente." if args.capa else ""))
        if nota:
            f.write(" * %s\n" % nota)
        f.write(" * Flash: indices %d B + paleta%s %d B%s = %d B (%.1f KB)\n"
                % (n_idx, "s" if roja else "", n_pal, (" + interior %d B" % n_int) if interior else "",
                   n_idx + n_pal + n_int, (n_idx + n_pal + n_int) / 1024.0))
        f.write(" * Incluir este archivo SOLO en tft_image.c */\n\n")
        f.write("#ifndef %s\n#define %s\n\n" % (guard, guard))
        f.write('#include "tft_image.h"\n\n')
        f.write("/* color del pixel (0,0), RGB565 nativo */\n")
        f.write("#define IMG_%s_ESQUINA_RGB565  0x%04Xu\n\n" % (nombre.upper(), esquina))
        for sufijo, paleta in (("_pal", pal), ("_pal_roja", roja)):
            if paleta is None:
                continue
            f.write("static const uint16_t img_%s%s[256] = {\n" % (nombre, sufijo))
            for i in range(0, 256, 12):
                f.write("  " + ",".join("0x%04X" % swap16(v) for v in paleta[i:i + 12]) + ",\n")
            f.write("};\n\n")
        for (suf, dx, dy, pw, ph) in piezas:
            datos = sub_indices(idx, w, dx, dy, pw, ph)
            f.write("static const uint8_t img_%s_idx%s[%d] = {\n" % (nombre, suf, pw * ph))
            for i in range(0, len(datos), 20):
                f.write("  " + ",".join("0x%02X" % v for v in datos[i:i + 20]) + ",\n")
            f.write("};\n\n")
        f.write("/* { ancho, alto, dx, dy, indices } de cada pieza */\n")
        f.write("static const tft_pieza_t img_%s_piezas[%d] = {\n" % (nombre, len(piezas)))
        for (suf, dx, dy, pw, ph) in piezas:
            f.write("  { %d, %d, %d, %d, img_%s_idx%s },\n" % (pw, ph, dx, dy, nombre, suf))
        f.write("};\n\n")
        if interior:
            f.write("/* interior del marco: { x0, x1 } de cada fila, x1 exclusivo ({ 0, 0 }: sin interior) */\n")
            f.write("static const tft_tramo_t img_%s_interior[%d] = {\n" % (nombre, h))
            for i in range(0, h, 8):
                f.write("  " + " ".join("{ %d, %d }," % t for t in interior[i:i + 8]) + "\n")
            f.write("};\n\n")
        campo_int = ("img_%s_interior" % nombre) if interior else "NULL"
        f.write("static const tft_imagen_pal_t img_%s = { %d, %d, img_%s_pal, %d, img_%s_piezas, %s };\n"
                % (nombre, w, h, nombre, len(piezas), nombre, campo_int))
        if roja:
            f.write("static const tft_imagen_pal_t img_%s_roja = { %d, %d, img_%s_pal_roja, %d, img_%s_piezas, %s };\n"
                    % (nombre, w, h, nombre, len(piezas), nombre, campo_int))
        f.write("\n#endif /* %s */\n" % guard)

    print("OK -> %s  (%dx%d px, %d pieza(s), %.1f KB en flash)%s"
          % (out, w, h, len(piezas), (n_idx + n_pal + n_int) / 1024.0, ("  " + nota) if nota else ""))
    return q, pal, roja, piezas


def generar_todas():
    total = 0
    for receta in RECETAS:
        nombre = receta[receta.index("-n") + 1]
        salida = os.path.join(PROYECTO, "Core", "Inc", "img_%s.h" % nombre)
        args = [os.path.join(PROYECTO, receta[0])] + receta[1:] + ["-o", salida]
        main(args)
        with open(salida) as f:
            total += int(re.search(r"= (\d+) B \(", f.read()).group(1))
    print("Total imagenes con paleta: %d B (%.1f KB)" % (total, total / 1024.0))


def main(argv=None):
    ap = argparse.ArgumentParser(description="Imagen -> array RGB565 o con paleta para ILI9341")
    ap.add_argument("input", nargs="?", help="archivo de imagen de entrada (png/jpg/bmp)")
    ap.add_argument("-W", "--width", type=int, default=240, help="ancho maximo (default 240)")
    ap.add_argument("-H", "--height", type=int, default=320, help="alto maximo (default 320)")
    ap.add_argument("--cover", action="store_true",
                    help="llena WxH exacto: escala y recorta el excedente (ideal fondo de pantalla)")
    ap.add_argument("--stretch", action="store_true",
                    help="llena WxH exacto deformando la imagen (sin recortar ni dejar bandas)")
    ap.add_argument("--no-swap", action="store_true",
                    help="NO intercambiar bytes (solo si tu funcion de dibujo hace el swap)")
    ap.add_argument("--paleta", action="store_true", help="formato con paleta de 256 colores")
    ap.add_argument("--recorte", help="x0,y0,x1,y1: recorta el original antes de escalar")
    ap.add_argument("--capa", action="store_true", help="imagen para mezclar (negro = transparente)")
    ap.add_argument("--roja", action="store_true", help="agrega la paleta roja (foco)")
    ap.add_argument("--piezas", action="store_true", help="capa: no guarda el negro (contorno e interior)")
    ap.add_argument("--interior", action="store_true",
                    help="marco (con --piezas): guarda el interior, un tramo por fila (TFT_CAPA_RECUADRO)")
    ap.add_argument("--fondo", help="R,G,B=RGB565: ese color (+-TOL_FONDO) queda exacto en ese RGB565")
    ap.add_argument("-n", "--nombre", help="nombre de los simbolos (default: el del archivo)")
    ap.add_argument("-o", "--salida", help="archivo de salida (default: img_<nombre>.h)")
    ap.add_argument("--todas", action="store_true", help="regenera todas las imagenes de la interfaz")
    crudos = list(argv) if argv is not None else sys.argv[1:]
    args = ap.parse_args(crudos)
    # opciones tal como se pasaron (sin la entrada), para documentar el comando;
    # la salida se anota relativa a la carpeta del proyecto
    args.originales = [a for a in crudos if a != args.input]
    if "-o" in args.originales:
        k = args.originales.index("-o")
        args.originales[k + 1] = os.path.relpath(args.originales[k + 1], PROYECTO).replace("\\", "/")

    if args.todas:
        generar_todas()
        return
    if not args.input:
        ap.error("falta la imagen de entrada")
    if args.paleta:
        modo_paleta(args)
    else:
        modo_rgb565(args)


if __name__ == "__main__":
    main()

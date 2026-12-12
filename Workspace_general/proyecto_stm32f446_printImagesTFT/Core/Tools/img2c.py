#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
img2c.py - Convierte una imagen (PNG/JPG/BMP) a un array RGB565 para el ILI9341.

Uso tipico:
    python img2c.py foto.jpg --cover           -> pantalla completa 240x320 (recorta si hace falta)
    python img2c.py foto.jpg                   -> encaja dentro de 240x320 manteniendo proporcion
    python img2c.py icono.png -W 64 -H 64      -> icono chico de 64x64 (encaja adentro)

Genera un archivo img_<nombre>.h con:
  - el array de pixeles RGB565 con los BYTES YA INTERCAMBIADOS (big-endian),
    listo para transmitir por DMA directo desde flash sin procesamiento
  - un descriptor tft_image_t con ancho, alto y puntero a los datos

IMPORTANTE: incluir cada img_*.h generado SOLO en tft_image.c (contiene datos).
"""
import argparse
import os
import re

from PIL import Image

try:
    RESAMPLE = Image.Resampling.LANCZOS
except AttributeError:  # Pillow < 9.1
    RESAMPLE = Image.LANCZOS


def rgb565(r, g, b):
    """Convierte un pixel de 24 bits (8-8-8) al formato 16 bits (5-6-5)."""
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def main():
    ap = argparse.ArgumentParser(description="Imagen -> array RGB565 para ILI9341")
    ap.add_argument("input", help="archivo de imagen de entrada (png/jpg/bmp)")
    ap.add_argument("-W", "--width", type=int, default=240, help="ancho maximo (default 240)")
    ap.add_argument("-H", "--height", type=int, default=320, help="alto maximo (default 320)")
    ap.add_argument("--cover", action="store_true",
                    help="llena WxH exacto: escala y recorta el excedente (ideal fondo de pantalla)")
    ap.add_argument("--stretch", action="store_true",
                    help="llena WxH exacto deformando la imagen (sin recortar ni dejar bandas)")
    ap.add_argument("--no-swap", action="store_true",
                    help="NO intercambiar bytes (solo si tu funcion de dibujo hace el swap)")
    args = ap.parse_args()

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
    name = re.sub(r"\W", "_", os.path.splitext(os.path.basename(args.input))[0]).lower()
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

    out = "img_%s.h" % name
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


if __name__ == "__main__":
    main()
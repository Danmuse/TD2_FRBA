#!/usr/bin/env python3
"""
Pruebas de img2flash.py. Desde Workspace_general/LoadImageToFlash:

    python -m unittest discover -s Tools -p "test_*.py" -v

Escriben solo en carpetas temporales. Las que leen los headers viejos
necesitan Proyecto_arduino en el repo; las de PNG (y las que regeneran las
imagenes nuevas del mapa desde Tools/imagenes) necesitan Pillow.
"""
import contextlib
import io
import os
import re
import tempfile
import unittest
import zlib

import img2flash as m

try:
    from PIL import Image
except ImportError:  # sin Pillow se saltean las pruebas de PNG
    Image = None

FLASH_MAP = os.path.join(m.PROYECTO, "Core", "Inc", "flash_map.h")

# Tamanos esperados (flash_map.h): (ancho, alto, bytes)
ESPERADO = {
    "instr": (240, 240, 115200),
    "induc": (240, 240, 115200),
    "qmeter": (240, 240, 115200),
    "sig": (240, 240, 115200),
    "mback": (240, 240, 115200),
    "mframe_entire": (240, 240, 115200),
    "header": (240, 33, 20040),
    "mframe": (240, 120, 57600),
}


def tabla_nibble():
    """Tabla de 16 entradas del CRC-32 reflejado (polinomio 0xEDB88320)"""
    t = []
    for i in range(16):
        c = i
        for _ in range(4):
            c = (c >> 1) ^ 0xEDB88320 if c & 1 else c >> 1
        t.append(c)
    return t


def crc32_nibble(datos, crc=0, tabla=None):
    """El mismo algoritmo que fmap_crc32() de flash_map.h"""
    tabla = tabla or tabla_nibble()
    crc = ~crc & 0xFFFFFFFF
    for b in datos:
        crc ^= b
        crc = (crc >> 4) ^ tabla[crc & 0xF]
        crc = (crc >> 4) ^ tabla[crc & 0xF]
    return ~crc & 0xFFFFFFFF


def valores_viejos(ruta):
    """Todos los valores de un header viejo, en el orden de los fragmentos"""
    with open(ruta, encoding="utf-8", errors="replace") as f:
        texto = f.read()
    arrays = m.RE_ARRAY.findall(texto)
    orden = {"FST": 0, "SND": 1, "TRD": 2, "FTH": 3}
    arrays.sort(key=lambda a: orden.get((re.search(r"_(FST|SND|TRD|FTH)_", a[0] + "_") or [None, "FST"])[1]))
    vals = []
    for _, cuerpo in arrays:
        vals.extend(int(h, 16) for h in m.RE_HEX.findall(cuerpo))
    return vals


def escribir_header_viejo(ruta, ancho, alto, fragmentos, extra=""):
    """fragmentos: lista de (sufijo, valores), en el orden en que van al archivo"""
    with open(ruta, "w", newline="\r\n") as f:
        f.write("// Image Width: %d Height: %d\n#include <avr/pgmspace.h>\n%s\n" % (ancho, alto, extra))
        for suf, vals in fragmentos:
            f.write("const uint16_t prueba_ST7789_%s_QUARTER[] PROGMEM = { \n" % suf)
            for i in range(0, len(vals), 8):
                f.write(", ".join("0x%04X" % v for v in vals[i:i + 8]) + ", \n")
            f.write("};\n\n")


class TestCRC(unittest.TestCase):
    def test_valor_de_referencia(self):
        self.assertEqual(m.crc32(b"123456789"), 0xCBF43926)
        self.assertEqual(crc32_nibble(b"123456789"), 0xCBF43926)

    def test_igual_a_zlib_y_encadenable(self):
        datos = bytes((i * 37 + 11) & 0xFF for i in range(5000))
        self.assertEqual(crc32_nibble(datos), zlib.crc32(datos) & 0xFFFFFFFF)
        parcial = crc32_nibble(datos[:1234])
        self.assertEqual(crc32_nibble(datos[1234:], parcial), zlib.crc32(datos) & 0xFFFFFFFF)

    def test_tabla_de_flash_map(self):
        """La tabla de fmap_crc32() en flash_map.h es la del polinomio"""
        with open(FLASH_MAP, encoding="ascii") as f:
            texto = f.read()
        bloque = re.search(r"uint32_t fmap_crc32\(.*?tabla\[16\]\s*=\s*\{(.*?)\};", texto, re.S)
        self.assertIsNotNone(bloque, "no se encontro la tabla en flash_map.h")
        tabla_c = [int(h, 16) for h in re.findall(r"0x([0-9A-Fa-f]{8})u", bloque.group(1))]
        self.assertEqual(tabla_c, tabla_nibble())


@unittest.skipUnless(os.path.isdir(m.ARDUINO), "falta Proyecto_arduino")
class TestHeadersViejos(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with contextlib.redirect_stdout(io.StringIO()):
            cls.imgs = {n: m.leer_header_viejo(os.path.join(m.ARDUINO, a), n) for a, n in m.RECETAS}

    def test_medidas(self):
        for nombre, (w, h, n) in ESPERADO.items():
            im = self.imgs[nombre]
            self.assertEqual((im.ancho, im.alto, len(im.datos)), (w, h, n), nombre)

    def test_bytes_son_los_valores_viejos_en_big_endian(self):
        for archivo, nombre in m.RECETAS:
            vals = valores_viejos(os.path.join(m.ARDUINO, archivo))
            im = self.imgs[nombre]
            n = len(im.datos) // 2
            self.assertEqual(m.de_bytes_be(im.datos), vals[:n], nombre)
            self.assertEqual(im.datos[0], vals[0] >> 8, nombre)       # byte alto primero
            self.assertEqual(im.datos[1], vals[0] & 0xFF, nombre)

    def test_relleno_descartado(self):
        vals = valores_viejos(os.path.join(m.ARDUINO, "header.h"))
        self.assertEqual(len(vals), 240 * 42)
        self.assertTrue(all(v == 0xFFFF for v in vals[10020:]))
        vals = valores_viejos(os.path.join(m.ARDUINO, "mFrame.h"))
        self.assertEqual(len(vals), 32768)
        self.assertEqual(set(vals[28800:]), {0x0020})

    def test_ida_y_vuelta_por_el_header_nuevo(self):
        with tempfile.TemporaryDirectory() as tmp:
            for nombre, im in self.imgs.items():
                ruta = os.path.join(tmp, "img_%s.h" % nombre)
                with contextlib.redirect_stdout(io.StringIO()):
                    m.escribir(im, "prueba", ruta, con_bin=True, carpeta=tmp)
                defs, datos = m.leer_header_nuevo(ruta)
                self.assertEqual(datos, im.datos, nombre)
                self.assertEqual(defs["ANCHO"], im.ancho)
                self.assertEqual(defs["ALTO"], im.alto)
                self.assertEqual(defs["BYTES"], len(im.datos))
                self.assertEqual(defs["FORMATO"], m.FORMATO_RGB565_BE)
                self.assertEqual(defs["CRC32"], zlib.crc32(datos) & 0xFFFFFFFF)
                self.assertEqual(defs["CRC32"], crc32_nibble(datos))
                with open(os.path.join(tmp, "img_%s.bin" % nombre), "rb") as f:
                    self.assertEqual(f.read(), datos, nombre + ".bin")
                with open(ruta, "rb") as f:
                    crudo = f.read()
                self.assertNotIn(b"\r", crudo)
                self.assertTrue(all(0x20 <= c <= 0x7E or c == 0x0A for c in crudo), "no ASCII")
                self.assertNotIn(b"PROGMEM", crudo)

    @unittest.skipIf(Image is None, "falta Pillow")
    def test_headers_del_repo_al_dia(self):
        """Core/Inc/imagenes/ es exactamente lo que genera --todas (las 10)"""
        nombres = [n for _, n in m.RECETAS] + [r[1] for r in m.RECETAS_NUEVAS]
        self.assertEqual(len(nombres), 10)
        with tempfile.TemporaryDirectory() as tmp:
            with contextlib.redirect_stdout(io.StringIO()):
                m.generar_todas(dir_headers=tmp, carpeta=tmp)
            for nombre in nombres:
                with open(os.path.join(tmp, "img_%s.h" % nombre), "rb") as f:
                    nuevo = f.read()
                with open(os.path.join(m.DIR_HEADERS, "img_%s.h" % nombre), "rb") as f:
                    repo = f.read()
                self.assertEqual(nuevo, repo, "img_%s.h desactualizado: correr --todas" % nombre)

    @unittest.skipIf(Image is None, "falta Pillow")
    def test_previsualizacion_es_la_expansion(self):
        with tempfile.TemporaryDirectory() as tmp:
            for nombre in ("header", "mframe", "instr"):
                im = self.imgs[nombre]
                rutas = m.guardar_png(im, tmp)
                vals = m.de_bytes_be(im.datos)
                principal = Image.open(rutas[0]).convert("RGB")
                self.assertEqual(principal.size, (im.ancho, im.alto))
                self.assertEqual(m.pixeles(principal), [m.expandir565(v) for v in vals[:im.ancho * im.alto]])
                if nombre == "header":
                    self.assertEqual(len(rutas), 6)
                    n = m.BAT_ANCHO * m.BAT_ALTO
                    for k in range(m.BAT_CANT):
                        icono = Image.open(rutas[1 + k]).convert("RGB")
                        self.assertEqual(icono.size, (m.BAT_ANCHO, m.BAT_ALTO))
                        ini = im.ancho * im.alto + k * n
                        self.assertEqual(m.pixeles(icono), [m.expandir565(v) for v in vals[ini:ini + n]])


@unittest.skipIf(Image is None, "falta Pillow")
class TestOriginalesDelMapa(unittest.TestCase):
    """SPLASH (id 8) y USERSET (id 9): los originales de Tools/imagenes"""

    def test_originales_y_headers(self):
        for archivo, nombre, ancho, alto in m.RECETAS_NUEVAS:
            ruta = os.path.join(m.DIR_ORIGINALES, archivo)
            self.assertTrue(os.path.isfile(ruta), ruta)
            im = m.leer_imagen(ruta, nombre, ancho, alto, "fit")
            self.assertEqual((im.ancho, im.alto, len(im.datos)), (240, 240, 115200), nombre)
            defs, datos = m.leer_header_nuevo(os.path.join(m.DIR_HEADERS, "img_%s.h" % nombre))
            self.assertEqual(datos, im.datos, nombre)
            self.assertEqual(defs["CRC32"], zlib.crc32(im.datos) & 0xFFFFFFFF, nombre)

    def test_ids_en_flash_map(self):
        with open(FLASH_MAP, encoding="ascii") as f:
            texto = f.read()
        self.assertRegex(texto, r"#define\s+FMAP_ID_SPLASH\s+8u")
        self.assertRegex(texto, r"#define\s+FMAP_ID_USERSET\s+9u")


class TestHeadersSinteticos(unittest.TestCase):
    def test_fragmentos_desordenados(self):
        a = list(range(0, 6))
        b = list(range(100, 102))
        with tempfile.TemporaryDirectory() as tmp:
            ruta = os.path.join(tmp, "x.h")
            escribir_header_viejo(ruta, 4, 2, [("SND", b), ("FST", a)])
            im = m.leer_header_viejo(ruta, "x")
        self.assertEqual(m.de_bytes_be(im.datos), a + b)

    def test_cantidad_incorrecta(self):
        with tempfile.TemporaryDirectory() as tmp:
            ruta = os.path.join(tmp, "x.h")
            escribir_header_viejo(ruta, 4, 2, [("FST", list(range(7)))])
            with self.assertRaises(m.ErrorConversion):
                m.leer_header_viejo(ruta, "x")

    def test_relleno_no_uniforme(self):
        with tempfile.TemporaryDirectory() as tmp:
            ruta = os.path.join(tmp, "x.h")
            escribir_header_viejo(ruta, 4, 2, [("FST", list(range(8)) + [0x20, 0x21])])
            with self.assertRaises(m.ErrorConversion):
                m.leer_header_viejo(ruta, "x")
            escribir_header_viejo(ruta, 4, 2, [("FST", list(range(8)) + [0x20, 0x20])])
            im = m.leer_header_viejo(ruta, "x")
            self.assertEqual(len(im.datos), 16)

    def test_header_con_relleno_que_no_es_ffff(self):
        extra = ("#define BATTERY_STATES_FRAGMENT_BYTES_LENGTH (28 * 15 * 5 * 2)\n"
                 "#define HEADER_IMAGE_BYTES_LENGTH (240 * 33 * 2 + BATTERY_STATES_FRAGMENT_BYTES_LENGTH)\n")
        vals = [i & 0xFFFF for i in range(240 * 42)]
        with tempfile.TemporaryDirectory() as tmp:
            ruta = os.path.join(tmp, "header.h")
            escribir_header_viejo(ruta, 240, 42, [("FST", vals)], extra)
            salida = io.StringIO()
            with contextlib.redirect_stdout(salida):
                im = m.leer_header_viejo(ruta, "header")
        self.assertIn("AVISO", salida.getvalue())
        self.assertEqual((im.ancho, im.alto, len(im.datos)), (240, 33, 20040))
        self.assertEqual(m.de_bytes_be(im.datos), vals[:10020])

    def test_nombre_invalido(self):
        im = m.Imagen("Mal-Nombre", 1, 1, b"\x00\x00", "prueba")
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(m.ErrorConversion):
                m.escribir(im, "prueba", os.path.join(tmp, "x.h"))

    def test_no_entra_en_un_slot(self):
        im = m.Imagen("grande", 320, 404, bytes(320 * 404 * 2), "prueba")
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(m.ErrorConversion):
                m.escribir(im, "prueba", os.path.join(tmp, "x.h"))


@unittest.skipIf(Image is None, "falta Pillow")
class TestImagenesNuevas(unittest.TestCase):
    def guardar(self, tmp, img, nombre="p.png"):
        ruta = os.path.join(tmp, nombre)
        img.save(ruta)
        return ruta

    def test_colores_puros(self):
        colores = [((255, 0, 0), b"\xF8\x00"), ((0, 255, 0), b"\x07\xE0"), ((0, 0, 255), b"\x00\x1F"),
                   ((255, 255, 255), b"\xFF\xFF"), ((0, 0, 0), b"\x00\x00")]
        img = Image.new("RGB", (len(colores), 1))
        img.putdata([c for c, _ in colores])
        with tempfile.TemporaryDirectory() as tmp:
            im = m.leer_imagen(self.guardar(tmp, img), "p", len(colores), 1, "stretch")
        self.assertEqual(im.datos, b"".join(b for _, b in colores))

    def test_truncamiento(self):
        self.assertEqual(m.rgb565(0x12, 0x34, 0x56), ((0x12 & 0xF8) << 8) | ((0x34 & 0xFC) << 3) | (0x56 >> 3))
        for v in (0x0000, 0xFFFF, 0xF800, 0x07E0, 0x001F, 0x1234, 0xABCD):
            self.assertEqual(m.rgb565(*m.expandir565(v)), v)

    def test_modos_de_tamano(self):
        img = Image.new("RGB", (480, 240), (10, 200, 30))
        with tempfile.TemporaryDirectory() as tmp:
            ruta = self.guardar(tmp, img)
            fit = m.leer_imagen(ruta, "p", 240, 320, "fit")
            cover = m.leer_imagen(ruta, "p", 240, 320, "cover")
            stretch = m.leer_imagen(ruta, "p", 240, 320, "stretch")
        self.assertEqual((fit.ancho, fit.alto), (240, 120))
        self.assertEqual((cover.ancho, cover.alto), (240, 320))
        self.assertEqual((stretch.ancho, stretch.alto), (240, 320))
        self.assertEqual(len(cover.datos), 240 * 320 * 2)

    def test_cover_recorta_centrado(self):
        """Mitad izquierda roja, mitad derecha azul, franja verde al medio:
        cover a un cuadrado deja la franja verde en el centro"""
        img = Image.new("RGB", (300, 100), (255, 0, 0))
        img.paste((0, 0, 255), (150, 0, 300, 100))
        img.paste((0, 255, 0), (140, 0, 160, 100))
        with tempfile.TemporaryDirectory() as tmp:
            im = m.leer_imagen(self.guardar(tmp, img), "p", 100, 100, "cover")
        vals = m.de_bytes_be(im.datos)
        self.assertEqual((im.ancho, im.alto), (100, 100))
        self.assertEqual(vals[50 * 100 + 50], 0x07E0)
        self.assertEqual(vals[50 * 100 + 5], 0xF800)
        self.assertEqual(vals[50 * 100 + 95], 0x001F)

    def test_transparente_queda_negro(self):
        img = Image.new("RGBA", (2, 1))
        img.putdata([(255, 255, 255, 0), (255, 255, 255, 255)])
        with tempfile.TemporaryDirectory() as tmp:
            im = m.leer_imagen(self.guardar(tmp, img), "p", 2, 1, "stretch")
        self.assertEqual(im.datos, b"\x00\x00\xFF\xFF")

    def test_main_con_png(self):
        img = Image.new("RGB", (64, 48), (255, 0, 0))
        with tempfile.TemporaryDirectory() as tmp:
            ruta = self.guardar(tmp, img, "Mi Foto.png")
            salida = os.path.join(tmp, "img_mi_foto.h")
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(m.main([ruta, "-W", "32", "-H", "32", "-o", salida]), 0)
            defs, datos = m.leer_header_nuevo(salida)
        self.assertEqual((defs["ANCHO"], defs["ALTO"]), (32, 24))
        self.assertEqual(datos, b"\xF8\x00" * 32 * 24)
        self.assertEqual(defs["CRC32"], zlib.crc32(datos) & 0xFFFFFFFF)


if __name__ == "__main__":
    unittest.main()

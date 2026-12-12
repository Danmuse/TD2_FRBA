# LoadImageToFlash

Firmware aparte para el mismo STM32F446RET6 de la placa del InducQGen v3.0. **Graba y verifica las imágenes de la interfaz gráfica en la Flash externa W25Q128JV** (16 MB, QUADSPI). Es el equivalente de `LoadImageToFlash.ino` del proyecto viejo (Blue Pill + W25Q64), hecho con la librería nueva `w25qxx.c/.h`.

Se usa como si fuera un programador:

1. Se graba LoadImageToFlash en el STM32.
2. LoadImageToFlash graba las imágenes en la W25Q128 y las verifica.
3. Se vuelve a grabar el programa principal (`proyecto_stm32f446`), que desde ahí solo lee la Flash.

## Por qué es un proyecto aparte

- **Las imágenes ocupan mucho.** Una de 240×240 son 115200 bytes, y las 10 suman 941640. El principal no puede llevarlas en su flash interna. El cargador sí, de a tandas, y después se reemplaza.
- **El principal no borra ni escribe la zona de imágenes**, así que no la puede pisar por error.
- **Misma configuración que el principal.** `LoadImageToFlash.ioc` es la del principal en el commit `b6deb24`: pines, reloj de 180 MHz, QUADSPI a 45 MHz con muestreo desplazado medio ciclo, y USART2. Por eso:
  - el cargador habla con la Flash igual que el principal;
  - la placa arranca en el mismo estado seguro: EN_OPAMP, EN_AMP, CFG_DCDC y EN_xxxCAP en bajo, y el DAC sin arrancar.
- **Sin los módulos de aplicación.** Se sacaron AD983x, MCP4725, MCP9808, el encoder, la FFT, el framework de objetos activos y la TFT.

## Mapa de la Flash

`Core/Inc/flash_map.h` es el contrato con el programa principal y con un futuro visor, así que los tres lo tienen que incluir. Trae:

- el mapa;
- el formato de la cabecera;
- el CRC-32;
- los offsets de los íconos;
- un ejemplo de cómo leer una imagen por bloques.

| Zona | Rango | Uso |
|---|---|---|
| Imágenes | 0x000000–0x7FFFFF | 32 slots de 256 KB, alineados a bloques de 64 KB: `FMAP_SLOT_DIR(id) = id × 0x40000` |
| Reservada | 0x800000–0xFFFFFF | Datos del programa principal (configuración, calibraciones). El cargador **nunca** la borra ni la escribe |

Cada slot de 256 KB tiene:

| Offset | Contenido |
|---|---|
| +0x0000 | Cabecera de 36 bytes, sola en su sector de 4 KB (`W25Q_WriteClean` borra sectores enteros) |
| +0x1000 | Datos, hasta 258048 bytes (`FMAP_DATOS_MAX`). Alcanza para una pantalla de 240×320 (153600 bytes) |

| id | Imagen | Medidas | Bytes | Slot | Datos desde | Tanda |
|---|---|---|---|---|---|---|
| 0 | INSTR | 240×240 | 115200 | 0x000000 | 0x001000 | 1 |
| 1 | INDUC | 240×240 | 115200 | 0x040000 | 0x041000 | 1 |
| 2 | QMETER | 240×240 | 115200 | 0x080000 | 0x081000 | 1 |
| 3 | SIG | 240×240 | 115200 | 0x0C0000 | 0x0C1000 | 2 |
| 4 | MBACK | 240×240 | 115200 | 0x100000 | 0x101000 | 2 |
| 5 | MFRAME_ENTIRE | 240×240 | 115200 | 0x140000 | 0x141000 | 2 |
| 6 | HEADER | barra de 240×33 y 5 íconos de 28×15 | 20040 | 0x180000 | 0x181000 | 2 |
| 7 | MFRAME | 240×120 | 57600 | 0x1C0000 | 0x1C1000 | 2 |
| 8 | SPLASH | 240×240 | 115200 | 0x200000 | 0x201000 | 3 |
| 9 | USERSET | 240×240 | 115200 | 0x240000 | 0x241000 | 3 |
| 10–31 | libres | | | | | |

SPLASH (la pantalla de arranque InducQGen) y USERSET (la ilustración de USER SETTINGS) son las imágenes nuevas de la interfaz del InducQGen v3.0. Sus originales de 240×240 están en `Tools/imagenes/`.

### Formato de los datos (`FMAP_FMT_RGB565_BE` = 1)

- Cada píxel ocupa 2 bytes, con el byte alto primero, que es el orden en que el ILI9341 recibe por SPI. Van fila por fila.
- El principal lee con `W25Q_Read(..., W25Q_UINT8, ...)` a un buffer y se lo pasa directo a `tft_draw_buffer()`, sin intercambiar bytes (ver el ejemplo en `flash_map.h`).
- El formato 2 (`FMAP_FMT_PAL8`) queda reservado y sin definir.

En HEADER, la barra de 240×33 ocupa los primeros 15840 bytes de los datos. Después van los 5 íconos de batería de 28×15. El ícono `n` está en `FMAP_BAT_OFFSET(n)` = 15840 + 840·n:

| n | Ícono |
|---|---|
| 0 | cargando |
| 1 | 4 rayitas |
| 2 | 3 rayitas |
| 3 | 2 rayitas |
| 4 | 1 rayita |

### Cabecera

Son 9 palabras de 32 bits en big-endian. Se pueden leer como bytes o con `W25Q_UINT32`.

| Offset | Campo | Valor |
|---|---|---|
| 0 | magic | 0x49514749 ("IQGI") |
| 4 | version | 1 |
| 8 | id | número de slot |
| 12 | ancho | píxeles |
| 16 | alto | píxeles |
| 20 | formato | 1 = RGB565_BE |
| 24 | largo | bytes de datos |
| 28 | crc32_datos | CRC-32 de los datos, tal como están en la Flash |
| 32 | crc32_cab | CRC-32 de los bytes 0 a 31; detecta una cabecera grabada a medias |

- Un slot es válido solo si `fmap_cab_validar()` devuelve `FMAP_CAB_VALIDA`.
- Una cabecera toda en 0xFF es un slot vacío.
- El CRC-32 es el estándar, el mismo que `zlib.crc32` de Python. `fmap_crc32()` está en `flash_map.h` y se puede encadenar por bloques.

### Orden de grabación, a prueba de cortes de luz

1. Borrar el sector de la cabecera. Desde acá el slot es inválido.
2. Grabar los datos en tramos de 4 KB alineados a sector.
3. Releerlos con 0x3B y compararlos byte a byte.
4. Recién ahí grabar la cabecera, y releerla.

Si se corta en el medio, el slot queda inválido, nunca con datos a medias. En la PC se probó cortando la luz en cada una de las operaciones de una grabación (ver [Pruebas](#pruebas-sin-la-placa)).

## Configuración: `Core/Inc/loader_config.h`

Toda la configuración está en ese archivo. Se elige el modo y las imágenes, se compila y se graba.

### Modos

| `LOADER_MODO` | Qué hace | Qué escribe |
|---|---|---|
| `LOADER_GRABAR` | Graba y verifica las imágenes elegidas | Solo los sectores de esas imágenes |
| `LOADER_VERIFICAR` (por defecto) | Lista los 32 slots (vacío, inválido o válido, y si el CRC da bien) y compara byte a byte las imágenes compiladas con lo que hay en la Flash | Nada |
| `LOADER_VOLCAR` | Vuelca el slot `LOADER_VOLCAR_ID` por la consola, con el formato del sketch viejo | Nada |
| `LOADER_BORRAR_IMAGENES` | Borra 0x000000–0x7FFFFF en bloques de 64 KB. Exige además `LOADER_BORRAR_CONFIRMADO 1` | Toda la zona de imágenes |

### Imágenes y tandas

Con `LOADER_IMG_<NOMBRE>` en 1, esa imagen se compila y se graba. Con 0, no se enlaza.

Las 10 no entran juntas en los 512 KB del STM32, así que van en tres compilaciones:

| Tanda | Imágenes | Bytes | Flash interna usada (text + data) |
|---|---|---|---|
| 1 | INSTR, INDUC, QMETER | 345600 | 401188 de 524288 (77 %) |
| 2 | SIG, MBACK, MFRAME_ENTIRE, HEADER, MFRAME | 423240 | 478912 de 524288 (91 %) |
| 3 | SPLASH, USERSET | 230400 | 285948 de 524288 (55 %) |

- **Para elegir una tanda:** las `LOADER_IMG_...` de esa tanda en 1 y **todas las demás en 0**. Por ejemplo, la tanda 3 es `LOADER_IMG_SPLASH 1` y `LOADER_IMG_USERSET 1`, con las otras 8 en 0.
- **Las tandas no se pisan:** grabar una no toca los slots de las otras.
- **Límite:** las elegidas no pueden pasar de 458752 bytes, que son 512 KB menos 64 KB para el código. El código mide unos 54 KB en Debug. Si se pasan, la compilación falla con `#error ... no entran en la flash interna ...`.
- **La flash usada** se midió con el gcc de CubeIDE 1.19.0, igual que el Debug (-O0).

### Opciones

| Macro | Por defecto | Para qué |
|---|---|---|
| `LOADER_VOLCAR_ID` | `FMAP_ID_INSTR` (0) | Slot que vuelca `LOADER_VOLCAR` (de 0 a 31) |
| `LOADER_ESPERAR_CONFIRMACION` | 1 | Antes de escribir o borrar, espera ENTER o 's' por la consola; con 'n' o ESC cancela. En 0 arranca sin esperar |
| `LOADER_BORRAR_CONFIRMADO` | 0 | Segunda llave de `LOADER_BORRAR_IMAGENES` |
| `LOADER_QSPI_PRESCALER` | sin definir: 3, o sea 45 MHz, como el principal | Solo para diagnóstico, por ejemplo 7 = 22,5 MHz. Tiene que estar entre 3 y 255 |

La compilación se frena con un `#error` en estos casos:

- el modo no es válido;
- GRABAR sin imágenes;
- las imágenes no entran;
- BORRAR sin `LOADER_BORRAR_CONFIRMADO 1`;
- `LOADER_VOLCAR_ID` fuera de 0 a 31.

## Uso paso a paso

### 1. Importar y compilar (STM32CubeIDE 1.19.0)

1. File > Import > General > Existing Projects into Workspace > Next.
2. En "Select root directory", elegí la carpeta `Workspace_general/LoadImageToFlash` del repo. Dejá **sin marcar** "Copy projects into workspace", así se compila la carpeta del repo. Finish.
3. Elegí el modo y las imágenes en `Core/Inc/loader_config.h`.
4. Project > Build Project (configuración Debug).
   - Tiene que terminar con `0 errors, 0 warnings`.
   - Al final de la consola del build, `arm-none-eabi-size` muestra text, data y bss.

No hace falta abrir el `.ioc` ni regenerar código.

### 2. Grabarlo en la placa

1. Conectá el ST-LINK al SWD de la placa, como para el principal.
2. Run > Run As > STM32 C/C++ Application, o el botón Run. Usa la configuración `LoadImageToFlash Debug` que viene con el proyecto.
3. Al terminar de grabar, el STM32 arranca el cargador.

También se puede grabar `Debug/LoadImageToFlash.elf` con STM32CubeProgrammer.

### 3. Leer la consola

- **Puerto:** el COM del CP2102N (el USB-C de la placa), a **115200 8N1** y sin control de flujo. Sirve PuTTY, Tera Term o cualquier terminal serie.
- **Auto-reset:** el DTR del CP2102N está acoplado a NRST. Al abrir el puerto, la placa se reinicia y el cargador arranca de cero, así que se ve el encabezado completo. Si la terminal no maneja DTR, reiniciá la placa después de abrir el puerto.
- **Confirmación (GRABAR y BORRAR_IMAGENES):**
  - El cargador muestra lo que va a hacer y espera **ENTER o 's'**. Con 'n' o ESC cancela sin escribir nada.
  - Lo que se haya tipeado antes de la pregunta se descarta.
  - Así no importa que la placa se reinicie al abrir la terminal: nada se escribe hasta que confirmes.
  - Con el Monitor Serie del IDE de Arduino, escribí `s` y Enviar.
- **Fin:** imprime `READY`, o `CRASH!! <código> <nombre>` con el detalle en las líneas anteriores.

### 4. Las tres tandas, de punta a punta

Para grabar, `LOADER_MODO` va en `LOADER_GRABAR`. En cada tanda, sus `LOADER_IMG_...` van en 1 y las demás en 0 (ver [Imágenes y tandas](#imágenes-y-tandas)).

1. **Tanda 1:** compilar, grabar, abrir la terminal y dar ENTER. Tiene que terminar en `READY`.
2. **Tanda 2:** cambiar las `LOADER_IMG_...`, compilar, grabar y dar ENTER. Tiene que terminar en `READY`.
3. **Tanda 3:** lo mismo, con SPLASH y USERSET. Tiene que terminar en `READY`.
4. **Recomendado, `LOADER_VERIFICAR`:** compilar, grabar y abrir la terminal. Tienen que aparecer 10 slots válidos con su CRC bien, y `READY`.
5. **Grabar el programa principal** (ver el punto 5).

Si las tandas 1 y 2 ya estaban grabadas, alcanza con la 3: grabar una tanda no toca los slots de las otras.

Tiempos aproximados (los reales dependen del chip):
- **Cada imagen de 240×240:** con los tiempos típicos de la hoja de datos, unos 1,6 s entre borrar, escribir y verificar. Con los máximos, hasta unos 14 s.
- **`LOADER_BORRAR_IMAGENES`:** unos 20 s típicos; con los máximos, hasta unos 4 min.
- **El volcado de una imagen de 240×240:** son unos 340 KB de texto, unos 30 s a 115200. El sketch viejo iba a 9600.

### 5. Volver a dejar el programa principal

Abrí `proyecto_stm32f446` y grabalo como siempre (Run). Grabar el STM32 no toca la W25Q128: las imágenes quedan.

> **Ojo con `W25Q64_RunSelfTest()`**, del `main.c` del principal (commit `b6deb24`):
> - borra y escribe los sectores 0 y 1, que son la cabecera y el primer sector de datos de INSTR;
> - hoy no se llama;
> - si se llama con las imágenes grabadas, INSTR queda inválida y hay que volver a grabar la tanda 1;
> - convendría moverlo a la zona reservada (0x800000 en adelante).

## Qué muestra la consola

Esta salida es real: es el cargador con las imágenes de la tanda 1, pero corriendo en la PC contra la Flash simulada (ver [Pruebas](#pruebas-sin-la-placa)). Los tiempos son los típicos de la hoja de datos, no medidos en la placa.

```
==================================================
LoadImageToFlash: cargador de imagenes de la W25Q128
InducQGen v3.0 - TD2 UTN FRBA - Grupo 1
Compilado: Dec  6 2026 15:14:26
Modo: GRABAR
==================================================
Flash: ID JEDEC 0xEF4018 -> W25Q128JV-IQ/JQ, 16 MB
Registros de estado (solo diagnostico, no se modifican):
  SR1 = 0x00: BUSY=0 WEL=0 BP2..0=000 TB=0 SEC=0 SRP=0
  SR2 = 0x02: SRL=0 QE=1 LB3..1=000 CMP=0 SUS=0
  SR3 = 0x60: WPS=0 DRV1..0=11 (salida al 25%)
  Proteccion por BP/TB/SEC/CMP: ninguna (valores de fabrica)
  QE=1: IO2 e IO3 no funcionan como /WP ni /HOLD
--------------------------------------------------
Imagenes compiladas: 3 (CRC32 de los arrays controlado)
  id  nombre          medidas   datos en   bytes    CRC32
   0  INSTR           240x240   0x001000  115200   0xACAF1C7D
   1  INDUC           240x240   0x041000  115200   0xE0391617
   2  QMETER          240x240   0x081000  115200   0x70623E82
Se van a borrar y escribir:
  slot  0: 0x000000-0x01DFFF (cabecera + 29 sectores de datos)
  slot  1: 0x040000-0x05DFFF (cabecera + 29 sectores de datos)
  slot  2: 0x080000-0x09DFFF (cabecera + 29 sectores de datos)
El resto de la Flash, incluida la mitad alta (0x800000-0xFFFFFF), no se toca.

ENTER o 's' para grabar; 'n' o ESC para cancelar.
Confirmado.

[0] INSTR: 240x240, 115200 B, slot 0x000000
    borrar la cabecera ............     45 ms
    borrar y escribir los datos ...   1511 ms (29 sectores de 4 KB)
    verificar (0x3B) ..............     10 ms, CRC32 0xACAF1C7D OK
    escribir y verificar cabecera .     46 ms
    OK
[1] INDUC: ...
[2] QMETER: ...
Grabadas y verificadas 3 imagenes en 4836 ms
READY
```

Sobre los tiempos que muestra:
- **"borrar y escribir los datos" va junto** porque la librería borra y escribe en una sola llamada (`W25Q_WriteClean`).
- **"borrar la cabecera"** es el borrado de un sector solo, y sirve de referencia.

Así se ve un error en el que la lectura dual falla pero los datos están bien grabados:

```
[1] INDUC: 240x240, 115200 B, slot 0x040000
    borrar la cabecera ............     45 ms
    borrar y escribir los datos ...   1511 ms (29 sectores de 4 KB)
  INDUC: con 0x3B difiere el byte 0x044039: esperado 0x53, leido 0x43
  INDUC: con la lectura estandar (0x03) el bloque 0x044000 esta bien.
  Los datos estan grabados: falla la lectura dual (IO0 + IO1 a 45 MHz).
CRASH!! 22 LECTURA_DUAL
```

## Códigos de resultado

El 0 y del 1 al 7 son los códigos de la librería (`W25Qxx_result_t`). Del 20 en adelante son los del cargador.

| Código | Nombre | Qué pasó | Qué revisar |
|---|---|---|---|
| 0 | `READY` | Todo bien | |
| 1 | `UPDATE_ERR` | La HAL del QUADSPI devolvió error. Si el detalle dice `(TIMEOUT)`, la Flash no bajó BUSY a tiempo o el QUADSPI quedó trabado | Alimentación y cableado de la Flash. El cargador reinicia el QUADSPI y la Flash (reset 0x66/0x99) y muestra SR1; reiniciá la placa y probá de nuevo |
| 2, 3, 4 | `PAGE_BLOCK_INVALID`, `OVERFLOW_INVALID`, `INCORRECT_MODIFIER` | Parámetros fuera de rango para la librería | No debería pasar: sería un error del cargador |
| 5 | `LATCHED_INVALID` | Después del Write Enable (0x06) la Flash no puso WEL en 1: no recibió el comando | Comunicación (cableado, /HOLD) y alimentación |
| 6 | `INCOMPATIBLE_MODULE` | El ID JEDEC no es de una W25Q que conozca la librería. No se escribe nada | Si el ID es 0xFFFFFF o 0x000000, la Flash no responde: revisar alimentación, cableado, /CS y /HOLD a 3,3 V |
| 7 | `TIMEOUT` | La librería lo define, pero con esta HAL nunca sale: un timeout llega como 1 con `(TIMEOUT)` | Ver los [hallazgos](#hallazgos-informados-sin-corregir) |
| 20 | `MODELO` | La Flash responde, pero no es una W25Q128JV. Por ejemplo, la librería acepta una W25Q64, pero el mapa usa 16 MB. No se escribe nada | El chip montado |
| 21 | `VERIFICACION` | Lo grabado no coincide, ni con 0x3B ni con 0x03. Se muestra el primer byte distinto. La cabecera no se graba: el slot queda inválido | Protección (BP, CMP), los 3,3 V durante el borrado y la programación, el chip |
| 22 | `LECTURA_DUAL` | Los datos están bien con 0x03, pero la lectura dual 0x3B, que es la que usa el principal, lee mal | La señal a 45 MHz: ver [abajo](#si-la-verificación-falla-o-falla-al-azar) |
| 23 | `CRC_ORIGEN` | Un array compilado no da el CRC32 de su header. No se escribe nada | El `img_*.h` se editó a mano o se rompió: regenerarlo con `img2flash.py` |
| 24 | `CABECERA` | La cabecera releída no coincide con la grabada. El slot queda inválido | Reintentar; si se repite, igual que el 21 |
| 25 | `DIFERENCIAS` | VERIFICAR encontró slots inválidos, con el CRC mal, o imágenes distintas o faltantes | El detalle está en las líneas anteriores |
| 26 | `CANCELADO` | Se respondió 'n' o ESC. No se escribió ni se borró nada | |
| 27 | `CONFIG` | Configuración inválida, detectada al correr | No debería pasar si `loader_config.h` compiló |
| 99 | `ERROR_HANDLER` | Falló una inicialización de la HAL, por ejemplo el reloj (una Nucleo sin `PRUEBAS_NUCLEO`), o un `assert_param` | Si la USART2 ya estaba iniciada, se imprime `CRASH!! 99 ERROR_HANDLER`, y si fue un assert, el archivo y la línea |

## LED_STATUS (PA1)

| Patrón | Estado |
|---|---|
| Fijo | Trabajando |
| Destello corto, una vez por segundo | Esperando ENTER o 's' |
| Parpadeo lento (1 Hz) | Terminó bien (`READY`) |
| Parpadeo rápido (5 Hz) | Terminó con error (`CRASH!!`) o se llegó a `Error_Handler` |

El LED (R35/D9) figura DNS en el esquemático, así que puede no estar montado. La salida principal es la consola.

## Si la verificación falla (o falla al azar)

1. **Mirá el encabezado de la consola.**
   - **`ID JEDEC`:** tiene que decir 0xEF4018 (o 0xEF7018). Si dice `sin respuesta` (0xFFFFFF o 0x000000), revisá alimentación, cableado y /CS.
   - **`QE=0`:** IO2 e IO3 funcionan como /WP y /HOLD.
     - Un /HOLD flotante pausa la Flash al azar.
     - Un /WP en bajo, con SRP=1, bloquea la escritura.
     - Hay que llevar **/HOLD (pin 7) y /WP (pin 3) a 3,3 V**; en el esquemático figuran sin conectar.
   - **`QE=1`:** es lo de fábrica en las W25Q128JV-IQ/JQ. IO2 e IO3 no cumplen esas funciones y la librería no los usa en modo de 1 línea. Igual conviene no dejarlos flotando.
   - **Protección:** el cargador avisa si hay BP/TB/SEC/CMP activos o WPS=1. No los cambia: son solo diagnóstico.
2. **Según el código de error:**
   - **22 (0x3B mal y 0x03 bien):** hay un problema de señal en la lectura dual a 45 MHz.
     - Probá `LOADER_QSPI_PRESCALER 7` (22,5 MHz). Si así funciona, es la señal: largo de pistas o cables, masa.
     - El principal lee con 0x3B a 45 MHz. Hay que resolverlo en el hardware, o bajar también el reloj del QUADSPI del principal (decisión del grupo).
   - **21 (mal con las dos lecturas):** la Flash no grabó lo que se le mandó. Mirá los bits de protección y los 3,3 V durante el borrado y la programación.
   - **1 con `(TIMEOUT)`:** la Flash quedó ocupada. El cargador la reinicia y muestra cómo quedó SR1. Si se repite, revisá la alimentación o el chip.
3. **Para descartar la grabación**, `LOADER_VERIFICAR` relee todo sin escribir. Si un CRC da mal con 0x3B, lo recalcula con 0x03 para separar un problema de señal de datos dañados.

## Agregar una imagen nueva

1. **Generar el header.** Desde esta carpeta:

   ```
   python Tools/img2flash.py foto.png -n logo --png
   ```

   - Genera `Core/Inc/imagenes/img_logo.h`. Trae `IMG_LOGO_ANCHO`, `_ALTO`, `_FORMATO`, `_BYTES`, `_CRC32` y el array `img_logo_datos[]`, con los bytes exactos de la Flash.
   - Con `--png` deja además `Tools/salida/img_logo.png`, para revisar colores y orientación antes de grabar.
   - Por defecto encaja la imagen en 240×320 manteniendo la proporción. `--cover` llena y recorta, `--stretch` deforma, y `-W`/`-H` cambian el tamaño. Son las mismas opciones de `img2c.py`.
   - `--bin` deja el `.bin` exacto.
   - `python Tools/img2flash.py --todas` regenera las 10 imágenes del mapa: las 8 del sketch viejo desde `Proyecto_arduino`, y SPLASH y USERSET desde `Tools/imagenes/` (estas dos necesitan Pillow).
2. **`flash_map.h`:** elegir un slot libre (de 10 a 31), por ejemplo `#define FMAP_ID_LOGO 10u`. Si el tamaño es fijo, conviene agregar también `#define FMAP_LARGO_LOGO 153600u`. Como este archivo es el contrato con el principal, acordalo con el grupo.
3. **`loader_config.h`:**
   - Agregar la macro:

     ```c
     #ifndef LOADER_IMG_LOGO
     #define LOADER_IMG_LOGO  1   /* id 10, 240x320 */
     #endif
     ```

   - Sumar `+ LOADER_IMG_LOGO` en `LOADER_CANT_IMAGENES`.
   - Sumar `+ LOADER_IMG_LOGO * FMAP_LARGO_LOGO` en `LOADER_BYTES_IMAGENES`.
4. **`Core/Src/imagenes.c`:** el include, con su control de medidas, y la entrada de la tabla:

   ```c
   #if LOADER_USA_IMAGENES && LOADER_IMG_LOGO
   #include "imagenes/img_logo.h"
   _Static_assert(IMG_LOGO_BYTES == FMAP_LARGO_LOGO, "IMG_LOGO: no coincide con flash_map.h");
   #endif
   ...
   #if LOADER_IMG_LOGO
     IMAGEN(FMAP_ID_LOGO, "LOGO", IMG_LOGO, img_logo_datos),
   #endif
   ```

5. **Compilar y grabar en modo GRABAR.** Antes de tocar la Flash, el cargador controla:
   - que el slot exista;
   - que no haya ids repetidos;
   - el formato;
   - que el largo entre en el slot;
   - que el CRC-32 del array sea el del header.

## Equivalencia con `LoadImageToFlash.ino`

| Sketch viejo (Blue Pill + W25Q64) | LoadImageToFlash |
|---|---|
| `NUM_IMAGE n` | `LOADER_IMG_<NOMBRE> 1`. Se pueden grabar varias en la misma compilación |
| `WRITE_OR_READ 0` | `LOADER_MODO LOADER_GRABAR`, que además verifica |
| `WRITE_OR_READ != 0` | `LOADER_MODO LOADER_VOLCAR` con `LOADER_VOLCAR_ID n` |
| `QUARTER_IMAGE_SELECTED q` | Ya no hace falta: la imagen entra entera en los 512 KB |
| Imagen n en `n × 0x20000`; fragmento q en `+ q × 0x8000` | Slot n en `n × 0x40000`, con la cabecera en +0 y los datos en +0x1000 |
| HEADER en el slot 63 con q = 2 (0x7F0000) | Slot 6 (0x180000) |
| MFRAME no se grababa (el visor lo leía en 0x7E0000) | Slot 7 (0x1C0000), 240×120 |
| Arrays `PROGMEM` de valores nativos, grabados con `UINT16` (big-endian) | Arrays `uint8_t` con esos mismos bytes, grabados con `W25Q_UINT8`. En la Flash quedan los mismos bytes |
| 9600 baudios | 115200 |
| `READY` / `CRASH!! <n>` | `READY` / `CRASH!! <n> <NOMBRE>` |
| No verificaba | Verifica byte a byte con 0x3B (y con 0x03 si falla) y por CRC-32 |

**El volcado es igual al viejo, byte a byte.** En la PC se lo comparó contra una reimplementación independiente del algoritmo viejo.

- **Encabezado y franjas:**
  - Empieza con `READING\n`.
  - Sigue en franjas de 4800 bytes (2400 valores, 10 filas).
  - Cada valor va en decimal y seguido de `.`.
- **Saltos de línea:**
  - Hay un `\n` después de cada valor cuyo índice dentro de su franja es múltiplo de 128, empezando por el índice 0.
  - Por eso la primera línea después de `READING` tiene un solo valor. En las franjas siguientes, el primer valor queda al final de la última línea (incompleta) de la franja anterior.
- **Lo que se agrega:**
  - Antes de `READING` sale el encabezado de la consola.
  - Al final sale `Volcados <n> bytes del slot <id>, CRC32 0x...` y `READY`.
- **Cuántos bytes se vuelcan:** los `largo` bytes de la cabecera. Si el slot no es válido, avisa y vuelca 115200 bytes, como el viejo.

El comentario del sketch sobre `offsetCorrection` (3968 bytes) corresponde a una versión anterior, con fragmentos de 28800 bytes. Con los fragmentos de 32768 bytes (8 sectores justos), la imagen vieja ya quedaba contigua y esa corrección está comentada. El volcado nuevo lee los mismos 115200 bytes contiguos.

## NUCLEO-F446RE

1. **Crear `Core/Inc/config_local.h`.** No se versiona.

   ```c
   #define PRUEBAS_NUCLEO
   /* #define LOADER_QSPI_PRESCALER 7 */
   ```

   - **Qué hace `PRUEBAS_NUCLEO`:**
     - Pone el HSE en modo bypass. La Nucleo no tiene cristal: los 8 MHz salen del MCO del ST-LINK.
     - Hace que LD2 (PA5) copie a LED_STATUS. Con `Error_Handler`, LD2 también parpadea.
   - **Nunca definirlo para la placa,** porque ahí PA5 es DAC_OUT2.
   - **Si falta en una Nucleo,** la configuración del reloj falla antes de que exista la UART. No sale nada por la consola y LD2 queda apagado: parece muerta.
2. **Cablear el módulo W25Q:**
   - PB2 → CLK.
   - PB6 → /CS.
   - PC9 → DI (IO0).
   - PC10 → DO (IO1).
   - 3V3 y GND.
   - /WP y /HOLD del módulo a 3V3.

   Con cables tipo dupont, la lectura dual a 45 MHz puede fallar (código 22). En ese caso, activar `LOADER_QSPI_PRESCALER 7` en `config_local.h`.
3. **Consola:**
   - La USART2 (PA2/PA3) sale por el puerto COM virtual del ST-LINK ("STMicroelectronics STLink Virtual COM Port"), a 115200 8N1.
   - **No hay auto-reset:** abrí la terminal y apretá RESET (el botón negro) para ver el encabezado.

## Pruebas sin la placa

- **Conversor:** desde esta carpeta, `python -m unittest discover -s Tools -p "test_*.py"`. Son 23 pruebas:
  - las cantidades de píxeles;
  - la ida y vuelta de header viejo a header nuevo, con valores idénticos;
  - el CRC igual a `zlib.crc32`;
  - los modos encajar, cover y stretch;
  - los colores puros;
  - el `.bin` y la previsualización;
  - que los 10 headers de `Core/Inc/imagenes/` sean exactamente lo que genera `--todas`, incluidos SPLASH y USERSET desde sus originales.
- **Firmware:** `sh Tests/host/run.sh`, en Git Bash con gcc.
  - Compila la librería **real** `w25qxx.c`, `cargador.c`, `flash_diag.c` e `imagenes.c` con `-Wall -Wextra -Werror` (y `-Wpedantic` en lo propio). Las compila contra dos stubs:
    - una HAL falsa, con la misma lógica de estados del QUADSPI que la HAL del paquete STM32Cube FW_F4 V1.28.3 (driver 1.8.5);
    - una W25Q128 simulada, que valida los modos de línea, la dirección y los dummy de cada comando, y lleva el tiempo con los valores típicos de la hoja de datos.
  - La W25Q128 simulada tiene:
    - 16 MB en RAM;
    - borrar deja 0xFF y programar solo baja bits;
    - WEL obligatorio y BUSY;
    - la vuelta al principio de la página;
    - power-down y reset 0x66/0x99.
  - Prueba:
    - grabar y verificar;
    - que fuera de los sectores de cada imagen no cambie ni un byte de los 16 MB;
    - un corte de luz en cada programación, borrado y lectura de una grabación: el slot queda inválido o con la imagen nueva completa, nunca con la vieja;
    - ID incompatible y Flash ausente, la W25Q64, BUSY colgado (timeout y recuperación), la HAL trabada al arrancar, bits que no se programan, falla solo de la lectura dual y timeout al leer;
    - VERIFICAR, VOLCAR (igual al viejo), BORRAR_IMAGENES y la confirmación;
    - la tabla de imágenes;
    - las tres tandas reales, con su CRC contra el de `zlib`;
    - los `#error` de `loader_config.h`.
- **Compilación ARM sin abrir CubeIDE:** el build headless, en un workspace temporal. En Windows, `-import` necesita la forma `file:/`.

  ```
  stm32cubeidec.exe --launcher.suppressErrors -nosplash
    -application org.eclipse.cdt.managedbuilder.core.headlessbuild
    -data <workspace temporal> -import file:/C:/.../LoadImageToFlash
    -cleanBuild LoadImageToFlash/Debug
  ```

## Hallazgos (informados, sin corregir)

En la librería `w25qxx.c/.h`, que se copió tal cual:

1. **`W25QXX_TIMEOUT` nunca sale.** La librería lo espera cuando la HAL devuelve `HAL_TIMEOUT` (`w25qxx.c:99`). Pero la HAL (paquete FW_F4 V1.28.3, driver 1.8.5), ante un timeout, devuelve `HAL_ERROR` (`stm32f4xx_hal_qspi.c:2723-2726`), así que llega como `W25QXX_UPDATE_ERR`.
2. **Después de un timeout, la HAL queda trabada.**
   - `hqspi.State` queda en `HAL_QSPI_STATE_ERROR`.
   - `HAL_QSPI_Abort()`, que es lo que llama la librería, solo actúa si `State & 0x2` (`stm32f4xx_hal_qspi.c:2361`), así que no hace nada.
   - Todas las llamadas siguientes devuelven `HAL_BUSY`, que llega como `UPDATE_ERR`.
   - Un timeout en `HAL_QSPI_Receive` deja `State` en READY con el periférico todavía ocupado, y el comando siguiente vence.
   - El cargador lo resuelve por su cuenta: ABORT por registro, `HAL_QSPI_DeInit`, reset del QUADSPI por RCC, `MX_QUADSPI_Init` y `W25Q_Begin`.
   - El principal va a necesitar algo parecido.
3. **`W25Q_Begin()` pierde el ID crudo.** Cuando el bus falla, devuelve `INCOMPATIBLE_MODULE` aunque la causa sea la HAL trabada. Por eso el cargador lee el 0x9F por su cuenta y, si la HAL estaba trabada, reinicia el QUADSPI y repite `W25Q_Begin` antes de culpar al chip.
4. **Comentarios de la W25Q64.** Todavía hay comentarios que hablan de la W25Q64, incluido el de `W25QXX_TIMEOUT_CHIP_ERASE` ("tCE máx. 100 s"). Según la hoja de datos de la W25Q128JV, el máximo es 200 s, y el timeout es de 120 s. El cargador nunca borra el chip entero.
5. **Chequeo de página que nunca rechaza.** `validate()` compara `startPage >= W25QXX_PAGES_QTY`, pero con 16 MB son 65536 páginas y `startPage` es `uint16_t`, así que siempre da falso. No es grave, porque todas las páginas existen, pero con `-Wextra` gcc avisa (`-Wtype-limits`).
6. **Acepta la W25Q64 con la geometría de 16 MB.** La librería acepta los IDs de la W25Q64 (0xEF4017 y 0xEF7017) con esa geometría. En una W25Q64, las direcciones desde 8 MB darían la vuelta. Por eso el cargador acepta solo la W25Q128 (error 20).

En el `main.c` del principal (commit `b6deb24`): `W25Q64_RunSelfTest()` borra y escribe los sectores 0 y 1, que son los de INSTR (ver el punto 5 de [Uso paso a paso](#uso-paso-a-paso)).

## Archivos

```
LoadImageToFlash/
  README.md               este archivo
  .gitignore              Debug/, Release/, Tests/build/, Tools/salida/, __pycache__/, config_local.h
  .project .cproject .mxproject .settings/ LoadImageToFlash.ioc
  "LoadImageToFlash Debug.launch"  STM32F446RETX_FLASH.ld  STM32F446RETX_RAM.ld
  Drivers/                CMSIS y HAL (los de b6deb24)
  Core/Startup/           startup_stm32f446retx.s
  Core/Inc/
    loader_config.h       TODA la configuracion
    flash_map.h           mapa de la Flash: contrato con el principal
    cargador.h            logica del cargador y codigos de resultado
    flash_diag.h          ID JEDEC y registros de estado (solo lectura)
    consola.h             USART2: printf y teclas
    plataforma.h          tiempo, LED y reinicio del QUADSPI (main.c / stub de la PC)
    imagenes.h            tabla de imagenes de la compilacion
    imagenes/img_*.h      las 10 imagenes (generadas: NO EDITAR)
    w25qxx.h main.h stm32f4xx_hal_conf.h stm32f4xx_it.h
  Core/Src/
    cargador.c flash_diag.c consola.c imagenes.c
    main.c                CubeMX; lo propio solo en los bloques USER CODE
    w25qxx.c stm32f4xx_it.c stm32f4xx_hal_msp.c system_stm32f4xx.c syscalls.c sysmem.c
  Tools/
    img2flash.py          imagenes y headers viejos -> img_*.h (+ .bin y .png)
    test_img2flash.py
    imagenes/             originales de SPLASH y USERSET (240x240)
  Tests/host/
    run.sh                pruebas del firmware en la PC
    test_cargador.c test_imagenes.c
    stubs/                HAL falsa, W25Q128 simulada y "placa" de la PC
```

CubeIDE solo compila `Core/` y `Drivers/`, así que `Tools/` y `Tests/` quedan fuera del firmware.

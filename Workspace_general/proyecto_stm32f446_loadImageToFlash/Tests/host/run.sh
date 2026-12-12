#!/bin/sh
#
# Pruebas en la PC del firmware de LoadImageToFlash. Uso, desde la raiz del
# repo o desde cualquier carpeta:
#
#     sh Workspace_general/LoadImageToFlash/Tests/host/run.sh
#
# Compila cargador.c, flash_diag.c, imagenes.c y la libreria w25qxx.c REAL
# contra una HAL falsa y una W25Q128 simulada (stubs/), y corre:
#   test_cargador   todas las pruebas del cargador (ver test_cargador.c)
#   test_tanda1/2/3 las imagenes reales de cada tanda: CRC, grabar, verificar
#   loader_config.h los #error que tienen que saltar (y los que no)
# Lo compilado queda en Tests/build/ (no se versiona).
#
# Flags: -std=c11 -Wall -Wextra -Werror -funsigned-char (char sin signo,
# como en ARM) y -Wpedantic en lo propio; sanitizers si el compilador los
# trae. Variables: CC (default gcc), ECO=1 (muestra la consola simulada).

set -eu

CC=${CC:-gcc}
AQUI=$(cd "$(dirname "$0")" && pwd)
PROY=$(cd "$AQUI/../.." && pwd)
OUT=$PROY/Tests/build
mkdir -p "$OUT"

INC="-I$AQUI/stubs -I$PROY/Core/Inc"
BASE="-std=c11 -Wall -Wextra -Werror -funsigned-char -g -O1"
PROPIO="$BASE -Wpedantic -Wshadow -Wstrict-prototypes -Wmissing-prototypes"

probar() {
  echo 'int main(void){return 0;}' > "$OUT/probe.c"
  $CC $1 "$OUT/probe.c" -o "$OUT/probe.exe" >/dev/null 2>&1 && "$OUT/probe.exe" >/dev/null 2>&1
}
if probar "-fsanitize=address,undefined"; then
  SAN="-fsanitize=address,undefined -fno-omit-frame-pointer"
elif probar "-fsanitize=undefined -fsanitize-undefined-trap-on-error"; then
  SAN="-fsanitize=undefined -fsanitize-undefined-trap-on-error"
else
  SAN=""
fi
echo "CC=$($CC --version | head -n 1)"
echo "sanitizers: ${SAN:-ninguno}"
echo "proyecto: $PROY"
echo

fallo=0

# Compila un .c a un .o: compilar <flags> <fuente> <objeto> [defines...]
compilar() {
  flags=$1; fuente=$2; objeto=$3; shift 3
  $CC $flags $SAN $INC "$@" -c "$fuente" -o "$objeto"
}

# ---- test_cargador ----
echo "== test_cargador"
# La libreria no es nuestra (se copia tal cual): sin -Wpedantic y con
# -Wno-type-limits, porque con la geometria de la W25Q128 su chequeo
# "startPage >= W25QXX_PAGES_QTY" compara un uint16_t con 65536 y -Wextra
# avisa que siempre es falso (hallazgo informado, no se corrige aca).
compilar "$BASE -Wno-type-limits" "$PROY/Core/Src/w25qxx.c" "$OUT/w25qxx.o"
compilar "$PROPIO" "$PROY/Core/Src/cargador.c"     "$OUT/cargador.o"
compilar "$PROPIO" "$PROY/Core/Src/flash_diag.c"   "$OUT/flash_diag.o"
compilar "$PROPIO" "$AQUI/stubs/sim_w25q128.c"     "$OUT/sim.o"
compilar "$PROPIO" "$AQUI/stubs/plataforma_host.c" "$OUT/plataforma.o"
compilar "$PROPIO" "$AQUI/test_cargador.c" "$OUT/test_cargador.o"
$CC $SAN "$OUT/test_cargador.o" "$OUT/w25qxx.o" "$OUT/cargador.o" "$OUT/flash_diag.o" \
  "$OUT/sim.o" "$OUT/plataforma.o" -o "$OUT/test_cargador.exe"
if (cd "$OUT" && ./test_cargador.exe); then :; else fallo=1; fi
echo

# ---- tandas reales ----
# imagenes <nombres...>: los -D de las 10 LOADER_IMG_..., las nombradas en 1
# y las demas en 0. Asi las pruebas no dependen de lo que tenga
# loader_config.h, que se edita a mano para grabar cada tanda.
TODAS="INSTR INDUC QMETER SIG MBACK MFRAME_ENTIRE HEADER MFRAME SPLASH USERSET"
imagenes() {
  r=""
  for i in $TODAS; do
    v=0
    for s in "$@"; do
      if [ "$s" = "$i" ]; then v=1; fi
    done
    r="$r -DLOADER_IMG_$i=$v"
  done
  echo "$r"
}
TANDA1=$(imagenes INSTR INDUC QMETER)
TANDA2=$(imagenes SIG MBACK MFRAME_ENTIRE HEADER MFRAME)
TANDA3=$(imagenes SPLASH USERSET)
NINGUNA=$(imagenes)
for t in 1 2 3; do
  eval "defs=\"-DLOADER_MODO=1 \$TANDA$t\""
  echo "== test_tanda$t ($defs)"
  # shellcheck disable=SC2086
  compilar "$PROPIO" "$PROY/Core/Src/imagenes.c" "$OUT/imagenes_t$t.o" $defs
  # shellcheck disable=SC2086
  compilar "$PROPIO" "$AQUI/test_imagenes.c" "$OUT/test_imagenes_t$t.o" $defs
  $CC $SAN "$OUT/test_imagenes_t$t.o" "$OUT/imagenes_t$t.o" "$OUT/w25qxx.o" "$OUT/cargador.o" \
    "$OUT/flash_diag.o" "$OUT/sim.o" "$OUT/plataforma.o" -o "$OUT/test_tanda$t.exe"
  if (cd "$OUT" && ./test_tanda$t.exe); then :; else fallo=1; fi
  echo
done

# ---- loader_config.h: #error esperados ----
echo "== loader_config.h"
# debe_fallar <texto del #error> <defines...>
debe_fallar() {
  texto=$1; shift
  if $CC -std=c11 $INC "$@" -fsyntax-only "$PROY/Core/Src/imagenes.c" > "$OUT/error.txt" 2>&1; then
    echo "FALLA no salto el #error con: $*"; fallo=1
  elif grep -q "$texto" "$OUT/error.txt"; then
    echo "OK    #error \"...$texto...\" con: $*"
  else
    echo "FALLA otro error con: $*"; cat "$OUT/error.txt"; fallo=1
  fi
}
debe_compilar() {
  if $CC -std=c11 -Wall -Wextra -Werror -Wpedantic $INC "$@" -fsyntax-only "$PROY/Core/Src/imagenes.c" > "$OUT/error.txt" 2>&1; then
    echo "OK    compila con: ${*:-(valores por defecto)}"
  else
    echo "FALLA no compila con: $*"; cat "$OUT/error.txt"; fallo=1
  fi
}
debe_compilar
for t in 1 2 3; do
  eval "defs=\$TANDA$t"
  # shellcheck disable=SC2086
  debe_compilar -DLOADER_MODO=1 $defs
  # shellcheck disable=SC2086
  debe_compilar -DLOADER_MODO=2 $defs
done
# shellcheck disable=SC2086
debe_compilar -DLOADER_MODO=2 $NINGUNA
debe_compilar -DLOADER_MODO=3 -DLOADER_VOLCAR_ID=31
debe_compilar -DLOADER_MODO=4 -DLOADER_BORRAR_CONFIRMADO=1
# shellcheck disable=SC2086
debe_compilar -DLOADER_MODO=3 $(imagenes $TODAS)
# shellcheck disable=SC2086
debe_fallar "no entran en la flash interna" -DLOADER_MODO=1 $(imagenes INSTR INDUC QMETER SIG)
# shellcheck disable=SC2086
debe_fallar "no entran en la flash interna" -DLOADER_MODO=2 $(imagenes INSTR INDUC QMETER SIG)
# shellcheck disable=SC2086
debe_fallar "no entran en la flash interna" -DLOADER_MODO=1 $(imagenes INSTR INDUC QMETER SPLASH)
# shellcheck disable=SC2086
debe_fallar "no entran en la flash interna" -DLOADER_MODO=1 $(imagenes SIG MBACK MFRAME_ENTIRE HEADER MFRAME USERSET)
debe_fallar "BORRAR_IMAGENES borra TODAS" -DLOADER_MODO=4
# shellcheck disable=SC2086
debe_fallar "sin imagenes" -DLOADER_MODO=1 $NINGUNA
debe_fallar "LOADER_MODO tiene que ser" -DLOADER_MODO=5
debe_fallar "LOADER_VOLCAR_ID tiene que estar" -DLOADER_MODO=3 -DLOADER_VOLCAR_ID=32
echo

if [ "$fallo" -eq 0 ]; then
  echo "TODO OK"
else
  echo "HUBO FALLAS"
fi
exit "$fallo"

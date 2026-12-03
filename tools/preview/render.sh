#!/usr/bin/env bash
# Usage: render.sh <lvgl source dir> <work dir>. Writes shot-0..3.png of main/app.c into <work dir>.
# Needs a generated assets/fonts/app_font_20.c and Pillow. <work dir>/liblvgl.a is reused when present.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
lvgl="$(cd -- "$1" && pwd)"; mkdir -p "$2"; work="$(cd -- "$2" && pwd)"
flags=(-std=gnu11 -O1 -w -DLV_CONF_INCLUDE_SIMPLE -I"${root}/tools/preview" -I"${lvgl}" -I"${root}/main")
if [[ ! -f "${work}/liblvgl.a" ]]; then
    mkdir -p "${work}/obj"
    ( cd "${work}/obj" && find "${lvgl}/src" -name '*.c' -print0 \
        | xargs -0 -P "$(getconf _NPROCESSORS_ONLN)" -I{} bash -c \
            'src="$1"; shift; cc "$@" -c "${src}" -o "$(printf %s "${src}" | cksum | tr " " -).o"' _ {} "${flags[@]}" )
    find "${work}/obj" -name '*.o' -print0 | xargs -0 ar rcs "${work}/liblvgl.a"
    rm -rf "${work}/obj"
fi
cc "${flags[@]}" "${root}/tools/preview/host.c" "${root}/main/app.c" "${root}/assets/fonts/app_font_20.c" \
    "${work}/liblvgl.a" -lm -o "${work}/host"
cd "${work}"
# Start screen; after UP; after OK and 3 s; after DOWN. The tool gets no environment, no network (on CI) and 60 s.
run=(env -i)
if [[ "${CI:-}" == true ]]; then run=(sudo unshare --net -- sudo -u "$(id -un)" env -i timeout 60); fi
"${run[@]}" "${work}/host" sUsOt3000sDs
python3 - <<'PY'
from PIL import Image
for i in range(4):
    Image.open(f"shot-{i}.ppm").save(f"shot-{i}.png", optimize=True)
PY

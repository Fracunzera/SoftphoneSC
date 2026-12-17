#!/usr/bin/env bash
# build.sh - Compila PJSIP y el softphone con MSYS2 (UCRT64) y genera el .msi.
# Lo llama build.ps1. Uso: build.sh <carpeta-de-salida-windows>
set -euo pipefail
OUT="$(cygpath -u "$1")"
LOG="$OUT/build.log"
exec > >(tee -a "$LOG") 2>&1
step() { echo; echo "=== [$(date +%T)] $* ==="; }
trap 'echo; echo "*** ERROR en la línea $LINENO (código $?) ***"' ERR

step "Paquetes de MSYS2 (compilador, CMake, Qt 6)"
pacman -S --needed --noconfirm git make \
    mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja \
    mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-qt6-base mingw-w64-ucrt-x86_64-openssl
pacman -S --needed --noconfirm mingw-w64-ucrt-x86_64-qt6-translations || echo "AVISO: sin traducciones de Qt"
pacman -S --needed --noconfirm mingw-w64-ucrt-x86_64-qtkeychain-qt6 \
    || echo "AVISO: no se pudo instalar QtKeychain; la clave irá al registro de Windows"

step "PJSIP"
mkdir -p /c/dev && cd /c/dev
[ -d pjproject ] || git clone --depth 1 https://github.com/pjsip/pjproject.git
cd pjproject
echo '#define PJMEDIA_HAS_VIDEO 0' > pjlib/include/pj/config_site.h
if [ ! -f /c/dev/pjsip/lib/pkgconfig/libpjproject.pc ]; then
    ./configure --prefix=/c/dev/pjsip --disable-video --disable-libwebrtc --disable-libyuv \
                --disable-openh264 --disable-v4l2 CFLAGS="-O2"
    make dep
    make -j"$(nproc)"
    make install
else
    echo "PJSIP ya estaba compilado"
fi
# El compilador nativo no entiende rutas estilo MSYS (/c/dev/...): pasarlas a C:/dev/...
sed -i 's#/c/dev/pjsip#C:/dev/pjsip#g' /c/dev/pjsip/lib/pkgconfig/libpjproject.pc
grep -E '^(prefix|libdir|includedir)' /c/dev/pjsip/lib/pkgconfig/libpjproject.pc || true

step "Softphone"
cd /c/dev/softphone-sc
echo "Versión: $(cat VERSION)"
export PKG_CONFIG_PATH=/c/dev/pjsip/lib/pkgconfig
rm -rf build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release ${SOFTPHONE_PROV_URL:+-DSOFTPHONE_PROV_URL=$SOFTPHONE_PROV_URL}
cmake --build build

step "DLL de Qt y de MinGW"
D=build/deploy
rm -rf "$D" && mkdir -p "$D"
P=/ucrt64/share/qt6/plugins
for sub in platforms styles tls networkinformation; do
    if [ -d "$P/$sub" ]; then mkdir -p "$D/$sub" && cp "$P/$sub"/*.dll "$D/$sub/"; fi
done
mkdir -p "$D/translations"
QM=$(find /ucrt64/share -name 'qtbase_es.qm' 2>/dev/null | head -1)
if [ -n "$QM" ]; then cp "$QM" "$D/translations/"; else echo "AVISO: sin traducción de Qt"; fi
deps() { ldd "$@" 2>/dev/null | awk '/\/ucrt64\//{print $3}' | sort -u; }
for i in 1 2 3 4; do
    deps build/softphone-sc.exe $(find "$D" -name '*.dll') | xargs -r cp -u -t "$D"
done
echo "$(find "$D" -name '*.dll' | wc -l) DLL copiadas"

step "Versión portable (.zip)"
P="build/portable/Softphone Santa Cruz"
rm -rf build/portable && mkdir -p "$P"
cp -r "$D"/. "$P/"
cp build/softphone-sc.exe recursos/Guia-rapida.txt "$P/"
rm -f "$OUT"/softphone-sc-*.zip "$OUT"/softphone-sc-*.msi "$OUT"/SoftphoneSC-*   # versiones anteriores
# portable.txt marca la versión portable: guarda la configuración en su carpeta "datos"
printf 'Versión portable: la configuración se guarda en la carpeta "datos".\r\n' > "$P/portable.txt"
(cd build/portable && cmake -E tar cf "$OUT/SoftphoneSC-Windows-portable.zip" --format=zip "Softphone Santa Cruz")

step "Instalador (Inno Setup)"
ISCC=""
for c in /c/dev/inno/ISCC.exe "/c/Program Files (x86)/Inno Setup 6/ISCC.exe" "/c/Program Files/Inno Setup 6/ISCC.exe"; do
    [ -x "$c" ] && ISCC="$c" && break
done
[ -n "$ISCC" ] || { echo "No encontré Inno Setup (ISCC.exe)"; exit 1; }
# MSYS2 no debe convertir los argumentos /D... en rutas
MSYS2_ARG_CONV_EXCL='*' "$ISCC" "/DVersion=$(cat VERSION)" \
    "/DOrigen=$(cygpath -w "$PWD/$P")" "$(cygpath -w "$PWD/empaquetado/softphone-sc.iss")"
cp dist/SoftphoneSC-Windows-instalador.exe "$OUT/"

step "TERMINADO OK"
ls -la "$OUT"/SoftphoneSC-*

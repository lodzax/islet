#!/usr/bin/env bash
# Build Islet as an AppImage, with this system's Qt and LayerShellQt bundled inside:
#
#   packaging/appimage/build-appimage.sh [OUTDIR]        (default: dist)
#
# Needs cmake, ninja, patchelf, mksquashfs (squashfs-tools) and rsvg-convert, plus the
# AppImage runtime from https://github.com/AppImage/type2-runtime/releases. Save it as
# build-appimage/runtime-x86_64 or pass RUNTIME=/path/to/runtime. Without it the script
# stops after assembling build-appimage/AppDir, which can be run directly (AppDir/AppRun).
#
# The AppImage runs on the distribution it was built on and on newer ones (same or newer
# glibc). Core system libraries (glibc, GPU drivers, Wayland, fonts, D-Bus, audio, OpenSSL)
# come from the host; Qt, ICU, LayerShellQt and FFmpeg are bundled.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
mkdir -p "${1:-$root/dist}"
out=$(cd "${1:-$root/dist}" && pwd)
arch=$(uname -m)
version=$(sed -n 's/^project(islet VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")
work=$root/build-appimage
appdir=$work/AppDir
runtime=${RUNTIME:-$work/runtime-$arch}

qmake=$(command -v qmake6 || command -v qmake)
qtplugins=$("$qmake" -query QT_INSTALL_PLUGINS)
qtqml=$("$qmake" -query QT_INSTALL_QML)
scanner=$("$qmake" -query QT_INSTALL_LIBEXECS)/qmlimportscanner

# Libraries the host provides. Everything else Islet links to goes into the AppImage.
host_libs=(
    'ld-linux*' 'libc.so*' 'libm.so*' 'libdl.so*' 'libpthread.so*' 'librt.so*' 'libresolv.so*'
    'libutil.so*' 'libmvec.so*' 'libanl.so*' 'libnsl.so*' 'libnss_*' 'libthread_db*'
    'libstdc++.so*' 'libgcc_s.so*' 'libatomic.so*'
    'libGL.so*' 'libEGL.so*' 'libGLX*' 'libGLdispatch*' 'libOpenGL*' 'libGLES*' 'libdrm*'
    'libgbm*' 'libvulkan*' 'libva.so*' 'libva-*' 'libvdpau*' 'libOpenCL*'
    'libwayland-*' 'libxkbcommon*' 'libX*' 'libxcb*' 'libxshmfence*' 'libSM.so*' 'libICE.so*'
    'libfontconfig*' 'libfreetype*' 'libharfbuzz*' 'libfribidi*' 'libgraphite2*' 'libbrotli*'
    'libpng16*' 'libjpeg.so*' 'libexpat*' 'libz.so*' 'libzstd*' 'liblzma*' 'libbz2*' 'liblz4*'
    'libdbus-1*' 'libsystemd*' 'libudev*' 'libglib-2.0*' 'libgobject-2.0*' 'libgio-2.0*'
    'libgmodule-2.0*' 'libgthread-2.0*' 'libffi*' 'libpcre2-8*' 'libmount*' 'libblkid*'
    'libuuid*' 'libselinux*' 'libcap.so*' 'libgcrypt*' 'libgpg-error*' 'libelf*' 'libxml2*'
    'libssl*' 'libcrypto*' 'libgssapi*' 'libkrb5*' 'libk5crypto*' 'libcom_err*' 'libkeyutils*'
    'libproxy*' 'libidn2*' 'libunistring*' 'libp11-kit*' 'libtasn1*' 'libgnutls*' 'libnettle*'
    'libhogweed*' 'libgmp*'
    'libasound*' 'libpulse*' 'libpipewire*' 'libjack*' 'libv4l*' 'libSDL2*' 'libdecor*'
    'libgomp*' 'libcairo*' 'libpango*' 'librsvg*' 'libgdk_pixbuf*' 'libglycin*' 'libpixman*'
    'libthai*' 'libdatrie*' 'liblcms2*' 'libseccomp*' 'libcurl*'
)
is_host_lib() {
    local name pat
    name=$(basename "$1")
    for pat in "${host_libs[@]}"; do
        # shellcheck disable=SC2053
        [[ $name == $pat ]] && return 0
    done
    return 1
}

echo "==> Building Islet $version"
rm -rf "$appdir"
cmake -S "$root" -B "$work/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build "$work/build"
DESTDIR="$appdir" cmake --install "$work/build"
rm -rf "$appdir/usr/lib/systemd" "$appdir/usr/share/applications" # AppRun --install writes these

echo "==> Copying Qt plugins"
plugins=(
    platforms/libqwayland.so platforms/libqoffscreen.so
    wayland-shell-integration/liblayer-shell.so wayland-shell-integration/libxdg-shell.so
    wayland-graphics-integration-client/libqt-plugin-wayland-egl.so
    imageformats/libqjpeg.so imageformats/libqsvg.so imageformats/libqgif.so
    imageformats/libqwebp.so imageformats/libqico.so
    iconengines/libqsvgicon.so
    sqldrivers/libqsqlite.so
    tls/libqopensslbackend.so tls/libqcertonlybackend.so
    multimedia/libffmpegmediaplugin.so
)
for p in "${plugins[@]}"; do
    install -Dm755 "$qtplugins/$p" "$appdir/usr/plugins/$p"
done

echo "==> Copying QML modules"
# Each module's own files only; nested folders are separate modules, copied if imported.
"$scanner" -rootPath "$root/qml" -importPath "$qtqml" |
    python3 -I -c '
import json, sys
for m in json.load(sys.stdin):
    if m.get("type") == "module" and m.get("path"):
        print(m["path"])' |
    while read -r dir; do
        rel=${dir#"$qtqml"/}
        mkdir -p "$appdir/usr/qml/$rel"
        find "$dir" -maxdepth 1 -type f -exec cp -L {} "$appdir/usr/qml/$rel/" \;
    done

echo "==> Bundling libraries"
mkdir -p "$appdir/usr/lib"
mapfile -t elves < <(find "$appdir/usr/bin" "$appdir/usr/plugins" "$appdir/usr/qml" -type f \
    \( -name islet -o -name '*.so' \))
missing=$(ldd "${elves[@]}" | grep 'not found' | sort -u || true)
[ -z "$missing" ] || { echo "error: unresolved libraries:"; echo "$missing"; exit 1; } >&2
# Walk DT_NEEDED from Islet and its plugins, stopping at host libraries (their own
# dependencies come from the host too). ldd tells where each soname lives.
declare -A where=() seen=()
while read -r soname path; do where[$soname]=$path; done < <(ldd "${elves[@]}" | awk '/=> \//{print $1, $3}')
queue=("${elves[@]}")
while ((${#queue[@]})); do
    elf=${queue[0]}
    queue=("${queue[@]:1}")
    for soname in $(patchelf --print-needed "$elf"); do
        [ -z "${seen[$soname]:-}" ] || continue
        seen[$soname]=1
        is_host_lib "$soname" && continue
        [ -n "${where[$soname]:-}" ] || { echo "error: can't find $soname (for $elf)" >&2; exit 1; }
        cp -L "${where[$soname]}" "$appdir/usr/lib/$soname"
        chmod 644 "$appdir/usr/lib/$soname"
        queue+=("$appdir/usr/lib/$soname")
    done
done

echo "==> Setting library search paths"
# RPATHs rather than LD_LIBRARY_PATH, so programs Islet opens (file managers, browsers)
# never pick up the bundled Qt.
patchelf --set-rpath '$ORIGIN/../lib' "$appdir/usr/bin/islet"
for f in "$appdir"/usr/lib/*; do patchelf --set-rpath '$ORIGIN' "$f"; done
find "$appdir/usr/plugins" "$appdir/usr/qml" -name '*.so' | while read -r f; do
    patchelf --set-rpath "\$ORIGIN/$(realpath --relative-to="$(dirname "$f")" "$appdir/usr/lib")" "$f"
done
cat > "$appdir/usr/bin/qt.conf" <<'EOF'
[Paths]
Prefix = ..
Libraries = lib
Plugins = plugins
QmlImports = qml
EOF

echo "==> Desktop integration files"
install -m755 "$here/AppRun" "$appdir/AppRun"
install -Dm644 "$here/islet.svg" "$appdir/islet.svg"
install -Dm644 "$here/islet.svg" "$appdir/usr/share/icons/hicolor/scalable/apps/islet.svg"
rsvg-convert -w 256 -h 256 "$here/islet.svg" -o "$appdir/.DirIcon"
# Templates for AppRun --install, which fills in where the AppImage lives.
install -Dm644 "$root/packaging/islet.service" "$appdir/usr/share/islet/islet.service"
install -Dm644 "$root/packaging/islet.desktop" "$appdir/usr/share/islet/islet.desktop"
sed -e 's|@BINDIR@/||g' -e 's|^Icon=.*|Icon=islet|' "$root/packaging/islet.desktop" > "$appdir/islet.desktop"
echo "X-AppImage-Version=$version" >> "$appdir/islet.desktop"

echo "AppDir: $appdir ($(du -sh "$appdir" | cut -f1), $(ls "$appdir/usr/lib" | wc -l) bundled libraries)"

if [ ! -f "$runtime" ]; then
    cat <<EOF

No AppImage runtime at $runtime, so stopping at the AppDir.
Download runtime-$arch from https://github.com/AppImage/type2-runtime/releases
to that path (or pass RUNTIME=...) and run this again.
EOF
    exit 0
fi

echo "==> Packing the AppImage"
image="$out/Islet-$version-$arch.AppImage"
rm -f "$work/islet.squashfs"
mksquashfs "$appdir" "$work/islet.squashfs" -root-owned -noappend -quiet \
    -comp zstd -Xcompression-level 19 -b 1M
cat "$runtime" "$work/islet.squashfs" > "$image"
chmod 755 "$image"
echo "Built $image ($(du -h "$image" | cut -f1))"

#!/usr/bin/env bash
# Build and test Islet's distribution packages. The release workflow runs this inside
# distro containers, but it works on any matching system:
#
#   packaging/ci.sh deps          install build dependencies (as root)
#   packaging/ci.sh build [DIR]   build this distro's package into DIR (default: dist)
#   packaging/ci.sh test [DIR]    install the package from DIR and smoke-test it (as root)
#   packaging/ci.sh smoke [BIN]   run an islet binary headless for a few seconds
#
# Arch Linux and Manjaro -> .pkg.tar.zst (makepkg), Fedora -> .rpm, Ubuntu -> .deb (CPack).
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
die() { echo "error: $*" >&2; exit 1; }

. /etc/os-release
case " $ID ${ID_LIKE:-} " in
    *" arch "*)               family=arch ;;
    *" fedora "*)             family=fedora ;;
    *" debian "*|*" ubuntu "*) family=debian ;;
    *) die "unsupported distribution: $ID" ;;
esac
version=$(sed -n 's/^project(islet VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")
[ -n "$version" ] || die "could not read the version from CMakeLists.txt"

check_version() {
    local pkgver
    pkgver=$(sed -n 's/^pkgver=//p' "$root/packaging/arch/PKGBUILD")
    [ "$pkgver" = "$version" ] ||
        die "packaging/arch/PKGBUILD has pkgver=$pkgver but CMakeLists.txt says $version"
    if [ "${GITHUB_REF_TYPE:-}" = tag ] && [ "${GITHUB_REF_NAME:-}" != "v$version" ]; then
        die "tag ${GITHUB_REF_NAME:-} does not match v$version from CMakeLists.txt"
    fi
}

deps() {
    case $family in
    arch)
        pacman -Syu --noconfirm --needed base-devel cmake ninja pkgconf dbus \
            qt6-base qt6-declarative qt6-wayland layer-shell-qt
        # makepkg refuses to run as root.
        id builder >/dev/null 2>&1 || useradd -m builder
        ;;
    fedora)
        dnf -y install cmake ninja-build gcc-c++ pkgconf-pkg-config rpm-build \
            qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtwayland-devel \
            layer-shell-qt-devel dbus-devel
        ;;
    debian)
        export DEBIAN_FRONTEND=noninteractive
        apt-get update
        apt-get install -y --no-install-recommends build-essential cmake ninja-build \
            pkg-config dpkg-dev file qt6-base-dev qt6-declarative-dev \
            qt6-declarative-dev-tools qt6-wayland-dev liblayershellqtinterface-dev libdbus-1-dev
        ;;
    esac
}

build() {
    local out
    mkdir -p "$1"
    out=$(cd "$1" && pwd)
    check_version

    if [ $family = arch ]; then
        # Fixed output folder and format, whatever makepkg.conf says (Manjaro uses .pkg.tar).
        local mk="PKGDEST=\"\$1\" PKGEXT=.pkg.tar.zst makepkg --noconfirm --cleanbuild --force"
        if [ "$(id -u)" = 0 ]; then
            local work=/tmp/islet-makepkg
            rm -rf "$work"
            cp -a "$root" "$work"
            mkdir -p "$work/out"
            chown -R builder: "$work"
            su builder -c "cd '$work/packaging/arch' && bash -c '$mk' _ '$work/out'"
            cp "$work"/out/islet-"$version"-*.pkg.tar.zst "$out/"
        else
            (cd "$root/packaging/arch" && bash -c "$mk" _ "$out")
        fi
    else
        local bld="$root/build-package" generator=RPM
        local args=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr)
        if [ $family = debian ]; then
            generator=DEB
            local tag="${ID}${VERSION_ID}"
            args+=(-DISLET_LICENSE_FILE=share/doc/islet/copyright
                   "-DCPACK_DEBIAN_PACKAGE_RELEASE=1~$tag"
                   "-DCPACK_DEBIAN_FILE_NAME=islet_${version}-1_${tag}_$(dpkg --print-architecture).deb")
        fi
        rm -rf "$bld"
        cmake -S "$root" -B "$bld" "${args[@]}"
        cmake --build "$bld"
        (cd "$bld" && cpack -G $generator)
        cp "$bld"/*."${generator,,}" "$out/"
    fi
    ls -l "$out"
}

smoke() {
    local bin=$1 tmp rc=0
    tmp=$(mktemp -d)
    mkdir -m 700 "$tmp/home" "$tmp/run"
    # A private session bus that can't start desktop services (notification daemons etc.).
    cat >"$tmp/bus.conf" <<EOF
<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN"
 "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig>
  <type>session</type>
  <listen>unix:dir=$tmp/run</listen>
  <auth>EXTERNAL</auth>
  <policy context="default">
    <allow send_destination="*" eavesdrop="true"/>
    <allow eavesdrop="true"/>
    <allow own="*"/>
  </policy>
</busconfig>
EOF
    # Private HOME, runtime dir and temp dir, so it never touches a running instance.
    # Qt logs to the journal when stderr isn't a terminal, and the environment may mute it;
    # keep its warnings in the log.
    HOME="$tmp/home" XDG_RUNTIME_DIR="$tmp/run" TMPDIR="$tmp" \
        QT_FORCE_STDERR_LOGGING=1 QT_LOGGING_RULES='*.debug=false' \
        QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
        dbus-run-session --config-file="$tmp/bus.conf" -- timeout 8 "$bin" >"$tmp/log" 2>&1 || rc=$?
    awk '!seen[$0]++' "$tmp/log" # print each distinct line once
    [ $rc -eq 124 ] || die "islet exited after starting (status $rc) instead of running"
    if grep -E 'is not installed|plugin .* not found|Cannot load library|could not find the Qt platform plugin' "$tmp/log"; then
        die "islet is missing runtime pieces (see above)"
    fi
    echo "smoke test passed: islet loaded its QML and kept running"
}

test_pkg() {
    local dir
    dir=$(cd "$1" && pwd)
    case $family in
    arch)
        pacman -Syu --noconfirm
        pacman -U --noconfirm "$dir"/islet-*.pkg.tar.zst
        ;;
    fedora)
        # Only hard dependencies, to prove they are enough to start.
        dnf -y install --setopt=install_weak_deps=False "$dir"/islet-*.rpm dbus-daemon dbus-tools
        ;;
    debian)
        export DEBIAN_FRONTEND=noninteractive
        apt-get update
        apt-get install -y --no-install-recommends "$dir"/islet_*.deb qt6-qpa-plugins
        ;;
    esac

    export QT_QPA_PLATFORM=offscreen
    islet --version | grep -Fx "islet $version"
    grep -qx 'ExecStart=/usr/bin/islet' /usr/lib/systemd/user/islet.service
    grep -qx 'Exec=/usr/bin/islet' /usr/share/applications/islet.desktop
    smoke islet
}

case "${1:-}" in
    deps)  deps ;;
    build) build "${2:-dist}" ;;
    test)  test_pkg "${2:-dist}" ;;
    smoke) smoke "${2:-islet}" ;;
    *)     sed -n '2,10s/^# \{0,1\}//p' "$0"; exit 2 ;;
esac

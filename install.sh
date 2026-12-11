#!/usr/bin/env bash
# Build Islet and install it for the current user (no root needed):
#   ~/.local/bin/islet
#   ~/.local/share/applications/islet.desktop
#   ~/.config/systemd/user/islet.service  (started with Plasma)
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
prefix="${PREFIX:-$HOME/.local}"
bindir="$prefix/bin"

cmake -S "$here" -B "$here/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix"
cmake --build "$here/build"
cmake --install "$here/build"

install -Dm644 "$here/packaging/islet.service" "$HOME/.config/systemd/user/islet.service"
sed "s|@BINDIR@|$bindir|g" "$here/packaging/islet.desktop" > "$HOME/.local/share/applications/islet.desktop"

systemctl --user daemon-reload
systemctl --user enable islet.service
systemctl --user restart islet.service
echo "Islet installed to $bindir/islet and running."

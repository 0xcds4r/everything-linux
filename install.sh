#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"

PREFIX="${PREFIX:-/usr/local}"
DESTDIR="${DESTDIR:-}"
USER_INSTALL=0
DO_BUILD=1
UNINSTALL=0

usage() {
    cat <<'EOF'
Usage: ./install.sh [options]

Options:
  --prefix PATH   Install prefix (default: /usr/local)
  --user          Install into ~/.local (same as --prefix "$HOME/.local")
  --no-build      Do not build before installing
  --uninstall     Remove the installed binary, desktop entry and fonts
  -h, --help      Show this help

Environment:
  DESTDIR         Stage the installation under a package root
  PREFIX          Default prefix when --prefix is not passed

Examples:
  sudo ./install.sh
  ./install.sh --user
  ./install.sh --prefix /opt/everything
  DESTDIR=/tmp/pkg ./install.sh --prefix /usr
EOF
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --prefix)
            PREFIX="${2:?--prefix requires a path}"
            shift 2
            ;;
        --prefix=*)
            PREFIX="${1#--prefix=}"
            shift
            ;;
        --user)
            USER_INSTALL=1
            if [ "$PREFIX" = "/usr/local" ]; then
                PREFIX="$HOME/.local"
            fi
            shift
            ;;
        --no-build)
            DO_BUILD=0
            shift
            ;;
        --uninstall)
            UNINSTALL=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            printf 'Unknown option: %s\n\n' "$1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

if [ -z "$PREFIX" ] || [ "$PREFIX" = "/" ]; then
    printf 'Refusing to install into prefix "%s"\n' "$PREFIX" >&2
    exit 2
fi

BIN_DIR="$DESTDIR$PREFIX/bin"
SHARE_DIR="$DESTDIR$PREFIX/share/everything-linux"
APPS_DIR="$DESTDIR$PREFIX/share/applications"
ICON_ROOT="$DESTDIR$PREFIX/share/icons/hicolor"

SUDO=""
if [ "$(id -u)" -ne 0 ] && [ -z "$DESTDIR" ] && [ "$USER_INSTALL" -eq 0 ] && [ ! -w "$PREFIX" ]; then
    SUDO="sudo"
fi
if [ -n "$SUDO" ]; then
    printf 'Elevated install requested: %s\n' "$SUDO"
fi

if [ "$UNINSTALL" -eq 1 ]; then
    $SUDO rm -f "$BIN_DIR/everything-linux" "$APPS_DIR/everything-linux.desktop"
    for size in 16 24 32 48 64 128 256; do
        $SUDO rm -f "$ICON_ROOT/${size}x${size}/apps/everything-linux.png"
    done
    $SUDO rm -rf "$SHARE_DIR"
    if [ -z "$DESTDIR" ] && command -v gtk-update-icon-cache >/dev/null 2>&1; then
        $SUDO gtk-update-icon-cache -f -t "$ICON_ROOT" >/dev/null 2>&1 || true
    fi
    printf 'Uninstalled Everything for Linux from %s\n' "$PREFIX"
    exit 0
fi

if [ "$DO_BUILD" -eq 1 ] && [ ! -x builds/everything ]; then
    ./build.sh
fi
if [ ! -x builds/everything ]; then
    printf 'Missing builds/everything; run ./build.sh first or omit --no-build\n' >&2
    exit 1
fi

$SUDO install -d "$BIN_DIR" "$SHARE_DIR/fonts" "$APPS_DIR"
$SUDO install -m 755 builds/everything "$BIN_DIR/everything-linux"
$SUDO install -m 644 external/fonts/*.ttf external/fonts/LICENSE-IBMPlex.txt "$SHARE_DIR/fonts/"
$SUDO install -m 644 data/everything-linux.desktop "$APPS_DIR/everything-linux.desktop"
for size in 16 24 32 48 64 128 256; do
    $SUDO install -Dm 644 "data/icons/everything-${size}.png" \
        "$ICON_ROOT/${size}x${size}/apps/everything-linux.png"
done
# A hicolor directory without index.theme is not a valid icon theme and
# gtk-update-icon-cache will ignore it.
if [ -f /usr/share/icons/hicolor/index.theme ]; then
    $SUDO install -m 644 /usr/share/icons/hicolor/index.theme "$ICON_ROOT/index.theme"
fi

if [ -z "$DESTDIR" ] && command -v update-desktop-database >/dev/null 2>&1; then
    $SUDO update-desktop-database "$APPS_DIR" >/dev/null 2>&1 || true
fi
if [ -z "$DESTDIR" ] && command -v gtk-update-icon-cache >/dev/null 2>&1; then
    $SUDO gtk-update-icon-cache -f -t "$ICON_ROOT" >/dev/null 2>&1 || true
fi

printf '\nInstalled Everything for Linux\n'
printf '  binary:  %s\n' "$BIN_DIR/everything-linux"
printf '  fonts:   %s\n' "$SHARE_DIR/fonts"
printf '  desktop: %s\n' "$APPS_DIR/everything-linux.desktop"
printf '  icons:   %s\n' "$ICON_ROOT"
if ! printf '%s' "$PATH" | tr ':' '\n' | grep -qx "$PREFIX/bin"; then
    printf '\nNote: %s is not in PATH.\n' "$PREFIX/bin"
fi

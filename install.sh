#!/bin/sh
# Сборка и установка Nova Snip для текущего пользователя (без sudo).
# Nova Snip — бесплатная программа с открытым исходным кодом (лицензия MIT).
set -e
cd "$(dirname "$0")"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$HOME/.local" >/dev/null
cmake --build build -j"$(nproc)"
cmake --install build >/dev/null

BIN="$HOME/.local/bin/nova-snip"
APPS="$HOME/.local/share/applications"
ICONS="$HOME/.local/share/icons/hicolor/scalable/apps"
mkdir -p "$APPS" "$ICONS"
cp data/nova-snip.svg "$ICONS/nova-snip.svg"
# PNG-версии значка: Qt без модуля SVG и некоторые панели берут именно их.
for size in 16 24 32 48 64 128 256; do
    dir="$HOME/.local/share/icons/hicolor/${size}x${size}/apps"
    mkdir -p "$dir"
    python3 -I -c "import gi,sys; gi.require_version('GdkPixbuf','2.0'); from gi.repository import GdkPixbuf; GdkPixbuf.Pixbuf.new_from_file_at_size(sys.argv[1], int(sys.argv[2]), int(sys.argv[2])).savev(sys.argv[3], 'png', [], [])" \
        data/nova-snip.svg "$size" "$dir/nova-snip.png"
done
sed "s|@BIN@|$BIN|g" data/nova-snip.desktop > "$APPS/nova-snip.desktop"

# Убираем файлы старой версии («Ножницы»).
rm -f "$HOME/.local/bin/nozhnitsy" "$APPS/nozhnitsy.desktop" "$ICONS/nozhnitsy.svg"
rm -f "$HOME"/.local/share/icons/hicolor/*/apps/nozhnitsy.png

gtk-update-icon-cache -f -t -q "$HOME/.local/share/icons/hicolor" 2>/dev/null || true
update-desktop-database -q "$APPS" 2>/dev/null || true
echo "Установлено: $BIN"

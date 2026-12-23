#!/usr/bin/env bash
# Builds the general interface (m20) into arayuz/build, then makes it easy to open:
#   - the short command auto-follow-arayuz (~/.local/bin, a link to the build) and its old name af_arayuz,
#   - the "Auto-Follow" entry of Ubuntu's application menu with its icon (kararlar K11, A3).
# Nothing outside ~/.local is touched; running it again only rebuilds and refreshes the same files.
#   arayuz/derle.sh
set -euo pipefail

here="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
build="$here/build"
bin_dir="$HOME/.local/bin"
apps_dir="$HOME/.local/share/applications"
icon_dir="$HOME/.local/share/icons/hicolor/scalable/apps"

cmake -S "$here" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release > /dev/null
# the progress of a long first build in percent: [ 46%]
NINJA_STATUS="[%p] " ninja -C "$build"

# a link of ours may be replaced; anything else with the same name is left alone
mkdir -p "$bin_dir"
for name in auto-follow-arayuz af_arayuz; do # the second: its name until 23.12.2026, goes after the next tag
	link="$bin_dir/$name"
	if [ -e "$link" ] && [ ! -L "$link" ]; then
		echo "ATLANDI: $link bir dosya (bağ değil); kısa komut kurulmadı."
	else
		ln -sfn "$build/$name" "$link"
	fi
done
echo "Kısa komut: auto-follow-arayuz"

mkdir -p "$apps_dir" "$icon_dir"
cp "$here/resources/icons/app.svg" "$icon_dir/auto-follow-arayuz.svg"
cat > "$apps_dir/auto-follow-arayuz.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Auto-Follow
Comment=Auto-Follow genel arayüzü (simülasyon ve gerçek uçuş)
Exec=$build/auto-follow-arayuz
Icon=auto-follow-arayuz
Terminal=false
Categories=Development;
StartupWMClass=auto-follow-arayuz
DESKTOP
echo "Uygulama menüsü: Auto-Follow"

case ":$PATH:" in
	*":$bin_dir:"*) ;;
	*) echo "NOT: $bin_dir PATH'te değil; auto-follow-arayuz yerine $bin_dir/auto-follow-arayuz yaz." ;;
esac
echo "Hazır: $build/auto-follow-arayuz"

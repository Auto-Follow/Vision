#!/bin/sh
# Starts a scenario with a home folder of its own whose ~/.local/bin holds stand-ins of m06's short commands under names
# found nowhere else (af_sahte_sim_kayit, af_sahte_ozet, af_sahte_karsilastir): kur.sh puts the real ones there, and an
# interface opened from the menu may have a PATH without that folder (sr, 01.12).
#   local_bin_home.sh <home folder> <folder of the stand-ins> <command> [arguments...]
set -e
home="$1"
from="$2"
shift 2
mkdir -p "$home/.local/bin"

for name in sim_kayit ozet karsilastir; do
	cp "$from/sahte_$name" "$home/.local/bin/af_sahte_$name"
	chmod +x "$home/.local/bin/af_sahte_$name"
done

HOME="$home"
export HOME
exec "$@"

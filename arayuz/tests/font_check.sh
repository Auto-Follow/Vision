#!/bin/sh
# No text of the interface is written with a font smaller than 13 pixels (olc, 03.12: Ahmet could not read the small ones).
#   font_check.sh <qml folder>
small=$(grep -nE '(pixelSize|fontSize): *([0-9]|1[0-2])([^0-9]|$)|font = "(bold )?([0-9]|1[0-2])px' "$1"/*.qml)
[ -z "$small" ] && { echo "geçti: 13 pikselden küçük yazı yok"; exit 0; }
echo "BAŞARISIZ: 13 pikselden küçük yazı:"
echo "$small"
exit 1

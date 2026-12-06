#!/usr/bin/env bash
# Oturum klasöründeki parca_*.mjpeg dosyalarını tek bir .mkv dosyasında birleştirir.
# Yeniden kodlama yok (-c copy): kalite kaybı yok, hızlıdır. Ham .mjpeg dosyaları silinmez.
#
# Kullanım:
#   ./mkv_yap.sh                         # ~/kayitlar altında .mkv'si olmayan tüm oturumlar
#   ./mkv_yap.sh <oturum_klasoru> ...    # belirli oturumlar
#
# Çıktı: <oturum_klasoru>/<oturum_adi>.mkv

set -euo pipefail

FPS=30
KAYIT_KOK="${KAYIT_KOK:-$HOME/kayitlar}"

command -v ffmpeg >/dev/null || { echo "HATA: ffmpeg yok. Kur: sudo apt install ffmpeg"; exit 1; }

if [ $# -eq 0 ]; then
    set -- "$KAYIT_KOK"/oturum_*/
fi

for D in "$@"; do
    D="${D%/}"
    [ -d "$D" ] || { echo "Atlandı (klasör değil): $D"; continue; }
    AD="$(basename "$D")"
    CIKTI="$D/$AD.mkv"

    shopt -s nullglob
    PARCALAR=("$D"/parca_*.mjpeg)
    shopt -u nullglob
    if [ ${#PARCALAR[@]} -eq 0 ]; then
        echo "Atlandı (parça yok): $AD"; continue
    fi
    if [ -f "$CIKTI" ] && [ "$CIKTI" -nt "${PARCALAR[-1]}" ]; then
        echo "Zaten var: $CIKTI"; continue
    fi

    echo ">> $AD: ${#PARCALAR[@]} parça birleştiriliyor..."
    # Parçalar sırayla uç uca eklenir (ham MJPEG bunu destekler), sonra MKV kabına konur.
    cat "${PARCALAR[@]}" | ffmpeg -hide_banner -loglevel error -y \
        -f mjpeg -framerate "$FPS" -i - -c copy "$CIKTI.tmp.mkv"
    mv "$CIKTI.tmp.mkv" "$CIKTI"

    SURE=$(ffprobe -v error -show_entries format=duration -of default=nw=1:nk=1 "$CIKTI" | cut -d. -f1)
    BOYUT=$(du -m "$CIKTI" | cut -f1)
    echo "   Tamam: $CIKTI ($((SURE / 60)) dk $((SURE % 60)) sn, ${BOYUT} MB)"
done

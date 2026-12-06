#!/usr/bin/env bash
# Drone kamera kaydı: Camera Module 3 -> MJPEG, ~1 dakikalık parçalar halinde.
# systemd servisi (kamera-kayit.service) tarafından açılışta başlatılır.
#
# - Her açılış yeni bir "oturum_NNNN_..." klasörü açar. Sıra numarası güvenilirdir;
#   uçuşta internet olmadığı için saat yanlış olabilir.
# - Ham MJPEG ani güç kesilmesine dayanıklıdır: en fazla son birkaç kare kaybolur.
# - Boş alan MIN_BOS_MB altına inerse kaydı temiz şekilde durdurur.
# - Kamera hata verip kapanırsa çıkış kodu 1 döner; systemd yeniden başlatır.

set -u

KAYIT_KOK="${KAYIT_KOK:-/home/yusuf/kayitlar}"
GENISLIK=1920
YUKSEKLIK=1080
FPS=30
KALITE=75            # MJPEG kalite (1-100)
PARCA_MS=60000       # her dosya ~60 sn
MIN_BOS_MB=500       # bu kadar boş alan kalınca dur
KONTROL_SN=5         # disk kontrol aralığı
DURUM_SN=30          # log'a durum satırı yazma aralığı

mkdir -p "$KAYIT_KOK"

# Oturum numarası: mevcut en büyük numara + 1
SON=$(ls -1 "$KAYIT_KOK" 2>/dev/null | grep -E '^oturum_[0-9]{4}' | sort | tail -1 | cut -c8-11)
NO=$(printf '%04d' $((10#${SON:-0} + 1)))
OTURUM="$KAYIT_KOK/oturum_${NO}_$(date +%Y%m%d_%H%M%S)"
mkdir -p "$OTURUM"
LOG="$OTURUM/kayit.log"

log() { echo "$(date '+%F %T') $*" | tee -a "$LOG"; }
bos_mb() { df -Pm "$KAYIT_KOK" | awk 'NR==2 {print $4}'; }
durum() {
    local parca boyut
    parca=$(ls -1 "$OTURUM"/parca_*.mjpeg 2>/dev/null | wc -l)
    boyut=$(du -sm "$OTURUM" 2>/dev/null | cut -f1)
    log "DURUM parca=$parca toplam=${boyut}MB bos=$(bos_mb)MB $(vcgencmd measure_temp 2>/dev/null) $(vcgencmd get_throttled 2>/dev/null)"
}

if [ "$(bos_mb)" -lt "$MIN_BOS_MB" ]; then
    log "HATA: yetersiz disk alanı ($(bos_mb) MB < $MIN_BOS_MB MB), kayıt başlatılmadı"
    exit 0   # yeniden denemenin anlamı yok
fi

log "BASLA ${GENISLIK}x${YUKSEKLIK}@${FPS} kalite=$KALITE parca=${PARCA_MS}ms bos=$(bos_mb)MB"

# Odak sonsuza sabit (lens-position 0): uçuşta otomatik odak "avlanmasın".
rpicam-vid -t 0 --nopreview \
    --codec mjpeg --quality "$KALITE" \
    --width "$GENISLIK" --height "$YUKSEKLIK" --framerate "$FPS" \
    --autofocus-mode manual --lens-position 0 \
    --segment "$PARCA_MS" \
    --save-pts "$OTURUM/pts.txt" \
    -o "$OTURUM/parca_%04d.mjpeg" >>"$LOG" 2>&1 &
PID=$!

dur() {
    log "DURDUR ($1)"
    kill -INT "$PID" 2>/dev/null
    wait "$PID" 2>/dev/null
    durum
    sync
    log "BITTI"
    exit 0
}
trap 'dur sinyal' INT TERM

SAYAC=0
while kill -0 "$PID" 2>/dev/null; do
    sleep "$KONTROL_SN" & wait $!
    if [ "$(bos_mb)" -lt "$MIN_BOS_MB" ]; then
        dur "disk doluyor: $(bos_mb) MB"
    fi
    SAYAC=$((SAYAC + KONTROL_SN))
    if [ "$SAYAC" -ge "$DURUM_SN" ]; then
        durum
        SAYAC=0
    fi
done

wait "$PID"
RC=$?
log "HATA: rpicam-vid beklenmedik şekilde kapandı (kod $RC), systemd yeniden başlatacak"
exit 1

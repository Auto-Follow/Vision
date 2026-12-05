#!/usr/bin/env bash
# Laptop'ta çalıştır. Pi'deki kayıtları WiFi üzerinden repo DIŞINDAKİ bir klasöre çeker
# (varsayılan ~/auto-follow-kayitlar/videolar). Videolar repoya girmez (kural 9).
#
# Kullanım:
#   ./videolari_al.sh              # yeni/eksik dosyaları kopyala (Pi'de silinmez)
#   ./videolari_al.sh --sil        # kopyaladıktan sonra Pi'den sil (yer açmak için)
#   ./videolari_al.sh --host 172.20.10.9   # dronepi.local çözülmezse IP ile
#   ./videolari_al.sh --hedef <klasör>     # başka bir yerel klasöre
#
# Tekrar çalıştırmak güvenlidir: sadece yeni veya yarım kalmış dosyalar aktarılır.

set -euo pipefail

HOST="dronepi.local"
KULLANICI="yusuf"
UZAK_KLASOR="/home/yusuf/kayitlar"
YEREL_KLASOR="${KAYIT_HEDEF:-$HOME/auto-follow-kayitlar/videolar}"
SIL=0

while [ $# -gt 0 ]; do
    case "$1" in
        --sil) SIL=1 ;;
        --host) HOST="$2"; shift ;;
        --hedef) YEREL_KLASOR="$2"; shift ;;
        -h|--help) sed -n '2,12p' "$0"; exit 0 ;;
        *) echo "Bilinmeyen seçenek: $1"; exit 1 ;;
    esac
    shift
done

PI="$KULLANICI@$HOST"
SSH=(ssh -n -o BatchMode=yes -o ConnectTimeout=8)

echo ">> $HOST ile bağlantı kontrol ediliyor..."
if ! "${SSH[@]}" "$PI" true 2>/dev/null; then
    echo "HATA: Pi'ye bağlanılamadı. Aynı WiFi'de misiniz? IP ile dene: $0 --host <IP>"
    exit 1
fi

# Kayıt sürüyorsa, yazılmakta olan oturumu dışarıda bırak
HARIC=()
if "${SSH[@]}" "$PI" 'systemctl is-active --quiet kamera-kayit'; then
    echo
    echo "!! Kayıt şu an DEVAM EDİYOR."
    read -r -p "   Kaydı durdurayım mı? (e = durdur ve hepsini al / h = devam eden oturumu atla) [h]: " CEVAP || CEVAP=h
    if [ "${CEVAP:-h}" = "e" ]; then
        "${SSH[@]}" "$PI" 'sudo systemctl stop kamera-kayit'
        echo ">> Kayıt durduruldu. (Tekrar başlatmak için: ssh $PI sudo systemctl start kamera-kayit)"
    else
        AKTIF=$("${SSH[@]}" "$PI" "ls -d $UZAK_KLASOR/oturum_* 2>/dev/null | tail -1 | xargs -r basename")
        if [ -n "$AKTIF" ]; then
            echo ">> Devam eden oturum atlanıyor: $AKTIF"
            HARIC=(--exclude "/$AKTIF/")
        fi
    fi
fi

# Yer kontrolü
UZAK_BAYT=$("${SSH[@]}" "$PI" "du -sb $UZAK_KLASOR 2>/dev/null | cut -f1")
mkdir -p "$YEREL_KLASOR"
YEREL_BAYT=$(du -sb "$YEREL_KLASOR" | cut -f1)
BOS_BAYT=$(df -PB1 "$YEREL_KLASOR" | awk 'NR==2 {print $4}')
GEREKEN=$(( UZAK_BAYT > YEREL_BAYT ? UZAK_BAYT - YEREL_BAYT : 0 ))

mb() { echo $(( $1 / 1024 / 1024 )); }
echo
echo ">> Pi'deki kayıtlar: $(mb "$UZAK_BAYT") MB | Burada zaten olan: $(mb "$YEREL_BAYT") MB"
echo ">> Aktarılacak (yaklaşık): $(mb "$GEREKEN") MB | Bu bilgisayarda boş: $(mb "$BOS_BAYT") MB"

if [ "$GEREKEN" -gt $(( BOS_BAYT - 1024*1024*1024 )) ]; then
    echo "HATA: Bu bilgisayarda yeterli yer yok (1 GB pay bırakılıyor). Önce yer aç."
    exit 1
fi

RSYNC_OPT=(-a --partial --info=progress2,stats1 -e "ssh -o BatchMode=yes")
[ "$SIL" -eq 1 ] && RSYNC_OPT+=(--remove-source-files)

echo
echo ">> Aktarılıyor -> $YEREL_KLASOR"
rsync "${RSYNC_OPT[@]}" "${HARIC[@]}" "$PI:$UZAK_KLASOR/" "$YEREL_KLASOR/"

if [ "$SIL" -eq 1 ]; then
    # Boşalan oturum klasörlerini Pi'den kaldır
    "${SSH[@]}" "$PI" "find $UZAK_KLASOR -mindepth 1 -type d -empty -delete"
    echo ">> Aktarılan dosyalar Pi'den silindi."
fi

echo
echo ">> Tamam. Oturumlar:"
ls -1 "$YEREL_KLASOR"
echo
echo "İzlemek için:  vlc --demux=mjpeg --mjpeg-fps=30 <dosya.mjpeg>"

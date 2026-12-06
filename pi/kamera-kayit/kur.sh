#!/usr/bin/env bash
# Pi üzerinde çalıştır: sudo ./kur.sh
# Kayıt script'ini, systemd servisini ve yazma ayarlarını kurar.
set -euo pipefail
cd "$(dirname "$0")"

install -d -o yusuf -g yusuf /home/yusuf/ucus /home/yusuf/kayitlar
install -m 755 -o yusuf -g yusuf kamera_kayit.sh /home/yusuf/ucus/kamera_kayit.sh
install -m 755 -o yusuf -g yusuf mkv_yap.sh /home/yusuf/ucus/mkv_yap.sh
install -m 644 99-kamera-kayit.conf /etc/sysctl.d/99-kamera-kayit.conf
install -m 644 kamera-kayit.service /etc/systemd/system/kamera-kayit.service

sysctl --system >/dev/null
systemctl daemon-reload
systemctl enable kamera-kayit.service
echo "Kuruldu. Başlatmak için: sudo systemctl start kamera-kayit"

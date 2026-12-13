#!/usr/bin/env bash
# mavlink-router v4'ü Raspberry Pi 5'e kaynaktan derleyip SİSTEM servisi olarak kurar.
# Pi'de, kullanıcı olarak çalıştır (sudo'yu betik kendisi ister):
#   bash ~/Desktop/Projects/Auto-Follow/Vision/pi/mavlink-router/kur.sh
#
# ICD spec'i: çatı repo agent-os/specs/2026-12-08-m04-m05-pi-pixhawk-icd/ (7.4, Ö17, S3).
# Tekrar çalıştırılabilir. Adımlar:
#   1. Derleme araçları apt ile kurulur; sürümleri ekrana yazılır (sonuç formuna yazın).
#   2. v4 etiketi ~/mavlink-router-v4 klasörüne alınır; commit 42529d55b6 olmalı.
#   3. Derlenir ve /usr/bin/mavlink-routerd olarak kurulur.
#   4. main-pi.conf -> /etc/mavlink-router/main.conf, servis -> /etc/systemd/system/.
#   5. Servis etkinleştirilir ve başlatılır.
#
# Bu betik /boot/firmware/config.txt'e DOKUNMAZ: UART ayarı doğrulama listesinde elle yapılır (D1).
set -euo pipefail

readonly ETIKET="v4"
readonly COMMIT="42529d55b6"
readonly KAYNAK_URL="https://github.com/mavlink-router/mavlink-router.git"
readonly KAYNAK_KLASORU="${HOME}/mavlink-router-v4"
readonly AYAR_KLASORU="/etc/mavlink-router"
readonly SERVIS="mavlink-router.service"

betik_klasoru="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly BETIK_KLASORU="${betik_klasoru}"

hata() {
    echo "HATA: $*" >&2
    exit 1
}

adim() {
    echo
    echo "== $*"
}

if [[ "${EUID}" -eq 0 ]]; then
    hata "kur.sh sudo ile değil, kullanıcı olarak çalıştırılır: bash $0"
fi
if [[ "$(uname -m)" != "aarch64" ]]; then
    echo "UYARI: bu makine aarch64 değil ($(uname -m)). Betik Raspberry Pi 5 içindir;"
    echo "       laptopta servis kurulmaz (VERSIONS.md 'mavlink-router' bölümüne bakın)."
    read -r -p "Yine de devam edilsin mi? [e/H] " cevap
    [[ "${cevap}" == "e" ]] || exit 1
fi

adim "1/5 Derleme araçları (apt)"
sudo apt-get install -y git meson ninja-build pkg-config gcc g++ systemd
echo "Kurulu sürümler (sonuç formuna yazın):"
dpkg-query -W -f='  ${Package} ${Version}\n' git meson ninja-build pkg-config gcc g++ systemd

adim "2/5 Kaynak kodu (${ETIKET})"
if [[ ! -d "${KAYNAK_KLASORU}/.git" ]]; then
    git clone --branch "${ETIKET}" --recurse-submodules "${KAYNAK_URL}" "${KAYNAK_KLASORU}"
fi
git -C "${KAYNAK_KLASORU}" checkout --quiet "${ETIKET}"
git -C "${KAYNAK_KLASORU}" submodule update --init --recursive
gercek_commit="$(git -C "${KAYNAK_KLASORU}" rev-parse --short=10 HEAD)"
if [[ "${gercek_commit}" != "${COMMIT}" ]]; then
    hata "${ETIKET} etiketi beklenen commit'te değil: ${gercek_commit} (beklenen ${COMMIT}). Repo sorumlusuna haber verin."
fi
echo "Commit: ${gercek_commit} (doğru)"

adim "3/5 Derleme ve kurulum"
if [[ ! -d "${KAYNAK_KLASORU}/build" ]]; then
    meson setup "${KAYNAK_KLASORU}/build" "${KAYNAK_KLASORU}" --buildtype=release
fi
ninja -C "${KAYNAK_KLASORU}/build"
sudo ninja -C "${KAYNAK_KLASORU}/build" install
/usr/bin/mavlink-routerd --version

adim "4/5 Ayar ve servis dosyaları"
sudo install -d -m 0755 "${AYAR_KLASORU}"
sudo install -m 0644 "${BETIK_KLASORU}/main-pi.conf" "${AYAR_KLASORU}/main.conf"
sudo install -m 0644 "${BETIK_KLASORU}/${SERVIS}" "/etc/systemd/system/${SERVIS}"
echo "Kopyalandı: ${AYAR_KLASORU}/main.conf, /etc/systemd/system/${SERVIS}"

adim "5/5 Servis"
sudo systemctl daemon-reload
sudo systemctl enable --now "${SERVIS}"
sleep 2
systemctl --no-pager status "${SERVIS}" || true
echo
echo "Bitti. Günlük: journalctl -u ${SERVIS} -f"
echo "Not: /dev/ttyAMA0 henüz yoksa servis 1 s arayla yeniden dener (UART ayarı: doğrulama listesi D1)."

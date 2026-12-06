#!/usr/bin/env bash
# İnsan tespiti servisini Pi'ye kurar (systemd KULLANICI servisi). Pi'de, sudo'suz çalıştır:
#   bash ~/Desktop/Projects/Auto-Follow/Vision/pi/insan-tespiti/kur.sh
#
# Kullanıcı olarak çalışır; sudo yalnızca sistem adımlarında (1-3) kullanılır. Tekrar
# çalıştırılabilir: yapılmış bir adım atlanır. Sırası (spec madde 9):
#   1. Açılış modu: graphical.target + lightdm autologin değilse
#      `sudo raspi-config nonint do_boot_behaviour B4` (masaüstü, otomatik oturum).
#   2. Eski kayıt servisi kamera-kayit.service varsa `sudo systemctl disable --now`;
#      dosyaları silinmez (geri dönüş: README "Eski kamera-kayit servisine geri dönüş").
#   3. `loginctl enable-linger`: kullanıcı servisleri açılışta, oturum açılmadan başlar.
#   4. Unit ~/.config/systemd/user/ altına kopyalanır, daemon-reload + enable yapılır.
#      Servis BAŞLATILMAZ; başlatma komutu basılır.
#
# Ön koşul: repo deploy aracının klon yolunda ve .venv kurulu (python3 pi/deploy/deploy.py).
set -euo pipefail

readonly SERVIS="insan-tespiti.service"
readonly ESKI_SERVIS="kamera-kayit.service"
readonly REPO_YOLU="${HOME}/Desktop/Projects/Auto-Follow/Vision"  # unit'teki %h/... ile aynı
readonly UNIT_KLASORU="${XDG_CONFIG_HOME:-${HOME}/.config}/systemd/user"

betik_klasoru="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
readonly BETIK_KLASORU="${betik_klasoru}"
kullanici="$(id -un)"
readonly KULLANICI="${kullanici}"
yeniden_baslat_gerekli=0

hata() {
    echo "HATA: $*" >&2
    exit 1
}

adim() {
    echo
    echo "== $*"
}

# --- Ön kontroller (hiçbir şey değiştirmez) ---
if [[ "${EUID}" -eq 0 ]]; then
    hata "kur.sh sudo ile değil, kullanıcı olarak çalıştırılır: bash $0"
fi
if [[ "$(cd "${BETIK_KLASORU}/../.." && pwd)" != "$(cd "${REPO_YOLU}" 2>/dev/null && pwd)" ]]; then
    hata "repo ${REPO_YOLU} yolunda olmalı (unit bu yolu kullanır); betik şurada: ${BETIK_KLASORU}"
fi
if [[ ! -x "${REPO_YOLU}/.venv/bin/python" ]]; then
    hata "${REPO_YOLU}/.venv yok. Önce laptoptan deploy edin: python3 pi/deploy/deploy.py <ref>"
fi
if ! systemctl --user show-environment >/dev/null 2>&1; then
    hata "systemd kullanıcı oturumuna ulaşılamadı (systemctl --user). Pi'ye kullanıcı olarak SSH ya da masaüstünden bağlanın."
fi

# --- 1. Açılış modu: masaüstü + otomatik oturum (pencere için Wayland soketi) ---
adim "1/4 Açılış modu"
varsayilan_hedef="$(systemctl get-default)"
autologin=0
if grep -Eqs "^[[:space:]]*autologin-user[[:space:]]*=[[:space:]]*${KULLANICI}[[:space:]]*$" \
    /etc/lightdm/lightdm.conf /etc/lightdm/lightdm.conf.d/*.conf; then
    autologin=1
fi
if [[ "${varsayilan_hedef}" == "graphical.target" && "${autologin}" -eq 1 ]]; then
    echo "Tamam: ${varsayilan_hedef}, lightdm autologin ${KULLANICI}."
else
    echo "Şu an: ${varsayilan_hedef}, lightdm autologin: $([[ ${autologin} -eq 1 ]] && echo var || echo yok)."
    command -v raspi-config >/dev/null 2>&1 || hata "raspi-config bulunamadı; açılış modu elle ayarlanmalı."
    echo "Masaüstü + otomatik oturum ayarlanıyor: sudo raspi-config nonint do_boot_behaviour B4"
    sudo raspi-config nonint do_boot_behaviour B4
    yeniden_baslat_gerekli=1
fi

# --- 2. Eski kayıt servisi: aynı kamerayı kullanır, birlikte çalışamaz ---
adim "2/4 Eski kayıt servisi (${ESKI_SERVIS})"
if systemctl cat "${ESKI_SERVIS}" >/dev/null 2>&1; then
    etkinlik="$(systemctl is-enabled "${ESKI_SERVIS}" 2>/dev/null || true)"
    durum="$(systemctl is-active "${ESKI_SERVIS}" 2>/dev/null || true)"
    if [[ "${etkinlik}" == "disabled" && "${durum}" != "active" && "${durum}" != "activating" ]]; then
        echo "Tamam: ${ESKI_SERVIS} zaten devre dışı ve durmuş."
    else
        echo "Şu an: ${etkinlik:-bilinmiyor}, ${durum:-bilinmiyor}. Devre dışı bırakılıp durduruluyor (dosyaları silinmez)."
        sudo systemctl disable --now "${ESKI_SERVIS}"
    fi
else
    echo "Tamam: ${ESKI_SERVIS} kurulu değil."
fi

# --- 3. Linger: kullanıcı servisi açılışta oturumdan bağımsız başlasın ---
adim "3/4 Linger (${KULLANICI})"
if [[ -e "/var/lib/systemd/linger/${KULLANICI}" ]]; then
    echo "Tamam: linger zaten açık."
else
    sudo loginctl enable-linger "${KULLANICI}"
    echo "Linger açıldı."
fi

# --- 4. Unit dosyası (sudo'suz) ---
adim "4/4 Kullanıcı servisi (${SERVIS})"
install -D -m 644 "${BETIK_KLASORU}/${SERVIS}" "${UNIT_KLASORU}/${SERVIS}"
echo "Kopyalandı: ${UNIT_KLASORU}/${SERVIS}"
systemctl --user daemon-reload
systemctl --user enable "${SERVIS}"
echo "Etkin: $(systemctl --user is-enabled "${SERVIS}")"

echo
echo "Kurulum bitti. Servis başlatılmadı; şimdi başlatmak için:"
echo "  systemctl --user start ${SERVIS%.service}"
echo "Durum ve log:"
echo "  systemctl --user status ${SERVIS%.service}"
echo "  journalctl --user-unit ${SERVIS%.service} -f"
echo "HEF dosyası yoksa servis 3 koduyla durur (README: HEF indirme)."
if [[ "${yeniden_baslat_gerekli}" -eq 1 ]]; then
    echo "Açılış modu değişti: masaüstü ve pencere için Pi'yi yeniden başlatın (sudo reboot)."
fi

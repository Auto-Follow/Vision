"""mavlink-router dosyaları (pi/mavlink-router/): uçlar, süzgeç, servis ve kur.sh.

Gerçek router ya da systemd çalıştırılmaz: dosyalar ``configparser`` ile okunur, ``kur.sh``
yalnız ``bash -n`` ile denetlenir. Değerler ``vision.icd`` sabitleriyle karşılaştırılır.
"""

import configparser
import subprocess
from pathlib import Path

import pytest

from vision import icd

KLASOR = Path(__file__).parents[1] / "pi" / "mavlink-router"
AYARLAR = {"pi": KLASOR / "main-pi.conf", "sitl": KLASOR / "main-sitl.conf"}
# Spec 6.6 serbest listesi: HEARTBEAT, PARAM_REQUEST_READ, COMMAND_LONG, TIMESYNC, DEBUG_FLOAT_ARRAY
SERBEST_MESAJLAR = {0, 20, 76, 111, icd.MSG_ID_DEBUG_FLOAT_ARRAY}


def _oku(yol: Path) -> configparser.ConfigParser:
    ayar = configparser.ConfigParser(interpolation=None)
    ayar.optionxform = str
    ayar.read(yol, encoding="utf-8")
    return ayar


def _px4_bolumu(ayar: configparser.ConfigParser) -> str:
    bolumler = [b for b in ayar.sections() if b.endswith(" px4")]
    assert len(bolumler) == 1
    return bolumler[0]


@pytest.mark.parametrize("ad", AYARLAR)
def test_program_uclari_icd_sabitleriyle_ayni(ad):
    ayar = _oku(AYARLAR[ad])
    uclar = {
        b: (ayar[b]["Mode"], ayar[b]["Address"], int(ayar[b]["Port"]))
        for b in ayar.sections()
        if b.startswith("UdpEndpoint ") and not b.endswith(" px4")
    }
    beklenen = {
        "UdpEndpoint gonderici": icd.UDP_GONDERICI,
        "UdpEndpoint osd": icd.UDP_OSD,
        "UdpEndpoint kayit": icd.UDP_KAYIT,
        "UdpEndpoint bench": icd.UDP_BENCH,
    }
    assert uclar == {b: ("Normal", icd.UDP_ADRES, p) for b, p in beklenen.items()}
    assert ayar["General"]["TcpServerPort"] == "0"


@pytest.mark.parametrize("ad", AYARLAR)
def test_px4_ucunda_cikis_suzgeci_serbest_listeyle_ayni(ad):
    ayar = _oku(AYARLAR[ad])
    px4 = ayar[_px4_bolumu(ayar)]
    izinli = {int(x) for x in px4["AllowMsgIdOut"].split(",")}
    assert izinli == SERBEST_MESAJLAR


def test_pi_ve_sitl_yalniz_px4_ucunda_farkli():
    pi, sitl = _oku(AYARLAR["pi"]), _oku(AYARLAR["sitl"])
    pi_px4, sitl_px4 = _px4_bolumu(pi), _px4_bolumu(sitl)

    assert pi_px4 == "UartEndpoint px4"
    assert dict(pi[pi_px4]) | {"AllowMsgIdOut": ""} == {
        "Device": "/dev/ttyAMA0",
        "Baud": "921600",
        "FlowControl": "false",
        "AllowMsgIdOut": "",
    }
    assert sitl_px4 == "UdpEndpoint px4"
    assert sitl[sitl_px4]["Mode"] == "Server"
    assert int(sitl[sitl_px4]["Port"]) == icd.UDP_PX4_SITL

    def _geri_kalan(ayar, px4):
        return {b: dict(ayar[b]) for b in ayar.sections() if b != px4}

    assert _geri_kalan(pi, pi_px4) == _geri_kalan(sitl, sitl_px4)


def test_servis_dosyasi_sistem_servisi_ve_yeniden_baslar():
    unit = _oku(KLASOR / "mavlink-router.service")
    servis = unit["Service"]
    assert servis["ExecStart"] == "/usr/bin/mavlink-routerd -c /etc/mavlink-router/main.conf"
    assert servis["Restart"] == "always"
    assert servis["SupplementaryGroups"] == "dialout"
    assert unit["Unit"]["StartLimitIntervalSec"] == "0"
    assert unit["Install"]["WantedBy"] == "multi-user.target"  # sistem servisi (S3)


def test_kur_sh_sozdizimi_ve_surum():
    kur = KLASOR / "kur.sh"
    subprocess.run(["bash", "-n", str(kur)], check=True)
    metin = kur.read_text(encoding="utf-8")
    assert 'ETIKET="v4"' in metin
    assert 'COMMIT="42529d55b6"' in metin
    assert "main-pi.conf" in metin
    assert "config.txt" in metin  # dokunmadığını açıkça söyler

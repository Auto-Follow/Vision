"""Tespit servisi dosyaları (pi/insan-tespiti/): unit ayarları, programla tutarlılık, kur.sh.

Gerçek systemd kullanılmaz: unit dosyası ``configparser`` ile okunur, ``kur.sh`` yalnızca
``bash -n`` ile sözdizimi açısından denetlenir. README'deki çıkış kodu tablolarının koddaki
sabitlerle aynı olduğu da burada kontrol edilir.
"""

import configparser
import os
import subprocess
import sys
from pathlib import Path

import deploy

from vision.insan_tespiti import TESPIT_SERVISI, CikisKodu

REPO = Path(__file__).parents[1]
SERVIS_KLASORU = REPO / "pi" / "insan-tespiti"
UNIT = SERVIS_KLASORU / "insan-tespiti.service"
KUR_SH = SERVIS_KLASORU / "kur.sh"
PI_KLON_YOLU = "%h/Desktop/Projects/Auto-Follow/Vision"


def _unit_oku():
    # systemd'nin %h belirteci configparser'ın % enterpolasyonuna takılmasın; anahtarlar
    # büyük/küçük harf korunarak okunur.
    unit = configparser.ConfigParser(interpolation=None)
    unit.optionxform = str
    unit.read(UNIT, encoding="utf-8")
    return unit


def test_unit_dosyasi_spec_ayarlarini_icerir():
    unit = _unit_oku()
    servis = unit["Service"]

    assert servis["WorkingDirectory"] == PI_KLON_YOLU
    assert servis["ExecStart"].startswith(
        f"{PI_KLON_YOLU}/.venv/bin/python -m vision.insan_tespiti --ayar "
    )
    assert servis["KillSignal"] == "SIGINT"
    assert servis["TimeoutStopSec"] == "15"
    assert servis["Restart"] == "on-failure"
    assert servis["RestartSec"] == "3"
    assert unit["Unit"]["StartLimitIntervalSec"] == "0"
    assert unit["Install"]["WantedBy"] == "default.target"
    # Kullanıcı servisinde Nice=-5 verilemez; kullanıcı adı ve ev klasörü sabit yazılmaz.
    assert all("Nice" not in unit[bolum] for bolum in unit.sections())
    metin = UNIT.read_text(encoding="utf-8")
    assert "/home/" not in metin
    assert "User=" not in metin


def test_unit_program_ve_deploy_araci_ile_tutarli():
    unit = _unit_oku()
    servis = unit["Service"]

    yeniden_baslatilmayan = {int(kod) for kod in servis["RestartPreventExitStatus"].split()}
    assert yeniden_baslatilmayan == {
        CikisKodu.AYAR,
        CikisKodu.HEF,
        CikisKodu.KAMERA_MESGUL,
        CikisKodu.HAILO,
    }
    # Çalışma hatası (1) yeniden başlatılır.
    assert CikisKodu.CALISMA_HATASI not in yeniden_baslatilmayan

    # Unit adı, programın mesajlarındaki ve deploy aracının okuduğu servis adıyla aynı.
    assert UNIT.stem == TESPIT_SERVISI
    assert deploy.TESPIT_SERVISI == f"{TESPIT_SERVISI}.service"
    assert f"{TESPIT_SERVISI}.service" in KUR_SH.read_text(encoding="utf-8")

    # --ayar ile verilen dosya (WorkingDirectory'ye göre) repoda var.
    ayar_yolu = servis["ExecStart"].split("--ayar ", 1)[1].split()[0]
    assert (REPO / ayar_yolu).is_file()


def test_unit_komutu_gercek_giris_noktasindan_calisir_hef_yokken_3_ile_cikar(tmp_path):
    komut = _unit_oku()["Service"]["ExecStart"].split()
    assert komut[0] == f"{PI_KLON_YOLU}/.venv/bin/python"

    # Unit'teki komut aynen (WorkingDirectory = repo); yalnızca Python bu ortamınki ve HOME
    # boş bir klasör: varsayılan HEF yolu (~/auto-follow-modeller/...) yok.
    sonuc = subprocess.run(
        [sys.executable, *komut[1:]],
        cwd=REPO,
        env={**os.environ, "HOME": str(tmp_path)},
        capture_output=True,
        text=True,
        check=False,
        timeout=60,
    )

    assert sonuc.returncode == CikisKodu.HEF, sonuc.stderr
    assert str(tmp_path / "auto-follow-modeller") in sonuc.stderr
    assert "wget" in sonuc.stderr and "sha256sum" in sonuc.stderr
    # HEF doğrulanmadan kamera, kayıt ve JSONL açılmaz: ev klasöründe dosya oluşmaz.
    assert list(tmp_path.iterdir()) == []


def test_kur_sh_soz_dizimi_gecerli():
    sonuc = subprocess.run(["bash", "-n", str(KUR_SH)], capture_output=True, text=True, check=False)

    assert sonuc.returncode == 0, sonuc.stderr


def test_readme_cikis_kodu_tablolari_koddaki_sabitlerle_ayni():
    readme = (REPO / "README.md").read_text(encoding="utf-8")

    for kod, aciklama in deploy.CIKIS_ACIKLAMALARI.items():
        assert f"| {kod} | {aciklama} |" in readme
    for kod in CikisKodu:
        assert f"| {kod.value} | `{kod.name}` |" in readme

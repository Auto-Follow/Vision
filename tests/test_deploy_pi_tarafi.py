"""Deploy aracının Pi tarafı (pi/deploy/pi_tarafi.py): durma kuralları, log, requirements, pytest.

Gerçek git, pip, ssh çağrılmaz; komutlar sahte bir çalıştırıcıyla yanıtlanır.
"""

import os
import subprocess
import sys
from datetime import datetime, timedelta, timezone
from pathlib import Path

import pi_tarafi
import pytest
from pi_tarafi import KomutSonucu

SHA = "0123456789abcdef0123456789abcdef01234567"
REF = "ozellik/m00-pi-deploy"
SABIT_SAAT = datetime(2026, 12, 5, 19, 40, 12, tzinfo=timezone(timedelta(hours=3)))
PYTEST_GECTI = KomutSonucu(0, "....s\n12 passed, 1 skipped in 0.50s\n")


class SahteKomut:
    """Komut satırındaki bir parçaya göre hazır yanıt döner ve çağrıları kaydeder.

    Eşleşme geçici klasör adlarına takılmasın diye klon yolu ``<klon>`` ile değiştirilir.
    """

    def __init__(self, klon, yanitlar=None):
        self.klon = str(klon)
        self.yanitlar = {
            "rev-parse --show-toplevel": KomutSonucu(0, f"{klon}\n"),
            "remote get-url origin": KomutSonucu(0, f"{pi_tarafi.VARSAYILAN_KLON_ADRESI}\n"),
            "status --porcelain": KomutSonucu(0, ""),
            "-m pytest": PYTEST_GECTI,
        }
        self.yanitlar.update(yanitlar or {})
        self.cagrilar = []

    def __call__(self, komut, cwd=None, canli=True):
        satir = " ".join(str(parca) for parca in komut).replace(self.klon, "<klon>")
        self.cagrilar.append(satir)
        for parca, yanit in self.yanitlar.items():
            if parca in satir:
                return yanit
        return KomutSonucu(0, "")

    def cagrildi_mi(self, parca):
        return any(parca in satir for satir in self.cagrilar)


def _klon_hazirla(ev: Path) -> Path:
    klon = ev / pi_tarafi.KLON_GORELI_YOLU
    (klon / "requirements").mkdir(parents=True)
    (klon / "requirements" / "pi.txt").write_text("numpy==2.4.6\n")
    (klon / "requirements" / "pi-test.txt").write_text("-r pi.txt\npytest==9.1.1\n")
    (klon / ".venv" / "bin").mkdir(parents=True)
    (klon / ".venv" / "bin" / "python").touch()
    return klon


def _calistir(ev: Path, komut: SahteKomut) -> int:
    return pi_tarafi.deploy_calistir([SHA, REF], ev=ev, komut=komut, simdi=lambda: SABIT_SAAT)


def _log_satirlari(ev: Path) -> list[str]:
    return (ev / pi_tarafi.LOG_GORELI_YOLU).read_text(encoding="utf-8").splitlines()


def _alanlar(satir: str) -> dict[str, str]:
    return dict(parca.split("=", 1) for parca in satir.split(" "))


@pytest.mark.parametrize("porcelain", [" M src/vision/__init__.py\n", "?? elle_eklenen.txt\n"])
def test_kirli_calisma_agacinda_durur_ve_hicbir_seyin_uzerine_yazmaz(tmp_path, porcelain):
    klon = _klon_hazirla(tmp_path)
    komut = SahteKomut(klon, {"status --porcelain": KomutSonucu(0, porcelain)})

    kod = _calistir(tmp_path, komut)

    assert kod == pi_tarafi.CIKIS_AGAC_KIRLI
    assert _alanlar(_log_satirlari(tmp_path)[-1])["sonuc"] == "DURDU:agac_kirli"
    for yazan in ("fetch", "checkout", "-m venv", "-m pip", "-m pytest"):
        assert not komut.cagrildi_mi(yazan)


@pytest.mark.parametrize(
    ("yanitlar", "beklenen_kod", "beklenen_sebep"),
    [
        (
            {"rev-parse --show-toplevel": KomutSonucu(128, "fatal: not a git repository\n")},
            pi_tarafi.CIKIS_DEPO_DEGIL,
            "depo_degil",
        ),
        (
            {"rev-parse --show-toplevel": KomutSonucu(0, "/home/pi/baska-depo\n")},
            pi_tarafi.CIKIS_DEPO_DEGIL,
            "depo_degil",
        ),
        (
            {"remote get-url origin": KomutSonucu(0, "https://github.com/baska/Vision.git\n")},
            pi_tarafi.CIKIS_ORIGIN_FARKLI,
            "origin_farkli",
        ),
    ],
)
def test_git_deposu_degilse_ya_da_origin_farkliysa_durur(
    tmp_path, yanitlar, beklenen_kod, beklenen_sebep
):
    klon = _klon_hazirla(tmp_path)
    komut = SahteKomut(klon, yanitlar)

    kod = _calistir(tmp_path, komut)

    assert kod == beklenen_kod
    assert _alanlar(_log_satirlari(tmp_path)[-1])["sonuc"] == f"DURDU:{beklenen_sebep}"
    assert not komut.cagrildi_mi("clone")
    assert not komut.cagrildi_mi("checkout")


def test_fetch_sonrasi_commit_bulunamazsa_durur(tmp_path):
    klon = _klon_hazirla(tmp_path)
    komut = SahteKomut(klon, {"cat-file": KomutSonucu(128, "fatal: Not a valid object name\n")})

    kod = _calistir(tmp_path, komut)

    assert kod == pi_tarafi.CIKIS_COMMIT_YOK
    assert komut.cagrildi_mi("fetch --tags origin")
    assert not komut.cagrildi_mi("checkout")
    assert _alanlar(_log_satirlari(tmp_path)[-1])["sonuc"] == "DURDU:commit_yok"


def test_requirements_hash_ayniysa_pip_atlanir_degisince_kurulur(tmp_path):
    klon = _klon_hazirla(tmp_path)

    ilk = SahteKomut(klon)
    assert _calistir(tmp_path, ilk) == pi_tarafi.CIKIS_TAMAM
    assert ilk.cagrildi_mi("pip install -r requirements/pi-test.txt")

    ikinci = SahteKomut(klon)
    assert _calistir(tmp_path, ikinci) == pi_tarafi.CIKIS_TAMAM
    assert not ikinci.cagrildi_mi("pip install -r")
    assert ikinci.cagrildi_mi("pip install -e . --no-deps")

    (klon / "requirements" / "pi.txt").write_text("numpy==2.4.7\n")
    ucuncu = SahteKomut(klon)
    assert _calistir(tmp_path, ucuncu) == pi_tarafi.CIKIS_TAMAM
    assert ucuncu.cagrildi_mi("pip install -r requirements/pi-test.txt")

    req_degerleri = [_alanlar(satir)["req"] for satir in _log_satirlari(tmp_path)]
    assert req_degerleri == ["degisti", "ayni", "degisti"]


def test_pip_basarisizsa_req_kurulamadi_yazar_ve_hash_saklanmaz(tmp_path):
    klon = _klon_hazirla(tmp_path)
    basarisiz = SahteKomut(klon, {"pip install -r": KomutSonucu(1, "ERROR: No matching dist\n")})

    kod = _calistir(tmp_path, basarisiz)

    assert kod == pi_tarafi.CIKIS_PIP_HATASI
    alanlar = _alanlar(_log_satirlari(tmp_path)[-1])
    assert alanlar["req"] == "kurulamadi"
    assert alanlar["sonuc"].startswith("DURDU:")
    assert not basarisiz.cagrildi_mi("-m pytest")

    sonraki = SahteKomut(klon)
    _calistir(tmp_path, sonraki)
    assert sonraki.cagrildi_mi("pip install -r requirements/pi-test.txt")


def test_import_kontrolu_basarisizsa_durur_ve_kontrol_kodu_surumleri_denetler(tmp_path):
    klon = _klon_hazirla(tmp_path)
    eksik = KomutSonucu(1, "ModuleNotFoundError: No module named 'picamera2'\n")
    komut = SahteKomut(klon, {"import hailo_platform": eksik})

    kod = _calistir(tmp_path, komut)

    assert kod == pi_tarafi.CIKIS_IMPORT_HATASI
    assert _alanlar(_log_satirlari(tmp_path)[-1])["sonuc"] == "DURDU:import_hatasi"
    assert not komut.cagrildi_mi("-m pytest")

    # Pi'de venv Python'unun çalıştırdığı kontrol kodu: picamera2 ve hailo_platform yerine
    # boş sahte modüller; numpy ve cv2 bu ortamınkiler.
    sahte = tmp_path / "sahte_moduller"
    sahte.mkdir()
    for modul in ("picamera2", "hailo_platform"):
        (sahte / f"{modul}.py").write_text("", encoding="utf-8")
    surumler = subprocess.run(
        [sys.executable, "-c", "import numpy, cv2; print(numpy.__version__, cv2.__version__)"],
        capture_output=True,
        text=True,
        check=True,
        timeout=60,
    ).stdout.split()

    def kontrol(numpy_surumu, cv2_surumu):
        return subprocess.run(
            [sys.executable, "-c", pi_tarafi.IMPORT_KONTROL_KODU, numpy_surumu, cv2_surumu],
            env={**os.environ, "PYTHONPATH": str(sahte)},
            capture_output=True,
            text=True,
            check=False,
            timeout=60,
        )

    assert kontrol(*surumler).returncode == 0
    yanlis = kontrol("0.0.0", surumler[1])
    assert yanlis.returncode != 0
    assert f"numpy {surumler[0]} (beklenen 0.0.0)" in yanlis.stderr


def test_log_satiri_tek_satir_anahtar_deger_ve_sira_no_son_satir_arti_bir(tmp_path):
    klon = _klon_hazirla(tmp_path)

    assert _calistir(tmp_path, SahteKomut(klon)) == pi_tarafi.CIKIS_TAMAM
    basarisiz_test = KomutSonucu(1, "F.\n1 failed, 1 passed in 0.20s\n")
    kod = _calistir(tmp_path, SahteKomut(klon, {"-m pytest": basarisiz_test}))

    assert kod == pi_tarafi.CIKIS_TEST_BASARISIZ
    satirlar = _log_satirlari(tmp_path)
    assert len(satirlar) == 2
    ilk, ikinci = (_alanlar(satir) for satir in satirlar)
    assert list(ilk) == ["no", "saat", "sha", "ref", "req", "pytest", "python", "sonuc"]
    assert ilk["no"] == "0001"
    assert ilk["saat"] == "2026-12-05T19:40:12+03:00"
    assert ilk["sha"] == SHA
    assert ilk["ref"] == REF
    assert ilk["pytest"] == "passed:12,failed:0,skipped:1,errors:0"
    assert ilk["sonuc"] == "TAMAM"
    assert ikinci["no"] == "0002"
    assert ikinci["sonuc"] == "FAIL"

    log_yolu = tmp_path / pi_tarafi.LOG_GORELI_YOLU
    with log_yolu.open("a", encoding="utf-8") as log:
        log.write("no=0041 saat=- sha=- ref=- req=- pytest=- python=- sonuc=TAMAM\n")
    _calistir(tmp_path, SahteKomut(klon))
    assert _alanlar(_log_satirlari(tmp_path)[-1])["no"] == "0042"


@pytest.mark.parametrize(
    ("cikti", "beklenen"),
    [
        ("..........\n10 passed in 0.12s\n", (10, 0, 0, 0)),
        ("F.s\n3 failed, 10 passed, 2 skipped, 1 warning in 1.20s\n", (10, 3, 2, 0)),
        ("\nno tests ran in 0.01s\n", (0, 0, 0, 0)),
        ("===== 1 error, 4 passed in 0.30s =====\n", (4, 0, 0, 1)),
    ],
)
def test_pytest_ozet_satiri_ayristirilir(cikti, beklenen):
    ozet = pi_tarafi.pytest_ozetini_ayristir(cikti)

    assert ozet is not None
    assert (ozet.passed, ozet.failed, ozet.skipped, ozet.errors) == beklenen


def test_tek_dosya_olarak_stdin_ile_yalnizca_standart_kutuphaneyle_calisir():
    kaynak = (Path(__file__).parents[1] / "pi" / "deploy" / "pi_tarafi.py").read_text("utf-8")

    sonuc = subprocess.run(
        [sys.executable, "-I", "-S", "-", "--help"],
        input=kaynak,
        capture_output=True,
        text=True,
        timeout=30,
        check=False,
    )

    assert sonuc.returncode == 0, sonuc.stderr
    assert "sha" in sonuc.stdout

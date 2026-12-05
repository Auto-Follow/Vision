"""Deploy aracının laptop komutu (pi/deploy/deploy.py): durma kuralları, SSH komutu, çıkış kodları.

Gerçek git, ssh veya ağ kullanılmaz; komutlar sahte bir çalıştırıcıyla yanıtlanır.
"""

import logging
import shlex
import subprocess
import sys
from pathlib import Path

import deploy
import pi_tarafi
import pytest
from deploy import KomutSonucu

SHA = "0123456789abcdef0123456789abcdef01234567"
TAG_NESNESI = "fedcba9876543210fedcba9876543210fedcba98"
BRANCH = "ozellik/m00-pi-deploy"
REPO = Path("/laptop/Vision")
PI_BETIGI = Path(__file__).parents[1] / "pi" / "deploy" / "pi_tarafi.py"


class SahteKomut:
    """Komut satırındaki bir parçaya göre hazır yanıt döner ve çağrıları kaydeder."""

    def __init__(self, yanitlar=None):
        self.yanitlar = {
            "status --porcelain": KomutSonucu(0, ""),
            "rev-parse": KomutSonucu(0, f"{SHA}\n"),
            "for-each-ref": KomutSonucu(0, f"refs/remotes/origin/{BRANCH} {SHA} \n"),
            "ls-remote": KomutSonucu(0, f"{SHA}\tHEAD\n{SHA}\trefs/heads/{BRANCH}\n"),
            "is-active": KomutSonucu(3, "inactive\n"),
            "python3 -": KomutSonucu(0, ""),
        }
        self.yanitlar.update(yanitlar or {})
        self.cagrilar = []

    def __call__(self, komut, girdi=None, yakala=True):
        komut = [str(parca) for parca in komut]
        self.cagrilar.append((komut, girdi))
        satir = " ".join(komut)
        for parca, yanit in self.yanitlar.items():
            if parca in satir:
                return yanit
        return KomutSonucu(0, "")

    def ssh_cagrilari(self):
        return [(komut, girdi) for komut, girdi in self.cagrilar if komut[0] == "ssh"]

    def cagrildi_mi(self, parca):
        return any(parca in " ".join(komut) for komut, _ in self.cagrilar)


def _calistir(argv, komut):
    return deploy.deploy_calistir(argv, repo=REPO, komut=komut, pi_betigi=PI_BETIGI)


@pytest.mark.parametrize("porcelain", [" M src/vision/__init__.py\n", "?? yeni_dosya.py\n"])
def test_kirli_calisma_agacinda_pi_ye_komut_gitmeden_durur(porcelain):
    komut = SahteKomut({"status --porcelain": KomutSonucu(0, porcelain)})

    kod = _calistir([BRANCH], komut)

    assert kod == deploy.CIKIS_AGAC_KIRLI
    assert komut.cagrildi_mi("--untracked-files=normal")
    assert komut.ssh_cagrilari() == []


@pytest.mark.parametrize(
    ("yanitlar", "beklenen_kod"),
    [
        # SHA hiçbir origin branch'inde veya tag'de yok.
        ({"for-each-ref": KomutSonucu(0, "")}, deploy.CIKIS_ORIGINDE_YOK),
        # Laptopta kalmış origin/<branch> var ama branch origin'de silinmiş.
        ({"ls-remote": KomutSonucu(0, f"{SHA}\trefs/heads/main\n")}, deploy.CIKIS_ORIGINDE_YOK),
        # Tag yalnızca laptopta, origin'e push edilmemiş.
        (
            {
                "for-each-ref": KomutSonucu(0, f"refs/tags/tez-ucus-1 {TAG_NESNESI} {SHA}\n"),
                "ls-remote": KomutSonucu(0, f"{SHA}\trefs/heads/main\n"),
            },
            deploy.CIKIS_ORIGINDE_YOK,
        ),
        ({"rev-parse": KomutSonucu(128, "")}, deploy.CIKIS_REF_COZULEMEDI),
        ({"fetch": KomutSonucu(128, "")}, deploy.CIKIS_GIT_HATASI),
        # Origin'deki annotated tag: ls-remote'un soyulmuş (^{}) satırı commit'i verir.
        (
            {
                "for-each-ref": KomutSonucu(0, f"refs/tags/tez-ucus-1 {TAG_NESNESI} {SHA}\n"),
                "ls-remote": KomutSonucu(
                    0, f"{TAG_NESNESI}\trefs/tags/tez-ucus-1\n{SHA}\trefs/tags/tez-ucus-1^{{}}\n"
                ),
            },
            pi_tarafi.CIKIS_TAMAM,
        ),
    ],
)
def test_sha_yalnizca_origin_de_erisilebilirse_pi_ye_gidilir(yanitlar, beklenen_kod):
    komut = SahteKomut(yanitlar)

    kod = _calistir(["tez-ucus-1"], komut)

    assert kod == beklenen_kod
    if beklenen_kod == pi_tarafi.CIKIS_TAMAM:
        assert komut.cagrildi_mi("fetch origin --tags")
        assert len(komut.ssh_cagrilari()) == 2
    else:
        assert komut.ssh_cagrilari() == []


def test_ref_verilmezse_head_tam_sha_ya_cozulur_ve_pi_ye_sha_ile_gider():
    komut = SahteKomut()

    assert _calistir([], komut) == pi_tarafi.CIKIS_TAMAM

    assert komut.cagrildi_mi("rev-parse --verify --quiet HEAD^{commit}")
    deploy_komutu, _ = komut.ssh_cagrilari()[0]
    assert shlex.split(deploy_komutu[-1]) == [
        "python3",
        "-",
        SHA,
        "HEAD",
        pi_tarafi.VARSAYILAN_KLON_ADRESI,
    ]


def test_ssh_komutu_batchmode_quote_edilmis_argumanlar_ve_stdin_de_pi_tarafi():
    komut = SahteKomut()
    klon_adresi = "https://ornek.invalid/a b;rm -rf ~.git"

    kod = _calistir(["HEAD~1", "--host", "dronepi.local", "--klon-adresi", klon_adresi], komut)

    assert kod == pi_tarafi.CIKIS_TAMAM
    (deploy_komutu, girdi), (servis_komutu, servis_girdisi) = komut.ssh_cagrilari()
    assert deploy_komutu[:6] == [
        "ssh",
        "-o",
        "BatchMode=yes",
        "-o",
        f"ConnectTimeout={deploy.VARSAYILAN_BAGLANTI_ZAMAN_ASIMI}",
        "dronepi.local",
    ]
    assert len(deploy_komutu) == 7
    assert deploy_komutu[6] == f"python3 - {SHA} 'HEAD~1' {shlex.quote(klon_adresi)}"
    assert shlex.split(deploy_komutu[6])[2:] == [SHA, "HEAD~1", klon_adresi]
    assert girdi == PI_BETIGI.read_text(encoding="utf-8")
    for ssh_komutu in (deploy_komutu, servis_komutu):
        assert not any("@" in parca for parca in ssh_komutu[:6])
    assert servis_komutu[-1] == f"systemctl --user is-active {deploy.TESPIT_SERVISI}"
    assert servis_girdisi is None


@pytest.mark.parametrize(
    ("uzak_kod", "beklenen_kod"),
    [
        (pi_tarafi.CIKIS_TAMAM, pi_tarafi.CIKIS_TAMAM),
        (pi_tarafi.CIKIS_TEST_BASARISIZ, pi_tarafi.CIKIS_TEST_BASARISIZ),
        (pi_tarafi.CIKIS_COMMIT_YOK, pi_tarafi.CIKIS_COMMIT_YOK),
        (255, deploy.CIKIS_SSH_HATASI),
    ],
)
def test_uzak_cikis_kodu_aracin_kodu_olur_ssh_hatasi_ayri_koda_eslenir(uzak_kod, beklenen_kod):
    komut = SahteKomut({"python3 -": KomutSonucu(uzak_kod, "")})

    kod = _calistir([BRANCH], komut)

    assert kod == beklenen_kod
    assert komut.cagrildi_mi("is-active") is (uzak_kod != 255)


@pytest.mark.parametrize(("durum", "hatirlatma_var"), [("active", True), ("inactive", False)])
def test_servis_calisiyorsa_yeniden_baslatma_hatirlatmasi_basilir(caplog, durum, hatirlatma_var):
    komut = SahteKomut({"is-active": KomutSonucu(0 if durum == "active" else 3, durum + "\n")})

    with caplog.at_level(logging.INFO, logger="deploy"):
        kod = _calistir([BRANCH], komut)

    assert kod == pi_tarafi.CIKIS_TAMAM
    assert ("servis eski kodla çalışıyor" in caplog.text) is hatirlatma_var
    pi_ye_giden = [komut_[-1] for komut_, _ in komut.ssh_cagrilari()]
    for yasak in ("start", "stop", "restart", "enable", "disable"):
        assert not any(f" {yasak}" in uzak for uzak in pi_ye_giden)


def test_cikis_kodlari_ayri_ve_pi_tarafi_kodlariyla_ve_ssh_255_ile_cakismaz():
    laptop_kodlari = list(deploy.LAPTOP_CIKIS_KODLARI)
    pi_kodlari = {
        deger
        for ad, deger in vars(pi_tarafi).items()
        if ad.startswith("CIKIS_") and isinstance(deger, int)
    }

    assert len(laptop_kodlari) == len(set(laptop_kodlari))
    assert not set(laptop_kodlari) & (pi_kodlari | {0, 1, 2, 255})
    assert set(laptop_kodlari) | pi_kodlari <= set(deploy.CIKIS_ACIKLAMALARI)


def test_tek_basina_yalnizca_standart_kutuphaneyle_calisir(tmp_path):
    deploy_yolu = Path(__file__).parents[1] / "pi" / "deploy" / "deploy.py"

    sonuc = subprocess.run(
        [sys.executable, "-S", str(deploy_yolu), "--help"],
        cwd=tmp_path,
        capture_output=True,
        text=True,
        timeout=30,
        check=False,
    )

    assert sonuc.returncode == 0, sonuc.stderr
    assert "--host" in sonuc.stdout

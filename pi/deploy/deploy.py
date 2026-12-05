"""Deploy aracının laptop komutu: istenen Vision commit'ini SSH ile Raspberry Pi'ye kurar.

Kullanım::

    python3 pi/deploy/deploy.py [ref] [--host dronepi.local] [--klon-adresi <adres>]

``ref`` branch, commit veya ``tez-*`` tag olabilir; verilmezse laptoptaki HEAD kullanılır.

Sıra:
    1. Laptop çalışma ağacı temiz mi (``git status --porcelain``, izlenmeyen dosyalar dahil).
    2. ``git fetch origin --tags``; ref tam SHA'ya çözülür.
    3. SHA'ya bir ``origin/*`` branch'inden ya da origin'deki bir tag'den erişilebiliyor mu.
    4. ``pi_tarafi.py``'nin içeriği SSH stdin'iyle Pi'nin sistem Python'una verilir
       (``ssh <host> python3 - <sha> <ref> <klon_adresi>``); Pi çıktısı terminale canlı akar.
    5. Tespit servisinin durumu yalnızca okunur; çalışıyorsa yeniden başlatma hatırlatması basılır.

Uzak çıkış kodu aracın çıkış kodu olur (Pi tarafı: 0 ve 10-20). SSH'nin kendi hatası (255)
ve laptop tarafındaki durmalar 30-36 aralığında ayrı kodlar alır.

1-3. adımlarda duran bir deploy Pi'ye hiç bağlanmaz; bu yüzden Pi'deki ``deploy.log``'a
satır yazılmaz. SSH bağlantısı kurulamazsa (255) da satır yazılmaz, çünkü log'u Pi tarafı
yazar ve Pi'ye ulaşılamamıştır. Araç servisi başlatmaz ve durdurmaz.
"""

import argparse
import logging
import shlex
import subprocess
import sys
from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path
from typing import NoReturn, Protocol

import pi_tarafi

logger = logging.getLogger("deploy")

REPO_KOKU = Path(__file__).resolve().parents[2]
PI_TARAFI_YOLU = Path(__file__).resolve().with_name("pi_tarafi.py")
VARSAYILAN_HOST = "dronepi.local"
VARSAYILAN_BAGLANTI_ZAMAN_ASIMI = 10  # [s] ssh ConnectTimeout
# Grup 9'daki systemd kullanıcı servisinin unit adı (pi/insan-tespiti/insan-tespiti.service).
TESPIT_SERVISI = "insan-tespiti.service"
SSH_HATA_KODU = 255  # ssh'ın kendi hatası; Pi tarafı bu kodu hiç kullanmaz

# Laptop tarafı çıkış kodları. Pi tarafının kodlarıyla (0, 10-20), Python'un 1 ve 2'siyle
# ve ssh'ın 255'iyle çakışmaz.
CIKIS_ARGUMAN = 30
CIKIS_GIT_HATASI = 31  # laptopta git status, fetch, ls-remote veya for-each-ref başarısız
CIKIS_AGAC_KIRLI = 32
CIKIS_REF_COZULEMEDI = 33
CIKIS_ORIGINDE_YOK = 34  # SHA'ya hiçbir origin branch'inden veya origin tag'inden erişilmiyor
CIKIS_SSH_HATASI = 35
CIKIS_BEKLENMEYEN_HATA = 36
CIKIS_KESILDI = 130  # Ctrl-C; kabuk geleneği 128 + SIGINT

LAPTOP_CIKIS_KODLARI = (
    CIKIS_ARGUMAN,
    CIKIS_GIT_HATASI,
    CIKIS_AGAC_KIRLI,
    CIKIS_REF_COZULEMEDI,
    CIKIS_ORIGINDE_YOK,
    CIKIS_SSH_HATASI,
    CIKIS_BEKLENMEYEN_HATA,
    CIKIS_KESILDI,
)

CIKIS_ACIKLAMALARI = {
    pi_tarafi.CIKIS_TAMAM: "tamam: kuruldu ve testler geçti",
    pi_tarafi.CIKIS_TEST_BASARISIZ: "Pi: pytest başarısız (Pi yeni commit'te kaldı)",
    pi_tarafi.CIKIS_ARGUMAN: "Pi: argüman hatası",
    pi_tarafi.CIKIS_DEPO_DEGIL: "Pi: klon klasörü var ama depo kökü değil",
    pi_tarafi.CIKIS_ORIGIN_FARKLI: "Pi: klonun origin'i farklı",
    pi_tarafi.CIKIS_AGAC_KIRLI: "Pi: çalışma ağacı kirli",
    pi_tarafi.CIKIS_COMMIT_YOK: "Pi: commit fetch sonrasında bulunamadı",
    pi_tarafi.CIKIS_GIT_HATASI: "Pi: git komutu başarısız",
    pi_tarafi.CIKIS_VENV_HATASI: "Pi: venv oluşturulamadı",
    pi_tarafi.CIKIS_PIP_HATASI: "Pi: pip başarısız",
    pi_tarafi.CIKIS_IMPORT_HATASI: "Pi: import kontrolü başarısız",
    pi_tarafi.CIKIS_BEKLENMEYEN_HATA: "Pi: beklenmeyen hata",
    CIKIS_ARGUMAN: "laptop: argüman hatası",
    CIKIS_GIT_HATASI: "laptop: git komutu başarısız",
    CIKIS_AGAC_KIRLI: "laptop: çalışma ağacı kirli",
    CIKIS_REF_COZULEMEDI: "laptop: ref commit'e çözülemedi",
    CIKIS_ORIGINDE_YOK: "laptop: commit origin'de yok",
    CIKIS_SSH_HATASI: "SSH bağlantı hatası (Pi'ye ulaşılamadı ya da bağlantı koptu)",
    CIKIS_BEKLENMEYEN_HATA: "laptop: beklenmeyen hata",
    CIKIS_KESILDI: "kullanıcı durdurdu (Ctrl-C)",
}


@dataclass(frozen=True)
class KomutSonucu:
    """Bir dış komutun çıkış kodu ve (yakalandıysa) stdout'u; stderr terminale akar."""

    kod: int
    cikti: str


class KomutCalistirici(Protocol):
    """Dış komut çalıştıran fonksiyon; testlerde sahtesiyle değiştirilir."""

    def __call__(
        self, komut: Sequence[str], girdi: str | None = None, yakala: bool = True
    ) -> KomutSonucu:
        """``komut``'u çalıştırır.

        ``girdi`` verilirse stdin'e yazılır, verilmezse stdin kapalıdır. ``yakala`` ise
        stdout toplanır, değilse terminale canlı akar.
        """
        ...


class DeployDurdu(Exception):  # noqa: N818 - hata değil, bir durma kuralının sonucudur
    """Laptop tarafındaki bir durma kuralı tetiklendi; Pi'ye hiçbir komut gitmez."""

    def __init__(self, kod: int, mesaj: str) -> None:
        super().__init__(mesaj)
        self.kod = kod
        self.mesaj = mesaj


class _ArgumanHatasi(Exception):  # noqa: N818 - Türkçe adlandırma, "Error" eki yok
    """argparse'ın ``sys.exit(2)`` yerine fırlattığı hata; 2 Pi koduyla karışmasın diye."""


class _ArgumanAyristirici(argparse.ArgumentParser):
    def error(self, message: str) -> NoReturn:
        raise _ArgumanHatasi(message)


def gercek_komut_calistir(
    komut: Sequence[str], girdi: str | None = None, yakala: bool = True
) -> KomutSonucu:
    """Komutu çalıştırır. stdin kapalıdır: ssh terminal girdisini Pi'ye aktarmasın."""
    stdin_ayari = {"input": girdi} if girdi is not None else {"stdin": subprocess.DEVNULL}
    sonuc = subprocess.run(
        list(komut),
        stdout=subprocess.PIPE if yakala else None,
        text=True,
        encoding="utf-8",
        errors="replace",
        check=False,
        **stdin_ayari,
    )
    return KomutSonucu(sonuc.returncode, sonuc.stdout or "")


def argumanlari_ayristir(argv: Sequence[str]) -> argparse.Namespace:
    """``[ref] [--host] [--klon-adresi] [--baglanti-zaman-asimi]`` argümanlarını ayrıştırır."""
    ayristirici = _ArgumanAyristirici(
        prog="deploy.py",
        description="Vision commit'ini Raspberry Pi'ye kurar ve Pi'de testleri çalıştırır.",
    )
    ayristirici.add_argument(
        "ref", nargs="?", default="HEAD", help="branch, commit veya tez-* tag (varsayılan HEAD)"
    )
    ayristirici.add_argument(
        "--host",
        default=VARSAYILAN_HOST,
        help=f"Pi'nin SSH adresi; kullanıcı adı ssh ayarından gelir (varsayılan {VARSAYILAN_HOST})",
    )
    ayristirici.add_argument(
        "--klon-adresi",
        default=pi_tarafi.VARSAYILAN_KLON_ADRESI,
        help=f"Pi'deki klonun origin adresi (varsayılan {pi_tarafi.VARSAYILAN_KLON_ADRESI})",
    )
    ayristirici.add_argument(
        "--baglanti-zaman-asimi",
        type=int,
        default=VARSAYILAN_BAGLANTI_ZAMAN_ASIMI,
        metavar="SN",
        help=f"ssh ConnectTimeout [s] (varsayılan {VARSAYILAN_BAGLANTI_ZAMAN_ASIMI})",
    )
    argumanlar = ayristirici.parse_args(list(argv))
    if argumanlar.baglanti_zaman_asimi <= 0:
        ayristirici.error("--baglanti-zaman-asimi pozitif olmalı")
    if not argumanlar.host or argumanlar.host.startswith("-"):
        ayristirici.error(f"geçersiz --host: {argumanlar.host!r}")
    return argumanlar


def ssh_komutu(host: str, zaman_asimi: int, uzak_komut: str) -> list[str]:
    """``ssh -o BatchMode=yes -o ConnectTimeout=<sn> <host> <uzak_komut>``.

    BatchMode parola sormayı engeller: anahtar yoksa ssh beklemeden 255 ile çıkar.
    """
    return ["ssh", "-o", "BatchMode=yes", "-o", f"ConnectTimeout={zaman_asimi}", host, uzak_komut]


def pi_tarafi_komutu(sha: str, ref: str, klon_adresi: str) -> str:
    """Pi'de kabuğun çalıştıracağı ``python3 - <sha> <ref> <klon_adresi>`` satırı."""
    return " ".join(
        ["python3", "-", *(shlex.quote(arguman) for arguman in (sha, ref, klon_adresi))]
    )


def _git(repo: Path, *argumanlar: str) -> list[str]:
    return ["git", "-C", str(repo), *argumanlar]


def _agac_temiz_mi(repo: Path, komut: KomutCalistirici) -> None:
    durum = komut(_git(repo, "status", "--porcelain", "--untracked-files=normal"))
    if durum.kod != 0:
        raise DeployDurdu(CIKIS_GIT_HATASI, "git status başarısız.")
    if durum.cikti.strip():
        raise DeployDurdu(
            CIKIS_AGAC_KIRLI,
            "Laptop çalışma ağacı kirli; Pi'deki kodun hangi commit olduğu belli olsun diye "
            f"önce commit edin ya da geri alın:\n{durum.cikti.rstrip()}",
        )


def _ref_coz(repo: Path, ref: str, komut: KomutCalistirici) -> str:
    """Ref'i tam SHA'ya çözer; laptopta yerel branch yoksa ``origin/<ref>`` da denenir."""
    for aday in (ref, f"origin/{ref}"):
        sonuc = komut(_git(repo, "rev-parse", "--verify", "--quiet", f"{aday}^{{commit}}"))
        sha = sonuc.cikti.strip()
        if sonuc.kod == 0 and pi_tarafi.TAM_SHA_DESENI.fullmatch(sha):
            return sha
    raise DeployDurdu(CIKIS_REF_COZULEMEDI, f"'{ref}' bir commit'e çözülemedi.")


def _uzak_refler(cikti: str) -> dict[str, str]:
    """``git ls-remote`` çıktısı: ref adı → commit. Annotated tag'de ``^{}`` satırı kazanır."""
    refler: dict[str, str] = {}
    for satir in cikti.splitlines():
        parcalar = satir.split()
        if len(parcalar) != 2:
            continue
        sha, ad = parcalar
        if ad.endswith("^{}"):
            refler[ad.removesuffix("^{}")] = sha
        else:
            refler.setdefault(ad, sha)
    return refler


def _origindeki_ref(repo: Path, sha: str, komut: KomutCalistirici) -> str:
    """SHA'yı içeren ve origin'de aynı commit'i gösteren ilk branch ya da tag adını döner.

    ``for-each-ref --contains`` laptoptaki ``origin/*`` ve tag'leri tarar. Origin'de silinmiş
    branch'in laptopta kalan kopyası veya push edilmemiş tag sayılmasın diye her aday
    ``git ls-remote origin``'deki commit'le karşılaştırılır.
    """
    yerel = komut(
        _git(
            repo,
            "for-each-ref",
            "--contains",
            sha,
            "--format=%(refname) %(objectname) %(*objectname)",
            "refs/remotes/origin",
            "refs/tags",
        )
    )
    uzak = komut(_git(repo, "ls-remote", "origin"))
    if yerel.kod != 0 or uzak.kod != 0:
        raise DeployDurdu(CIKIS_GIT_HATASI, "git for-each-ref veya git ls-remote başarısız.")
    uzak_refler = _uzak_refler(uzak.cikti)
    for satir in yerel.cikti.splitlines():
        parcalar = satir.split()
        if len(parcalar) < 2:
            continue
        ad, commit = parcalar[0], parcalar[-1]  # tag'de son alan soyulmuş commit'tir
        if ad.startswith("refs/remotes/origin/"):
            uzak_ad = "refs/heads/" + ad.removeprefix("refs/remotes/origin/")
        else:
            uzak_ad = ad
        if uzak_refler.get(uzak_ad) == commit:
            return uzak_ad
    raise DeployDurdu(
        CIKIS_ORIGINDE_YOK,
        f"{sha} commit'ine hiçbir origin branch'inden veya origin'deki bir tag'den "
        "erişilemiyor. Pi bu commit'i alamaz: önce branch'i push edin.",
    )


def _servis_durumunu_bildir(host: str, zaman_asimi: int, komut: KomutCalistirici) -> None:
    """Servisin durumunu yalnızca okur; çalışıyorsa elle yeniden başlatmayı hatırlatır."""
    durum = komut(ssh_komutu(host, zaman_asimi, f"systemctl --user is-active {TESPIT_SERVISI}"))
    if durum.kod == SSH_HATA_KODU:
        logger.warning("%s durumu okunamadı (SSH hatası).", TESPIT_SERVISI)
        return
    if durum.cikti.strip() == "active":
        logger.warning(
            "%s çalışıyor: servis eski kodla çalışıyor, yeni kod için yeniden başlatın: "
            "ssh %s systemctl --user restart %s",
            TESPIT_SERVISI,
            host,
            TESPIT_SERVISI,
        )
    else:
        logger.info("%s durumu: %s", TESPIT_SERVISI, durum.cikti.strip() or "bilinmiyor")


def _deploy_et(
    argumanlar: argparse.Namespace, repo: Path, komut: KomutCalistirici, pi_betigi: Path
) -> int:
    _agac_temiz_mi(repo, komut)
    if komut(_git(repo, "fetch", "origin", "--tags"), yakala=False).kod != 0:
        raise DeployDurdu(CIKIS_GIT_HATASI, "git fetch origin --tags başarısız.")
    sha = _ref_coz(repo, argumanlar.ref, komut)
    origin_ref = _origindeki_ref(repo, sha, komut)
    logger.info("%s → %s (origin'de: %s)", argumanlar.ref, sha, origin_ref)

    betik = pi_betigi.read_text(encoding="utf-8")
    zaman_asimi = argumanlar.baglanti_zaman_asimi
    uzak_komut = pi_tarafi_komutu(sha, argumanlar.ref, argumanlar.klon_adresi)
    logger.info("Pi'ye bağlanılıyor: %s", argumanlar.host)
    sonuc = komut(ssh_komutu(argumanlar.host, zaman_asimi, uzak_komut), girdi=betik, yakala=False)
    if sonuc.kod == SSH_HATA_KODU:
        logger.error(
            "SSH hatası: %s adresine bağlanılamadı ya da bağlantı koptu. Ağ bağlantısını ve "
            "'ssh -o BatchMode=yes %s true' ile anahtarla girişi kontrol edin.",
            argumanlar.host,
            argumanlar.host,
        )
        return CIKIS_SSH_HATASI
    _servis_durumunu_bildir(argumanlar.host, zaman_asimi, komut)
    return sonuc.kod


def deploy_calistir(
    argv: Sequence[str],
    repo: Path,
    komut: KomutCalistirici,
    pi_betigi: Path = PI_TARAFI_YOLU,
) -> int:
    """Laptop adımlarını çalıştırır ve aracın çıkış kodunu döner.

    Laptop tarafındaki durmalarda (argüman, kirli ağaç, ref, origin, git hatası) Pi'ye hiçbir
    komut gitmez ve Pi'deki ``deploy.log``'a satır yazılmaz: log'u Pi tarafı yazar ve Pi'ye
    hiç ulaşılmamıştır. SSH hatasında (255) da aynı sebeple satır olmayabilir.

    Args:
        argv: Komut satırı argümanları (program adı hariç).
        repo: Laptoptaki Vision deposunun kökü.
        komut: Dış komut çalıştırıcı.
        pi_betigi: SSH stdin'iyle Pi'ye verilecek ``pi_tarafi.py``.
    """
    try:
        argumanlar = argumanlari_ayristir(argv)
        kod = _deploy_et(argumanlar, repo, komut, pi_betigi)
    except _ArgumanHatasi as hata:
        logger.error("Argüman hatası: %s", hata)
        kod = CIKIS_ARGUMAN
    except DeployDurdu as durma:
        logger.error("Deploy durdu, Pi'ye bağlanılmadı: %s", durma.mesaj)
        kod = durma.kod
    except KeyboardInterrupt:
        logger.error("Kullanıcı durdurdu. Pi'deki adımlar yarım kalmış olabilir.")
        kod = CIKIS_KESILDI
    except Exception:
        logger.exception("Beklenmeyen hata; deploy durdu.")
        kod = CIKIS_BEKLENMEYEN_HATA
    aciklama = CIKIS_ACIKLAMALARI.get(kod, "tanımsız kod (Pi'deki python3 veya kabuk hatası)")
    logger.info("Çıkış kodu %d: %s", kod, aciklama)
    return kod


def main() -> int:
    """``python3 pi/deploy/deploy.py [ref] [--host ...]`` giriş noktası."""
    logging.basicConfig(level=logging.INFO, stream=sys.stdout, format="[laptop] %(message)s")
    return deploy_calistir(sys.argv[1:], repo=REPO_KOKU, komut=gercek_komut_calistir)


if __name__ == "__main__":
    sys.exit(main())

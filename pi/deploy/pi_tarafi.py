"""Deploy aracının Pi tarafı: klon, ortam, import kontrolü, pytest ve deploy log'u.

Laptoptaki deploy komutu bu dosyanın içeriğini SSH stdin'i üzerinden Pi'nin sistem
Python'una verir::

    ssh <host> python3 - <sha> <ref> [<klon_adresi>]

Bu yüzden dosya tek başına çalışır: yalnızca standart kütüphaneyi kullanır ve repodaki
başka bir modülü import etmez. Pi'de çalışan adımlar, eski bir commit deploy edilse bile
laptoptaki aracın sürümüyle aynı olur.

Sıra:
    1. Klon yoksa ``git clone``; varsa git deposu mu ve origin aynı mı diye kontrol.
    2. Çalışma ağacı temiz mi (değişmiş izlenen veya ignore edilmeyen izlenmeyen dosya yok).
    3. ``git fetch --tags origin``, commit var mı, ``git checkout --detach <SHA>``.
    4. venv yoksa ``--system-site-packages`` ile oluşturulur.
    5. ``requirements/`` hash'i değiştiyse ``pip install -r requirements/pi-test.txt``.
    6. ``pip install -e . --no-deps`` ve venv Python'uyla import kontrolü.
    7. ``.venv/bin/python -m pytest -q``; FAIL'de geri alma yapılmaz.

Pi'ye ulaşılan her deneme ``$HOME/auto-follow-kayitlar/deploy.log`` dosyasının sonuna tek
satır ekler; durma da dahildir. Bu araç servise, kameraya, model dosyasına ve tespit
programına dokunmaz, model indirmez ve ``systemctl`` çağırmaz.
"""

import argparse
import hashlib
import logging
import os
import platform
import re
import subprocess
import sys
from collections.abc import Callable, Sequence
from dataclasses import dataclass
from datetime import datetime
from pathlib import Path
from typing import NoReturn, Protocol

logger = logging.getLogger("pi_tarafi")

VARSAYILAN_KLON_ADRESI = "https://github.com/Auto-Follow/Vision.git"
KLON_GORELI_YOLU = Path("Desktop/Projects/Auto-Follow/Vision")  # $HOME'a göre
LOG_GORELI_YOLU = Path("auto-follow-kayitlar/deploy.log")  # $HOME'a göre
VENV_KLASORU = ".venv"
# Hash venv içinde durur: venv silinirse kurulum kendiliğinden tekrarlanır.
REQ_HASH_DOSYASI = "auto-follow-requirements.sha256"
PI_TEST_REQUIREMENTS = "requirements/pi-test.txt"
BEKLENEN_NUMPY = "2.4.6"  # requirements/common.txt
BEKLENEN_OPENCV = "5.0.0"  # requirements/pi.txt: opencv-python-headless==5.0.0.93

# Çıkış kodları. Uzak çıkış kodu laptop aracının çıkış kodu olur; Pi tarafı 10-20
# aralığını kullanır (1 ve 2 Python'un kendi hata kodlarıyla karışmasın diye kullanılmaz).
CIKIS_TAMAM = 0
CIKIS_TEST_BASARISIZ = 10  # pytest başarısız (sonuc=FAIL); Pi yeni commit'te kalır
CIKIS_ARGUMAN = 11
CIKIS_DEPO_DEGIL = 12  # klasör var ama bu deponun kökü değil
CIKIS_ORIGIN_FARKLI = 13
CIKIS_AGAC_KIRLI = 14  # Pi çalışma ağacında elle değişiklik var
CIKIS_COMMIT_YOK = 15  # fetch sonrası commit Pi'de bulunamadı
CIKIS_GIT_HATASI = 16  # clone, fetch, status veya checkout başarısız
CIKIS_VENV_HATASI = 17
CIKIS_PIP_HATASI = 18  # requirements ya da editable kurulum başarısız
CIKIS_IMPORT_HATASI = 19  # numpy/cv2 sürümü veya picamera2/hailo_platform importu
CIKIS_BEKLENMEYEN_HATA = 20

TAM_SHA_DESENI = re.compile(r"[0-9a-f]{40}")
LOG_NO_DESENI = re.compile(r"^no=(\d+)\b")
PYTEST_SURE_DESENI = re.compile(r"\bin \d+(?:\.\d+)?s\b")
PYTEST_SAYI_DESENI = re.compile(r"(\d+) (passed|failed|skipped|errors?)\b")

IMPORT_KONTROL_KODU = """\
import sys
import numpy
import cv2
import picamera2
import hailo_platform
print(f"numpy {numpy.__version__}, cv2 {cv2.__version__}, picamera2 ve hailo_platform tamam")
hatalar = []
if numpy.__version__ != sys.argv[1]:
    hatalar.append(f"numpy {numpy.__version__} (beklenen {sys.argv[1]})")
if cv2.__version__ != sys.argv[2]:
    hatalar.append(f"cv2 {cv2.__version__} (beklenen {sys.argv[2]})")
if hatalar:
    sys.exit("Sürüm uyuşmuyor: " + ", ".join(hatalar))
"""


@dataclass(frozen=True)
class KomutSonucu:
    """Bir dış komutun çıkış kodu ve birleşik (stdout + stderr) çıktısı."""

    kod: int
    cikti: str


class KomutCalistirici(Protocol):
    """Dış komut çalıştıran fonksiyon; testlerde sahtesiyle değiştirilir."""

    def __call__(
        self, komut: Sequence[str], cwd: Path | None = None, canli: bool = True
    ) -> KomutSonucu:
        """``komut``'u ``cwd``'de çalıştırır; ``canli`` ise çıktıyı stdout'a da akıtır."""
        ...


@dataclass(frozen=True)
class PytestOzeti:
    """pytest özet satırından ayrıştırılan sayılar."""

    passed: int
    failed: int
    skipped: int
    errors: int

    def log_degeri(self) -> str:
        """Log satırındaki ``pytest=`` alanının değeri (boşluksuz)."""
        return (
            f"passed:{self.passed},failed:{self.failed},skipped:{self.skipped},errors:{self.errors}"
        )


@dataclass
class LogAlanlari:
    """Deploy log satırına yazılacak, adımlar ilerledikçe dolan alanlar."""

    sha: str = "-"
    ref: str = "-"
    req: str = "-"
    pytest: str = "-"
    sonuc: str = "-"


class DeployDurdu(Exception):  # noqa: N818 - hata değil, bir durma kuralının sonucudur
    """Bir durma kuralı tetiklendi; log'a ``sonuc=DURDU:<sebep>`` yazılır."""

    def __init__(self, sebep: str, kod: int, mesaj: str) -> None:
        super().__init__(mesaj)
        self.sebep = sebep
        self.kod = kod
        self.mesaj = mesaj


class _ArgumanHatasi(Exception):  # noqa: N818 - Türkçe adlandırma, "Error" eki yok
    """argparse'ın ``sys.exit`` yerine fırlattığı hata; log satırı yazılabilsin diye."""


class _ArgumanAyristirici(argparse.ArgumentParser):
    def error(self, message: str) -> NoReturn:
        raise _ArgumanHatasi(message)


def gercek_komut_calistir(
    komut: Sequence[str], cwd: Path | None = None, canli: bool = True
) -> KomutSonucu:
    """Komutu çalıştırır, çıktıyı toplar ve ``canli`` ise satır satır stdout'a akıtır.

    stdin kapalıdır ve git'in parola sorması engellenir: SSH üzerinden kimse yanıt veremez.
    """
    ortam = dict(os.environ, PYTHONUNBUFFERED="1", GIT_TERMINAL_PROMPT="0")
    if canli:
        logger.info("$ %s", " ".join(str(parca) for parca in komut))
    satirlar: list[str] = []
    try:
        with subprocess.Popen(
            [str(parca) for parca in komut],
            cwd=cwd,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            encoding="utf-8",
            errors="replace",
            env=ortam,
        ) as surec:
            assert surec.stdout is not None
            for satir in surec.stdout:
                satirlar.append(satir)
                if canli:
                    sys.stdout.write(satir)
                    sys.stdout.flush()
            kod = surec.wait()
    except OSError as hata:
        logger.error("Komut çalıştırılamadı (%s): %s", komut[0], hata)
        return KomutSonucu(127, str(hata))
    return KomutSonucu(kod, "".join(satirlar))


def argumanlari_ayristir(argv: Sequence[str]) -> argparse.Namespace:
    """``<sha> <ref> [<klon_adresi>]`` argümanlarını ayrıştırır."""
    ayristirici = _ArgumanAyristirici(
        prog="pi_tarafi.py",
        description="Vision deploy aracının Pi tarafı (laptop aracı SSH stdin'iyle çalıştırır).",
    )
    ayristirici.add_argument("sha", help="deploy edilecek tam (40 karakter) commit sha'sı")
    ayristirici.add_argument("ref", help="laptopta verilen ref adı (yalnızca log için)")
    ayristirici.add_argument(
        "klon_adresi",
        nargs="?",
        default=VARSAYILAN_KLON_ADRESI,
        help=f"origin adresi (varsayılan {VARSAYILAN_KLON_ADRESI})",
    )
    return ayristirici.parse_args(list(argv))


def requirements_hash(requirements_klasoru: Path) -> str:
    """``requirements/`` altındaki dosyaların, ada göre sıralı, birleşik sha256'sı."""
    ozet = hashlib.sha256()
    for dosya in sorted(requirements_klasoru.iterdir(), key=lambda yol: yol.name):
        if dosya.is_file():
            ozet.update(dosya.name.encode("utf-8") + b"\0")
            ozet.update(dosya.read_bytes() + b"\0")
    return ozet.hexdigest()


def pytest_ozetini_ayristir(cikti: str) -> PytestOzeti | None:
    """pytest çıktısının son özet satırından passed/failed/skipped/errors sayılarını okur.

    Özet satırı bulunamazsa ``None`` döner (ör. pytest hiç başlayamadıysa).
    """
    for satir in reversed(cikti.splitlines()):
        if not PYTEST_SURE_DESENI.search(satir):
            continue
        sayilar = {tur.rstrip("s"): int(adet) for adet, tur in PYTEST_SAYI_DESENI.findall(satir)}
        if sayilar or "no tests ran" in satir:
            return PytestOzeti(
                passed=sayilar.get("passed", 0),
                failed=sayilar.get("failed", 0),
                skipped=sayilar.get("skipped", 0),
                errors=sayilar.get("error", 0),
            )
    return None


def siradaki_log_no(log_yolu: Path) -> int:
    """Son satırdaki ``no=`` + 1; dosya yoksa 1. Son satır okunamazsa satır sayısı + 1."""
    if not log_yolu.exists():
        return 1
    satirlar = [satir for satir in log_yolu.read_text(encoding="utf-8").splitlines() if satir]
    if not satirlar:
        return 1
    eslesme = LOG_NO_DESENI.match(satirlar[-1])
    if eslesme is None:
        logger.warning("deploy.log son satırında no= okunamadı; satır sayısı kullanılıyor.")
        return len(satirlar) + 1
    return int(eslesme.group(1)) + 1


def _log_degeri(deger: str) -> str:
    """Değeri tek satırlık ``anahtar=deger`` biçimine uygun hale getirir (boşluksuz)."""
    temiz = re.sub(r"\s+", "_", deger.strip())
    return temiz or "-"


def log_satiri_ekle(log_yolu: Path, alanlar: LogAlanlari, saat: datetime) -> str:
    """deploy.log'un sonuna tek bir ``anahtar=deger`` satırı ekler ve satırı döner."""
    log_yolu.parent.mkdir(parents=True, exist_ok=True)
    degerler = {
        "no": f"{siradaki_log_no(log_yolu):04d}",
        "saat": saat.isoformat(timespec="seconds"),
        "sha": alanlar.sha,
        "ref": alanlar.ref,
        "req": alanlar.req,
        "pytest": alanlar.pytest,
        "python": platform.python_version(),
        "sonuc": alanlar.sonuc,
    }
    satir = " ".join(f"{anahtar}={_log_degeri(deger)}" for anahtar, deger in degerler.items())
    with log_yolu.open("a", encoding="utf-8") as log:
        log.write(satir + "\n")
    return satir


def _origin_adresi_normal(adres: str) -> str:
    """Karşılaştırma için sondaki ``/`` ve ``.git`` atılır."""
    adres = adres.strip().rstrip("/")
    return adres.removesuffix(".git")


def _git(klon: Path, *argumanlar: str) -> list[str]:
    return ["git", "-C", str(klon), *argumanlar]


def _klonu_hazirla(klon: Path, klon_adresi: str, komut: KomutCalistirici) -> None:
    """Klon yoksa oluşturur; varsa bu deponun kökü olduğunu ve origin'ini doğrular."""
    if not klon.exists():
        klon.parent.mkdir(parents=True, exist_ok=True)
        if komut(["git", "clone", klon_adresi, str(klon)]).kod != 0:
            raise DeployDurdu(
                "clone_basarisiz",
                CIKIS_GIT_HATASI,
                f"git clone başarısız: {klon_adresi}. Pi'nin internet bağlantısını kontrol edin.",
            )
        return

    kok = komut(_git(klon, "rev-parse", "--show-toplevel"), canli=False)
    if kok.kod != 0 or Path(kok.cikti.strip()).resolve() != klon.resolve():
        raise DeployDurdu(
            "depo_degil",
            CIKIS_DEPO_DEGIL,
            f"{klon} var ama bir git deposunun kökü değil. Klasörü elle inceleyin; "
            "araç üzerine yazmaz.",
        )
    origin = komut(_git(klon, "remote", "get-url", "origin"), canli=False)
    if origin.kod != 0 or _origin_adresi_normal(origin.cikti) != _origin_adresi_normal(klon_adresi):
        raise DeployDurdu(
            "origin_farkli",
            CIKIS_ORIGIN_FARKLI,
            f"{klon} deposunun origin'i '{origin.cikti.strip()}', beklenen '{klon_adresi}'. "
            "Klonu elle düzeltin ya da doğru adresi verin.",
        )


def _calisma_agaci_temiz_mi(klon: Path, komut: KomutCalistirici) -> None:
    """Değişmiş izlenen veya ignore edilmeyen izlenmeyen dosya varsa durur."""
    durum = komut(_git(klon, "status", "--porcelain", "--untracked-files=normal"), canli=False)
    if durum.kod != 0:
        raise DeployDurdu("status_basarisiz", CIKIS_GIT_HATASI, "git status başarısız.")
    if durum.cikti.strip():
        raise DeployDurdu(
            "agac_kirli",
            CIKIS_AGAC_KIRLI,
            "Pi çalışma ağacında elle yapılmış değişiklik var; hiçbir şeyin üzerine "
            f"yazılmadı. Pi'de inceleyin ({klon}):\n{durum.cikti.rstrip()}",
        )


def _commiti_al(klon: Path, sha: str, komut: KomutCalistirici) -> None:
    """``git fetch --tags origin``, commit kontrolü ve ``git checkout --detach``."""
    if komut(_git(klon, "fetch", "--tags", "origin")).kod != 0:
        raise DeployDurdu(
            "fetch_basarisiz",
            CIKIS_GIT_HATASI,
            "git fetch başarısız. Pi'nin internet bağlantısını kontrol edin.",
        )
    if komut(_git(klon, "cat-file", "-e", f"{sha}^{{commit}}"), canli=False).kod != 0:
        raise DeployDurdu(
            "commit_yok",
            CIKIS_COMMIT_YOK,
            f"{sha} commit'i fetch sonrasında Pi'de bulunamadı (ör. squash merge'den sonra "
            "silinmiş branch). Origin'de bulunan bir commit, branch veya tag verin.",
        )
    if komut(_git(klon, "checkout", "--detach", sha)).kod != 0:
        raise DeployDurdu("checkout_basarisiz", CIKIS_GIT_HATASI, f"git checkout {sha} başarısız.")


def _venv_hazirla(klon: Path, komut: KomutCalistirici) -> Path:
    """venv yoksa ``--system-site-packages`` ile oluşturur; venv Python'unun yolunu döner."""
    venv = klon / VENV_KLASORU
    venv_python = venv / "bin" / "python"
    if not venv_python.exists():
        sonuc = komut([sys.executable, "-m", "venv", "--system-site-packages", str(venv)])
        if sonuc.kod != 0:
            raise DeployDurdu("venv_kurulamadi", CIKIS_VENV_HATASI, "venv oluşturulamadı.")
    return venv_python


def _requirements_kur(
    klon: Path, venv_python: Path, komut: KomutCalistirici, alanlar: LogAlanlari
) -> None:
    """requirements hash'i değiştiyse pip ile kurar; hash yalnızca başarıda saklanır."""
    hash_dosyasi = klon / VENV_KLASORU / REQ_HASH_DOSYASI
    yeni_hash = requirements_hash(klon / "requirements")
    eski_hash = hash_dosyasi.read_text(encoding="utf-8").strip() if hash_dosyasi.exists() else ""
    if yeni_hash == eski_hash:
        alanlar.req = "ayni"
        logger.info("requirements değişmedi; pip atlandı.")
        return

    sonuc = komut([str(venv_python), "-m", "pip", "install", "-r", PI_TEST_REQUIREMENTS], cwd=klon)
    if sonuc.kod != 0:
        alanlar.req = "kurulamadi"
        raise DeployDurdu(
            "pip_kurulamadi",
            CIKIS_PIP_HATASI,
            f"pip install -r {PI_TEST_REQUIREMENTS} başarısız. İnternet bağlantısını ve "
            "paket sürümlerini kontrol edin; bir sonraki deploy kurulumu tekrar dener.",
        )
    hash_dosyasi.write_text(yeni_hash + "\n", encoding="utf-8")
    alanlar.req = "degisti"


def _paketi_kur_ve_kontrol_et(klon: Path, venv_python: Path, komut: KomutCalistirici) -> None:
    """``pip install -e . --no-deps`` ve venv Python'uyla import/sürüm kontrolü."""
    sonuc = komut([str(venv_python), "-m", "pip", "install", "-e", ".", "--no-deps"], cwd=klon)
    if sonuc.kod != 0:
        raise DeployDurdu(
            "editable_kurulamadi", CIKIS_PIP_HATASI, "pip install -e . --no-deps başarısız."
        )
    kontrol = komut(
        [str(venv_python), "-c", IMPORT_KONTROL_KODU, BEKLENEN_NUMPY, BEKLENEN_OPENCV], cwd=klon
    )
    if kontrol.kod != 0:
        raise DeployDurdu(
            "import_hatasi",
            CIKIS_IMPORT_HATASI,
            f"venv'de import kontrolü başarısız (numpy {BEKLENEN_NUMPY}, cv2 {BEKLENEN_OPENCV}, "
            "picamera2, hailo_platform). picamera2 ve hailo_platform apt'den gelir; venv "
            "--system-site-packages ile oluşturulmuş olmalıdır.",
        )


def _testleri_calistir(
    klon: Path, venv_python: Path, komut: KomutCalistirici, alanlar: LogAlanlari
) -> int:
    """pytest'i çalıştırır, özeti log alanlarına yazar ve çıkış kodunu döner."""
    sonuc = komut([str(venv_python), "-m", "pytest", "-q"], cwd=klon)
    ozet = pytest_ozetini_ayristir(sonuc.cikti)
    alanlar.pytest = ozet.log_degeri() if ozet is not None else "ayristirilamadi"
    if sonuc.kod != 0:
        alanlar.sonuc = "FAIL"
        logger.error(
            "pytest başarısız (kod %d). Geri alma yapılmadı; Pi yeni commit'te kaldı.", sonuc.kod
        )
        return CIKIS_TEST_BASARISIZ
    alanlar.sonuc = "TAMAM"
    return CIKIS_TAMAM


def _adimlari_calistir(
    argumanlar: argparse.Namespace, ev: Path, komut: KomutCalistirici, alanlar: LogAlanlari
) -> int:
    klon = ev / KLON_GORELI_YOLU
    _klonu_hazirla(klon, argumanlar.klon_adresi, komut)
    _calisma_agaci_temiz_mi(klon, komut)
    _commiti_al(klon, argumanlar.sha, komut)
    venv_python = _venv_hazirla(klon, komut)
    _requirements_kur(klon, venv_python, komut, alanlar)
    _paketi_kur_ve_kontrol_et(klon, venv_python, komut)
    return _testleri_calistir(klon, venv_python, komut, alanlar)


def _yerel_saat() -> datetime:
    return datetime.now().astimezone()


def deploy_calistir(
    argv: Sequence[str],
    ev: Path,
    komut: KomutCalistirici,
    simdi: Callable[[], datetime] = _yerel_saat,
) -> int:
    """Pi tarafı adımlarını çalıştırır, deploy.log'a bir satır ekler ve çıkış kodunu döner.

    Args:
        argv: ``<sha> <ref> [<klon_adresi>]``.
        ev: Kullanıcının ev klasörü; klon ve log yolları buna göre kurulur.
        komut: Dış komut çalıştırıcı.
        simdi: Log satırındaki Pi saati için zaman kaynağı.
    """
    alanlar = LogAlanlari()
    try:
        argumanlar = argumanlari_ayristir(argv)
        alanlar.sha, alanlar.ref = argumanlar.sha, argumanlar.ref
        if not TAM_SHA_DESENI.fullmatch(argumanlar.sha):
            raise DeployDurdu(
                "arguman",
                CIKIS_ARGUMAN,
                f"Tam (40 karakter) commit sha'sı bekleniyor: {argumanlar.sha}",
            )
        kod = _adimlari_calistir(argumanlar, ev, komut, alanlar)
    except _ArgumanHatasi as hata:
        logger.error("Argüman hatası: %s", hata)
        alanlar.sonuc, kod = "DURDU:arguman", CIKIS_ARGUMAN
    except DeployDurdu as durma:
        logger.error("Deploy durdu (%s): %s", durma.sebep, durma.mesaj)
        alanlar.sonuc, kod = f"DURDU:{durma.sebep}", durma.kod
    except Exception:
        logger.exception("Beklenmeyen hata; deploy durdu.")
        alanlar.sonuc, kod = "DURDU:beklenmeyen_hata", CIKIS_BEKLENMEYEN_HATA

    log_yolu = ev / LOG_GORELI_YOLU
    try:
        satir = log_satiri_ekle(log_yolu, alanlar, simdi())
    except OSError:
        logger.exception("%s dosyasına yazılamadı.", log_yolu)
        return kod if kod != CIKIS_TAMAM else CIKIS_BEKLENMEYEN_HATA
    logger.info("deploy.log: %s", satir)
    return kod


def main() -> int:
    """``python3 - <sha> <ref> [<klon_adresi>]`` giriş noktası."""
    logging.basicConfig(level=logging.INFO, stream=sys.stdout, format="[pi] %(message)s")
    return deploy_calistir(sys.argv[1:], ev=Path.home(), komut=gercek_komut_calistir)


if __name__ == "__main__":
    sys.exit(main())

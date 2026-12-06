"""Ham kayıt: oturum numaralama, parçalı MJPEG yazıcı, ``pts.txt`` ve ``kayit.log``.

Biçim ``kamera_kayit.sh`` (PR #9) ve ``rpicam-vid --segment --save-pts`` ile aynı olmalıdır.
Dosyalar ``tmp_path``'e yazılır; JPEG baytları, saatler, boş alan ve ``vcgencmd`` sahtedir.
picamera2, kamera ve Pi gerekmez.
"""

import os
import re
import subprocess
import threading
from datetime import datetime

from vision.ham_kayit import (
    ILK_PARCA_NO,
    PTS_BASLIGI,
    HamKayit,
    KayitBasladi,
    KayitDurdu,
    ParcaAcildi,
    ParcaliMjpegYazici,
    SistemDurumu,
    kodlayici_zamani_ns,
    oturum_olustur,
    pts_metni,
    sistem_durumu_oku,
    sonraki_oturum_adi,
)
from vision.tespit_ayarlari import KayitBolumu

PTS_SIFIRI_NS = 5_000_000_000
ZAMAN = datetime(2026, 12, 5, 10, 15, 0)
SATIR_DESENI = re.compile(r"^2026-12-05 10:15:00 (?P<mesaj>.*)$")


class SahteSaat:
    """Elle ilerletilen monotonik saat [s]."""

    def __init__(self):
        self.simdi = 100.0

    def __call__(self):
        return self.simdi


class SahteDisk:
    """Sıradaki boş alan değerini [MB] döndürür; çağrılan yolları kaydeder."""

    def __init__(self, bos_mb):
        self.bos_mb = bos_mb
        self.yollar = []

    def __call__(self, yol):
        self.yollar.append(yol)
        return self.bos_mb


def jpeg(no):
    """Bağımsız sahte bir JPEG karesi: SOI ... EOI."""
    return b"\xff\xd8" + f"kare-{no}".encode() + b"\xff\xd9"


def kayit_ayarlari(tmp_path, **degisen):
    alanlar = {
        "etkin": True,
        "kok": tmp_path / "kayitlar",
        "kalite": 75,
        "parca_suresi_s": 60,
        "en_az_bos_alan_mb": 500,
        "durum_araligi_s": 30,
        "disk_kontrol_araligi_s": 5,
    }
    alanlar.update(degisen)
    return KayitBolumu(**alanlar)


def ham_kayit(tmp_path, saat, disk, sistem=None, **degisen):
    return HamKayit(
        kayit_ayarlari(tmp_path, **degisen),
        ana_boyut=(1920, 1080),
        fps=30.0,
        pts_sifiri_ns_oku=lambda: PTS_SIFIRI_NS,
        etkin_ayarlar={"kayit": {"kalite": 75}, "tespit": {"esik": 0.4}},
        saat=saat,
        duvar_saati=lambda: ZAMAN,
        bos_alan_mb=disk,
        sistem_durumu=sistem or (lambda: SistemDurumu(sicaklik="48.3'C", throttled="0x0")),
    )


def log_mesajlari(oturum):
    satirlar = (oturum / "kayit.log").read_text(encoding="utf-8").splitlines()
    eslesmeler = [SATIR_DESENI.match(satir) for satir in satirlar]
    assert all(eslesmeler), satirlar
    return [eslesme["mesaj"] for eslesme in eslesmeler]


def test_oturum_numaralama_kamera_kayit_ile_ayni(tmp_path):
    kok = tmp_path / "kayitlar"

    assert sonraki_oturum_adi(kok, ZAMAN) == "oturum_0001_20261205_101500"

    for ad in ["oturum_0003_20261201_090000", "oturum_0012_20261202_090000", "baska", "oturum_7"]:
        (kok / ad).mkdir(parents=True)
    oturum = oturum_olustur(kok, ZAMAN)

    assert oturum == kok / "oturum_0013_20261205_101500"
    assert oturum.is_dir()
    assert sonraki_oturum_adi(kok, datetime(2026, 12, 5, 23, 59, 59)) == (
        "oturum_0014_20261205_235959"
    )


def test_parca_kare_sinirinda_60_s_gecince_bolunur(tmp_path):
    yazici = ParcaliMjpegYazici(
        tmp_path, parca_suresi_s=60, pts_sifiri_ns_oku=lambda: PTS_SIFIRI_NS
    )
    # [µs] kodlayıcının ilk kareye göre göreli zamanı; rpicam-vid gibi tam ms farkı
    # parça süresini "geçince" (>) bölünür: 60000.999 ms aynı parçada kalır.
    zamanlar_us = [0, 33_333, 60_000_999, 60_001_000, 120_001_999, 120_002_000]
    for no, zaman_us in enumerate(zamanlar_us):
        yazici.kare_yaz(jpeg(no), zaman_us)
    yazici.durdur("sinyal")

    adlar = [f"parca_{no:04d}.mjpeg" for no in range(ILK_PARCA_NO, ILK_PARCA_NO + 3)]
    assert sorted(yol.name for yol in tmp_path.glob("parca_*.mjpeg")) == adlar
    assert (tmp_path / adlar[0]).read_bytes() == jpeg(0) + jpeg(1) + jpeg(2)
    assert (tmp_path / adlar[1]).read_bytes() == jpeg(3) + jpeg(4)
    assert (tmp_path / adlar[2]).read_bytes() == jpeg(5)
    assert yazici.olaylari_al() == [
        KayitBasladi(pts_sifiri_ns=PTS_SIFIRI_NS),
        ParcaAcildi(parca_no=ILK_PARCA_NO, dosya=adlar[0], ilk_kare_pts_ms=0.0),
        ParcaAcildi(parca_no=ILK_PARCA_NO + 1, dosya=adlar[1], ilk_kare_pts_ms=60001.0),
        ParcaAcildi(parca_no=ILK_PARCA_NO + 2, dosya=adlar[2], ilk_kare_pts_ms=120002.0),
        KayitDurdu(sebep="sinyal"),
    ]
    assert yazici.olaylari_al() == []
    assert (yazici.kare_sayisi, yazici.parca_sayisi) == (6, 3)


def test_pts_dosyasi_oturum_boyunca_tek_ve_rpicam_bicimde(tmp_path, monkeypatch):
    fsync_edilenler = []
    gercek_fsync = os.fsync

    def kaydeden_fsync(fd):
        fsync_edilenler.append(os.path.basename(os.readlink(f"/proc/self/fd/{fd}")))
        gercek_fsync(fd)

    monkeypatch.setattr(os, "fsync", kaydeden_fsync)
    yazici = ParcaliMjpegYazici(tmp_path, parca_suresi_s=1, pts_sifiri_ns_oku=lambda: 7)
    for no, zaman_us in enumerate([0, 33_333, 999_999, 1_001_000, 2_002_001]):
        yazici.kare_yaz(jpeg(no), zaman_us)
        yazici.kare_yaz(jpeg(98), zaman_us)  # geri giden/aynı pts sırayı bozmasın: atlanır
    yazici.durdur("sinyal")
    yazici.kare_yaz(jpeg(99), 2_035_334)  # durduktan sonra gelen kare yazılmaz

    assert [yol.name for yol in tmp_path.glob("pts*")] == ["pts.txt"]
    assert (tmp_path / "pts.txt").read_text(encoding="utf-8").splitlines() == [
        PTS_BASLIGI,
        "0.000",
        "33.333",
        "999.999",
        "1001.000",
        "2002.001",
    ]
    assert PTS_BASLIGI == "# timecode format v2"
    assert pts_metni(1) == "0.001"
    assert yazici.kare_sayisi == 5 and yazici.atlanan_kare_sayisi == 5
    assert yazici.durdu and yazici.durma_sebebi == "sinyal"
    assert {"pts.txt", f"parca_{ILK_PARCA_NO + 2:04d}.mjpeg"} <= set(fsync_edilenler)
    # picamera2 firsttimestamp [µs] -> JSONL pts_sifiri_ns [ns]: tek çevrim noktası.
    assert kodlayici_zamani_ns(5_000_000) == PTS_SIFIRI_NS


def test_bos_alan_esigin_altina_inince_kayit_durur_tespit_icin_hata_yok(tmp_path):
    saat, disk = SahteSaat(), SahteDisk(1000)
    sira = []
    kayit = ham_kayit(tmp_path, saat, disk)
    kayit.kodlayici_durdurucusunu_ayarla(lambda: sira.append(("kodlayici", kayit.yazici.durdu)))
    kayit.yazici.kare_yaz(jpeg(0), 0)

    disk.bos_mb = 480
    saat.simdi += 4.9
    kayit.periyodik()  # disk kontrol aralığı (5 s) dolmadı
    assert kayit.kayit_ediyor
    saat.simdi += 0.1
    kayit.periyodik()

    assert not kayit.kayit_ediyor
    assert sira == [("kodlayici", False)]  # kodlayıcı dosyalardan önce durur
    assert kayit.durma_sebebi == "disk doluyor: 480 MB"
    assert kayit.olaylari_al()[-1] == KayitDurdu(sebep="disk doluyor: 480 MB")
    kayit.yazici.kare_yaz(jpeg(1), 33_333)
    kayit.periyodik()
    kayit.kapat("sinyal")
    mesajlar = log_mesajlari(kayit.oturum)
    assert mesajlar[1] == "DURDUR (disk doluyor: 480 MB)"
    assert mesajlar[2].startswith("DURUM parca=1 ")
    assert mesajlar[3:] == ["BITTI"]
    assert (kayit.oturum / f"parca_{ILK_PARCA_NO:04d}.mjpeg").read_bytes() == jpeg(0)


def test_baslangicta_bos_alan_esigin_altindaysa_kayit_baslamaz(tmp_path, caplog):
    kayit = ham_kayit(tmp_path, SahteSaat(), SahteDisk(499))
    kayit.periyodik()
    kayit.kapat("sinyal")

    assert kayit.yazici is None and not kayit.kayit_ediyor
    assert kayit.oturum.name == "oturum_0001_20261205_101500"
    assert sorted(yol.name for yol in kayit.oturum.iterdir()) == ["kayit.log"]
    assert log_mesajlari(kayit.oturum) == [
        "HATA: yetersiz disk alanı (499 MB < 500 MB), kayıt başlatılmadı"
    ]
    assert kayit.olaylari_al() == [KayitDurdu(sebep="yetersiz disk alanı (499 MB < 500 MB)")]
    assert "yetersiz disk alanı" in caplog.text


def test_kayit_log_satirlari_kamera_kayit_bicimindedir(tmp_path):
    saat, disk = SahteSaat(), SahteDisk(1000)
    kayit = ham_kayit(tmp_path, saat, disk)
    for no in range(30):
        kayit.yazici.kare_yaz(jpeg(no), no * 33_333)
    saat.simdi += 30.0
    kayit.periyodik()
    kayit.kapat("sinyal")
    kayit.kapat("sinyal")  # ikinci kapat bir şey yazmaz

    assert log_mesajlari(kayit.oturum) == [
        'BASLA 1920x1080@30 kalite=75 parca=60000ms bos=1000MB ayarlar={"kayit":{"kalite":75},'
        '"tespit":{"esik":0.4}}',
        "DURUM parca=1 toplam=1MB bos=1000MB temp=48.3'C throttled=0x0 fps=1.0",
        "DURDUR (sinyal)",
        "DURUM parca=1 toplam=1MB bos=1000MB temp=48.3'C throttled=0x0 fps=0.0",
        "BITTI",
    ]
    assert disk.yollar[0] == tmp_path / "kayitlar"


def test_vcgencmd_yoksa_ya_da_bozuksa_yok_yazilir():
    def calistir_yok(komut, **_):
        raise FileNotFoundError(komut[0])

    def calistir_tamam(komut, **_):
        cikti = {"measure_temp": "temp=48.3'C\n", "get_throttled": "throttled=0x50000\n"}
        return subprocess.CompletedProcess(komut, 0, stdout=cikti[komut[1]], stderr="")

    def calistir_bozuk(komut, **_):
        return subprocess.CompletedProcess(komut, 255, stdout="", stderr="VCHI başlatılamadı")

    assert sistem_durumu_oku(calistir_yok) == SistemDurumu(sicaklik="yok", throttled="yok")
    assert sistem_durumu_oku(calistir_tamam) == SistemDurumu("48.3'C", "0x50000")
    assert sistem_durumu_oku(calistir_bozuk) == SistemDurumu(sicaklik="yok", throttled="yok")


def test_olaylari_al_kodlayici_dosya_kilidini_tutarken_beklemez(tmp_path):
    # Kodlayıcı iş parçacığı kare_yaz içinde (dosya kilidi tutulurken) takılı kalır; Pi'de
    # bu, USB bellekte 70-280 ms süren bir write'tı. Ana döngünün her karede çağırdığı
    # olaylari_al beklememeli.
    girdi = threading.Event()
    serbest = threading.Event()

    def yavas_pts_sifiri():
        girdi.set()
        serbest.wait(5)
        return PTS_SIFIRI_NS

    yazici = ParcaliMjpegYazici(tmp_path, parca_suresi_s=60, pts_sifiri_ns_oku=yavas_pts_sifiri)
    kodlayici = threading.Thread(target=yazici.kare_yaz, args=(jpeg(0), 0))
    kodlayici.start()
    assert girdi.wait(5)

    sonuc = []
    ana = threading.Thread(target=lambda: sonuc.append(yazici.olaylari_al()))
    ana.start()
    ana.join(1)
    beklemedi = not ana.is_alive()
    serbest.set()
    kodlayici.join(5)
    ana.join(5)

    assert beklemedi
    assert sonuc == [[]]
    assert [type(olay) for olay in yazici.olaylari_al()] == [KayitBasladi, ParcaAcildi]
    assert yazici.kare_sayisi == 1
    yazici.durdur("test")

"""Tespit kaydı: JSON Lines satırları, saniyede bir flush ve saniyelik özet.

Dosyalar ``tmp_path``'e yazılır; saatler sahtedir (testler beklemez). Pi, kamera ve Hailo
gerekmez.
"""

import json
import platform
import subprocess
import threading
from datetime import datetime, timedelta, timezone
from pathlib import Path

import pytest

import vision
from vision.ham_kayit import kare_pts_us, kodlayici_zamani_ns, pts_metni
from vision.tespit_ayarlari import ayarlar_sozlugu, ayarlari_yukle
from vision.tespit_kaydi import (
    ASAMALAR,
    COMMIT_BILINMIYOR,
    KareOlcumu,
    SaniyelikOzet,
    jsonl_yolu,
    ozet_hesapla,
    ozet_metni,
    pts_ms,
    tespit_kaydi_ac,
    vision_commit_sha,
)
from vision.yolo_nms import Kutu

PI_AYARLARI = Path(__file__).resolve().parents[1] / "config" / "tespit" / "pi.yaml"
OTURUM = "oturum_0007_20261205_101500"
SURELER = {"kare_alma": 1.23456, "on_isleme": 2.0, "cikarim": 12.5, "son_isleme": 0.25}


class SahteSaat:
    """Elle ilerletilen monotonik saat [s]."""

    def __init__(self):
        self.simdi = 100.0

    def __call__(self):
        return self.simdi


def sabit_duvar_saati():
    return datetime(2026, 12, 5, 10, 15, 0, 123000, tzinfo=timezone(timedelta(hours=3)))


@pytest.fixture
def ayarlar(tmp_path, monkeypatch):
    monkeypatch.setenv("HOME", str(tmp_path / "ev"))
    return ayarlari_yukle(PI_AYARLARI)


def satirlar(yol):
    metin = yol.read_text(encoding="utf-8")
    return [json.loads(satir) for satir in metin.splitlines()]


def yazilan(kaydi):
    """Yazıcı iş parçacığına verilmiş satırlar diske inince dosyadaki satırlar."""
    kaydi.gonderilenleri_bekle()
    return satirlar(kaydi.yol)


def kaydi_ac(klasor, saat):
    return tespit_kaydi_ac(klasor, OTURUM, saat=saat, duvar_saati=sabit_duvar_saati)


def test_dosya_adi_oturum_adindan_kurulur_ve_ustune_yazilmaz(tmp_path):
    klasor = tmp_path / "auto-follow-kayitlar" / "tespit"

    with kaydi_ac(klasor, SahteSaat()) as kaydi:
        assert kaydi.yol == klasor / f"{OTURUM}.jsonl" == jsonl_yolu(klasor, OTURUM)
        assert kaydi.yol.is_file()

    with pytest.raises(FileExistsError):
        kaydi_ac(klasor, SahteSaat())
    for hatali in ["", "a/b", "../oturum", ".gizli"]:
        with pytest.raises(ValueError, match="oturum"):
            jsonl_yolu(klasor, hatali)


def test_satir_turleri_beklenen_alanlara_sahip(tmp_path, ayarlar):
    kamera = {"main": {"size": (1920, 1080), "format": "YUV420"}, "transform": object()}
    with kaydi_ac(tmp_path, SahteSaat()) as kaydi:
        kaydi.baslik_yaz(
            ayarlar=ayarlar,
            kamera_yapilandirmasi=kamera,
            scaler_crop=(0, 0, 4608, 2592),
            oturum_klasoru=tmp_path / "kayitlar" / OTURUM,
            commit_sha=COMMIT_BILINMIYOR,
        )
        kaydi.kayit_basladi_yaz(pts_sifiri_ns=5_000_000_000)
        kaydi.parca_acildi_yaz(parca_no=1, dosya="parca_0001.mjpeg", ilk_kare_pts_ms=0.0)
        kaydi.kare_yaz(sensor_ts_ns=5_033_333_000, sureler_ms=SURELER, insanlar=[])
        kaydi.kayit_durdu_yaz("disk dolu")
        kaydi.bitis_yaz("SIGINT")

    baslik, basladi, parca, kare, durdu, bitis = satirlar(tmp_path / f"{OTURUM}.jsonl")
    model = ayarlar.model.etkin_model()
    assert baslik["tur"] == "baslik"
    assert baslik["program_surumu"] == vision.__version__
    assert baslik["vision_commit"] == "bilinmiyor"
    assert baslik["python_surumu"] == platform.python_version()
    assert baslik["model"] == {"ad": model.ad, "yol": str(model.yol), "sha256": model.sha256}
    assert baslik["ayarlar"] == json.loads(json.dumps(ayarlar_sozlugu(ayarlar)))
    assert baslik["kamera"]["yapilandirma"]["main"]["size"] == [1920, 1080]
    assert baslik["kamera"]["scaler_crop"] == [0, 0, 4608, 2592]
    assert baslik["oturum_klasoru"] == str(tmp_path / "kayitlar" / OTURUM)
    assert baslik["baslangic_duvar_saati"] == "2026-12-05T10:15:00.123+03:00"

    assert basladi == {
        "tur": "kayit",
        "olay": "basladi",
        "duvar_saati": "2026-12-05T10:15:00.123+03:00",
        "pts_sifiri_ns": 5_000_000_000,
    }
    assert parca["olay"] == "parca_acildi"
    assert (parca["parca_no"], parca["dosya"], parca["ilk_kare_pts_ms"]) == (
        1,
        "parca_0001.mjpeg",
        0.0,
    )
    assert durdu["olay"] == "durdu" and durdu["sebep"] == "disk dolu"
    assert kare["tur"] == "kare" and kare["kare_no"] == 1
    assert bitis == {
        "tur": "bitis",
        "duvar_saati": "2026-12-05T10:15:00.123+03:00",
        "sebep": "SIGINT",
        "kare_sayisi": 1,
    }
    # Eşleştirme formülü: kaydın ilk karesinden 33.333 ms sonra.
    assert pts_ms(kare["sensor_ts_ns"], basladi["pts_sifiri_ns"]) == pytest.approx(33.333)


def test_pts_ms_kodlayici_gibi_mikrosaniyeye_keser_ve_pts_txt_satirini_verir():
    ilk_us = 7_123_456  # picamera2 encoder.firsttimestamp [µs]
    sifir_ns = kodlayici_zamani_ns(ilk_us)  # JSONL basladi.pts_sifiri_ns

    # SensorTimestamp'in ns kısmı ne olursa olsun kodlayıcı aynı µs'yi yazar (int(ns / 1000)).
    for ns_kismi in (0, 1, 499, 500, 999):
        ts = sifir_ns + 33_333_000 + ns_kismi
        assert kare_pts_us(ts, sifir_ns) == int(ts / 1000) - ilk_us == 33_333
        assert f"{pts_ms(ts, sifir_ns):.3f}" == pts_metni(33_333) == "33.333"
    assert pts_ms(sifir_ns + 999, sifir_ns) == 0.0
    # Kayıt başlamadan önce işlenen kare: negatif, pts.txt'de karşılığı yok.
    assert pts_ms(sifir_ns - 1, sifir_ns) == -0.001


def test_baslik_ilk_satir_olmali_ve_bitisten_sonra_satir_yazilmaz(tmp_path, ayarlar):
    with kaydi_ac(tmp_path, SahteSaat()) as kaydi:
        with pytest.raises(RuntimeError, match="baslik"):
            kaydi.kare_yaz(sensor_ts_ns=1, sureler_ms=SURELER, insanlar=[])
        kaydi.baslik_yaz(
            ayarlar=ayarlar,
            kamera_yapilandirmasi={},
            scaler_crop=None,
            oturum_klasoru=None,
            commit_sha=COMMIT_BILINMIYOR,
        )
        kaydi.bitis_yaz("normal")
        with pytest.raises(RuntimeError, match="bitis"):
            kaydi.kare_yaz(sensor_ts_ns=1, sureler_ms=SURELER, insanlar=[])

    baslik, bitis = satirlar(kaydi.yol)
    assert baslik["oturum_klasoru"] is None and baslik["kamera"]["scaler_crop"] is None
    assert bitis["kare_sayisi"] == 0


def test_kare_satiri_yuvarlanir_bos_liste_yazilir_sureler_dort_asama(tmp_path, ayarlar):
    kutu = Kutu(x1=100.04, y1=200.06, x2=300.15, y2=400.94, cx=200.095, cy=300.5, conf=0.87654)
    with kaydi_ac(tmp_path, SahteSaat()) as kaydi:
        kaydi.baslik_yaz(
            ayarlar=ayarlar,
            kamera_yapilandirmasi={},
            scaler_crop=None,
            oturum_klasoru=None,
            commit_sha="0" * 40,
        )
        assert kaydi.kare_yaz(sensor_ts_ns=10, sureler_ms=SURELER, insanlar=[kutu]) == 1
        assert kaydi.kare_yaz(sensor_ts_ns=20, sureler_ms=SURELER, insanlar=[]) == 2
        for hatali in [
            {k: v for k, v in SURELER.items() if k != "cikarim"},
            {**SURELER, "overlay": 1.0},
            {**SURELER, "cikarim": float("nan")},
            {**SURELER, "cikarim": -1.0},
        ]:
            with pytest.raises(ValueError, match="sureler_ms"):
                kaydi.kare_yaz(sensor_ts_ns=30, sureler_ms=hatali, insanlar=[])

    metin = kaydi.yol.read_text(encoding="utf-8")
    assert all(satir.startswith("{") and satir.endswith("}") for satir in metin.splitlines())
    _, dolu, bos = satirlar(kaydi.yol)
    assert dolu["insanlar"] == [
        {
            "x1": 100.0,
            "y1": 200.1,
            "x2": 300.1,
            "y2": 400.9,
            "cx": 200.1,
            "cy": 300.5,
            "conf": 0.877,
        }
    ]
    assert (
        set(dolu["sureler_ms"])
        == set(ASAMALAR)
        == {
            "kare_alma",
            "on_isleme",
            "cikarim",
            "son_isleme",
        }
    )
    assert dolu["sureler_ms"]["kare_alma"] == 1.235
    assert (bos["kare_no"], bos["sensor_ts_ns"], bos["insanlar"]) == (2, 20, [])
    assert bos["duvar_saati"] == "2026-12-05T10:15:00.123+03:00"


def test_satirlar_tamponlu_yazilir_saat_bir_saniye_ilerleyince_flush(tmp_path, ayarlar):
    saat = SahteSaat()
    with kaydi_ac(tmp_path, saat) as kaydi:
        kaydi.baslik_yaz(
            ayarlar=ayarlar,
            kamera_yapilandirmasi={},
            scaler_crop=None,
            oturum_klasoru=None,
            commit_sha=COMMIT_BILINMIYOR,
        )
        # Başlık hemen diske gider.
        assert len(yazilan(kaydi)) == 1

        saat.simdi += 0.5
        kaydi.kare_yaz(sensor_ts_ns=1, sureler_ms=SURELER, insanlar=[])
        saat.simdi += 0.4
        kaydi.kare_yaz(sensor_ts_ns=2, sureler_ms=SURELER, insanlar=[])
        kaydi.zamani_geldiyse_flush()
        assert len(yazilan(kaydi)) == 1

        saat.simdi += 0.1  # başlıktan bu yana 1 s
        kaydi.kare_yaz(sensor_ts_ns=3, sureler_ms=SURELER, insanlar=[])
        assert len(yazilan(kaydi)) == 4

        saat.simdi += 0.5
        kaydi.kare_yaz(sensor_ts_ns=4, sureler_ms=SURELER, insanlar=[])
        assert len(yazilan(kaydi)) == 4
        saat.simdi += 0.5
        kaydi.zamani_geldiyse_flush()  # kare gelmese de döngü çağırır
        assert len(yazilan(kaydi)) == 5

        saat.simdi += 0.1
        kaydi.kare_yaz(sensor_ts_ns=5, sureler_ms=SURELER, insanlar=[])
    # Kapanışta kalan satırlar yazılır.
    assert len(yazilan(kaydi)) == 6


def baslik_yaz(kaydi, ayarlar):
    kaydi.baslik_yaz(
        ayarlar=ayarlar,
        kamera_yapilandirmasi={},
        scaler_crop=None,
        oturum_klasoru=None,
        commit_sha=COMMIT_BILINMIYOR,
    )


class YavasFsync:
    """``os.fsync`` yerine: serbest bırakılana kadar bekler (Pi'deki yavaş USB bellek gibi)."""

    def __init__(self):
        self.cagrildi = threading.Event()
        self.serbest = threading.Event()
        self.bitti = threading.Event()

    def __call__(self, fd):
        self.cagrildi.set()
        self.serbest.wait(5)
        self.bitti.set()


def test_yavas_fsync_tespit_dongusunu_bekletmez_satir_sirasi_korunur(
    tmp_path, ayarlar, monkeypatch
):
    saat = SahteSaat()
    with kaydi_ac(tmp_path, saat) as kaydi:
        baslik_yaz(kaydi, ayarlar)
        fsync = YavasFsync()
        monkeypatch.setattr("vision.tespit_kaydi.os.fsync", fsync)

        saat.simdi += 1.0
        kaydi.kare_yaz(sensor_ts_ns=1, sureler_ms=SURELER, insanlar=[])  # flush zamanı
        assert fsync.cagrildi.wait(5)
        # Yazıcı fsync'te beklerken ana iş parçacığı kare ve olay yazmayı sürdürür.
        saat.simdi += 1.0
        kaydi.kare_yaz(sensor_ts_ns=2, sureler_ms=SURELER, insanlar=[])
        kaydi.kayit_basladi_yaz(7_000)
        assert not fsync.bitti.is_set()

        fsync.serbest.set()
        assert [satir["tur"] for satir in yazilan(kaydi)] == ["baslik", "kare", "kare", "kayit"]


def test_yazici_hatasi_sonraki_cagrida_yukselir_kapanis_takilmaz(
    tmp_path, ayarlar, monkeypatch, caplog
):
    saat = SahteSaat()
    kaydi = kaydi_ac(tmp_path, saat)
    baslik_yaz(kaydi, ayarlar)

    def dolu_disk(fd):
        raise OSError(28, "No space left on device")

    monkeypatch.setattr("vision.tespit_kaydi.os.fsync", dolu_disk)
    saat.simdi += 1.0
    kaydi.kare_yaz(sensor_ts_ns=1, sureler_ms=SURELER, insanlar=[])  # beklemeden döner
    with pytest.raises(OSError, match="tespit kaydı yazılamadı"):
        kaydi.gonderilenleri_bekle()
    saat.simdi += 1.0
    with pytest.raises(OSError, match="No space left"):
        kaydi.kare_yaz(sensor_ts_ns=2, sureler_ms=SURELER, insanlar=[])
    with pytest.raises(OSError):
        kaydi.kapat()
    kaydi.kapat()  # dosya kapandı; ikinci çağrı bir şey yapmaz
    assert "tespit kaydı yazılamadı" in caplog.text


def olcum(zaman_s, kisi, cikarim_ms):
    return KareOlcumu(
        zaman_s=zaman_s,
        kisi_sayisi=kisi,
        sureler_ms={"kare_alma": 1.0, "cikarim": cikarim_ms},
    )


def test_ozet_son_bir_saniyelik_pencereden_hesaplanir():
    # 9.5 s pencere dışı; (9.9, 10.9] içinde 20 kare: çıkarım 1..20 ms, kişi sayısı son 2.
    olcumler = [olcum(9.5, 7, 500.0)]
    olcumler += [olcum(9.9 + 0.05 * (i + 1), i % 4, float(i + 1)) for i in range(20)]
    olcumler[-1] = olcum(10.9, 2, 20.0)

    ozet = ozet_hesapla(olcumler, simdi_s=10.9)

    assert ozet.kare_sayisi == 20
    assert ozet.fps == pytest.approx(20.0)
    assert (ozet.kisi_son, ozet.kisi_en_cok) == (2, 3)
    assert ozet.gecikmeler_ms["cikarim"].medyan == pytest.approx(10.5)
    assert ozet.gecikmeler_ms["cikarim"].p95 == pytest.approx(19.05)
    assert ozet.gecikmeler_ms["kare_alma"].medyan == pytest.approx(1.0)
    metin = ozet_metni(ozet)
    assert "fps=20.0" in metin and "kisi=2" in metin and "cikarim=10.5/" in metin

    bos = ozet_hesapla([], simdi_s=10.9)
    assert (bos.kare_sayisi, bos.fps, bos.kisi_son, bos.gecikmeler_ms) == (0, 0.0, 0, {})
    assert "fps=0.0" in ozet_metni(bos)


def test_saniyelik_ozet_saniyede_bir_uretilir_ve_eski_olcumleri_atar():
    toplayici = SaniyelikOzet(baslangic_s=0.0)
    for i in range(1, 31):
        toplayici.ekle(olcum(i / 30, 1, 10.0))
        if i < 30:
            assert toplayici.hazirsa_ozet(simdi_s=i / 30) is None

    ilk = toplayici.hazirsa_ozet(simdi_s=1.0)
    assert ilk is not None and ilk.kare_sayisi == 30
    assert toplayici.hazirsa_ozet(simdi_s=1.5) is None

    toplayici.ekle(olcum(1.9, 0, 5.0))
    ikinci = toplayici.hazirsa_ozet(simdi_s=2.0)
    assert ikinci is not None
    assert (ikinci.kare_sayisi, ikinci.kisi_son) == (1, 0)


def test_commit_sha_okunur_bulunamazsa_bilinmiyor(tmp_path):
    assert vision_commit_sha(tmp_path) == COMMIT_BILINMIYOR

    depo = tmp_path / "depo"
    depo.mkdir()
    git = ["git", "-C", str(depo), "-c", "user.name=test", "-c", "user.email=test@ornek"]
    subprocess.run([*git, "init", "-q"], check=True)
    subprocess.run([*git, "commit", "-q", "--allow-empty", "-m", "ilk"], check=True)
    beklenen = subprocess.run(
        [*git, "rev-parse", "HEAD"], check=True, capture_output=True, text=True
    ).stdout.strip()

    assert vision_commit_sha(depo) == beklenen
    assert len(beklenen) == 40

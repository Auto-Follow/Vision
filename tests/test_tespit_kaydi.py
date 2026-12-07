"""Tespit kaydı: JSON Lines satırları, saniyede bir flush ve saniyelik özet.

Dosyalar ``tmp_path``'e yazılır; saatler sahtedir (testler beklemez). Pi, kamera ve Hailo
gerekmez.
"""

import json
import math
import platform
import subprocess
import threading
from datetime import datetime, timedelta, timezone
from pathlib import Path

import pytest

import vision
from vision.ham_kayit import kare_pts_us, kodlayici_zamani_ns, pts_metni
from vision.tespit_ayarlari import ayarlar_sozlugu, ayarlari_yukle
from vision.tespit_donusumu import SecilenKisi, ana_akisa_olcekle, baslik_bilgisi, profili_hazirla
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
SURELER = {
    "kare_alma": 1.23456,
    "on_isleme": 2.0,
    "cikarim": 12.5,
    "son_isleme": 0.25,
    "donusum": 0.0421,
}
# FRD üretilmeyen kare (kişi yok ya da dönüşüm sonuç vermedi): seçilen ve FRD süreleri null.
FRD_YOK = {"tespit_frd_ms": None, "sensorden_frd_ms": None, "secilen": None}
# Başlığın donusum bloğunu denetlemeyen testler için küçük bir blok.
DONUSUM = {"secim_kurali": "en_yuksek_conf_gecici"}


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


def donusum_blogu(ayarlar):
    """Ana programdaki gibi: profil + eğim + 1920x1080 ölçeği → başlığın donusum bloğu."""
    return baslik_bilgisi(ana_akisa_olcekle(profili_hazirla(ayarlar.donusum), (1920, 1080)))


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
    donusum = donusum_blogu(ayarlar)
    with kaydi_ac(tmp_path, SahteSaat()) as kaydi:
        kaydi.baslik_yaz(
            ayarlar=ayarlar,
            kamera_yapilandirmasi=kamera,
            scaler_crop=(0, 0, 4608, 2592),
            scaler_crop_maximum=(16, 24, 4608, 2592),
            donusum=donusum,
            oturum_klasoru=tmp_path / "kayitlar" / OTURUM,
            commit_sha=COMMIT_BILINMIYOR,
        )
        kaydi.kayit_basladi_yaz(pts_sifiri_ns=5_000_000_000)
        kaydi.parca_acildi_yaz(parca_no=1, dosya="parca_0001.mjpeg", ilk_kare_pts_ms=0.0)
        kaydi.kare_yaz(sensor_ts_ns=5_033_333_000, sureler_ms=SURELER, insanlar=[], **FRD_YOK)
        kaydi.kayit_durdu_yaz("disk dolu")
        kaydi.bitis_yaz("SIGINT")

    baslik, basladi, parca, kare, durdu, bitis = satirlar(tmp_path / f"{OTURUM}.jsonl")
    model = ayarlar.model.etkin_model()
    assert list(baslik) == [
        "tur",
        "bicim_surumu",
        "program_surumu",
        "vision_commit",
        "python_surumu",
        "model",
        "ayarlar",
        "kamera",
        "donusum",
        "oturum_klasoru",
        "baslangic_duvar_saati",
    ]
    assert baslik["tur"] == "baslik"
    assert baslik["bicim_surumu"] == 2
    assert baslik["program_surumu"] == vision.__version__
    assert baslik["vision_commit"] == "bilinmiyor"
    assert baslik["python_surumu"] == platform.python_version()
    assert baslik["model"] == {"ad": model.ad, "yol": str(model.yol), "sha256": model.sha256}
    assert baslik["ayarlar"] == json.loads(json.dumps(ayarlar_sozlugu(ayarlar)))
    assert baslik["kamera"]["yapilandirma"]["main"]["size"] == [1920, 1080]
    assert baslik["kamera"]["scaler_crop"] == [0, 0, 4608, 2592]
    assert baslik["kamera"]["scaler_crop_maximum"] == [16, 24, 4608, 2592]
    # donusum bloğu verilen sözlüğün aynısıdır (yuvarlanmaz, anahtar sırası korunur).
    assert baslik["donusum"] == donusum and list(baslik["donusum"]) == list(donusum)
    assert baslik["donusum"]["kamera_profili"] == str(ayarlar.donusum.kamera_profili)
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
            kaydi.kare_yaz(sensor_ts_ns=1, sureler_ms=SURELER, insanlar=[], **FRD_YOK)
        kaydi.baslik_yaz(
            ayarlar=ayarlar,
            kamera_yapilandirmasi={},
            scaler_crop=None,
            scaler_crop_maximum=None,
            donusum=DONUSUM,
            oturum_klasoru=None,
            commit_sha=COMMIT_BILINMIYOR,
        )
        kaydi.bitis_yaz("normal")
        with pytest.raises(RuntimeError, match="bitis"):
            kaydi.kare_yaz(sensor_ts_ns=1, sureler_ms=SURELER, insanlar=[], **FRD_YOK)

    baslik, bitis = satirlar(kaydi.yol)
    assert baslik["oturum_klasoru"] is None and baslik["kamera"]["scaler_crop"] is None
    assert baslik["kamera"]["scaler_crop_maximum"] is None
    assert bitis["kare_sayisi"] == 0


def test_kare_satiri_yuvarlanir_bos_liste_yazilir_sureler_bes_asama(tmp_path, ayarlar):
    kutu = Kutu(x1=100.04, y1=200.06, x2=300.15, y2=400.94, cx=200.095, cy=300.5, conf=0.87654)
    with kaydi_ac(tmp_path, SahteSaat()) as kaydi:
        kaydi.baslik_yaz(
            ayarlar=ayarlar,
            kamera_yapilandirmasi={},
            scaler_crop=None,
            scaler_crop_maximum=None,
            donusum=DONUSUM,
            oturum_klasoru=None,
            commit_sha="0" * 40,
        )
        assert kaydi.kare_yaz(sensor_ts_ns=10, sureler_ms=SURELER, insanlar=[kutu], **FRD_YOK) == 1
        assert kaydi.kare_yaz(sensor_ts_ns=20, sureler_ms=SURELER, insanlar=[], **FRD_YOK) == 2
        for hatali in [
            {k: v for k, v in SURELER.items() if k != "cikarim"},
            {k: v for k, v in SURELER.items() if k != "donusum"},
            {**SURELER, "overlay": 1.0},
            {**SURELER, "cikarim": float("nan")},
            {**SURELER, "cikarim": -1.0},
        ]:
            with pytest.raises(ValueError, match="sureler_ms"):
                kaydi.kare_yaz(sensor_ts_ns=30, sureler_ms=hatali, insanlar=[], **FRD_YOK)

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
        list(dolu["sureler_ms"])
        == list(ASAMALAR)
        == ["kare_alma", "on_isleme", "cikarim", "son_isleme", "donusum"]
    )
    assert dolu["sureler_ms"]["kare_alma"] == 1.235
    assert dolu["sureler_ms"]["donusum"] == 0.042
    assert (bos["kare_no"], bos["sensor_ts_ns"], bos["insanlar"]) == (2, 20, [])
    assert bos["duvar_saati"] == "2026-12-05T10:15:00.123+03:00"


# Seçilen kişi: govde 6, açılar 3 ondalığa yuvarlanır; y ve yükseliş yuvarlamada −0.0'a iner.
SECILEN = SecilenKisi(
    sira=1, govde=(0.98765441, -4e-7, 0.15678912), azimut_der=12.34567, yukselis_der=-2e-4
)
FRD_VAR = {"tespit_frd_ms": 12.34567, "sensorden_frd_ms": 45.67891, "secilen": SECILEN}
IKINCI_KUTU = Kutu(x1=1200.0, y1=180.0, x2=1680.0, y2=900.0, cx=1440.0, cy=540.0, conf=0.6)


def test_kare_satiri_v2_frd_sureleri_ve_secilen_yuvarlanir_null_kurali_negatif_gecikme(
    tmp_path, ayarlar
):
    kutu = Kutu(x1=480.0, y1=270.0, x2=960.0, y2=810.0, cx=720.0, cy=540.0, conf=0.9)
    kutular = [kutu, IKINCI_KUTU]
    with kaydi_ac(tmp_path, SahteSaat()) as kaydi:
        baslik_yaz(kaydi, ayarlar)
        # FRD üretildi; sira insanlar listesindeki indekstir.
        kaydi.kare_yaz(sensor_ts_ns=10, sureler_ms=SURELER, insanlar=kutular, **FRD_VAR)
        # Saat varsayımı bozulursa sensorden_frd_ms negatiftir: reddedilmez, olduğu gibi yazılır.
        kaydi.kare_yaz(
            sensor_ts_ns=20,
            sureler_ms=SURELER,
            insanlar=kutular,
            **{**FRD_VAR, "sensorden_frd_ms": -2.5004},
        )
        # Dönüşüm sonuç vermedi: insanlar dolu, seçilen ve FRD süreleri null.
        kaydi.kare_yaz(sensor_ts_ns=30, sureler_ms=SURELER, insanlar=kutular, **FRD_YOK)
        # Kişi yok: insanlar boş.
        kaydi.kare_yaz(sensor_ts_ns=40, sureler_ms=SURELER, insanlar=[], **FRD_YOK)
        hatalilar = [
            ({"tespit_frd_ms": -0.001}, "tespit_frd_ms sonlu ve negatif olmayan"),
            ({"tespit_frd_ms": float("nan")}, "tespit_frd_ms sonlu"),
            ({"sensorden_frd_ms": float("inf")}, "sensorden_frd_ms sonlu"),
            ({"sensorden_frd_ms": True}, "sensorden_frd_ms sonlu"),
            ({"sensorden_frd_ms": "45.7"}, "sensorden_frd_ms sonlu"),
            # FRD süreleri ve seçilen birlikte dolu ya da birlikte null olmalı.
            ({"secilen": None}, "birlikte"),
            ({"tespit_frd_ms": None}, "birlikte"),
            ({"sensorden_frd_ms": None}, "birlikte"),
            ({"secilen": SecilenKisi(2, (1.0, 0.0, 0.0), 0.0, 0.0)}, "secilen.sira"),
            ({"secilen": {"sira": 0}}, "SecilenKisi"),
        ]
        for degisiklik, mesaj in hatalilar:
            with pytest.raises(ValueError, match=mesaj):
                kaydi.kare_yaz(
                    sensor_ts_ns=50,
                    sureler_ms=SURELER,
                    insanlar=kutular,
                    **{**FRD_VAR, **degisiklik},
                )
        assert kaydi.kare_sayisi == 4  # hatalı çağrılar satır yazmadı

    _, frd, negatif, sonucsuz, kisisiz = satirlar(kaydi.yol)
    assert list(frd) == [
        "tur",
        "kare_no",
        "sensor_ts_ns",
        "duvar_saati",
        "sureler_ms",
        "tespit_frd_ms",
        "sensorden_frd_ms",
        "insanlar",
        "secilen",
    ]
    assert list(frd["sureler_ms"]) == list(ASAMALAR) and len(ASAMALAR) == 5
    assert (frd["tespit_frd_ms"], frd["sensorden_frd_ms"]) == (12.346, 45.679)
    assert frd["secilen"] == {
        "sira": 1,
        "govde": [0.987654, 0.0, 0.156789],
        "aci_der": {"azimut": 12.346, "yukselis": 0.0},
    }
    # −0.0 yazılmaz: yön işareti gibi görünürdü.
    assert math.copysign(1.0, frd["secilen"]["govde"][1]) == 1.0
    assert math.copysign(1.0, frd["secilen"]["aci_der"]["yukselis"]) == 1.0
    # insanlar v1'deki gibidir (1920x1080, sürekli koordinat, piksel 1 / conf 3 ondalık).
    assert frd["insanlar"] == [
        {"x1": 480.0, "y1": 270.0, "x2": 960.0, "y2": 810.0, "cx": 720.0, "cy": 540.0, "conf": 0.9},
        {
            "x1": 1200.0,
            "y1": 180.0,
            "x2": 1680.0,
            "y2": 900.0,
            "cx": 1440.0,
            "cy": 540.0,
            "conf": 0.6,
        },
    ]
    assert negatif["sensorden_frd_ms"] == -2.5 and negatif["secilen"] == frd["secilen"]
    # "Dönüşüm sonuç vermedi" ile "kişi yok" yalnızca insanlar'ın boşluğundan ayırt edilir.
    for kare, kisi_sayisi in ((sonucsuz, 2), (kisisiz, 0)):
        assert (kare["tespit_frd_ms"], kare["sensorden_frd_ms"], kare["secilen"]) == (None,) * 3
        assert len(kare["insanlar"]) == kisi_sayisi
        assert list(kare) == list(frd)


def test_satirlar_tamponlu_yazilir_saat_bir_saniye_ilerleyince_flush(tmp_path, ayarlar):
    saat = SahteSaat()
    with kaydi_ac(tmp_path, saat) as kaydi:
        kaydi.baslik_yaz(
            ayarlar=ayarlar,
            kamera_yapilandirmasi={},
            scaler_crop=None,
            scaler_crop_maximum=None,
            donusum=DONUSUM,
            oturum_klasoru=None,
            commit_sha=COMMIT_BILINMIYOR,
        )
        # Başlık hemen diske gider.
        assert len(yazilan(kaydi)) == 1

        saat.simdi += 0.5
        kaydi.kare_yaz(sensor_ts_ns=1, sureler_ms=SURELER, insanlar=[], **FRD_YOK)
        saat.simdi += 0.4
        kaydi.kare_yaz(sensor_ts_ns=2, sureler_ms=SURELER, insanlar=[], **FRD_YOK)
        kaydi.zamani_geldiyse_flush()
        assert len(yazilan(kaydi)) == 1

        saat.simdi += 0.1  # başlıktan bu yana 1 s
        kaydi.kare_yaz(sensor_ts_ns=3, sureler_ms=SURELER, insanlar=[], **FRD_YOK)
        assert len(yazilan(kaydi)) == 4

        saat.simdi += 0.5
        kaydi.kare_yaz(sensor_ts_ns=4, sureler_ms=SURELER, insanlar=[], **FRD_YOK)
        assert len(yazilan(kaydi)) == 4
        saat.simdi += 0.5
        kaydi.zamani_geldiyse_flush()  # kare gelmese de döngü çağırır
        assert len(yazilan(kaydi)) == 5

        saat.simdi += 0.1
        kaydi.kare_yaz(sensor_ts_ns=5, sureler_ms=SURELER, insanlar=[], **FRD_YOK)
    # Kapanışta kalan satırlar yazılır.
    assert len(yazilan(kaydi)) == 6


def baslik_yaz(kaydi, ayarlar):
    kaydi.baslik_yaz(
        ayarlar=ayarlar,
        kamera_yapilandirmasi={},
        scaler_crop=None,
        scaler_crop_maximum=None,
        donusum=DONUSUM,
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
        kaydi.kare_yaz(sensor_ts_ns=1, sureler_ms=SURELER, insanlar=[], **FRD_YOK)  # flush zamanı
        assert fsync.cagrildi.wait(5)
        # Yazıcı fsync'te beklerken ana iş parçacığı kare ve olay yazmayı sürdürür.
        saat.simdi += 1.0
        kaydi.kare_yaz(sensor_ts_ns=2, sureler_ms=SURELER, insanlar=[], **FRD_YOK)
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
    kaydi.kare_yaz(sensor_ts_ns=1, sureler_ms=SURELER, insanlar=[], **FRD_YOK)  # beklemeden döner
    with pytest.raises(OSError, match="tespit kaydı yazılamadı"):
        kaydi.gonderilenleri_bekle()
    saat.simdi += 1.0
    with pytest.raises(OSError, match="No space left"):
        kaydi.kare_yaz(sensor_ts_ns=2, sureler_ms=SURELER, insanlar=[], **FRD_YOK)
    with pytest.raises(OSError):
        kaydi.kapat()
    kaydi.kapat()  # dosya kapandı; ikinci çağrı bir şey yapmaz
    assert "tespit kaydı yazılamadı" in caplog.text


def olcum(zaman_s, kisi, cikarim_ms):
    return KareOlcumu(
        zaman_s=zaman_s,
        kisi_sayisi=kisi,
        sureler_ms={"kare_alma": 1.0, "cikarim": cikarim_ms},
        frd_uretildi=False,
        donusum_hatasi=False,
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


def frd_olcumu(zaman_s, *, tespit_frd=None, sensorden_frd=None, hata=False, overlay=False):
    """Döngünün özete verdiği ölçüm: FRD gecikmeleri yalnızca FRD üretilen karede konur."""
    sureler = {asama: 1.0 for asama in ASAMALAR}
    frd_var = tespit_frd is not None
    if frd_var:
        sureler.update(tespit_frd=tespit_frd, sensorden_frd=sensorden_frd)
    if overlay:
        sureler["overlay"] = 2.0
    return KareOlcumu(
        zaman_s=zaman_s,
        kisi_sayisi=1,
        sureler_ms=sureler,
        frd_uretildi=frd_var,
        donusum_hatasi=hata,
    )


def test_ozet_frd_gecikmeleri_yalniz_frd_karelerinden_sayaclar_satirda():
    # Pencerede 6 kare: 3 FRD'li, 2 dönüşüm hatalı, 1 FRD'siz/hatasız (kişi yok). İlk karede FRD
    # yok ama overlay var: satırdaki sıra yine aşamalar → FRD gecikmeleri → overlay.
    olcumler = [
        frd_olcumu(10.1, hata=True, overlay=True),
        frd_olcumu(10.2, tespit_frd=20.0, sensorden_frd=50.0, overlay=True),
        frd_olcumu(10.3),
        frd_olcumu(10.4, tespit_frd=30.0, sensorden_frd=-10.0),
        frd_olcumu(10.5, hata=True),
        frd_olcumu(10.6, tespit_frd=40.0, sensorden_frd=60.0),
    ]

    ozet = ozet_hesapla(olcumler, simdi_s=10.6)

    assert (ozet.kare_sayisi, ozet.frd_sayisi, ozet.donusum_hata_sayisi) == (6, 3, 2)
    assert list(ozet.gecikmeler_ms) == [*ASAMALAR, "tespit_frd", "sensorden_frd", "overlay"]
    # Yalnızca FRD'li üç kareden: [20, 30, 40] ve [-10, 50, 60] (negatif değer de sayılır).
    assert ozet.gecikmeler_ms["tespit_frd"].medyan == 30.0
    assert ozet.gecikmeler_ms["tespit_frd"].p95 == pytest.approx(39.0)
    assert ozet.gecikmeler_ms["sensorden_frd"].medyan == 50.0
    assert ozet.gecikmeler_ms["sensorden_frd"].p95 == pytest.approx(59.0)
    assert ozet.gecikmeler_ms["donusum"].medyan == 1.0  # donusum her karede ölçülür
    metin = ozet_metni(ozet)
    assert "kisi=1 (en çok 1) frd=3 donusum_hata=2 | medyan/p95 ms:" in metin
    assert "donusum=1.0/1.0 tespit_frd=30.0/39.0 sensorden_frd=50.0/59.0 overlay=2.0/2.0" in metin

    bos = ozet_hesapla([], simdi_s=10.6)
    assert (bos.frd_sayisi, bos.donusum_hata_sayisi) == (0, 0)
    assert "frd=0 donusum_hata=0" in ozet_metni(bos)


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

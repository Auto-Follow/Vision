"""İnsan tespiti ana programı: sahte kamera ve sahte modelle kısa döngü, JSONL ve çıkış kodları.

Kamera ve model ``vision.insan_tespiti``'nin ``Protocol`` arayüzlerine uyan sahtelerdir;
picamera2, libcamera, hailo_platform, kamera ve Hailo gerekmez. Ayarlar repodaki
``config/tespit/pi.yaml``'dan okunur; HEF, JSONL ve kayıt yolları ``tmp_path``'e çevrilir.
Uçtan uca testler kamera → çıkarım → JSONL → ham kayıt (``pts.txt``, parça dosyaları)
eşleşmesini gerçek ``HamKayit``/``ParcaliMjpegYazici``/``TespitKaydi`` ile sınar. Gövde FRD
dönüşümü (m10) gerçek ``TespitDonusturucu`` ile çalışır; ``sensorden_frd_ms``'in saati sahtedir.
"""

import hashlib
import json
import logging
import signal
import subprocess
import sys
import types
from dataclasses import replace
from pathlib import Path

import cv2
import numpy as np
import pytest
import yaml

from vision import insan_tespiti, pi_donanim, tespit_donusumu
from vision.gorus_dogrultusu import govde_acilari_der, pikselden_govde_dogrultusu
from vision.ham_kayit import ParcaliMjpegYazici, SistemDurumu, kare_pts_us, pts_metni
from vision.insan_tespiti import CikisKodu, DurmaIstegi, calistir, sinyalleri_bagla
from vision.kamera_modeli import (
    ic_parametreleri_olcekle,
    kamera_modeli_yukle,
    montaj_egimini_ayarla,
)
from vision.overlay import KUTU_RENGI, SECILEN_KUTU_RENGI
from vision.pi_donanim import (
    LORES_BICIMI,
    LORES_YEDEK_BICIMI,
    HailoHatasi,
    KameraHatasi,
    KameraKaresi,
    KameraMesgulHatasi,
    kamera_acma_hatasi,
    kareyi_yaziciya_ilet,
    lores_rgb_yap,
)
from vision.tespit_ayarlari import COCO_SINIF_SAYISI, ayarlari_yukle, dosya_sha256
from vision.tespit_kaydi import ASAMALAR, ozet_hesapla, ozet_metni, pts_ms
from vision.yolo_nms import NmsBicimHatasi

AYAR_DOSYASI = Path(__file__).resolve().parents[1] / "config" / "tespit" / "pi.yaml"
# Ayar dosyasındaki donusum.kamera_profili (../kamera/pi.yaml) çözülünce bu yol olur.
PI_PROFILI = Path(__file__).resolve().parents[1] / "config" / "kamera" / "pi.yaml"
T0_NS = 5_000_000_000  # ilk karenin SensorTimestamp'i [ns]
KARE_ARALIGI_NS = 33_333_000  # [ns] µs'ye tam bölünür: pts.txt ile birebir karşılaştırılabilir


def nms_ciktisi(kutular=()):
    """80 sınıflı sahte Hailo NMS çıktısı; ``kutular`` sınıf 0'a (insan) yazılır."""
    cikti = [np.zeros((0, 5), dtype=np.float32) for _ in range(COCO_SINIF_SAYISI)]
    cikti[0] = np.asarray(kutular, dtype=np.float32).reshape(-1, 5)
    return cikti


# Lores 640x360 → letterbox üst dolgu 140. Lores kutusu x 160..320, y 90..270 → model girişi
# y 230..410; ana akışta (x3) x 480..960, y 270..810, merkez (720, 540).
INSAN = (230 / 640, 160 / 640, 410 / 640, 320 / 640, 0.9)
ESIK_ALTI = (0.4, 0.4, 0.5, 0.5, 0.3)
# İkinci kişi, eşiğin (0.4) üstünde ama INSAN'dan düşük conf'lu: lores x 400..560, y 60..300 →
# model girişi y 200..440; ana akışta x 1200..1680, y 180..900, merkez (1440, 540).
DUSUK_CONF_KISI = (200 / 640, 400 / 640, 440 / 640, 560 / 640, 0.6)


class SahteKamera:
    """``Kamera`` arayüzüne uyan sahte kamera; ``kare_sayisi`` kareden sonra durma ister.

    Kayıt başlatılmışsa her karede kodlayıcı iş parçacığı gibi sahte bir JPEG'i yazıcıya
    verir (pts: ilk kareye göre göreli µs).
    """

    def __init__(self, durma, olaylar, kare_sayisi=5, kok=None):
        self._durma = durma
        self._olaylar = olaylar
        self._kare_sayisi = kare_sayisi
        self._kok = kok
        self._sayac = 0
        self._yazici = None
        self.kayit_basladi = False
        self.overlay_sayisi = 0
        self.son_katman = None

    @property
    def ana_boyut(self):
        return (1920, 1080)

    def yapilandirma(self):
        return {"main": {"size": (1920, 1080), "format": "YUV420"}, "lores": {"size": (640, 360)}}

    def scaler_crop(self):
        return (0, 0, 4608, 2592)

    def scaler_crop_maximum(self):
        # ScalerCrop ile aynı: tam görüş alanı (görüş alanı kontrolü geçer).
        return (0, 0, 4608, 2592)

    def kare_al(self):
        ts = T0_NS + self._sayac * KARE_ARALIGI_NS
        if self._yazici is not None:
            jpeg = b"\xff\xd8" + f"kare-{self._sayac}".encode() + b"\xff\xd9"
            kareyi_yaziciya_ilet(self._yazici, jpeg, (ts - T0_NS) // 1000)
        self._sayac += 1
        if self._sayac >= self._kare_sayisi:
            self._durma.iste("test")
        return KameraKaresi(lores=np.zeros((360, 640, 3), dtype=np.uint8), sensor_ts_ns=ts)

    def kodlayici_ilk_zaman_us(self):
        return T0_NS // 1000

    def kaydi_baslat(self, yazici):
        self.kayit_basladi = True
        self._yazici = yazici

    def kaydi_durdur(self):
        self._olaylar.append("kodlayici")
        self._yazici = None

    def overlay_ayarla(self, katman):
        assert katman.dtype == np.uint8 and katman.shape == (540, 960, 4)
        self.overlay_sayisi += 1
        self.son_katman = katman

    def onizlemeyi_kapat(self):
        # Ham kayıt dosyaları önizlemeden önce kapanmış olmalı (kayit.log son satırı BITTI).
        if self._kok is not None:
            loglar = list(self._kok.glob("oturum_*/kayit.log"))
            if loglar and loglar[0].read_text().rstrip().endswith("BITTI"):
                self._olaylar.append("dosyalar")
        self._olaylar.append("onizleme")

    def kapat(self):
        self._olaylar.append("kamera")


class SahteModel:
    """``Model`` arayüzüne uyan sahte Hailo modeli; her karede aynı NMS çıktısını verir."""

    def __init__(self, olaylar, cikti):
        self._olaylar = olaylar
        self._cikti = cikti

    def cikar(self, giris):
        assert giris.shape == (640, 640, 3) and giris.dtype == np.uint8
        return self._cikti

    def kapat(self):
        self._olaylar.append("hailo")


def argumanlar(tmp_path, *ek):
    """Repodaki ayar dosyası + tmp_path'teki sahte HEF, JSONL ve kayıt kökü."""
    hef = tmp_path / "sahte.hef"
    hef.write_bytes(b"sahte hef")
    return [
        "--ayar",
        str(AYAR_DOSYASI),
        "--hef",
        str(hef),
        "--sha256",
        hashlib.sha256(b"sahte hef").hexdigest(),
        "--ekran",
        "kapali",
        "--ayarla",
        f"tespit.jsonl_klasoru={tmp_path / 'tespit'}",
        "--ayarla",
        f"kayit.kok={tmp_path / 'kayitlar'}",
        "--ayarla",
        "kayit.en_az_bos_alan_mb=0",
        *ek,
    ]


def calistir_sahteyle(
    tmp_path,
    *ek,
    cikti=None,
    kare_sayisi=5,
    ortam=None,
    kamera_yap=None,
    model_yap=None,
    monotonik_ns=None,
):
    """Programı sahte kamera ve modelle çalıştırır: (çıkış kodu, kamera, kapanış olayları).

    ``kamera_yap(durma, olaylar)`` verilirse sahte kamera, ``model_yap(olaylar)`` verilirse sahte
    model onunla kurulur. ``monotonik_ns`` verilirse ``sensorden_frd_ms``'in saati odur.
    """
    durma = DurmaIstegi()
    olaylar = []
    kameralar = []

    def kamera_ac(ayarlar, pencere):
        if kamera_yap is not None:
            kamera = kamera_yap(durma, olaylar)
        else:
            kamera = SahteKamera(durma, olaylar, kare_sayisi, kok=tmp_path / "kayitlar")
        kamera.pencere = pencere
        kameralar.append(kamera)
        return kamera

    def model_ac(model):
        if model_yap is not None:
            return model_yap(olaylar)
        return SahteModel(olaylar, nms_ciktisi([INSAN, ESIK_ALTI]) if cikti is None else cikti)

    saat = {} if monotonik_ns is None else {"monotonik_ns": monotonik_ns}
    kod = calistir(
        argumanlar(tmp_path, *ek),
        kamera_ac=kamera_ac,
        model_ac=model_ac,
        durma=durma,
        ortam={} if ortam is None else ortam,
        **saat,
    )
    return kod, (kameralar[0] if kameralar else None), olaylar


def jsonl_satirlari(tmp_path):
    (dosya,) = (tmp_path / "tespit").glob("*.jsonl")
    return dosya, [json.loads(satir) for satir in dosya.read_text(encoding="utf-8").splitlines()]


def renkli_piksel_var(katman, renk):
    """RGBA katmanda tam olarak ``renk`` olan bir piksel varsa True."""
    return bool(np.all(katman == np.asarray(renk, dtype=np.uint8), axis=-1).any())


def test_pi_donanim_ve_ana_program_pi_kutuphaneleri_olmadan_import_edilir():
    # Ayrı süreçte: bu test sürecinde başka bir test bu modülleri yüklemiş olabilir.
    kod = (
        "import sys, vision.pi_donanim, vision.insan_tespiti\n"
        "yuklu = {'picamera2', 'libcamera', 'hailo_platform'} & set(sys.modules)\n"
        "assert not yuklu, yuklu\n"
    )
    sonuc = subprocess.run(
        [sys.executable, "-c", kod], capture_output=True, text=True, timeout=60, check=False
    )
    assert sonuc.returncode == 0, sonuc.stderr


def test_pencere_acilirsa_qt_xwayland_secilir_kullanici_degeri_korunur(tmp_path):
    # Pi'de qtwayland5 yok: Qt "wayland" eklentisini seçerse süreç abort eder (Görev 11.8).
    for alt in "abc":
        (tmp_path / alt).mkdir()
    ortam = {"WAYLAND_DISPLAY": "wayland-0"}
    kod, kamera, _ = calistir_sahteyle(tmp_path / "a", "--ekran", "otomatik", ortam=ortam)
    assert kod == 0 and kamera.pencere
    assert ortam["QT_QPA_PLATFORM"] == "xcb" and ortam["DISPLAY"] == ":0"

    ortam = {"WAYLAND_DISPLAY": "wayland-0", "QT_QPA_PLATFORM": "eglfs", "DISPLAY": ":1"}
    calistir_sahteyle(tmp_path / "b", "--ekran", "otomatik", ortam=ortam)
    assert ortam["QT_QPA_PLATFORM"] == "eglfs" and ortam["DISPLAY"] == ":1"

    ortam = {"WAYLAND_DISPLAY": "wayland-0"}
    kod, kamera, _ = calistir_sahteyle(tmp_path / "c", "--ekran", "kapali", ortam=ortam)
    assert kod == 0 and not kamera.pencere
    assert "QT_QPA_PLATFORM" not in ortam and "DISPLAY" not in ortam


def test_kisa_dongu_jsonl_kayit_ve_overlay(tmp_path):
    kod, kamera, _ = calistir_sahteyle(
        tmp_path, "--ekran", "otomatik", ortam={"WAYLAND_DISPLAY": "wayland-0"}
    )

    assert kod == CikisKodu.NORMAL == 0
    assert kamera.pencere and kamera.overlay_sayisi == 5  # overlay_her_n_kare = 1
    dosya, satirlar = jsonl_satirlari(tmp_path)
    (oturum,) = (tmp_path / "kayitlar").iterdir()
    assert dosya.name == f"{oturum.name}.jsonl"

    baslik = satirlar[0]
    assert baslik["tur"] == "baslik" and baslik["bicim_surumu"] == 2
    assert baslik["oturum_klasoru"] == str(oturum)
    assert baslik["kamera"]["scaler_crop"] == [0, 0, 4608, 2592]
    assert baslik["kamera"]["scaler_crop_maximum"] == [0, 0, 4608, 2592]
    assert baslik["ayarlar"]["kayit"]["en_az_bos_alan_mb"] == 0
    # donusum bloğu: çözülmüş profil, sha256'sı, kameranın ana akış boyutu, eğim, seçim kuralı.
    donusum = baslik["donusum"]
    assert donusum["kamera_profili"] == str(PI_PROFILI)
    assert donusum["profil_sha256"] == dosya_sha256(PI_PROFILI)
    assert (donusum["profil_boyutu"], donusum["ana_boyut"]) == ([2304, 1296], [1920, 1080])
    assert donusum["kamera_egimi_der"] == 35.0
    assert donusum["montaj"]["pitch"] == pytest.approx(-np.radians(35.0), abs=1e-12)
    assert donusum["secim_kurali"] == "en_yuksek_conf_gecici"
    kareler = [s for s in satirlar if s["tur"] == "kare"]
    assert [k["kare_no"] for k in kareler] == [1, 2, 3, 4, 5]
    assert kareler[0]["insanlar"] == [
        {"x1": 480.0, "y1": 270.0, "x2": 960.0, "y2": 810.0, "cx": 720.0, "cy": 540.0, "conf": 0.9}
    ]
    assert list(kareler[0]["sureler_ms"]) == [
        "kare_alma",
        "on_isleme",
        "cikarim",
        "son_isleme",
        "donusum",
    ]
    assert all(k["secilen"] is not None and k["secilen"]["sira"] == 0 for k in kareler)
    # Önizlemeye seçilen kişiyle çizilen katman verildi: seçilen kutu sarıdır.
    assert renkli_piksel_var(kamera.son_katman, SECILEN_KUTU_RENGI)
    assert satirlar[-1] == {**satirlar[-1], "tur": "bitis", "sebep": "test", "kare_sayisi": 5}

    # Kayıt olayları ve pts eşleşmesi: (sensor_ts_ns − pts_sifiri_ns) → pts.txt satırı.
    olaylar = [s for s in satirlar if s["tur"] == "kayit"]
    assert [o["olay"] for o in olaylar] == ["basladi", "parca_acildi", "durdu"]
    assert olaylar[0]["pts_sifiri_ns"] == T0_NS
    assert olaylar[2]["sebep"] == "test"
    pts = (oturum / "pts.txt").read_text().splitlines()[1:]
    beklenen = [pts_metni((k["sensor_ts_ns"] - T0_NS) // 1000) for k in kareler]
    assert pts == beklenen
    assert (oturum / "parca_0000.mjpeg").read_bytes().count(b"\xff\xd8") == 5
    log = (oturum / "kayit.log").read_text()
    assert " BASLA 1920x1080@30 " in log and "DURDUR (test)" in log


def test_durma_istegi_kapanis_sirasi_ve_sinyal(tmp_path):
    kod, _, olaylar = calistir_sahteyle(tmp_path)

    assert kod == 0
    assert olaylar == ["kodlayici", "dosyalar", "onizleme", "kamera", "hailo"]
    _, satirlar = jsonl_satirlari(tmp_path)
    assert satirlar[-1]["tur"] == "bitis"

    # SIGTERM/SIGINT işleyicisi yalnızca durma isteğini işaretler; geri alınınca eskisi döner.
    durma = DurmaIstegi()
    eski = signal.getsignal(signal.SIGTERM)
    geri_al = sinyalleri_bagla(durma)
    try:
        signal.raise_signal(signal.SIGTERM)
    finally:
        geri_al()
    assert durma.istendi and durma.sebep == "sinyal (SIGTERM)"
    assert signal.getsignal(signal.SIGTERM) == eski


@pytest.mark.parametrize(
    ("durum", "beklenen"),
    [
        ("hef_yok", CikisKodu.HEF),
        ("ayarla_gecersiz", CikisKodu.AYAR),
        ("ayarla_bicimsiz", CikisKodu.AYAR),
        ("kamera_mesgul", CikisKodu.KAMERA_MESGUL),
        ("hailo_mesgul", CikisKodu.HAILO),
        ("nms_bicimi_bozuk", CikisKodu.CALISMA_HATASI),
        ("ekran_acik_soket_yok", CikisKodu.CALISMA_HATASI),
    ],
)
def test_cikis_kodlari(tmp_path, caplog, durum, beklenen):
    assert [int(k) for k in CikisKodu] == [0, 1, 2, 3, 4, 5]
    olaylar = []
    ek = []
    kamera_ac_hatasi = model_ac_hatasi = None
    cikti = nms_ciktisi()
    if durum == "hef_yok":
        ek = ["--hef", str(tmp_path / "yok.hef")]
    elif durum == "ayarla_gecersiz":
        ek = ["--ayarla", "tespit.esik=2"]
    elif durum == "ayarla_bicimsiz":
        ek = ["--ayarla", "tespit.esik"]
    elif durum == "kamera_mesgul":
        kamera_ac_hatasi = KameraMesgulHatasi("Failed to acquire camera: Device or resource busy")
    elif durum == "hailo_mesgul":
        model_ac_hatasi = HailoHatasi("HAILO_OUT_OF_PHYSICAL_DEVICES", mesgul=True)
    elif durum == "nms_bicimi_bozuk":
        cikti = cikti[:79]
    elif durum == "ekran_acik_soket_yok":
        ek = ["--ekran", "acik"]

    durma = DurmaIstegi()

    def kamera_ac(ayarlar, pencere):
        if kamera_ac_hatasi is not None:
            raise kamera_ac_hatasi
        return SahteKamera(durma, olaylar)

    def model_ac(model):
        if model_ac_hatasi is not None:
            raise model_ac_hatasi
        return SahteModel(olaylar, cikti)

    with caplog.at_level(logging.ERROR):
        kod = calistir(
            [*argumanlar(tmp_path), *ek],
            kamera_ac=kamera_ac,
            model_ac=model_ac,
            durma=durma,
            ortam={},
        )

    assert kod == beklenen
    if durum == "hef_yok":
        assert str(tmp_path / "yok.hef") in caplog.text and "sha256sum" in caplog.text
    if durum == "kamera_mesgul":
        assert "sudo systemctl stop kamera-kayit" in caplog.text
        assert "systemctl --user stop insan-tespiti" in caplog.text
    if durum == "hailo_mesgul":
        # Kamera açılmıştı: Hailo hatasında da kapatılır.
        assert olaylar == ["onizleme", "kamera"]
    if durum == "nms_bicimi_bozuk":
        # Döngüdeki biçim hatası ayar hatası (2) değildir: servis yeniden başlatır (1).
        assert isinstance(NmsBicimHatasi("x"), ValueError)
        _, satirlar = jsonl_satirlari(tmp_path)
        assert satirlar[-1]["tur"] == "bitis" and satirlar[-1]["sebep"].startswith("hata")
        assert olaylar == ["kodlayici", "onizleme", "kamera", "hailo"]


class AcilisKamerasi(SahteKamera):
    """``ana_boyut``, ``scaler_crop`` ya da ``scaler_crop_maximum`` değeri verilen sahte kamera
    (dönüşümün açılış kontrolleri); verilmeyen değerler ``SahteKamera``'daki gibidir."""

    def __init__(self, durma, olaylar, **degerler):
        super().__init__(durma, olaylar)
        self._degerler = degerler

    @property
    def ana_boyut(self):
        return self._degerler.get("ana_boyut", super().ana_boyut)

    def scaler_crop(self):
        return self._degerler.get("scaler_crop", super().scaler_crop())

    def scaler_crop_maximum(self):
        return self._degerler.get("scaler_crop_maximum", super().scaler_crop_maximum())


def oturum_ve_jsonl_yok(tmp_path):
    """``kayitlar/`` altında oturum klasörü, ``tespit/`` altında JSONL yoksa True."""
    oturumlar = list((tmp_path / "kayitlar").glob("oturum_*"))
    jsonl = list((tmp_path / "tespit").glob("*.jsonl"))
    return not oturumlar and not jsonl


PROFIL_HATALARI = {
    "profil_yok": "kamera profili yüklenemedi: dosya yok",
    "bozuk_yaml": "kamera profili yüklenemedi: profil geçersiz",
    "bilinmeyen_anahtar": "kamera.odak bilinmeyen anahtar",
}


@pytest.mark.parametrize(
    "durum",
    [
        *PROFIL_HATALARI,
        "egim=-0.1",
        "egim=90.1",
        "egim=.nan",
        "egim=NaN",
        "egim=otuz",
        "egim=true",
    ],
)
def test_profil_ya_da_egim_hatasi_kamera_acilmadan_cikis_kodu_2_verir(tmp_path, caplog, durum):
    if durum.startswith("egim="):
        # Eğim ayar yüklemesinde (DonusumBolumu) reddedilir: calistir'ın ValueError dalı.
        ayarla = f"donusum.kamera_egimi_der={durum.removeprefix('egim=')}"
        sebep = "donusum.kamera_egimi_der"
        yapilacak = "Ayar dosyasını ya da --ayarla/kısa bayrakları düzeltin"
    else:
        profil = tmp_path / f"{durum}.yaml"
        sebep = PROFIL_HATALARI[durum]
        if durum == "bozuk_yaml":
            profil.write_text("kamera: [\n", encoding="utf-8")
        elif durum == "bilinmeyen_anahtar":
            veri = yaml.safe_load(PI_PROFILI.read_text(encoding="utf-8"))
            veri["kamera"]["odak"] = 1.0
            profil.write_text(yaml.safe_dump(veri, allow_unicode=True), encoding="utf-8")
        ayarla = f"donusum.kamera_profili={profil}"
        yapilacak = f"çözülmüş yol: {profil}"

    with caplog.at_level(logging.ERROR):
        kod, kamera, olaylar = calistir_sahteyle(tmp_path, "--ayarla", ayarla)

    assert kod == CikisKodu.AYAR == 2
    assert kamera is None and olaylar == []  # kamera açılmadı, kapatılacak kaynak yok
    assert sebep in caplog.text and yapilacak in caplog.text
    if not durum.startswith("egim="):
        assert "Ne yapılmalı:" in caplog.text
    assert not (tmp_path / "kayitlar").exists() and not (tmp_path / "tespit").exists()


@pytest.mark.parametrize(
    ("degerler", "sebep"),
    [
        ({"ana_boyut": (1920, 1088)}, "profil 2304x1296 (" + str(PI_PROFILI) + "), kameradan"),
        (
            {"scaler_crop": (576, 324, 3456, 1944)},
            "ScalerCrop (576, 324, 3456, 1944) ile ScalerCropMaximum (0, 0, 4608, 2592) farklı",
        ),
    ],
    ids=["en_boy_uyumsuz", "gorus_alani_kirpik"],
)
def test_olcek_ya_da_gorus_alani_hatasi_hailo_kayit_ve_jsonl_acilmadan_cikis_kodu_2_verir(
    tmp_path, caplog, degerler, sebep
):
    # Ayardaki ana akış 1920x1080'dir; ölçek kameranın gerçek ana_boyut'uyla yapılmalı.
    acilan_modeller = []

    def model_yap(olaylar):
        model = SahteModel(olaylar, nms_ciktisi())
        acilan_modeller.append(model)
        return model

    with caplog.at_level(logging.ERROR):
        kod, kamera, olaylar = calistir_sahteyle(
            tmp_path,
            kamera_yap=lambda durma, olaylar: AcilisKamerasi(durma, olaylar, **degerler),
            model_yap=model_yap,
        )

    # DonusumAyarHatasi Exception'dır: genel dala (1) düşmeden 2'ye eşlenmeli.
    assert kod == CikisKodu.AYAR == 2
    assert kamera is not None and kamera._sayac == 0  # kamera açıldı, kare alınmadı
    assert acilan_modeller == []  # Hailo açılmadı
    assert olaylar == ["onizleme", "kamera"]  # yalnızca açılan kaynaklar, sırayla
    assert oturum_ve_jsonl_yok(tmp_path)
    assert sebep in caplog.text and "Ne yapılmalı:" in caplog.text
    assert "çalışma hatası" not in caplog.text


def test_hef_ve_profil_yoksa_once_profil_denetlenir_cikis_kodu_2_verir(tmp_path, caplog):
    hef = tmp_path / "yok.hef"
    profil = tmp_path / "yok.yaml"

    with caplog.at_level(logging.ERROR):
        kod, kamera, _ = calistir_sahteyle(
            tmp_path, "--hef", str(hef), "--ayarla", f"donusum.kamera_profili={profil}"
        )

    assert kod == CikisKodu.AYAR != CikisKodu.HEF
    assert kamera is None
    assert f"çözülmüş yol: {profil}" in caplog.text
    # HEF kontrolüne gelinmedi: HEF mesajı (yol ve sha256sum önerisi) yazılmadı.
    assert str(hef) not in caplog.text and "sha256sum" not in caplog.text


@pytest.mark.parametrize("okunamayan", ["scaler_crop", "scaler_crop_maximum"])
def test_gorus_alani_degeri_okunamazsa_uyari_yazilir_program_surer(tmp_path, caplog, okunamayan):
    with caplog.at_level(logging.WARNING):
        kod, _, olaylar = calistir_sahteyle(
            tmp_path,
            kamera_yap=lambda durma, olaylar: AcilisKamerasi(durma, olaylar, **{okunamayan: None}),
        )

    assert kod == CikisKodu.NORMAL == 0
    uyarilar = [
        kayit.getMessage()
        for kayit in caplog.records
        if kayit.name == "vision.tespit_donusumu" and kayit.levelno == logging.WARNING
    ]
    assert len(uyarilar) == 1 and "görüş alanı kontrolü yapılamadı" in uyarilar[0]
    _, satirlar = jsonl_satirlari(tmp_path)
    assert sum(s["tur"] == "kare" for s in satirlar) == 5 and satirlar[-1]["tur"] == "bitis"
    assert olaylar[-1] == "hailo"


@pytest.mark.parametrize(
    ("ek", "egim", "pitch"),
    [
        ((), "35", "-0.610865"),
        (("--ayarla", "donusum.kamera_egimi_der=40"), "40", "-0.698132"),
    ],
    ids=["ayar_dosyasi_35", "ayarla_40"],
)
def test_acilis_logu_profili_olcegi_montaji_ve_bayraklari_info_duzeyinde_yazar(
    tmp_path, caplog, ek, egim, pitch
):
    with caplog.at_level(logging.INFO):
        kod, _, _ = calistir_sahteyle(tmp_path, *ek)

    assert kod == CikisKodu.NORMAL
    (acilis,) = [
        kayit
        for kayit in caplog.records
        if kayit.name == "vision.insan_tespiti" and "dönüşüm (m10) hazır" in kayit.getMessage()
    ]
    assert acilis.levelno == logging.INFO
    metin = acilis.getMessage()
    for parca in (
        f"kamera profili {PI_PROFILI} (sha256 {dosya_sha256(PI_PROFILI)})",
        "profil 2304x1296 → ana akış 1920x1080",
        "s_x 0.833333",
        "s_y 0.833333",
        "fx 1478.271",
        "fy 1478.271",
        "cx 959.917",
        "cy 539.917",
        f"eğim {egim}° aşağı → pitch {pitch} rad",
        "profilin pitch'i -0.610865 rad geçersiz kılındı",
        "roll 0.000000 rad",
        "yaw 0.000000 rad",
        "öteleme (0.151, 0, 0.035) m",
        "ic_yer_tutucu true",
        "montaj_yer_tutucu true",
        "seçim kuralı en_yuksek_conf_gecici",
    ):
        assert parca in metin, parca
    # Yer tutucu profil reddedilmez: yalnızca m10'un uyarısı yazılır.
    assert any(
        kayit.name == "vision.kamera_modeli"
        and kayit.levelno == logging.WARNING
        and "yer tutucu" in kayit.getMessage()
        for kayit in caplog.records
    )
    assert not [kayit for kayit in caplog.records if kayit.levelno >= logging.ERROR]


def test_ayarla_ile_goreli_profil_yolu_ayar_klasorune_gore_cozulur_basla_satirina_yazilir(
    tmp_path, monkeypatch
):
    # Program repo kökünden değil başka bir klasörden çalıştırılır: çalışma klasörüne göre
    # çözülseydi tmp_path'in üstündeki kamera/sitl.yaml aranırdı (yok, kod 2).
    sitl_profili = PI_PROFILI.with_name("sitl.yaml")
    monkeypatch.chdir(tmp_path)

    kod, _, _ = calistir_sahteyle(
        tmp_path, "--ayarla", "donusum.kamera_profili=../kamera/sitl.yaml"
    )

    assert kod == CikisKodu.NORMAL
    _, satirlar = jsonl_satirlari(tmp_path)
    baslik = satirlar[0]
    # Yüklenen profil ayar klasörüne (config/tespit/) göre çözülen dosyadır.
    assert baslik["donusum"]["kamera_profili"] == str(sitl_profili)
    assert baslik["donusum"]["profil_sha256"] == dosya_sha256(sitl_profili)
    assert baslik["ayarlar"]["donusum"]["kamera_profili"] == str(sitl_profili)
    # kayit.log BASLA satırındaki etkin ayarlar da çözülmüş yolu yazar.
    (oturum,) = (tmp_path / "kayitlar").iterdir()
    (basla,) = [s for s in (oturum / "kayit.log").read_text().splitlines() if " BASLA " in s]
    etkin_ayarlar = json.loads(basla.split(" ayarlar=", 1)[1])
    assert etkin_ayarlar["donusum"]["kamera_profili"] == str(sitl_profili)


def bagimsiz_secilen(cx, cy, egim_der=35.0):
    """Seçilen kişinin JSONL değeri, ``tespit_donusumu``'ndan bağımsız m10 zinciriyle: profil →
    eğim → 1920x1080 ölçeği → (cx − 0.5, cy − 0.5) → doğrultu → açılar; govde 6, açılar 3
    ondalık."""
    model = kamera_modeli_yukle(PI_PROFILI)
    model = replace(model, montaj=montaj_egimini_ayarla(model.montaj, egim_der))
    model = replace(model, ic=ic_parametreleri_olcekle(model.ic, 1920, 1080))
    govde = pikselden_govde_dogrultusu(model, cx - 0.5, cy - 0.5)
    azimut, yukselis = govde_acilari_der(govde)
    return {
        "sira": 0,
        "govde": [round(float(eksen), 6) + 0.0 for eksen in govde],
        "aci_der": {"azimut": round(azimut, 3) + 0.0, "yukselis": round(yukselis, 3) + 0.0},
    }


def test_en_yuksek_confli_kisi_secilir_secilen_m10_ile_bagimsiz_hesaplanana_esittir(tmp_path):
    # NMS çıktısında düşük conf'lu kişi önce verilir; seçilen yine en yüksek conf'lu kişidir.
    kod, _, _ = calistir_sahteyle(tmp_path, cikti=nms_ciktisi([DUSUK_CONF_KISI, INSAN]))

    assert kod == CikisKodu.NORMAL
    _, satirlar = jsonl_satirlari(tmp_path)
    kareler = [s for s in satirlar if s["tur"] == "kare"]
    beklenen = bagimsiz_secilen(720.0, 540.0)
    digeri = bagimsiz_secilen(1440.0, 540.0)
    assert beklenen["aci_der"]["azimut"] < 0 < digeri["aci_der"]["azimut"]  # sol / sağ kişi
    assert len(kareler) == 5
    for kare in kareler:
        assert [(k["cx"], k["conf"]) for k in kare["insanlar"]] == [(720.0, 0.9), (1440.0, 0.6)]
        assert kare["secilen"] == beklenen
        assert list(kare["sureler_ms"]) == list(ASAMALAR) and "donusum" in ASAMALAR
        # tespit_frd letterbox başından, donusum ana akışa dönüşümün bitişinden FRD'ye kadardır.
        sureler = kare["sureler_ms"]
        assert kare["tespit_frd_ms"] >= sureler["donusum"] >= 0.0
        # tespit_frd = letterbox + çıkarım + NMS/ana akış + dönüşüm (kare alma hariç); beş değer
        # ayrı ayrı 3 ondalığa yuvarlandığı için fark en çok 5 x 0.0005 ms'dir.
        aradakiler = ("on_isleme", "cikarim", "son_isleme", "donusum")
        assert kare["tespit_frd_ms"] == pytest.approx(
            sum(sureler[asama] for asama in aradakiler), abs=2.5e-3 + 1e-9
        )
        assert kare["sensorden_frd_ms"] is not None


# Ana akışta merkezi (960, 540) olan kişi: lores x 240..400, y 100..260 → model girişi
# y 240..400; ana akışta x 720..1200, y 300..780. m10 pikseli (959.5, 539.5), ölçeklenmiş
# principal point'in (959.917, 539.917) 0.417 piksel sol üstüdür.
MERKEZDEKI_KISI = (240 / 640, 240 / 640, 400 / 640, 400 / 640, 0.9)


@pytest.mark.parametrize("egim", [0.0, 45.0])
def test_ayarla_ile_verilen_egim_dongude_merkezdeki_kisinin_dogrultusunu_belirler(tmp_path, egim):
    # Pi'deki bilinen açı testinin (eğim 0, kamera yatay) laptoptaki karşılığı.
    kod, _, _ = calistir_sahteyle(
        tmp_path,
        "--ayarla",
        f"donusum.kamera_egimi_der={egim:g}",
        cikti=nms_ciktisi([MERKEZDEKI_KISI]),
    )

    assert kod == CikisKodu.NORMAL
    _, satirlar = jsonl_satirlari(tmp_path)
    donusum = satirlar[0]["donusum"]
    assert donusum["kamera_egimi_der"] == egim
    assert donusum["montaj"]["pitch"] == pytest.approx(-np.radians(egim), abs=1e-12)
    kareler = [s for s in satirlar if s["tur"] == "kare"]
    assert len(kareler) == 5
    beklenen = bagimsiz_secilen(960.0, 540.0, egim_der=egim)
    egim_rad = float(np.radians(egim))
    for kare in kareler:
        assert [(k["cx"], k["cy"]) for k in kare["insanlar"]] == [(960.0, 540.0)]
        secilen = kare["secilen"]
        assert secilen == beklenen
        # Optik eksen eğim kadar aşağı bakar: doğrultu (cos e, 0, sin e), azimut ≈ 0, yükseliş
        # ≈ −e. Fark, kutu merkezinin principal point'ten 0.417 piksel kaymasıdır
        # (0.417 / 1478.271 rad ≈ 0.016°); eğik montajda azimut farkı 1 / cos(e) kat büyür
        # (45°'de ≈ 0.023°).
        assert secilen["govde"] == pytest.approx(
            [np.cos(egim_rad), 0.0, np.sin(egim_rad)], abs=1e-3
        )
        assert secilen["aci_der"]["azimut"] == pytest.approx(0.0, abs=0.03)
        assert secilen["aci_der"]["yukselis"] == pytest.approx(-egim, abs=0.02)


class SirayliModel(SahteModel):
    """Her çağrıda sıradaki NMS çıktısını veren sahte model (kişili ve kişisiz kareler)."""

    def __init__(self, olaylar, ciktilar):
        super().__init__(olaylar, None)
        self._ciktilar = ciktilar
        self._cagri = 0

    def cikar(self, giris):
        assert giris.shape == (640, 640, 3) and giris.dtype == np.uint8
        cikti = self._ciktilar[self._cagri % len(self._ciktilar)]
        self._cagri += 1
        return cikti


def ozet_olcumlerini_kaydet(monkeypatch):
    """Döngünün saniyelik özete verdiği ``KareOlcumu``'ları bir listeye de yazar.

    Kısa testte döngü 1 s sürmediği için özet satırı oluşmaz; sayaçlar ve medyanlar bu
    ölçümlerden ``ozet_hesapla`` ile denetlenir.
    """
    olcumler = []

    class KaydedenOzet(insan_tespiti.SaniyelikOzet):
        def ekle(self, olcum):
            olcumler.append(olcum)
            super().ekle(olcum)

    monkeypatch.setattr(insan_tespiti, "SaniyelikOzet", KaydedenOzet)
    return olcumler


def tum_pencerenin_ozeti(olcumler):
    return ozet_hesapla(olcumler, simdi_s=olcumler[-1].zaman_s, pencere_s=60.0)


# Sahte monotonik saatin, son alınan karenin SensorTimestamp'inden farkı [ns]. µs'nin katıdır:
# ms değeri 3 ondalıkta tamdır. Kişisiz karelerde (2 ve 4) FRD yoktur, değer yazılmaz.
SAAT_FARKLARI_NS = (41_250_000, 7_000_000, -2_500_000, 9_000_000, -1_000_000)


def test_sensorden_frd_sahte_saatle_birebir_negatif_deger_yazilir_tek_uyari_dongu_surer(
    tmp_path, caplog, monkeypatch
):
    olcumler = ozet_olcumlerini_kaydet(monkeypatch)
    kameralar = []

    def kamera_yap(durma, olaylar):
        kameralar.append(SahteKamera(durma, olaylar, kare_sayisi=5))
        return kameralar[0]

    def sahte_monotonik_ns():
        i = kameralar[0]._sayac - 1  # son alınan karenin indeksi
        return T0_NS + i * KARE_ARALIGI_NS + SAAT_FARKLARI_NS[i]

    with caplog.at_level(logging.WARNING):
        kod, _, _ = calistir_sahteyle(
            tmp_path,
            kamera_yap=kamera_yap,
            model_yap=lambda olaylar: SirayliModel(olaylar, [nms_ciktisi([INSAN]), nms_ciktisi()]),
            monotonik_ns=sahte_monotonik_ns,
        )

    assert kod == CikisKodu.NORMAL
    _, satirlar = jsonl_satirlari(tmp_path)
    kareler = [s for s in satirlar if s["tur"] == "kare"]
    # (saat − sensor_ts_ns) / 1e6, birebir; negatif değer reddedilmez, döngü durmaz.
    assert [k["sensorden_frd_ms"] for k in kareler] == [41.25, None, -2.5, None, -1.0]
    assert [k["secilen"] is not None for k in kareler] == [True, False, True, False, True]
    assert [k["tespit_frd_ms"] is not None for k in kareler] == [True, False, True, False, True]
    assert satirlar[-1] == {**satirlar[-1], "tur": "bitis", "sebep": "test", "kare_sayisi": 5}
    uyarilar = [
        kayit.getMessage()
        for kayit in caplog.records
        if kayit.name == "vision.insan_tespiti" and kayit.levelno == logging.WARNING
    ]
    assert len(uyarilar) == 1  # iki negatif değerden yalnızca ilki
    assert "-2.500 ms" in uyarilar[0] and "varsayım" in uyarilar[0]

    # Özet: FRD gecikmeleri yalnızca FRD'li karelerin ölçümünde; medyan o üç kareden.
    assert [o.frd_uretildi for o in olcumler] == [True, False, True, False, True]
    assert [("sensorden_frd" in o.sureler_ms) for o in olcumler] == [True, False, True, False, True]
    assert not any(o.donusum_hatasi for o in olcumler)
    ozet = tum_pencerenin_ozeti(olcumler)
    assert (ozet.kare_sayisi, ozet.frd_sayisi, ozet.donusum_hata_sayisi) == (5, 3, 0)
    assert ozet.gecikmeler_ms["sensorden_frd"].medyan == -1.0  # [41.25, -2.5, -1.0]
    assert "frd=3 donusum_hata=0" in ozet_metni(ozet)


# Güçlü distorsiyonlu None test profili (gerekçe: test_tespit_donusumu.py, GUCLU_DISTORSIYON):
# k1 = −10'da INSAN kutusunun merkezine (720, 540) hiçbir nokta yansımaz, dönüşüm None verir.
GUCLU_DISTORSIYON = [-10.0, 0.0, 0.0, 0.0]


def guclu_distorsiyonlu_profil(klasor):
    """Repodaki Pi profilinin yalnızca distorsiyonu değişmiş kopyasını yazar."""
    veri = yaml.safe_load(PI_PROFILI.read_text(encoding="utf-8"))
    veri["kamera"]["distorsiyon"] = GUCLU_DISTORSIYON
    yol = klasor / "guclu_distorsiyon.yaml"
    yol.write_text(yaml.safe_dump(veri, allow_unicode=True), encoding="utf-8")
    return yol


@pytest.mark.parametrize("durum", ["kisi_yok", "cozum_yok", "gecersiz_girdi"])
def test_kisi_yoksa_ya_da_donusum_sonuc_vermezse_secilen_ve_frd_sureleri_null_dongu_surer(
    tmp_path, caplog, monkeypatch, durum
):
    olcumler = ozet_olcumlerini_kaydet(monkeypatch)
    ek = ["--ekran", "otomatik"]
    cikti = None
    if durum == "kisi_yok":
        cikti = nms_ciktisi([ESIK_ALTI])
    elif durum == "cozum_yok":
        ek += ["--ayarla", f"donusum.kamera_profili={guclu_distorsiyonlu_profil(tmp_path)}"]
    else:

        def gecersiz_girdi(model, u, v, *argumanlar, **anahtarlar):
            raise ValueError("piksel geçerli aralığın dışında (test)")

        monkeypatch.setattr(tespit_donusumu, "pikselden_govde_dogrultusu", gecersiz_girdi)

    with caplog.at_level(logging.WARNING):
        kod, kamera, _ = calistir_sahteyle(
            tmp_path, *ek, cikti=cikti, ortam={"WAYLAND_DISPLAY": "wayland-0"}
        )

    assert kod == CikisKodu.NORMAL == 0
    _, satirlar = jsonl_satirlari(tmp_path)
    kareler = [s for s in satirlar if s["tur"] == "kare"]
    assert len(kareler) == 5 and satirlar[-1]["tur"] == "bitis"
    kisi_var = durum != "kisi_yok"
    for kare in kareler:
        assert (kare["secilen"], kare["tespit_frd_ms"], kare["sensorden_frd_ms"]) == (None,) * 3
        # "Kişi yok" ile "dönüşüm sonuç vermedi" insanlar'ın boşluğundan ayırt edilir.
        assert bool(kare["insanlar"]) == kisi_var
        assert list(kare["sureler_ms"]) == list(ASAMALAR)  # donusum her karede ölçülür
    uyarilar = [
        kayit.getMessage()
        for kayit in caplog.records
        if kayit.name == "vision.tespit_donusumu" and kayit.levelno == logging.WARNING
    ]
    if kisi_var:
        assert len(uyarilar) == 1 and f"dönüşüm sonuç vermedi ({durum})" in uyarilar[0]
    else:
        assert uyarilar == []

    # Özet: FRD yok, hatalı kareler sayıldı; FRD gecikmesi ölçüme konmadı.
    hata_sayisi = 5 if kisi_var else 0
    assert not any(o.frd_uretildi for o in olcumler)
    assert sum(o.donusum_hatasi for o in olcumler) == hata_sayisi
    ozet = tum_pencerenin_ozeti(olcumler)
    assert (ozet.frd_sayisi, ozet.donusum_hata_sayisi) == (0, hata_sayisi)
    assert "tespit_frd" not in ozet.gecikmeler_ms and "sensorden_frd" not in ozet.gecikmeler_ms
    assert "donusum" in ozet.gecikmeler_ms
    assert f"frd=0 donusum_hata={hata_sayisi}" in ozet_metni(ozet)

    # Önizleme: seçilen yok → sarı yok; kutular yeşil çizilir.
    assert kamera.overlay_sayisi == 5
    assert not renkli_piksel_var(kamera.son_katman, SECILEN_KUTU_RENGI)
    assert renkli_piksel_var(kamera.son_katman, KUTU_RENGI) == kisi_var


def test_kayit_kapaliyken_kayit_dosyasi_olusmaz_tespit_surer(tmp_path):
    kod, kamera, _ = calistir_sahteyle(tmp_path, "--kayitsiz")

    assert kod == 0
    assert not kamera.kayit_basladi
    assert not (tmp_path / "kayitlar").exists()
    dosya, satirlar = jsonl_satirlari(tmp_path)
    assert dosya.name.startswith("oturum_0001_") and dosya.name.endswith("_kayitsiz.jsonl")
    assert satirlar[0]["oturum_klasoru"] is None
    assert [s["tur"] for s in satirlar] == ["baslik"] + ["kare"] * 5 + ["bitis"]


def test_baslangicta_disk_azsa_kayit_baslamaz_jsonl_durdu_olayiyla_surer(tmp_path):
    kod, kamera, _ = calistir_sahteyle(tmp_path, "--ayarla", "kayit.en_az_bos_alan_mb=999999999")

    assert kod == 0
    assert not kamera.kayit_basladi
    (oturum,) = (tmp_path / "kayitlar").iterdir()
    assert [p.name for p in oturum.iterdir()] == ["kayit.log"]
    _, satirlar = jsonl_satirlari(tmp_path)
    assert satirlar[0]["oturum_klasoru"] == str(oturum)
    olaylar = [s for s in satirlar if s["tur"] == "kayit"]
    assert [o["olay"] for o in olaylar] == ["durdu"]  # "basladi" yok: kayıt hiç başlamadı
    assert olaylar[0]["sebep"].startswith("yetersiz disk alanı")
    assert sum(s["tur"] == "kare" for s in satirlar) == 5


def test_pi_donanim_yardimcilari_hata_esleme_kanal_ve_kodlayici_baglantisi(tmp_path, caplog):
    # Kamera meşgul sezgisi istisna zincirine bakar (picamera2 asıl hatayı sarar).
    try:
        try:
            raise RuntimeError("Failed to acquire camera: Device or resource busy")
        except RuntimeError as ic:
            raise RuntimeError("Camera __init__ sequence did not complete.") from ic
    except RuntimeError as hata:
        assert isinstance(kamera_acma_hatasi(hata), KameraMesgulHatasi)
    assert type(kamera_acma_hatasi(IndexError("list index out of range"))) is KameraHatasi

    # Lores: seçili biçim (bellekte RGB) aynen, YUV420 yedeği cvtColor ile RGB'ye çevrilir.
    kirmizi = np.zeros((360, 640, 3), dtype=np.uint8)
    kirmizi[..., 0] = 255
    assert np.array_equal(lores_rgb_yap(kirmizi, LORES_BICIMI, (640, 360)), kirmizi)
    yuv = cv2.cvtColor(kirmizi, cv2.COLOR_RGB2YUV_I420)
    rgb = lores_rgb_yap(yuv, LORES_YEDEK_BICIMI, (640, 360))
    assert rgb.shape == (360, 640, 3) and rgb[180, 320, 0] > 200 and rgb[180, 320, 2] < 50

    # pts sıfırı okunamazsa kodlayıcı iş parçacığına istisna geçmez: loglanır, kayıt durur.
    def bozuk_sifir():
        raise TypeError("firsttimestamp None")

    yazici = ParcaliMjpegYazici(tmp_path, parca_suresi_s=60, pts_sifiri_ns_oku=bozuk_sifir)
    with caplog.at_level(logging.ERROR):
        kareyi_yaziciya_ilet(yazici, b"\xff\xd8x\xff\xd9", 0)
        kareyi_yaziciya_ilet(yazici, b"\xff\xd8y\xff\xd9", 33_333)
    assert yazici.durdu and "firsttimestamp None" in yazici.durma_sebebi
    assert "ham kayıt" in caplog.text and caplog.text.count("Traceback") == 1


# Gerçekçi sensör zamanları: libcamera SensorTimestamp'i 1000'in katı değildir.
T0_GERCEKCI_NS = 7_123_456_789  # [ns]
SENSOR_KARE_ARALIGI_NS = 33_333_333  # [ns] 30 FPS


def sensor_jpeg(sensor_ts_ns):
    """Karenin sensör zamanını taşıyan sahte JPEG; parça dosyasında kare bununla tanınır."""
    return b"\xff\xd8" + f"ts-{sensor_ts_ns}".encode() + b"\xff\xd9"


def jpeg_kareleri(veri):
    """Parça dosyasını kareler listesine böler (sahte JPEG'lerde 0xFF yalnızca işaretlerde)."""
    return [b"\xff\xd8" + parca for parca in veri.split(b"\xff\xd8")[1:]]


class KayitliKamera(SahteKamera):
    """Kodlayıcıya her sensör karesini, tespite her ``atlama``'ncı kareyi veren sahte kamera.

    Kodlayıcı picamera2 ``Encoder._timestamp`` gibi çalışır: zaman ``int(SensorTimestamp /
    1000)`` µs'dir, ilk kayıt karesinin zamanı ``firsttimestamp`` olur ve kareye ondan farkı
    verilir. Tespit kare atlar, kayıt atlamaz (spec madde 4). ``her_kare(no)`` her tespit
    karesinden sonra çağrılır (test durumu değiştirebilsin diye).
    """

    def __init__(self, durma, olaylar, kare_sayisi, *, atlama=2, her_kare=None):
        super().__init__(durma, olaylar, kare_sayisi)
        self._atlama = atlama
        self._her_kare = her_kare
        self._sensor_no = 0
        self._ilk_us = None

    def _sensor_karesi(self):
        no = self._sensor_no
        self._sensor_no += 1
        # Kare aralığında birkaç yüz ns titreşim: ns kısmı 000..999 arasında dolaşır.
        ts = T0_GERCEKCI_NS + no * SENSOR_KARE_ARALIGI_NS + (no * 389) % 1000
        if self._yazici is not None:
            zaman_us = int(ts / 1000)
            if self._ilk_us is None:
                self._ilk_us = zaman_us
            kareyi_yaziciya_ilet(self._yazici, sensor_jpeg(ts), zaman_us - self._ilk_us)
        return ts

    def kodlayici_ilk_zaman_us(self):
        return self._ilk_us

    def kare_al(self):
        for _ in range(self._atlama):
            ts = self._sensor_karesi()
        self._sayac += 1
        if self._her_kare is not None:
            self._her_kare(self._sayac)
        if self._sayac >= self._kare_sayisi:
            self._durma.iste("test")
        return KameraKaresi(lores=np.zeros((360, 640, 3), dtype=np.uint8), sensor_ts_ns=ts)


def test_jsonl_karesi_pts_txt_satiri_ve_parca_icindeki_kareyle_birebir_eslesir(tmp_path):
    # Tespit her 2. sensör karesini işler; kayıt hepsini yazar. Parça süresi 0.1 s.
    kod, _, _ = calistir_sahteyle(
        tmp_path,
        "--ayarla",
        "kayit.parca_suresi_s=0.1",
        kamera_yap=lambda durma, olaylar: KayitliKamera(durma, olaylar, kare_sayisi=12),
    )

    assert kod == 0
    _, satirlar = jsonl_satirlari(tmp_path)
    (oturum,) = (tmp_path / "kayitlar").iterdir()
    kareler = [s for s in satirlar if s["tur"] == "kare"]
    olaylar = [s for s in satirlar if s["tur"] == "kayit"]
    (sifir_ns,) = [o["pts_sifiri_ns"] for o in olaylar if o["olay"] == "basladi"]
    parcalar = [o for o in olaylar if o["olay"] == "parca_acildi"]
    pts = (oturum / "pts.txt").read_text(encoding="ascii").splitlines()[1:]
    assert (len(kareler), len(pts), len(parcalar)) == (12, 24, 6)
    parca_kareleri = {
        p["dosya"]: jpeg_kareleri((oturum / p["dosya"]).read_bytes()) for p in parcalar
    }
    assert sum(len(k) for k in parca_kareleri.values()) == len(pts)

    for kare in kareler:
        # JSONL'deki iki değerden pts: pts.txt'de tam bir satır, birebir.
        kare_pts = pts_ms(kare["sensor_ts_ns"], sifir_ns)
        metin = pts_metni(kare_pts_us(kare["sensor_ts_ns"], sifir_ns))
        assert f"{kare_pts:.3f}" == metin
        assert pts.count(metin) == 1, (kare["kare_no"], kare_pts)
        # Parça olaylarından: hangi dosya ve parçanın kaçıncı karesi.
        parca = [p for p in parcalar if p["ilk_kare_pts_ms"] <= kare_pts][-1]
        sira = sum(parca["ilk_kare_pts_ms"] <= float(satir) < kare_pts for satir in pts)
        assert parca_kareleri[parca["dosya"]][sira] == sensor_jpeg(kare["sensor_ts_ns"])


def test_kayit_disk_nedeniyle_durunca_tespit_ve_jsonl_surer(tmp_path, monkeypatch):
    # Ham kaydın saati ve boş alanı sahte: 4. tespit karesinden sonra disk eşiğin altına iner
    # ve disk kontrol aralığı (5 s) dolar.
    saat = [0.0]
    disk = {"bos_mb": 10_000}
    gercek_ham_kayit = insan_tespiti.HamKayit

    def ham_kayit_ac(*args, **kwargs):
        return gercek_ham_kayit(
            *args,
            saat=lambda: saat[0],
            bos_alan_mb=lambda kok: disk["bos_mb"],
            sistem_durumu=lambda: SistemDurumu(sicaklik="yok", throttled="yok"),
            **kwargs,
        )

    def her_kare(no):
        if no == 4:
            disk["bos_mb"] = 100
            saat[0] += 5.0

    monkeypatch.setattr(insan_tespiti, "HamKayit", ham_kayit_ac)
    kod, _, kapanis = calistir_sahteyle(
        tmp_path,
        "--ayarla",
        "kayit.en_az_bos_alan_mb=500",
        kamera_yap=lambda durma, olaylar: KayitliKamera(
            durma, olaylar, kare_sayisi=10, her_kare=her_kare
        ),
    )

    assert kod == 0
    assert kapanis.count("kodlayici") == 1  # disk durmasında; kapanışta ikinci kez değil
    _, satirlar = jsonl_satirlari(tmp_path)
    turler = [(s["tur"], s.get("olay")) for s in satirlar]
    assert turler.count(("kayit", "durdu")) == 1
    durdu = turler.index(("kayit", "durdu"))
    assert satirlar[durdu]["sebep"] == "disk doluyor: 100 MB"
    assert turler[:durdu].count(("kare", None)) == 4
    assert turler[durdu:].count(("kare", None)) == 6  # kayıt durdu, tespit ve JSONL sürdü
    assert satirlar[-1] == {**satirlar[-1], "tur": "bitis", "sebep": "test", "kare_sayisi": 10}

    (oturum,) = (tmp_path / "kayitlar").iterdir()
    pts = (oturum / "pts.txt").read_text(encoding="ascii").splitlines()[1:]
    assert len(pts) == 8  # 4 tespit karesi x 2 sensör karesi; sonra kodlayıcı durdu
    log = (oturum / "kayit.log").read_text(encoding="utf-8").splitlines()
    assert [satir.split(" ", 2)[2] for satir in log if " DURDUR " in satir] == [
        "DURDUR (disk doluyor: 100 MB)"
    ]
    assert log[-1].endswith(" BITTI")


PI_AYARLARI = Path(__file__).resolve().parents[1] / "config" / "tespit" / "pi.yaml"


class SahteTransform:
    """libcamera ``Transform`` yerine: yalnızca ``hflip`` ve ``vflip`` tutar."""

    def __init__(self, hflip=0, vflip=0):
        self.hflip, self.vflip = hflip, vflip


def sahte_libcamera_yukle(monkeypatch):
    """libcamera laptopta yok: ``_kamera_yapilandirmasi``'nın kullandığı iki ad sahte modülle
    verilir."""
    sahte = types.ModuleType("libcamera")
    sahte.Transform = SahteTransform
    sahte.controls = types.SimpleNamespace(AfModeEnum=types.SimpleNamespace(Manual="manuel"))
    monkeypatch.setitem(sys.modules, "libcamera", sahte)


def test_dondur_180_kamera_yapilandirmasina_transform_olarak_gecer(monkeypatch):
    sahte_libcamera_yukle(monkeypatch)

    class SahtePicam:
        def create_video_configuration(self, **secenekler):
            return secenekler

    for dondur, beklenen in ((False, (0, 0)), (True, (1, 1))):
        ayarlar = ayarlari_yukle(PI_AYARLARI, [("kamera.dondur_180", str(dondur).lower())])
        yapilandirma = pi_donanim._kamera_yapilandirmasi(SahtePicam(), ayarlar, "BGR888")
        donusum = yapilandirma["transform"]
        assert (donusum.hflip, donusum.vflip) == beklenen


# m00 Pi ölçümü (pi-dogrulama.md 11.6): ScalerCrop = ScalerCropMaximum = (16, 24, 4608, 2592).
TAM_ALAN = (16, 24, 4608, 2592)
# picamera2 camera_controls["ScalerCrop"] = (min, max, varsayılan). Üç değer bilerek farklı:
# yedek kaynağın max'ı (ne min ne varsayılan) aldığı sonuçtan görülür.
KONTROL_EN_BUYUK = (0, 0, 4608, 2592)
KONTROL_UCLUSU = ((0, 0, 64, 64), KONTROL_EN_BUYUK, TAM_ALAN)


def _deger_ya_da_hata(deger):
    if isinstance(deger, Exception):
        raise deger
    return deger


class SahteOzellikliPicam:
    """``scaler_crop_maximum_oku``'nun okuduğu iki picamera2 sözlüğünü veren sahte kamera.

    Sözlük yerine istisna verilirse ilgili özellik onu yükseltir (ör. kapanmış kamera).
    """

    def __init__(self, ozellikler, kontroller):
        self._ozellikler = ozellikler
        self._kontroller = kontroller

    @property
    def camera_properties(self):
        return _deger_ya_da_hata(self._ozellikler)

    @property
    def camera_controls(self):
        return _deger_ya_da_hata(self._kontroller)


@pytest.mark.parametrize(
    ("ozellikler", "beklenen", "kaynak"),
    [
        ({"ScalerCropMaximum": list(TAM_ALAN)}, TAM_ALAN, "camera_properties"),
        ({}, KONTROL_EN_BUYUK, "camera_controls"),
        (RuntimeError("kamera kapalı"), KONTROL_EN_BUYUK, "camera_controls"),
        ({"ScalerCropMaximum": None}, KONTROL_EN_BUYUK, "camera_controls"),
        ({"ScalerCropMaximum": (0, 0, 0, 0)}, KONTROL_EN_BUYUK, "camera_controls"),
        ({"ScalerCropMaximum": (0, 0, 4608)}, KONTROL_EN_BUYUK, "camera_controls"),
    ],
    ids=["ozellik", "ozellik_yok", "okuma_hatasi", "none", "bos_dikdortgen", "uc_eleman"],
)
def test_scaler_crop_maximum_once_ozellikten_okunamazsa_kontrolun_max_degerinden(
    caplog, ozellikler, beklenen, kaynak
):
    picam2 = SahteOzellikliPicam(ozellikler, {"ScalerCrop": KONTROL_UCLUSU})

    with caplog.at_level(logging.INFO, logger="vision.pi_donanim"):
        deger, bulunan_kaynak = pi_donanim.scaler_crop_maximum_oku(picam2)

    assert (deger, bulunan_kaynak) == (beklenen, kaynak)
    assert type(deger) is tuple and all(type(d) is int for d in deger)
    uyarilar = [k.getMessage() for k in caplog.records if k.levelno >= logging.WARNING]
    if kaynak == "camera_properties":
        assert uyarilar == []
    else:
        # Yedeğe geçiş görünür olmalı: kaynak Pi'de doğrulanacak (Grup 9).
        assert len(uyarilar) == 1 and "yedek" in uyarilar[0]


@pytest.mark.parametrize(
    "kontroller",
    [
        {},
        {"ScalerCrop": (None, None, None)},
        {"ScalerCrop": ((0, 0, 64, 64), KONTROL_EN_BUYUK)},
        RuntimeError("kamera kapalı"),
    ],
    ids=["kontrol_yok", "uclu_bos", "uclu_eksik", "okuma_hatasi"],
)
def test_scaler_crop_maximum_okunamazsa_none_doner_uyari_yazilir_istisna_yukselmez(
    caplog, kontroller
):
    picam2 = SahteOzellikliPicam({}, kontroller)

    with caplog.at_level(logging.WARNING, logger="vision.pi_donanim"):
        deger, kaynak = pi_donanim.scaler_crop_maximum_oku(picam2)

    assert (deger, kaynak) == (None, "yok")
    uyarilar = [k.getMessage() for k in caplog.records if k.levelno == logging.WARNING]
    assert any("ScalerCropMaximum okunamadı" in uyari for uyari in uyarilar)


class SahtePicamera2:
    """picamera2 ``Picamera2`` yerine: ``kamera_ac``'ın çağırdığı yöntemler.

    picamera2 ``configure``'da ``camera_properties``'i yeniden okur. Sahte de yapılandırmadan
    önce eski (sensör moduna uymayan) bir değer, sonra gerçek değeri verir.
    """

    def __init__(self):
        self.yapilandirildi = False

    def create_video_configuration(self, **secenekler):
        return secenekler

    def configure(self, yapilandirma):
        self.yapilandirildi = True

    def start_preview(self, *args, **kwargs):
        pass

    def start(self):
        pass

    def camera_configuration(self):
        return {
            "main": {"size": (1920, 1080), "format": "YUV420"},
            "lores": {"size": (640, 360), "format": LORES_BICIMI},
            "sensor": {"output_size": (2304, 1296), "bit_depth": 10},
        }

    def capture_metadata(self):
        return {"ScalerCrop": TAM_ALAN}

    @property
    def camera_properties(self):
        return {"ScalerCropMaximum": TAM_ALAN if self.yapilandirildi else (0, 0, 2304, 1296)}

    @property
    def camera_controls(self):
        return {"ScalerCrop": KONTROL_UCLUSU}

    def close(self):
        pass


def test_kamera_ac_scaler_crop_maximumu_configuredan_sonra_okur_kameraya_verir_ve_loglar(
    monkeypatch, caplog
):
    sahte_libcamera_yukle(monkeypatch)
    sahte = types.ModuleType("picamera2")
    sahte.Picamera2 = SahtePicamera2
    sahte.Preview = types.SimpleNamespace(QTGL="qtgl", NULL="null")
    monkeypatch.setitem(sys.modules, "picamera2", sahte)

    with caplog.at_level(logging.INFO, logger="vision.pi_donanim"):
        kamera = pi_donanim.kamera_ac(ayarlari_yukle(PI_AYARLARI), pencere=False)

    assert kamera.scaler_crop() == TAM_ALAN
    # Yapılandırma öncesi değer (0, 0, 2304, 1296) değil: configure'dan sonra okundu.
    assert kamera.scaler_crop_maximum() == TAM_ALAN
    assert "ScalerCropMaximum (16, 24, 4608, 2592) (kaynak camera_properties)" in caplog.text
    assert not [k for k in caplog.records if k.levelno >= logging.WARNING]

    # Sahte kameralar da değer verir; alt sınıflar miras alır (görüş alanı kontrolü geçer).
    for sinif in (SahteKamera, KayitliKamera):
        sahte_kamera = sinif(DurmaIstegi(), [], 1)
        assert sahte_kamera.scaler_crop_maximum() == sahte_kamera.scaler_crop()

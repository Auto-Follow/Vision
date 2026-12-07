"""İnsan tespiti programı: Camera Module 3 + Hailo-8 (YOLOv8) ile insan tespiti, önizleme,
JSON Lines tespit kaydı ve ``kamera-kayit`` biçiminde ham kayıt.

Çalıştırma::

    python -m vision.insan_tespiti --ayar config/tespit/pi.yaml [--model yolov8n]
        [--ekran otomatik|acik|kapali] [--kayitsiz] [--ayarla bolum.anahtar=deger ...]

Başlangıç sırası: ayarlar → kamera profili + montaj eğimi → HEF sha256 → ekran kararı →
kamera → profilin ana akışa ölçeklenmesi + görüş alanı (``ScalerCrop``) kontrolü → Hailo → ham
kayıt (boş alan kontrolüyle) → JSONL (``baslik``). Dönüşüm (m10) adımları
``vision.tespit_donusumu``'ndadır: profil hatası kamera açılmadan verilir; ölçek ve görüş alanı
hataları Hailo, ham kayıt ve JSONL açılmadan verilir, oturum klasörü oluşmaz. Ölçek, ayardaki
istenen boyutla değil kameradan okunan gerçek ana akış boyutuyla yapılır. Dönüşüm hazırlanınca
açılış logu (profil yolu ve sha256, ölçek, ölçeklenmiş iç parametreler, montaj, ``yer_tutucu``
bayrakları, seçim kuralı) INFO düzeyinde yazılır.

Döngü (kare başına): kare alma → letterbox → ``infer`` → NMS ayrıştırma → ana akışa geri
dönüşüm → kişi seçimi ve gövde FRD dönüşümü (``TespitDonusturucu``) → JSONL ``kare`` satırı →
overlay. **Geçici seçim kuralı (en yüksek conf), madde 11'de tartışılacak:** kutular conf'a göre
azalan sırada olduğu için ilk kutu seçilir. Seçilen doğrultu ICD'deki hedef vektörü değildir.

Aşama süreleri ``time.perf_counter_ns`` ile ölçülür. ``donusum`` aşaması ana akışa dönüşümün
bitişinden FRD doğrultusu hazır olana kadardır (kişi yoksa seçimin bitişine kadar, ~0) ve her
karede yazılır. FRD üretilen karede iki gecikme daha yazılır:

- ``tespit_frd_ms``: letterbox başından (``kare_al`` dönüşü) FRD hazır olana kadar
  (``perf_counter_ns``); letterbox, çıkarım, NMS, ana akışa ölçek, seçim ve dönüşümü içerir.
- ``sensorden_frd_ms`` = (monotonik saat − ``SensorTimestamp``) / 1e6; saat FRD hazır olduğu
  anda ``time.monotonic_ns`` ile okunur (``perf_counter_ns`` ile karıştırılmaz; testlerde
  ``calistir(monotonik_ns=...)`` ile verilir). ``SensorTimestamp``'in CLOCK_MONOTONIC ile aynı
  saat olduğu varsayımdır: negatif değer döngüyü durdurmaz, olduğu gibi yazılır ve ilk seferde
  bir uyarı loglanır.

Kişi yoksa ya da dönüşüm sonuç vermezse ``secilen``, ``tespit_frd_ms`` ve ``sensorden_frd_ms``
``null`` yazılır (FRD üretilmedi): kişisiz karelerin kısa süreleri FRD gecikme istatistiğini
kirletmesin diye. Saniyelik özet FRD gecikmelerinin medyan/p95'ini yalnızca FRD'li karelerden
hesaplar ve FRD kare sayısını (``frd=``) ve dönüşüm hatası sayısını (``donusum_hata=``) yazar.
Overlay süresi ayrıca ölçülür ve yalnızca saniyelik özete girer; önizlemede seçilen kişi sarı
çizilir. Ham kayıt picamera2'nin kodlayıcı iş parçacığında sürer; kayıt durursa (disk) tespit
ve JSONL sürer.

Kapanış (SIGINT/SIGTERM ya da hata): kodlayıcı → ham kayıt dosyaları (``flush`` +
``os.fsync``) → önizleme → kamera → Hailo; en sonda JSONL ``bitis`` satırı. Yalnızca açılmış
kaynaklar kapatılır: açılışta çıkılırsa (ör. görüş alanı kontrolü) JSONL yoktur ve ``bitis``
yazılmaz. Kutulu görüntü hiçbir zaman kaydedilmez: overlay yalnızca önizlemeye giden ayrı bir
RGBA katmandır.

Çıkış kodları (:class:`CikisKodu`, spec madde 9): 0 normal, 1 çalışma hatası (servis yeniden
başlatır), 2 ayar/argüman, 3 HEF, 4 kamera meşgul, 5 Hailo. Program hiçbir servisi
durdurmaz; mesajlar ne yapılacağını söyler. Çıkış kodu 2'nin sebepleri:

- ayar dosyası ya da komut satırı hatası; montaj eğimi (``donusum.kamera_egimi_der``) sayı
  değil ya da [0, 90] dışında;
- kamera profili (``donusum.kamera_profili``) yok, okunamıyor ya da geçersiz;
- profil ile kameranın gerçek ana akış boyutu arasında en-boy oranı uyumsuz;
- ``ScalerCrop`` ile ``ScalerCropMaximum`` farklı (ana akış tam görüş alanı değil).

Döngüdeki ``ValueError`` (ör. NMS biçim hatası) ayar hatası değildir: çalışma hatası (1).

Kamera ve model ``Protocol`` arayüzleri (:class:`Kamera`, :class:`Model`) üzerinden alınır;
gerçekleri ``vision.pi_donanim``'dadır, testler sahtelerini verir.
"""

import argparse
import logging
import os
import signal
import sys
import threading
import time
from collections.abc import Callable, Mapping, MutableMapping, Sequence
from datetime import datetime
from enum import IntEnum
from types import FrameType
from typing import Any, Protocol

import numpy as np

from vision import pi_donanim
from vision.ham_kayit import (
    HamKayit,
    KayitBasladi,
    KayitDurdu,
    ParcaAcildi,
    ParcaliMjpegYazici,
    kodlayici_zamani_ns,
    sonraki_oturum_adi,
)
from vision.letterbox import letterbox
from vision.overlay import EkranHatasi, ekran_karari, overlay_ciz
from vision.pi_donanim import (
    HailoHatasi,
    HefUyumsuzHatasi,
    KameraKaresi,
    KameraMesgulHatasi,
)
from vision.tespit_ayarlari import (
    EtkinModel,
    HefHatasi,
    TespitAyarlari,
    argumanlari_ekle,
    ayarlar_sozlugu,
    ayarlari_argumanlardan_yukle,
    hef_dogrula,
)
from vision.tespit_donusumu import (
    DonusumAyarHatasi,
    HazirProfil,
    OlcekliProfil,
    TespitDonusturucu,
    acilis_logu_metni,
    ana_akisa_olcekle,
    baslik_bilgisi,
    gorus_alanini_dogrula,
    profili_hazirla,
)
from vision.tespit_kaydi import (
    KareOlcumu,
    SaniyelikOzet,
    TespitKaydi,
    ozet_metni,
    tespit_kaydi_ac,
    vision_commit_sha,
)
from vision.yolo_nms import ana_akisa_donustur, nms_ayristir

_logger = logging.getLogger(__name__)

# systemd kullanıcı servisinin adı (Grup 9: pi/insan-tespiti/insan-tespiti.service).
TESPIT_SERVISI: str = "insan-tespiti"
ESKI_KAYIT_SERVISI: str = "kamera-kayit"
# Kayıt kapalıyken (kayit.etkin: false) JSONL adı: sıradaki oturum adı + bu ek. Klasör
# açılmaz; ek, adın bir ham kayıt klasörüne karşılık gelmediğini gösterir.
KAYITSIZ_EKI: str = "_kayitsiz"
_NS_BASINA_MS: float = 1e6
# Önizleme Qt'si XWayland üzerinden açılır: Pi'de qtwayland5 kurulu değil ve Qt "wayland"
# eklentisini seçerse süreç abort eder (kod 134, systemd döngüsü). Doğrulandı: 2026-12-05,
# Görev 11.8 (labwc XWayland soketi /tmp/.X11-unix/X0). Kullanıcı değer verdiyse korunur.
QT_ORTAMI: dict[str, str] = {"QT_QPA_PLATFORM": "xcb", "DISPLAY": ":0"}


class CikisKodu(IntEnum):
    """Programın çıkış kodları; spec madde 9 ve servis unit'indeki
    ``RestartPreventExitStatus=2 3 4 5`` ile aynıdır."""

    NORMAL = 0  # durma isteği (SIGINT/SIGTERM)
    CALISMA_HATASI = 1  # beklenmeyen hata; servis yeniden başlatır
    AYAR = 2  # ayar/komut satırı; dönüşüm: profil, eğim, en-boy oranı, ScalerCrop
    HEF = 3  # HEF yok, sha256 tutmuyor ya da yapısı uyumsuz
    KAMERA_MESGUL = 4  # kamera başka bir süreçte açık
    HAILO = 5  # Hailo-8 cihazı yok ya da meşgul


class Kamera(Protocol):
    """Ana programın kullandığı kamera arayüzü (gerçeği ``pi_donanim.PiKamera``)."""

    @property
    def ana_boyut(self) -> tuple[int, int]:
        """Gerçek ana akış boyutu ``(genişlik, yükseklik)`` [piksel]."""
        ...

    def yapilandirma(self) -> Mapping[str, Any]:
        """Kamera yapılandırması (JSONL başlığı için)."""
        ...

    def scaler_crop(self) -> Sequence[int] | None:
        """``ScalerCrop`` [sensör pikseli]; okunamadıysa None."""
        ...

    def scaler_crop_maximum(self) -> Sequence[int] | None:
        """``ScalerCropMaximum``: tam görüş alanı dikdörtgeni (x, y, genişlik, yükseklik)
        [sensör pikseli]; okunamadıysa None."""
        ...

    def kare_al(self) -> KameraKaresi:
        """Sıradaki karenin RGB lores dizisi ve ``SensorTimestamp``'i."""
        ...

    def kodlayici_ilk_zaman_us(self) -> int | None:
        """Kodlayıcının ilk kayıt karesinin mutlak sensör zamanı [µs]."""
        ...

    def kaydi_baslat(self, yazici: ParcaliMjpegYazici) -> None:
        """Ana akışın JPEG kodlayıcısını başlatır; kareleri ``yazici``'ya verir."""
        ...

    def kaydi_durdur(self) -> None:
        """Kodlayıcıyı durdurur."""
        ...

    def overlay_ayarla(self, katman: np.ndarray) -> None:
        """RGBA overlay katmanını önizleme penceresine verir."""
        ...

    def onizlemeyi_kapat(self) -> None:
        """Önizlemeyi durdurur."""
        ...

    def kapat(self) -> None:
        """Kamerayı durdurur ve kapatır."""
        ...


class Model(Protocol):
    """Ana programın kullandığı model arayüzü (gerçeği ``pi_donanim.HailoModel``)."""

    def cikar(self, giris: np.ndarray) -> Sequence[np.ndarray]:
        """Letterbox'lı 640x640x3 karenin NMS çıktısı (80 sınıflı liste)."""
        ...

    def kapat(self) -> None:
        """Cihazı bırakır."""
        ...


type KameraAcici = Callable[[TespitAyarlari, bool], Kamera]
type ModelAcici = Callable[[EtkinModel], Model]
# sensorden_frd_ms'in saati [ns]; SensorTimestamp ile aynı saat olduğu varsayılır.
type MonotonikSaat = Callable[[], int]


class DurmaIstegi:
    """İş parçacığı ve sinyal güvenli durma bayrağı; ilk isteğin sebebi saklanır."""

    def __init__(self) -> None:
        """İstenmemiş durumda kurar."""
        self._olay = threading.Event()
        self._sebep: str | None = None

    def iste(self, sebep: str) -> None:
        """Durmayı ister; sonraki istekler sebebi değiştirmez."""
        if not self._olay.is_set():
            self._sebep = sebep
            self._olay.set()

    @property
    def istendi(self) -> bool:
        """Durma istendiyse True."""
        return self._olay.is_set()

    @property
    def sebep(self) -> str | None:
        """İlk isteğin sebebi; istenmediyse None."""
        return self._sebep


def sinyalleri_bagla(durma: DurmaIstegi) -> Callable[[], None]:
    """SIGINT ve SIGTERM'ü durma isteğine bağlar; eski işleyicileri geri yükleyen fonksiyonu
    döndürür.

    İşleyici yalnızca bayrağı işaretler (log yazmaz: sinyal işleyicisinde logging kilidi
    beklenebilir); döngü bayrağı bir sonraki karede görür ve sıralı kapanışı yapar. Servis
    ``KillSignal=SIGINT`` ile durdurur.
    """

    def isleyici(numara: int, cerceve: FrameType | None) -> None:
        durma.iste(f"sinyal ({signal.Signals(numara).name})")

    eskiler = {
        numara: signal.signal(numara, isleyici) for numara in (signal.SIGINT, signal.SIGTERM)
    }

    def geri_al() -> None:
        for numara, eski in eskiler.items():
            signal.signal(numara, eski)

    return geri_al


def arguman_ayristiricisi() -> argparse.ArgumentParser:
    """Programın komut satırı ayrıştırıcısı (bütün argümanlar ``tespit_ayarlari``'ndan)."""
    ayristirici = argparse.ArgumentParser(
        prog="python -m vision.insan_tespiti",
        description="Camera Module 3 + Hailo-8 ile insan tespiti, önizleme, JSONL ve ham kayıt.",
    )
    argumanlari_ekle(ayristirici)
    return ayristirici


def _ms(baslangic_ns: int, bitis_ns: int) -> float:
    """İki ``perf_counter_ns`` değeri arasındaki süre [ms]."""
    return (bitis_ns - baslangic_ns) / _NS_BASINA_MS


def _olaylari_yaz(kayit: HamKayit, jsonl: TespitKaydi) -> None:
    """Ham kaydın bekleyen olaylarını JSONL ``kayit`` satırlarına yazar."""
    for olay in kayit.olaylari_al():
        match olay:
            case KayitBasladi():
                jsonl.kayit_basladi_yaz(olay.pts_sifiri_ns)
            case ParcaAcildi():
                jsonl.parca_acildi_yaz(olay.parca_no, olay.dosya, olay.ilk_kare_pts_ms)
            case KayitDurdu():
                jsonl.kayit_durdu_yaz(olay.sebep)


class _Calisma:
    """Bir çalıştırmanın açık kaynakları ve sıralı kapanışı."""

    def __init__(
        self, ayarlar: TespitAyarlari, durma: DurmaIstegi, monotonik_ns: MonotonikSaat
    ) -> None:
        self.ayarlar = ayarlar
        self.durma = durma
        self._monotonik_ns = monotonik_ns
        self._saat_uyarildi = False
        self.kamera: Kamera | None = None
        # Ana akışa ölçeklenmiş dönüşüm (m10); kameradan sonra, Hailo'dan önce kurulur.
        self.donusum: OlcekliProfil | None = None
        self.model: Model | None = None
        self.kayit: HamKayit | None = None
        self.jsonl: TespitKaydi | None = None

    def donusumu_hazirla(self, profil: HazirProfil, kamera: Kamera) -> OlcekliProfil:
        """Profili kameranın gerçek ana akış boyutuna ölçekler ve görüş alanını denetler.

        Kameradan sonra, Hailo, ham kayıt ve JSONL açılmadan çağrılır: hata olursa oturum
        klasörü oluşmaz. Ölçek ayardaki istenen boyutla değil ``kamera.ana_boyut``'la yapılır
        (hizalama boyutu değiştirebilir). ``ScalerCrop`` ya da ``ScalerCropMaximum``
        okunamadıysa uyarı yazılır ve devam edilir. Başarıda açılış logu INFO düzeyinde yazılır
        ve sonuç ``self.donusum``'da tutulur.

        Raises:
            DonusumAyarHatasi: En-boy oranı uyumsuzsa ya da ana akış tam görüş alanı değilse
                (ana program çıkış kodu 2'ye eşler).
        """
        donusum = ana_akisa_olcekle(profil, kamera.ana_boyut)
        gorus_alanini_dogrula(kamera.scaler_crop(), kamera.scaler_crop_maximum())
        _logger.info("%s", acilis_logu_metni(donusum))
        self.donusum = donusum
        return donusum

    def _hazir_donusum(self) -> OlcekliProfil:
        """``donusumu_hazirla``'nın kurduğu dönüşümü döndürür.

        Raises:
            RuntimeError: Dönüşüm hazırlanmadan çağrılırsa (açılış sırası hatası).
        """
        if self.donusum is None:
            raise RuntimeError("dönüşüm hazırlanmadı: önce donusumu_hazirla çağrılmalı")
        return self.donusum

    def _sensorden_frd_ms(self, sensor_ts_ns: int) -> float:
        """FRD hazır olduğu anda monotonik saati okur; karenin sensör zamanından farkı [ms].

        Fark negatifse ilk seferde bir WARNING yazılır; değer olduğu gibi döner, döngü sürer.
        """
        simdi_ns = self._monotonik_ns()
        fark_ms = (simdi_ns - sensor_ts_ns) / _NS_BASINA_MS
        if fark_ms < 0 and not self._saat_uyarildi:
            self._saat_uyarildi = True
            _logger.warning(
                "sensörden FRD'ye süre negatif: %.3f ms (monotonik saat %d ns, kare "
                "SensorTimestamp %d ns). SensorTimestamp'in CLOCK_MONOTONIC ile aynı saat olduğu "
                "varsayımı bu karede tutmuyor; sensorden_frd_ms değerleri gecikme olarak "
                "okunmamalı. Değer olduğu gibi yazılır, döngü sürer; bu uyarı bir kez yazılır. "
                "SensorTimestamp'in saat kaynağını Pi'de kontrol edin.",
                fark_ms,
                simdi_ns,
                sensor_ts_ns,
            )
        return fark_ms

    def kaydi_ac(self, kamera: Kamera) -> None:
        """Ham kaydı açar (boş alan kontrolüyle) ve yeterliyse kodlayıcıyı başlatır."""
        ayarlar = self.ayarlar
        if not ayarlar.kayit.etkin:
            _logger.info("ham kayıt kapalı (kayit.etkin: false); tespit ve JSONL sürer")
            return
        self.kayit = HamKayit(
            ayarlar.kayit,
            ana_boyut=kamera.ana_boyut,
            fps=ayarlar.kamera.fps,
            # Kodlayıcı iş parçacığında ilk karede çağrılır; hata pi_donanim'da loglanır.
            pts_sifiri_ns_oku=lambda: kodlayici_zamani_ns(kamera.kodlayici_ilk_zaman_us()),
            etkin_ayarlar=ayarlar_sozlugu(ayarlar),
        )
        if self.kayit.yazici is None:
            _logger.warning(
                "ham kayıt başlamadı (%s); tespit ve JSONL sürer", self.kayit.durma_sebebi
            )
            return
        self.kayit.kodlayici_durdurucusunu_ayarla(kamera.kaydi_durdur)
        kamera.kaydi_baslat(self.kayit.yazici)

    def jsonl_ac(self, kamera: Kamera) -> TespitKaydi:
        """JSONL'i oturum adıyla açar, ``baslik``'ı ve bekleyen kayıt olaylarını yazar."""
        ayarlar = self.ayarlar
        if self.kayit is not None:
            oturum_adi = self.kayit.oturum_adi
            oturum = self.kayit.oturum
        else:
            oturum_adi = sonraki_oturum_adi(ayarlar.kayit.kok, datetime.now()) + KAYITSIZ_EKI
            oturum = None
        donusum = baslik_bilgisi(self._hazir_donusum())
        self.jsonl = tespit_kaydi_ac(ayarlar.tespit.jsonl_klasoru, oturum_adi)
        _logger.info("tespit kaydı: %s", self.jsonl.yol)
        self.jsonl.baslik_yaz(
            ayarlar=ayarlar,
            kamera_yapilandirmasi=kamera.yapilandirma(),
            scaler_crop=kamera.scaler_crop(),
            scaler_crop_maximum=kamera.scaler_crop_maximum(),
            donusum=donusum,
            oturum_klasoru=oturum,
            commit_sha=vision_commit_sha(),
        )
        if self.kayit is not None:
            # Başlangıçta disk azsa kuyrukta yalnızca KayitDurdu vardır ("basladi" yok).
            _olaylari_yaz(self.kayit, self.jsonl)
        return self.jsonl

    def dongu(self, kamera: Kamera, model: Model, jsonl: TespitKaydi, pencere: bool) -> None:
        """Durma istenene kadar kare başına tespit ve gövde FRD dönüşümü yapar.

        Seçim kuralı, süre noktaları ve FRD yokken ``null`` kuralı modül docstring'indedir.
        """
        ayarlar = self.ayarlar
        ana_boyut = kamera.ana_boyut
        overlay_boyutu = (ayarlar.ekran.overlay_genislik, ayarlar.ekran.overlay_yukseklik)
        donusturucu = TespitDonusturucu(self._hazir_donusum().model)
        ozet = SaniyelikOzet(time.monotonic())
        son_fps: float | None = None
        _logger.info("tespit döngüsü başladı (durdurmak için SIGINT/SIGTERM)")
        while not self.durma.istendi:
            t0 = time.perf_counter_ns()
            kare = kamera.kare_al()
            t1 = time.perf_counter_ns()
            giris, parametreler = letterbox(kare.lores, ayarlar.tespit.letterbox_dolgu)
            t2 = time.perf_counter_ns()
            cikti = model.cikar(giris)
            t3 = time.perf_counter_ns()
            tespitler = nms_ayristir(cikti, ayarlar.tespit.sinif, ayarlar.tespit.esik)
            kutular = ana_akisa_donustur(tespitler, parametreler, ana_boyut)
            t4 = time.perf_counter_ns()
            # Geçici seçim kuralı (en yüksek conf), madde 11'de tartışılacak: ilk kutu seçilir.
            sonuc = donusturucu.donustur(kutular)
            t5 = time.perf_counter_ns()  # FRD hazır; kişi yoksa ya da sonuç yoksa seçim bitti
            tespit_frd_ms: float | None = None
            sensorden_frd_ms: float | None = None
            if sonuc.secilen is not None:
                sensorden_frd_ms = self._sensorden_frd_ms(kare.sensor_ts_ns)
                tespit_frd_ms = _ms(t1, t5)
            sureler = {
                "kare_alma": _ms(t0, t1),
                "on_isleme": _ms(t1, t2),
                "cikarim": _ms(t2, t3),
                "son_isleme": _ms(t3, t4),
                "donusum": _ms(t4, t5),
            }
            kare_no = jsonl.kare_yaz(
                kare.sensor_ts_ns,
                sureler,
                kutular,
                tespit_frd_ms=tespit_frd_ms,
                sensorden_frd_ms=sensorden_frd_ms,
                secilen=sonuc.secilen,
            )

            olcum = dict(sureler)
            if tespit_frd_ms is not None and sensorden_frd_ms is not None:
                # Yalnızca FRD'li karede: özetteki FRD medyanları bu karelerden hesaplanır.
                olcum["tespit_frd"] = tespit_frd_ms
                olcum["sensorden_frd"] = sensorden_frd_ms
            if pencere and kare_no % ayarlar.ekran.overlay_her_n_kare == 0:
                t6 = time.perf_counter_ns()
                katman = overlay_ciz(
                    kutular,
                    son_fps,
                    ana_boyut=ana_boyut,
                    overlay_boyutu=overlay_boyutu,
                    secilen=sonuc.secilen,
                )
                kamera.overlay_ayarla(katman)
                olcum["overlay"] = _ms(t6, time.perf_counter_ns())

            simdi = time.monotonic()
            ozet.ekle(
                KareOlcumu(
                    simdi,
                    len(kutular),
                    olcum,
                    frd_uretildi=sonuc.secilen is not None,
                    donusum_hatasi=sonuc.hata is not None,
                )
            )
            saniyelik = ozet.hazirsa_ozet(simdi)
            if saniyelik is not None:
                son_fps = saniyelik.fps
                _logger.info("özet: %s", ozet_metni(saniyelik))

            if self.kayit is not None:
                self.kayit.periyodik()
                _olaylari_yaz(self.kayit, jsonl)
        _logger.info("durma istendi: %s", self.durma.sebep)

    def kapat(self, sebep: str) -> None:
        """Sıralı kapanış: kodlayıcı → dosyalar → önizleme → kamera → Hailo → ``bitis``.

        Yalnızca açılmış kaynaklar kapatılır: açılışta çıkılırsa (ör. dönüşüm kontrolü, Hailo
        hatası) JSONL açılmamıştır ve ``bitis`` yazılmaz. Her adım ayrı korunur: bir adımın
        hatası loglanır, sonraki adımlar yine yapılır.
        """
        kayit, jsonl = self.kayit, self.jsonl
        if kayit is not None:
            # HamKayit: DURDUR → kodlayıcı → parça/pts flush + fsync → DURUM → BITTI.
            self._adim("ham kayıt", lambda: kayit.kapat(sebep))
            if jsonl is not None:
                self._adim("kayıt olayları", lambda: _olaylari_yaz(kayit, jsonl))
        if self.kamera is not None:
            self._adim("önizleme", self.kamera.onizlemeyi_kapat)
            self._adim("kamera", self.kamera.kapat)
        if self.model is not None:
            self._adim("Hailo", self.model.kapat)
        if jsonl is not None:
            self._adim("JSONL bitis", lambda: jsonl.bitis_yaz(sebep))
            self._adim("JSONL", jsonl.kapat)

    @staticmethod
    def _adim(ad: str, islem: Callable[[], object]) -> None:
        """Bir kapanış adımını çalıştırır; hatası loglanır, sonraki adımlar yine yapılır."""
        try:
            islem()
        except Exception:
            _logger.exception("kapanış adımı başarısız: %s", ad)


_KAMERA_MESGUL_MESAJI = (
    "Kamera başka bir süreçte açık. Olası sahipleri ve durdurma komutları:\n"
    f"  - eski kayıt servisi {ESKI_KAYIT_SERVISI}: sudo systemctl stop {ESKI_KAYIT_SERVISI}\n"
    f"  - tespit servisi {TESPIT_SERVISI}: systemctl --user stop {TESPIT_SERVISI}\n"
    "  - elle başlatılmış rpicam-*/python süreçleri: pgrep -af 'rpicam|python'\n"
    "Program servisleri kendisi durdurmaz. Ayrıntı: %s"
)
_HAILO_MESAJI = (
    "Hailo-8 cihazı %s. Tespit servisi çalışıyorsa: systemctl --user stop "
    f"{TESPIT_SERVISI}. Cihazı kontrol: ls /dev/hailo0 ve hailortcli scan. Ayrıntı: %s"
)
# DonusumAyarHatasi'nın mesajı sebebi ve ne yapılacağını kendisi söyler.
_DONUSUM_AYAR_MESAJI = "dönüşüm (m10) ayar hatası: %s"


def _ayarlarla_calistir(
    ayarlar: TespitAyarlari,
    kamera_ac: KameraAcici,
    model_ac: ModelAcici,
    durma: DurmaIstegi,
    ortam: MutableMapping[str, str],
    monotonik_ns: MonotonikSaat,
) -> CikisKodu:
    """Doğrulanmış ayarlarla programı çalıştırır ve çıkış kodunu döndürür.

    Açılış sırası ve hataların çıkış kodları modül docstring'indedir.
    """
    # Profil + eğim HEF'ten önce ve kamera açılmadan: hata ayar hatasıdır, kaynak açılmaz.
    try:
        profil = profili_hazirla(ayarlar.donusum)
    except DonusumAyarHatasi as hata:
        _logger.error(_DONUSUM_AYAR_MESAJI, hata)
        return CikisKodu.AYAR

    model_tanimi = ayarlar.model.etkin_model()
    try:
        hef_dogrula(model_tanimi)
    except HefHatasi as hata:
        _logger.error("%s", hata)
        return CikisKodu.HEF

    try:
        karar = ekran_karari(
            ayarlar.ekran.mod,
            ortam,
            soket=ayarlar.ekran.soket,
            bekleme_s=ayarlar.ekran.wayland_bekleme_s,
        )
    except EkranHatasi as hata:
        # Spec madde 9'da ekran için kod yok: masaüstü sonradan açılabilir, servis yeniden
        # denesin diye çalışma hatası (1).
        _logger.error("%s", hata)
        return CikisKodu.CALISMA_HATASI
    _logger.info("ekran: %s", karar.sebep)
    if karar.wayland_display is not None:
        ortam["WAYLAND_DISPLAY"] = karar.wayland_display  # kamera/önizleme açılmadan önce
    if karar.pencere:
        for anahtar, deger in QT_ORTAMI.items():
            ortam.setdefault(anahtar, deger)
    if durma.istendi:
        _logger.info("durma istendi (%s); kamera açılmadan çıkılıyor", durma.sebep)
        return CikisKodu.NORMAL

    calisma = _Calisma(ayarlar, durma, monotonik_ns)
    kod = CikisKodu.NORMAL
    sebep = "bilinmiyor"
    try:
        calisma.kamera = kamera_ac(ayarlar, karar.pencere)
        calisma.donusumu_hazirla(profil, calisma.kamera)
        calisma.model = model_ac(model_tanimi)
        calisma.kaydi_ac(calisma.kamera)
        jsonl = calisma.jsonl_ac(calisma.kamera)
        calisma.dongu(calisma.kamera, calisma.model, jsonl, karar.pencere)
        sebep = durma.sebep or "durma istendi"
    except KameraMesgulHatasi as hata:
        _logger.error(_KAMERA_MESGUL_MESAJI, hata)
        kod, sebep = CikisKodu.KAMERA_MESGUL, "kamera meşgul"
    except HailoHatasi as hata:
        durum = "başka bir süreçte açık (meşgul)" if hata.mesgul else "açılamadı (yok ya da meşgul)"
        _logger.error(_HAILO_MESAJI, durum, hata)
        kod, sebep = CikisKodu.HAILO, "Hailo hatası"
    except HefUyumsuzHatasi as hata:
        _logger.error("%s. Listedeki bir modeli seçin (--model) ya da HEF'i değiştirin.", hata)
        kod, sebep = CikisKodu.HEF, "HEF uyumsuz"
    except DonusumAyarHatasi as hata:
        # Ölçek ya da görüş alanı: yalnızca kamera açıktı. Exception'ın alt tipidir; bu dal
        # genel daldan önce olmalı, yoksa çalışma hatası (1) sayılır.
        _logger.error(_DONUSUM_AYAR_MESAJI, hata)
        kod, sebep = CikisKodu.AYAR, "dönüşüm ayar hatası"
    except Exception as hata:
        # NMS biçim hatası (ValueError alt tipi) da buradadır: döngüdeki hata ayar hatası
        # değildir, servis yeniden başlatır.
        _logger.exception("çalışma hatası; servis yeniden başlatır")
        kod, sebep = CikisKodu.CALISMA_HATASI, f"hata: {type(hata).__name__}: {hata}"
    finally:
        calisma.kapat(sebep)
    _logger.info("program bitti: %s (çıkış kodu %d)", sebep, kod)
    return kod


def calistir(
    argv: Sequence[str] | None = None,
    *,
    kamera_ac: KameraAcici | None = None,
    model_ac: ModelAcici | None = None,
    durma: DurmaIstegi | None = None,
    ortam: MutableMapping[str, str] | None = None,
    monotonik_ns: MonotonikSaat = time.monotonic_ns,
) -> int:
    """Programı çalıştırır ve çıkış kodunu döndürür (sinyal işleyicisi kurmaz; bkz. ``main``).

    Args:
        argv: Komut satırı argümanları; None ise ``sys.argv[1:]``.
        kamera_ac: Kamera açıcı; None ise ``pi_donanim.kamera_ac``.
        model_ac: Model açıcı; None ise ``pi_donanim.hailo_ac``.
        durma: Durma bayrağı; None ise yenisi (yalnızca hata ile biter).
        ortam: Ortam değişkenleri; None ise ``os.environ`` (``WAYLAND_DISPLAY`` buraya yazılır).
        monotonik_ns: ``sensorden_frd_ms``'in saati [ns], FRD hazır olduğu anda okunur;
            ``SensorTimestamp`` ile aynı saat olduğu varsayılır (testler sahtesini verir).

    Returns:
        :class:`CikisKodu` değeri.
    """
    try:
        argumanlar = arguman_ayristiricisi().parse_args(argv)
    except SystemExit as cikis:
        # argparse hatada 2 ile, --help'te 0 ile çıkar.
        return cikis.code if isinstance(cikis.code, int) else CikisKodu.AYAR
    # ValueError yalnızca burada 2'ye eşlenir: döngüdeki ValueError'lar çalışma hatasıdır.
    try:
        ayarlar = ayarlari_argumanlardan_yukle(argumanlar)
    except ValueError as hata:
        _logger.error(
            "ayar/argüman hatası: %s\nAyar dosyasını ya da --ayarla/kısa bayrakları düzeltin "
            "(yardım: python -m vision.insan_tespiti --help).",
            hata,
        )
        return CikisKodu.AYAR
    return _ayarlarla_calistir(
        ayarlar,
        kamera_ac if kamera_ac is not None else pi_donanim.kamera_ac,
        model_ac if model_ac is not None else pi_donanim.hailo_ac,
        durma if durma is not None else DurmaIstegi(),
        ortam if ortam is not None else os.environ,
        monotonik_ns,
    )


def main() -> None:
    """Giriş noktası: loglamayı ve sinyalleri kurar, programı çalıştırır, kodla çıkar."""
    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(name)s: %(message)s")
    durma = DurmaIstegi()
    geri_al = sinyalleri_bagla(durma)
    try:
        kod = calistir(durma=durma)
    finally:
        geri_al()
    sys.exit(int(kod))


if __name__ == "__main__":
    main()

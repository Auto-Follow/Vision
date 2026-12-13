"""Pi ↔ Pixhawk ICD sürüm 1: sabitler, ``KISI_BRG`` paketleme ve ``TAKIP_DRM`` çözümleme.

Kaynak: çatı repodaki ortak spec ``agent-os/specs/2026-12-08-m04-m05-pi-pixhawk-icd/spec.md``
(yol haritası maddeleri 4 ve 5). Bu modül o dosyayı **okumaz** (kural 7); değerler buraya
kopyalanmıştır. ICD değişirse önce spec, sonra bu modül değişir ve ``ICD_SURUM`` artar (7.1).

İki mesaj da MAVLink ``DEBUG_FLOAT_ARRAY`` (id 350) ile taşınır:

- Pi → PX4 ``KISI_BRG`` (``array_id`` 1): 20 alan, paket 112 bayt (3.2, 3.3).
- PX4 → Pi ``TAKIP_DRM`` (``array_id`` 2): 23 alan, paket 124 bayt (4.2).

"Tam sayı" alanlar float32 olarak taşınır ve okurken en yakın tam sayıya yuvarlanır;
"değer yok" NaN'dır. Ayrılmış alanlar 0 yazılır; MAVLink 2 sondaki sıfırları göndermez.

Bu modül yalnız mesajın biçimini bilir: göndermeden önceki doğrulama (kutu sırası vb.),
gönderme sıklığı ve zaman eşleme göndericinin (m12) işidir. Saf modüldür: ağ ya da seri
port açmaz; yalnız pymavlink'in MAVLink 2 sözlüğünü kullanır.

Sözlük ``development``'tır (``common``'ı içerir). pymavlink 2.4.50'nin ``common`` sözlüğünde
PX4 v1.17.0'ın gönderdiği ``AVAILABLE_MODES`` (435) ve ``CURRENT_MODE`` (436) yoktur (ICD 4.1,
OSD için); ``development``'ta vardır. Laptop SITL doğrulamasında görüldü (2026-12-13).
"""

from __future__ import annotations

import math
from collections.abc import Sequence
from dataclasses import dataclass, fields

from pymavlink.dialects.v20 import development as mavlink2

# --- Genel (ICD sürüm 1) -------------------------------------------------------------------
ICD_SURUM = 1
MSG_ID_DEBUG_FLOAT_ARRAY = 350
DATA_UZUNLUGU = 58  # DEBUG_FLOAT_ARRAY.data[] eleman sayısı
TAM_SAYI_SINIRI = 16_777_216  # 2**24: float32'nin hatasız taşıdığı tam sayı sınırı

# --- Kimlikler (ICD sürüm 1, spec 2.4) -----------------------------------------------------
SYSID = 1
COMPID_PX4 = 1
COMPID_GONDERICI = 191  # MAV_COMP_ID_ONBOARD_COMPUTER
COMPID_OSD = 157  # MAV_COMP_ID_OSD
COMPID_KAYIT = 155  # MAV_COMP_ID_LOG
COMPID_BENCH = 25  # MAV_COMP_ID_USER1

# --- UDP uçları (ICD sürüm 1, spec 2.3); hepsi 127.0.0.1 ----------------------------------
UDP_ADRES = "127.0.0.1"
UDP_GONDERICI = 14601
UDP_OSD = 14602
UDP_KAYIT = 14603
UDP_BENCH = 14604
UDP_PX4_SITL = 14540  # router'ın SITL'deki PX4 ucu; programlar buna bağlanmaz

# --- Süreler (ICD sürüm 1, spec 6.1, 6.2; başlangıç değerleri) ----------------------------
PX4_ZAMAN_ASIMI_S = 0.5  # AF_DATA_TOUT
PX4_KAYIP_SURESI_S = 1.0  # AF_LOST_T
KARESIZ_ARALIK_S = 0.2  # bu kadar kare yoksa karesiz durum = 2 mesajı
PI_YAS_SINIRI_MS = 500.0  # gönderimde kare bundan yaşlıysa durum = 2

# --- KISI_BRG (ICD sürüm 1, spec 3.1, 3.2) ------------------------------------------------
KISI_BRG_NAME = "KISI_BRG"
KISI_BRG_ARRAY_ID = 1
KISI_BRG_ALAN_SAYISI = 20
KISI_BRG_PAKET_BAYT = 112

DURUM_KISI_YOK = 0
DURUM_GECERLI = 1
DURUM_GECERSIZ = 2

PI_DURUM_BASLIYOR = 0
PI_DURUM_KAMERA_HAZIR = 1
PI_DURUM_ALGILAMA = 2
PI_DURUM_HATA = 3

# --- TAKIP_DRM (ICD sürüm 1, spec 4.2) ----------------------------------------------------
TAKIP_DRM_NAME = "TAKIP_DRM"
TAKIP_DRM_ARRAY_ID = 2
TAKIP_DRM_ALAN_SAYISI = 23
TAKIP_DRM_PAKET_BAYT = 124


@dataclass(frozen=True)
class KisiBrg:
    """``KISI_BRG`` alanları, ``data[]`` indeks sırasıyla (spec 3.2).

    Tam sayı alanlar ``int``; "değer yok" olabilen alanlar NaN alır (``math.nan``).
    """

    icd_surum: int
    oturum_no: int
    sira_no: int
    durum: int
    saat_eslendi: int
    pi_durum: int
    cekim_s: float
    cekim_us: float
    yas_ms: float
    algilama_ms: float
    tilt_deg: float
    brg_x: float
    brg_y: float
    brg_z: float
    guven: float
    kutu_u0: float
    kutu_v0: float
    kutu_u1: float
    kutu_v1: float
    mesafe_m: float


@dataclass(frozen=True)
class TakipDrm:
    """``TAKIP_DRM`` alanları, ``data[]`` indeks sırasıyla (spec 4.2).

    İndeks 0–13 her zaman doludur (tam sayı). İndeks 14–22 için "değer yok" ``None``'dır.
    """

    icd_surum: int
    takip_durum: int
    mod_aktif: int
    arac_arm: int
    nav_state: int
    mod_nav_state: int
    pi_bagli: int
    debug_frame: int
    kontrol_sonuc: int
    kabul_sayisi: int
    ret_sayisi: int
    son_oturum_no: int
    son_sira_no: int
    gecikme_yontem: int
    gecikme_ms: float | None
    islem_ms: float | None
    varis_s: int | None
    varis_us: int | None
    ned_x: float | None
    ned_y: float | None
    ned_z: float | None
    mesafe_filtreli_m: float | None
    mesafe_ham_m: float | None


KISI_BRG_ALANLARI: tuple[str, ...] = tuple(f.name for f in fields(KisiBrg))
TAKIP_DRM_ALANLARI: tuple[str, ...] = tuple(f.name for f in fields(TakipDrm))

# Tam sayı olarak okunan alanlar (NaN değilse yuvarlanır)
_KISI_BRG_TAM = frozenset(KISI_BRG_ALANLARI[:6])
_TAKIP_DRM_TAM = frozenset(TAKIP_DRM_ALANLARI[:14]) | {"varis_s", "varis_us"}


def cekim_zamani_bol(zaman_us: int) -> tuple[int, int]:
    """PX4 saatindeki zamanı [µs] tam saniye ve mikrosaniye kalanına böler (spec 3.2, Ö3).

    İki parça da 2**24'ün altında kalır ve float32'de hatasız taşınır (≈194 gün).
    """
    if zaman_us < 0:
        raise ValueError(f"zaman negatif olamaz: {zaman_us}")
    saniye, kalan = divmod(int(zaman_us), 1_000_000)
    if saniye >= TAM_SAYI_SINIRI:
        raise ValueError(f"zaman float32 sınırını aşıyor: {zaman_us} µs")
    return saniye, kalan


def cekim_zamani_birlestir(saniye: float, mikrosaniye: float) -> int | None:
    """Bölünmüş zamanı tek tam sayıya [µs] çevirir; parçalardan biri NaN ise ``None``."""
    if math.isnan(saniye) or math.isnan(mikrosaniye):
        return None
    return round(saniye) * 1_000_000 + round(mikrosaniye)


def ileri_mi(onceki: int, yeni: int) -> bool:
    """Aynı oturumda ``sira_no``'nun ileri gidip gitmediği (spec 6.3, Karar Ö4)."""
    fark = (yeni - onceki) % TAM_SAYI_SINIRI
    return 1 <= fark < TAM_SAYI_SINIRI // 2


def _data_dizisi(degerler: Sequence[float], alan_sayisi: int) -> list[float]:
    if len(degerler) != alan_sayisi:
        raise ValueError(f"{alan_sayisi} alan bekleniyordu, {len(degerler)} geldi")
    return [float(d) for d in degerler] + [0.0] * (DATA_UZUNLUGU - alan_sayisi)


def kisi_brg_data(alanlar: KisiBrg) -> list[float]:
    """``KisiBrg``'yi 58 elemanlı ``data[]`` dizisine çevirir (ayrılmış alanlar 0)."""
    return _data_dizisi([getattr(alanlar, ad) for ad in KISI_BRG_ALANLARI], KISI_BRG_ALAN_SAYISI)


def kisi_brg_mesaji(alanlar: KisiBrg, time_usec: int) -> mavlink2.MAVLink_debug_float_array_message:
    """``KISI_BRG`` mesajını üretir.

    ``time_usec`` = karenin çekim zamanı, PX4 saatiyle [µs]; saat eşlenmediyse 0
    (spec 3.1, Karar Ö21). PX4 bu alanı okumaz.
    """
    return mavlink2.MAVLink_debug_float_array_message(
        int(time_usec), KISI_BRG_NAME.encode("ascii"), KISI_BRG_ARRAY_ID, kisi_brg_data(alanlar)
    )


def takip_drm_mesaji(
    degerler: Sequence[float], time_usec: int
) -> mavlink2.MAVLink_debug_float_array_message:
    """``TAKIP_DRM`` mesajı üretir (23 alan). PX4'ün işidir; burada test ve taklit içindir."""
    return mavlink2.MAVLink_debug_float_array_message(
        int(time_usec),
        TAKIP_DRM_NAME.encode("ascii"),
        TAKIP_DRM_ARRAY_ID,
        _data_dizisi(degerler, TAKIP_DRM_ALAN_SAYISI),
    )


def paketle(
    mesaj: mavlink2.MAVLink_message,
    sysid: int = SYSID,
    compid: int = COMPID_GONDERICI,
    seq: int = 0,
) -> bytes:
    """Mesajı MAVLink 2 paketine çevirir (imzasız). Sondaki sıfır baytlar kırpılır."""
    mav = mavlink2.MAVLink(None, srcSystem=sysid, srcComponent=compid)
    mav.seq = seq % 256
    return bytes(mesaj.pack(mav))


def paketi_coz(paket: bytes) -> mavlink2.MAVLink_message:
    """Tek bir MAVLink 2 paketini mesaja çevirir."""
    mav = mavlink2.MAVLink(None)
    return mav.decode(bytearray(paket))


def _ad(mesaj: mavlink2.MAVLink_message) -> str:
    ad = mesaj.name
    if isinstance(ad, bytes):
        ad = ad.decode("ascii", errors="replace")
    return ad.rstrip("\x00")


def _yuvarla(deger: float) -> int:
    return int(round(deger))


def kisi_brg_coz(mesaj: mavlink2.MAVLink_message) -> KisiBrg | None:
    """350 kimlikli mesajı ``KisiBrg``'ye çevirir; ``KISI_BRG``/1 değilse ``None``.

    Pi tarafındaki araçlar (dinleyici, kayıt) içindir; PX4'ün kabul/ret kontrollerini yapmaz.
    """
    if mesaj.get_msgId() != MSG_ID_DEBUG_FLOAT_ARRAY:
        return None
    if _ad(mesaj) != KISI_BRG_NAME or mesaj.array_id != KISI_BRG_ARRAY_ID:
        return None
    degerler = {}
    for ad, deger in zip(KISI_BRG_ALANLARI, mesaj.data[:KISI_BRG_ALAN_SAYISI], strict=True):
        degerler[ad] = _yuvarla(deger) if ad in _KISI_BRG_TAM and math.isfinite(deger) else deger
    return KisiBrg(**degerler)


@dataclass(frozen=True)
class TakipDrmSonucu:
    """``takip_drm_coz`` sonucu.

    ``veri`` yalnız mesaj kullanılabilirse doludur. ``neden`` mesajın neden kullanılmadığını
    söyler: ``"kaynak"``, ``"ad"``, ``"surum"`` ya da ``"bozuk"``; kullanıldıysa ``None``.
    ``"surum"`` görünür kılınmalıdır (spec 7.1).
    """

    veri: TakipDrm | None
    neden: str | None
    icd_surum: float | None = None


def takip_drm_coz(mesaj: mavlink2.MAVLink_message) -> TakipDrmSonucu:
    """350 kimlikli mesajın ``TAKIP_DRM`` olup olmadığına bakar ve çözer (spec 4.2, 4.3).

    Süzgeç: kaynak sysid 1 / compid 1 **ve** ``name = TAKIP_DRM`` **ve** ``array_id = 2``.
    Böylece PX4'ün yankıladığı ``KISI_BRG`` (yankı, 4.3) ve router'ın başka bir Pi
    programından ilettiği mesajlar ``TAKIP_DRM`` sayılmaz. Sürümü uyuşmayan mesaj kullanılmaz.
    """
    if mesaj.get_msgId() != MSG_ID_DEBUG_FLOAT_ARRAY:
        return TakipDrmSonucu(None, "ad")
    if mesaj.get_srcSystem() != SYSID or mesaj.get_srcComponent() != COMPID_PX4:
        return TakipDrmSonucu(None, "kaynak")
    if _ad(mesaj) != TAKIP_DRM_NAME or mesaj.array_id != TAKIP_DRM_ARRAY_ID:
        return TakipDrmSonucu(None, "ad")
    ham = list(mesaj.data[:TAKIP_DRM_ALAN_SAYISI])
    surum = ham[0]
    if not math.isfinite(surum) or _yuvarla(surum) != ICD_SURUM:
        return TakipDrmSonucu(None, "surum", surum)
    degerler: dict[str, float | int | None] = {}
    for ad, deger in zip(TAKIP_DRM_ALANLARI, ham, strict=True):
        if not math.isfinite(deger):
            if ad in TAKIP_DRM_ALANLARI[:14]:  # "değer yok" olamaz
                return TakipDrmSonucu(None, "bozuk", surum)
            degerler[ad] = None
        elif ad in _TAKIP_DRM_TAM:
            degerler[ad] = _yuvarla(deger)
        else:
            degerler[ad] = deger
    return TakipDrmSonucu(TakipDrm(**degerler), None, surum)


def px4_verisi_mi(mesaj: mavlink2.MAVLink_message) -> bool:
    """Mesaj PX4'ten mi geldi (kaynak sysid 1 / compid 1, spec 2.4)."""
    return mesaj.get_srcSystem() == SYSID and mesaj.get_srcComponent() == COMPID_PX4


def yanki_mi(mesaj: mavlink2.MAVLink_message) -> bool:
    """PX4'ün ``debug_array``'i geri yayınlamasıyla dönen ``KISI_BRG`` mi (spec 4.3)."""
    return (
        mesaj.get_msgId() == MSG_ID_DEBUG_FLOAT_ARRAY
        and px4_verisi_mi(mesaj)
        and _ad(mesaj) == KISI_BRG_NAME
        and mesaj.array_id == KISI_BRG_ARRAY_ID
    )

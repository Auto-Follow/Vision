"""ICD sürüm 1 doğrulama programı: ``gonder``, ``dinle``, ``zaman-olc``.

Laptopta (PX4 SITL + mavlink-router) ve Raspberry Pi 5'te (Pixhawk 6C + mavlink-router)
aynı şekilde çalışır. Kaynak: çatı repodaki ICD spec'i
``agent-os/specs/2026-12-08-m04-m05-pi-pixhawk-icd/spec.md`` (2.2–2.4, 4.1, 4.3, 5.2, 5.4, 6.4).

- ``gonder``: router'ın 14601 ucundan (compid 191) 1 Hz heartbeat ve 10 Hz ``KISI_BRG`` (TV1
  değerleri, ``sira_no`` her mesajda 1 artar) gönderir. ``--yanki-kapat`` yankıyı kapatır
  (``SET_MESSAGE_INTERVAL(350, -1)``), ``--heartbeat-istegi`` HEARTBEAT'i 5 Hz istemeyi dener
  (PX4 v1.17.0 reddeder, Ö10).
- ``dinle``: bir uçta gelen mesajları kaynak + tür bazında sayar; hız ve en uzun boşluğu yazar.
- ``zaman-olc``: 10 Hz TIMESYNC sorusu gönderir, gidiş-dönüş süresini ölçer; hat gecikmesi
  ≈ gidiş-dönüş / 2 + ``KISI_BRG`` ile TIMESYNC arasındaki iletim farkı (D14 Aşama 1).

``gonder`` ve ``zaman-olc`` gönderici rolündedir (14601) ve **aynı anda çalıştırılmaz**
(spec 2.2 kural 3 ve 4). Program spec 6.6 izin listesinin dışında mesaj göndermez.
Bu program asıl gönderici (m12) değildir; yalnız doğrulama içindir.
"""

from __future__ import annotations

import argparse
import csv
import math
import random
import statistics
import sys
import time
from collections.abc import Callable, Iterable
from dataclasses import dataclass, field
from pathlib import Path

from pymavlink import mavutil
from pymavlink.dialects.v20 import development as mavlink2

from vision import icd

PX4_BAUD = 921_600
# Spec 5.4'teki varsayım: TIMESYNC 30 bayt (12 çerçeve + 18 içerik). MAVLink 2 sondaki sıfır
# baytları kırptığı için gerçek paket biraz kısadır (ts1 ≈ 10¹³ ns -> ≈ 26 bayt); zaman-olc
# gerçekten gönderdiği paketin boyutunu kullanır. Fark 4 bayt ≈ 0,04 ms'dir.
TIMESYNC_PAKET_BAYT = 30


def iletim_farki_ms(timesync_bayt: int = TIMESYNC_PAKET_BAYT) -> float:
    """KISI_BRG (112 bayt) ile TIMESYNC arasındaki iletim süresi farkı (8N1: bayt = 10 bit)."""
    return (icd.KISI_BRG_PAKET_BAYT - timesync_bayt) * 10 / PX4_BAUD * 1000


ILETIM_FARKI_MS = iletim_farki_ms()

KOMUT_ARALIGI = mavlink2.MAV_CMD_SET_MESSAGE_INTERVAL  # 511
ACK_BEKLEME_S = 1.0
ACK_YINELEME = 3  # spec 6.4 adım 4


def tv1_alanlari(oturum_no: int, sira_no: int) -> icd.KisiBrg:
    """Test vektörü TV1'in alanları (spec 7.2), verilen oturum ve sıra numarasıyla."""
    return icd.KisiBrg(
        icd_surum=icd.ICD_SURUM,
        oturum_no=oturum_no,
        sira_no=sira_no,
        durum=icd.DURUM_GECERLI,
        saat_eslendi=1,
        pi_durum=icd.PI_DURUM_ALGILAMA,
        cekim_s=100,
        cekim_us=250000,
        yas_ms=60,
        algilama_ms=40,
        tilt_deg=-35.0,
        brg_x=0.8,
        brg_y=0.0,
        brg_z=0.6,
        guven=0.87,
        kutu_u0=0.40,
        kutu_v0=0.30,
        kutu_u1=0.55,
        kutu_v1=0.80,
        mesafe_m=math.nan,
    )


TV1_TIME_USEC = 100_250_000


class Tv1Ureteci:
    """Her çağrıda ``sira_no``'su 1 artan TV1 mesajı üretir (spec 6.2, Karar Ö4)."""

    def __init__(self, oturum_no: int | None = None, rastgele: random.Random | None = None) -> None:
        r = rastgele or random.SystemRandom()
        self.oturum_no = oturum_no or r.randint(1, icd.TAM_SAYI_SINIRI - 1)
        self.sira_no = 0
        self.uretilen = 0

    def sonraki(self) -> mavlink2.MAVLink_debug_float_array_message:
        alanlar = tv1_alanlari(self.oturum_no, self.sira_no)
        self.sira_no = (self.sira_no + 1) % icd.TAM_SAYI_SINIRI
        self.uretilen += 1
        return icd.kisi_brg_mesaji(alanlar, TV1_TIME_USEC)


# --- dinle ---------------------------------------------------------------------------------


def mesaj_anahtari(mesaj: mavlink2.MAVLink_message) -> str:
    """Sayım anahtarı: ``kaynak sysid/compid`` + tür (+ 350 için ad/array_id)."""
    tur = mesaj.get_type()
    if mesaj.get_msgId() == icd.MSG_ID_DEBUG_FLOAT_ARRAY:
        ad = mesaj.name.decode() if isinstance(mesaj.name, bytes) else mesaj.name
        tur = f"{tur}[{ad.rstrip(chr(0))}/{mesaj.array_id}]"
    etiket = ""
    if icd.yanki_mi(mesaj):
        etiket = " (yankı)"
    elif mesaj.get_srcComponent() == icd.COMPID_GONDERICI:
        etiket = " (router iletti)"
    return f"{mesaj.get_srcSystem()}/{mesaj.get_srcComponent()} {tur}{etiket}"


@dataclass
class _Sayac:
    adet: int = 0
    ilk: float = 0.0
    son: float = 0.0
    en_uzun_bosluk: float = 0.0


@dataclass
class MesajSayaci:
    """Gelen mesajları anahtara göre sayar (``dinle``)."""

    sayaclar: dict[str, _Sayac] = field(default_factory=dict)
    en_uzun_bosluk_hepsi: float = 0.0
    _son_hepsi: float | None = None

    def ekle(self, mesaj: mavlink2.MAVLink_message, an: float) -> None:
        if self._son_hepsi is not None:
            self.en_uzun_bosluk_hepsi = max(self.en_uzun_bosluk_hepsi, an - self._son_hepsi)
        self._son_hepsi = an
        s = self.sayaclar.setdefault(mesaj_anahtari(mesaj), _Sayac(ilk=an, son=an))
        if s.adet:
            s.en_uzun_bosluk = max(s.en_uzun_bosluk, an - s.son)
        s.adet += 1
        s.son = an

    def ozet(self, sure_s: float) -> str:
        satirlar = [f"{'kaynak / mesaj':<52} {'adet':>7} {'Hz':>7} {'en uzun boşluk [s]':>19}"]
        for anahtar in sorted(self.sayaclar):
            s = self.sayaclar[anahtar]
            hz = s.adet / sure_s if sure_s > 0 else 0.0
            satirlar.append(f"{anahtar:<52} {s.adet:>7} {hz:>7.2f} {s.en_uzun_bosluk:>19.3f}")
        toplam = sum(s.adet for s in self.sayaclar.values())
        satirlar.append(
            f"toplam {toplam} mesaj, {sure_s:.1f} s; herhangi iki mesaj arasındaki en uzun "
            f"boşluk {self.en_uzun_bosluk_hepsi:.3f} s"
        )
        return "\n".join(satirlar)


# --- zaman-olc -----------------------------------------------------------------------------


def px4_timesync_cevabi_mi(mesaj: mavlink2.MAVLink_message, bekleyenler: Iterable[int]) -> bool:
    """Mesaj, bizim sorumuza PX4'ün cevabı mı (kaynak 1/1, ``tc1 ≠ 0``, ``ts1`` bizim)."""
    return (
        mesaj.get_type() == "TIMESYNC"
        and icd.px4_verisi_mi(mesaj)
        and mesaj.tc1 != 0
        and mesaj.ts1 in set(bekleyenler)
    )


@dataclass(frozen=True)
class GidisDonusOzeti:
    adet: int
    kayip: int
    ortanca_ms: float
    yuzde95_ms: float
    en_buyuk_ms: float

    timesync_bayt: int = TIMESYNC_PAKET_BAYT

    @property
    def iletim_farki_ms(self) -> float:
        return iletim_farki_ms(self.timesync_bayt)

    @property
    def hat_gecikmesi_ms(self) -> float:
        """Tek yön hat gecikmesi tahmini: ortanca / 2 + iletim farkı (spec 5.4 Aşama 1)."""
        return self.ortanca_ms / 2 + self.iletim_farki_ms


def gidis_donus_ozeti(
    olcumler_ms: list[float], gonderilen: int, timesync_bayt: int = TIMESYNC_PAKET_BAYT
) -> GidisDonusOzeti:
    """Ortanca, %95'lik değer (en yakın sıra yöntemi) ve en büyük değer."""
    if not olcumler_ms:
        raise ValueError("hiç cevap alınmadı")
    sirali = sorted(olcumler_ms)
    sira95 = max(0, math.ceil(0.95 * len(sirali)) - 1)
    return GidisDonusOzeti(
        adet=len(sirali),
        kayip=gonderilen - len(sirali),
        ortanca_ms=statistics.median(sirali),
        yuzde95_ms=sirali[sira95],
        en_buyuk_ms=sirali[-1],
        timesync_bayt=timesync_bayt,
    )


# --- bağlantı yardımcıları -----------------------------------------------------------------


def _baglan(adres: str, compid: int) -> mavutil.mavfile:
    return mavutil.mavlink_connection(
        adres, source_system=icd.SYSID, source_component=compid, dialect="development"
    )


def _px4_bekle(baglanti: mavutil.mavfile, zaman_asimi_s: float = 30.0) -> None:
    """PX4'ün heartbeat'ini (kaynak 1/1) görene kadar bekler (spec 6.4 adım 3)."""
    bitis = time.monotonic() + zaman_asimi_s
    while time.monotonic() < bitis:
        m = baglanti.recv_match(type="HEARTBEAT", blocking=True, timeout=1)
        if m is not None and icd.px4_verisi_mi(m):
            print("PX4 heartbeat görüldü (kaynak 1/1).")
            return
    raise SystemExit(
        f"HATA: {zaman_asimi_s:.0f} s içinde PX4 heartbeat'i gelmedi. Router ve PX4 çalışıyor mu?"
    )


def _aralik_iste(baglanti: mavutil.mavfile, mesaj_id: int, aralik_us: float) -> int | None:
    """``SET_MESSAGE_INTERVAL`` gönderir, ``COMMAND_ACK`` sonucunu döndürür (yoksa ``None``)."""
    for deneme in range(1, ACK_YINELEME + 1):
        baglanti.mav.command_long_send(
            icd.SYSID, icd.COMPID_PX4, KOMUT_ARALIGI, 0, mesaj_id, aralik_us, 0, 0, 0, 0, 0
        )
        bitis = time.monotonic() + ACK_BEKLEME_S
        while time.monotonic() < bitis:
            ack = baglanti.recv_match(type="COMMAND_ACK", blocking=True, timeout=0.2)
            if ack is not None and icd.px4_verisi_mi(ack) and ack.command == KOMUT_ARALIGI:
                return int(ack.result)
        print(f"  COMMAND_ACK gelmedi (deneme {deneme}/{ACK_YINELEME})")
    return None


def _sonuc_adi(sonuc: int | None) -> str:
    if sonuc is None:
        return "cevap yok"
    enum = mavlink2.enums["MAV_RESULT"]
    return f"{sonuc} ({enum[sonuc].name if sonuc in enum else '?'})"


# --- alt komutlar --------------------------------------------------------------------------


def gonder(args: argparse.Namespace) -> int:
    baglanti = _baglan(args.baglanti, icd.COMPID_GONDERICI)
    _px4_bekle(baglanti)
    if args.heartbeat_istegi:
        sonuc = _aralik_iste(baglanti, mavlink2.MAVLINK_MSG_ID_HEARTBEAT, 200_000)
        print(f"HEARTBEAT 5 Hz isteği: COMMAND_ACK sonucu {_sonuc_adi(sonuc)}")
    if args.yanki_kapat:
        sonuc = _aralik_iste(baglanti, icd.MSG_ID_DEBUG_FLOAT_ARRAY, -1)
        print(f"Yankı kapatma (350 -> -1): COMMAND_ACK sonucu {_sonuc_adi(sonuc)}")

    uretec = Tv1Ureteci()
    print(f"Gönderim başladı: oturum_no {uretec.oturum_no}, {args.hz:g} Hz, {args.sure:g} s")
    baslangic = time.monotonic()
    sonraki_kisi = sonraki_hb = baslangic
    while (simdi := time.monotonic()) - baslangic < args.sure:
        if simdi >= sonraki_hb:
            baglanti.mav.heartbeat_send(
                mavlink2.MAV_TYPE_ONBOARD_CONTROLLER,
                mavlink2.MAV_AUTOPILOT_INVALID,
                0,
                0,
                mavlink2.MAV_STATE_ACTIVE,
            )
            sonraki_hb += 1.0
        if simdi >= sonraki_kisi:
            baglanti.mav.send(uretec.sonraki())
            sonraki_kisi += 1.0 / args.hz
        baglanti.recv_match(blocking=False)  # gelen kutuyu boşalt
        time.sleep(0.002)
    print(f"Gönderilen KISI_BRG: {uretec.uretilen} (son sira_no {uretec.sira_no - 1})")
    return 0


def dinle(args: argparse.Namespace) -> int:
    baglanti = _baglan(f"udpin:{icd.UDP_ADRES}:{args.port}", icd.COMPID_BENCH)
    sayac = MesajSayaci()
    print(f"{args.port} dinleniyor, {args.sure:g} s ...")
    baslangic = time.monotonic()
    while time.monotonic() - baslangic < args.sure:
        m = baglanti.recv_match(blocking=True, timeout=0.5)
        if m is not None and m.get_type() != "BAD_DATA":
            sayac.ekle(m, time.monotonic())
    print(sayac.ozet(time.monotonic() - baslangic))
    return 0


def zaman_olc(args: argparse.Namespace, saat_ns: Callable[[], int] = time.monotonic_ns) -> int:
    baglanti = _baglan(args.baglanti, icd.COMPID_GONDERICI)
    _px4_bekle(baglanti)
    bekleyenler: dict[int, int] = {}
    olcumler: list[tuple[int, float]] = []
    gonderilen = 0
    timesync_bayt = TIMESYNC_PAKET_BAYT
    aralik_ns = int(1e9 / args.hz)
    print(f"TIMESYNC ölçümü: {args.hz:g} Hz, {args.sure:g} s ...")
    baslangic = saat_ns()
    sonraki = baslangic
    bitis = baslangic + int(args.sure * 1e9)
    while (simdi := saat_ns()) < bitis + int(ACK_BEKLEME_S * 1e9):
        if simdi >= sonraki and simdi < bitis:
            soru = mavlink2.MAVLink_timesync_message(0, simdi)
            baglanti.mav.send(soru)
            timesync_bayt = len(soru.get_msgbuf())
            bekleyenler[simdi] = gonderilen
            gonderilen += 1
            sonraki += aralik_ns
        m = baglanti.recv_match(type="TIMESYNC", blocking=True, timeout=0.005)
        if m is not None and px4_timesync_cevabi_mi(m, bekleyenler):
            alis = saat_ns()
            bekleyenler.pop(m.ts1)
            olcumler.append((m.ts1, (alis - m.ts1) / 1e6))
    if args.csv:
        with Path(args.csv).open("w", newline="", encoding="utf-8") as f:
            yazici = csv.writer(f)
            yazici.writerow(["soru_ns", "gidis_donus_ms"])
            yazici.writerows(olcumler)
        print(f"Ham ölçümler: {args.csv} (repoya EKLEMEYİN)")
    ozet = gidis_donus_ozeti([o[1] for o in olcumler], gonderilen, timesync_bayt)
    print(f"Gönderilen soru: {gonderilen}, alınan cevap: {ozet.adet}, kayıp: {ozet.kayip}")
    print(
        f"Gidiş-dönüş [ms]: ortanca {ozet.ortanca_ms:.3f}, %95 {ozet.yuzde95_ms:.3f}, "
        f"en büyük {ozet.en_buyuk_ms:.3f}"
    )
    print(
        f"Hat gecikmesi tahmini [ms]: ortanca / 2 + {ozet.iletim_farki_ms:.3f} (iletim farkı, "
        f"TIMESYNC {ozet.timesync_bayt} bayt) = "
        f"{ozet.hat_gecikmesi_ms:.3f}"
    )
    return 0


def _parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(
        prog="python -m vision.icd_dogrulama",
        description="ICD sürüm 1 doğrulama programı (router üzerinden PX4 ile). "
        "'gonder' ve 'zaman-olc' aynı anda çalıştırılmaz: ikisi de 14601'i kullanır.",
    )
    alt = p.add_subparsers(dest="komut", required=True)
    varsayilan = f"udpin:{icd.UDP_ADRES}:{icd.UDP_GONDERICI}"

    g = alt.add_parser("gonder", help="14601'den 1 Hz heartbeat + 10 Hz KISI_BRG (TV1) gönder")
    g.add_argument("--baglanti", default=varsayilan, help=f"varsayılan {varsayilan}")
    g.add_argument("--sure", type=float, default=30.0, help="saniye (varsayılan 30)")
    g.add_argument("--hz", type=float, default=10.0, help="KISI_BRG sıklığı (varsayılan 10)")
    g.add_argument("--yanki-kapat", action="store_true", help="SET_MESSAGE_INTERVAL(350, -1)")
    g.add_argument(
        "--heartbeat-istegi",
        action="store_true",
        help="HEARTBEAT 5 Hz iste (PX4 v1.17.0'ın reddetmesi beklenir)",
    )
    g.set_defaults(islev=gonder)

    d = alt.add_parser("dinle", help="bir uçtaki mesajları kaynak ve türe göre say")
    d.add_argument("--port", type=int, default=icd.UDP_BENCH, help="varsayılan 14604")
    d.add_argument("--sure", type=float, default=30.0, help="saniye (30 dk testi: 1800)")
    d.set_defaults(islev=dinle)

    z = alt.add_parser("zaman-olc", help="TIMESYNC gidiş-dönüşü ve hat gecikmesi (D14)")
    z.add_argument("--baglanti", default=varsayilan, help=f"varsayılan {varsayilan}")
    z.add_argument("--sure", type=float, default=600.0, help="saniye (varsayılan 600 = 10 dk)")
    z.add_argument("--hz", type=float, default=10.0, help="soru sıklığı (varsayılan 10)")
    z.add_argument("--csv", help="ham ölçümler için dosya (repo DIŞINDA bir yol verin)")
    z.set_defaults(islev=zaman_olc)
    return p


def main(argv: list[str] | None = None) -> int:
    args = _parser().parse_args(argv)
    return args.islev(args)


if __name__ == "__main__":
    sys.exit(main())

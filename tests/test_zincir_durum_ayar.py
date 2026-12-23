"""Vision zinciri (m12): durum yayini (UDP 5610), ayar kanali (UDP 5611), vision_ayar, kayit
istegi (O1), golge karsilastirmasi (O2)."""

import json
import socket
import threading
import time

import pytest

from vision.zincir import ana
from vision.zincir import ayar as vision_ayar
from vision.zincir.bloklar import (
    DosyaYon,
    EnGuvenli,
    GovdeDogrultusuYon,
    GroundTruthKutu,
    KutuDinleyici,
)
from vision.zincir.dongu import Zincir
from vision.zincir.golge import GolgeKarsilastirma
from vision.zincir.komut import istek_gonder
from vision.zincir.sozlesmeler import Kare, Kutu
from vision.zincir.tarif import ayar_kur, depo_koku

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")
ORTA = Kutu(1102.0, 548.0, 1202.0, 748.0, 1.0)


def _bos_kapi():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", 0))
    kapi = s.getsockname()[1]
    s.close()
    return kapi


class SaatliKaynak:
    """Frames on demand; the source's clock is the wall clock."""

    def __init__(self, kamera_bilgisi=None):
        self.kamera_bilgisi = kamera_bilgisi
        self.no = 0

    def ac(self):
        pass

    def al(self, bekle_s, resim_gerekli):
        time.sleep(0.005)
        self.no += 1
        return Kare(time.monotonic(), self.no, 2304, 1296, t_duvar_gelis=time.monotonic())

    def simdi(self):
        return time.monotonic()

    def bak(self):
        pass

    def bitti(self):
        return False

    def sayaclar(self):
        return {"atlanan": 0}

    def kapat(self):
        pass


class KutuAlgilayici:
    ad = "kutular"
    kare_gerekli = False

    def __init__(self, n=1):
        self.n = n

    def algila(self, kare):
        return [Kutu(10.0 * i, 0.0, 10.0 * i + 5.0, 5.0, 0.5) for i in range(self.n - 1)] + [ORTA]


def _ayar(tmp_path, ek="", profil="sim"):
    yol = tmp_path / f"t_{_bos_kapi()}.yaml"
    algilayici = "kusursuz_kutu" if profil == "sim" else "{tur: dosya, yol: /yok.py}"
    yol.write_text(
        f"ad: t\nprofil: {profil}\nalgilayici: {algilayici}\n"
        f"durum: {{adresler: ['127.0.0.1:{_bos_kapi()}', '127.0.0.1:{_bos_kapi()}']}}\n"
        f"komut: {{adres: '127.0.0.1:{_bos_kapi()}'}}\n"
        f"mavlink: {{baglanti: 'udpin:127.0.0.1:{_bos_kapi()}', kalp_atisi_bekle_s: 0.3}}\n" + ek
    )
    return ayar_kur(yol)


def _zincir(tmp_path, ayar, algilayici=None, **anahtarlar):
    klasorler = iter(tmp_path / f"kayit_{_bos_kapi()}_{i}" for i in range(100))

    def kayit_kur(klasor):
        return ana.Kayit(klasor or next(klasorler), {"tarif": "t"})

    z = Zincir(
        ayar,
        anahtarlar.pop("kaynak", SaatliKaynak()),
        algilayici or KutuAlgilayici(),
        EnGuvenli(),
        GovdeDogrultusuYon(SITL),
        yaz=lambda s: None,
        kayit_kur=kayit_kur,
        **anahtarlar,
    )
    z.kayit = kayit_kur(None)
    z.yuz_ac()
    return z


class Calistirici:
    """Runs the chain's loop in a thread (as the program does) for the requests of a test."""

    def __init__(self, zincir):
        self.zincir = zincir
        self.dur = threading.Event()
        self.is_ = threading.Thread(target=self._dongu, daemon=True)

    def _dongu(self):
        while not self.dur.is_set():
            self.zincir.adim()

    def __enter__(self):
        self.is_.start()
        return self

    def __exit__(self, *_):
        self.dur.set()
        self.is_.join(5)
        self.zincir.kapat()


def _dinleyici(adres):
    makine, kapi = adres.split(":")
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind((makine, int(kapi)))
    s.settimeout(2)
    return s


def test_durum_paketi_alanlari_ve_adresler(tmp_path):
    ayar = _ayar(tmp_path)
    alicilar = [_dinleyici(a) for a in ayar["durum"]["adresler"]]
    zincir = _zincir(tmp_path, ayar, KutuAlgilayici(n=25))
    try:
        zincir.adim()
        paketler = [s.recvfrom(65536)[0] for s in alicilar]  # every address of the list
    finally:
        zincir.kapat()
        for s in alicilar:
            s.close()
    assert paketler[0] == paketler[1] and len(paketler[0]) < 8192
    d = json.loads(paketler[0])
    for alan in (
        "surum", "t_kare", "kare_no", "profil", "tarif", "kip", "bloklar", "kutular", "secilen",
        "yon", "hedef_var", "karar", "seq", "yas_ms", "sureler", "sayaclar", "ayarlar", "px4",
        "kamera", "hata", "son_olay", "kayit",
    ):  # fmt: skip
        assert alan in d, alan
    assert (
        d["surum"] == 2 and d["kip"] == "golge" and d["karar"] == "gonder"
    )  # 2: open blocks (K12)
    assert len(d["kutular"]) == 20  # at most 20 boxes
    assert d["bloklar"]["pikselden_yon"].startswith("govde_dogrultusu+sitl.yaml@")
    assert d["px4"] == {"bagli": False, "armed": None}
    assert d["ayarlar"]["gecikme_ms"] == 0 and d["ayarlar"]["her"] == 1


def test_ayar_istekleri_kabul_ret_ve_olaylar(tmp_path):
    ayar = _ayar(tmp_path)
    zincir = _zincir(tmp_path, ayar)
    adres = ayar["komut"]["adres"]
    with Calistirici(zincir):
        cevap = istek_gonder(adres, {"komut": "durum", "no": 7}, 2.0)
        assert cevap["tamam"] is True and cevap["no"] == 7
        assert cevap["ayarlar"]["kip"] == "golge"
        cevap = istek_gonder(adres, {"komut": "ayar", "ad": "gecikme_ms", "deger": 80}, 2.0)
        assert cevap["tamam"] is True and cevap["mesaj"] == "gecikme 80 ms (sonraki kareden)"
        assert cevap["ayarlar"]["gecikme_ms"] == 80
        time.sleep(0.3)
        assert zincir.son_gonderim.yas_ms >= 80.0  # the delay is in the age
        for istek, neden in [
            ({"komut": "ayar", "ad": "her", "deger": 0}, "her 1 ile 30 arasında olmalı"),
            ({"komut": "ayar", "ad": "gecikme_ms", "deger": 5000}, "gecikme 0 ile 1000 ms"),
            ({"komut": "ayar", "ad": "renk", "deger": 1}, "bilinmeyen ayar"),
            ({"komut": "uc"}, "bilinmeyen istek"),
        ]:
            cevap = istek_gonder(adres, istek, 2.0)
            assert cevap["tamam"] is False and neden in cevap["mesaj"]
        assert (
            zincir.bozucu.her == 1 and zincir.bozucu.gecikme_ms == 80
        )  # unchanged by the refusals
    olaylar = (zincir.kayit.klasor / "olaylar.txt").read_text()
    assert "ayar kabul" in olaylar and "ayar ret" in olaylar


def test_kip_etkin_reddi_kapi_dolu_ve_kamera_farkli(tmp_path):
    ayar = _ayar(tmp_path)
    kapi = int(ayar["mavlink"]["baglanti"].rsplit(":", 1)[1])
    tutan = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    tutan.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    tutan.bind(("127.0.0.1", kapi))
    zincir = _zincir(tmp_path, ayar)
    with Calistirici(zincir):
        cevap = istek_gonder(ayar["komut"]["adres"], {"komut": "kip", "kip": "etkin"}, 2.0)
    tutan.close()
    assert cevap["tamam"] is False and f"{kapi} kullanımda" in cevap["mesaj"]
    assert zincir.kip == "golge"
    farkli = SaatliKaynak(kamera_bilgisi=(1280, 720, 900.0, 900.0, 640.0, 360.0))
    zincir = _zincir(tmp_path, _ayar(tmp_path), kaynak=farkli)
    with Calistirici(zincir):
        time.sleep(0.05)
        cevap = istek_gonder(zincir.ayar["komut"]["adres"], {"komut": "kip", "kip": "etkin"}, 2.0)
    assert cevap["tamam"] is False and "farklı" in cevap["mesaj"] and zincir.kip == "golge"


class SahteDinleme:
    """The listening link of the pi profile (armed state only)."""

    gercek = True

    def __init__(self, armed):
        self.armed, self.px4_bagli, self.seq, self.son_t = armed, armed is not None, 0, None

    def ac(self):
        pass

    def oku(self):
        pass

    def kapat(self):
        pass


@pytest.mark.parametrize("armed", [True, None])
def test_takas_kilidi_pi(tmp_path, armed):
    ayar = _ayar(tmp_path, profil="pi")
    zincir = _zincir(tmp_path, ayar, gonderici_kur=lambda: SahteDinleme(armed))
    zincir.baslat()  # pi: the link is opened in the shadow too, to listen
    adres = ayar["komut"]["adres"]
    with Calistirici(zincir):
        cevap = istek_gonder(adres, {"komut": "ayar", "ad": "her", "deger": 1}, 2.0)
        assert cevap["tamam"] is False
        assert cevap["mesaj"] == "Motorlar çalışıyor ya da durum bilinmiyor: değişiklik yapılmaz"
        assert istek_gonder(adres, {"komut": "kip", "kip": "golge"}, 2.0)["tamam"] is True
        assert istek_gonder(adres, {"komut": "durum"}, 2.0)["tamam"] is True


def test_vision_ayar_yavas_isi_daha_uzun_bekler(tmp_path, monkeypatch):
    """A block or a model is tried and started before the answer (30 s at most, tarif.py)."""
    beklenen = []
    monkeypatch.setattr(
        vision_ayar, "istek_gonder", lambda adres, istek, sure: beklenen.append(sure)
    )
    for argumanlar in (["gecikme", "80"], ["model", str(tmp_path / "m.onnx")], ["geri_al"]):
        assert vision_ayar.main(argumanlar, adres="127.0.0.1:1") == 2
    assert beklenen == [15.0, 45.0, 45.0]


def test_vision_ayar_komutu(tmp_path, capsys):
    bos = f"127.0.0.1:{_bos_kapi()}"
    assert vision_ayar.main(["gecikme", "80"], adres=bos, sure_s=0.3) == 2
    assert "cevap vermiyor" in capsys.readouterr().err
    ayar = _ayar(tmp_path)
    zincir = _zincir(tmp_path, ayar, GroundTruthKutu(KutuDinleyici(), 0.5, 0.01))
    adres = ayar["komut"]["adres"]
    with Calistirici(zincir):
        assert vision_ayar.main([], adres=adres, sure_s=2) == 0
        cikti = capsys.readouterr().out
        assert "shadow mode" in cikti and "gecikme 0 ms" in cikti and "görünen 0,5" in cikti
        assert vision_ayar.main(["gecikme", "80"], adres=adres, sure_s=2) == 0
        assert "Tamam: gecikme 80 ms (sonraki kareden)" in capsys.readouterr().out
        assert vision_ayar.main(["her", "0"], adres=adres, sure_s=2) == 1
        assert "HATA: her 1 ile 30 arasında olmalı" in capsys.readouterr().out
        assert vision_ayar.main(["gorunen", "0,7"], adres=adres, sure_s=2) == 0  # Turkish comma
        assert "Tamam: görünen 0,70 (sonraki kareden)" in capsys.readouterr().out
        assert zincir.algilayici.gorunen_esigi == 0.7
        assert vision_ayar.main(["uc", "1"], adres=adres, sure_s=2) == 2


def test_vision_ayar_yardim(capsys):
    """--help / -h: the usage on stdout, exit 0, no chain needed; a wrong command still exits 2."""
    bos = f"127.0.0.1:{_bos_kapi()}"
    for secenek in ("--help", "-h"):
        assert vision_ayar.main([secenek], adres=bos, sure_s=0.3) == 0
        cikti = capsys.readouterr()
        assert cikti.out.startswith("Kullanım: vision_ayar [") and cikti.err == ""
    for yanlis in (["--help", "fazla"], ["uc", "1"], ["uc"]):
        assert vision_ayar.main(yanlis, adres=bos, sure_s=0.3) == 2
        assert capsys.readouterr().err.startswith("HATA: Kullanım: vision_ayar [")


def test_kayit_istegi_klasor_degisir_sira_surer(tmp_path):
    ayar = _ayar(tmp_path)
    zincir = _zincir(tmp_path, ayar)
    adres = ayar["komut"]["adres"]
    eski = zincir.kayit.klasor
    deneme = tmp_path / "denemeler" / "d1"
    with Calistirici(zincir):
        time.sleep(0.1)
        seq_once = zincir.golge_gonderici.seq
        cevap = istek_gonder(adres, {"komut": "kayit", "klasor": str(deneme)}, 2.0)
        assert cevap["tamam"] is True and str(deneme) in cevap["mesaj"]
        time.sleep(0.1)
        assert zincir.kayit.klasor == deneme
        cevap = istek_gonder(adres, {"komut": "kayit", "klasor": str(eski)}, 2.0)  # has the files
        assert cevap["tamam"] is False and "ezilmez" in cevap["mesaj"]
        assert zincir.kayit.klasor == deneme
        cevap = istek_gonder(adres, {"komut": "kayit", "klasor": None}, 2.0)
        assert cevap["tamam"] is True and zincir.kayit.klasor not in (eski, deneme)
    satirlar = (deneme / "af_los.csv").read_text().splitlines()[1:]
    assert int(satirlar[0].split(",")[0]) > seq_once  # the counter went on, not from 1
    for klasor in (eski, deneme):
        assert {"tarif.yaml", "algilama.csv", "af_los.csv", "olaylar.txt"} <= {
            p.name for p in klasor.iterdir()
        }
    assert "kayıt klasörü değişti" in (eski / "olaylar.txt").read_text()


def test_golge_karsilastirmasi_ve_uyari(tmp_path):
    egimsiz = tmp_path / "yon_egimsiz.py"
    egimsiz.write_text(
        "import math\n"
        "def piksel_to_yon(u, v, kamera):\n"
        "    x, y, z = 1.0, (u - kamera['cx']) / kamera['fx'], (v - kamera['cy']) / kamera['fy']\n"
        "    n = math.sqrt(x * x + y * y + z * z)\n"
        "    return x / n, y / n, z / n\n"
    )
    dinleyici = KutuDinleyici()
    m10 = GovdeDogrultusuYon(SITL)
    golge = GolgeKarsilastirma(
        dinleyici, m10, uyari_deg=1.0, pencere_s=10.0, en_az=10, bekleme_s=0.01
    )
    kare = Kare(1.0, 1, 2304, 1296)
    dinleyici.ekle(1.0, [1102.0, 548.0, 1202.0, 748.0, 1.0])
    assert golge.fark(kare, m10.yon(ORTA)) == pytest.approx(0.0, abs=1e-9)
    yanlis = DosyaYon(str(egimsiz), m10.kamera)
    assert golge.fark(kare, yanlis.yon(ORTA)) == pytest.approx(35.0, abs=0.01)
    assert golge.fark(kare, None) is None  # no direction in this frame
    dinleyici.ekle(2.0, [-30.0, 548.0, 70.0, 748.0, 0.7])  # not all of it in the picture
    assert golge.fark(Kare(2.0, 2, 2304, 1296), m10.yon(ORTA)) is None
    assert golge.fark(Kare(3.0, 3, 2304, 1296), m10.yon(ORTA)) is None  # no box came
    olaylar = [golge.ekle(10.0 + 0.1 * i, 35.0) for i in range(12)]
    assert [o for o in olaylar if o] == [olaylar[9]]  # one warning, at the 10th value
    assert golge.uyari is True and golge.ortanca == pytest.approx(35.0)
    assert "UYARI" in olaylar[9]
    sonra = [golge.ekle(30.0 + 0.1 * i, 0.0) for i in range(12)]  # the old values left the window
    assert golge.uyari is False and sum(1 for o in sonra if o) == 1

    # in the chain: the status has golge_fark_deg with a box topic (sim), not without one (pi)
    class SabitKaynak(SaatliKaynak):
        def al(self, bekle_s, resim_gerekli):
            self.no += 1
            return Kare(5.0 + 0.033 * self.no, self.no, 2304, 1296, t_duvar_gelis=time.monotonic())

        def simdi(self):
            return 5.0 + 0.033 * self.no + 0.02

    for n in range(1, 4):
        dinleyici.ekle(5.0 + 0.033 * n, [1102.0, 548.0, 1202.0, 748.0, 1.0])
    ayar = _ayar(tmp_path)
    alici = _dinleyici(ayar["durum"]["adresler"][0])
    zincir = _zincir(tmp_path, ayar, GroundTruthKutu(dinleyici, 0.5, 0.05), kaynak=SabitKaynak())
    zincir.golge = GolgeKarsilastirma(dinleyici, m10, 1.0, 10.0, 10, 0.05)
    try:
        zincir.adim()
        d = json.loads(alici.recvfrom(65536)[0])
    finally:
        zincir.kapat()
        alici.close()
    assert d["golge_fark_deg"] == pytest.approx(0.0, abs=1e-9)
    assert d["golge_uyari"] is False and d["golge_ortanca_deg"] is None
    ayar_pi = _ayar(tmp_path, profil="pi")
    alici = _dinleyici(ayar_pi["durum"]["adresler"][0])
    zincir = _zincir(tmp_path, ayar_pi, gonderici_kur=lambda: SahteDinleme(False))
    try:
        zincir.adim()
        d = json.loads(alici.recvfrom(65536)[0])
    finally:
        zincir.kapat()
        alici.close()
    assert "golge_fark_deg" not in d


def test_sim_profili_durumu_sim_kayita_da_yollar(tmp_path):
    """In the sim (spec §25) the status goes to the interface (5610, first) and to sim_kayit
    (5614: the Vision slots of the trial card); the pi profile is unchanged."""
    yol = tmp_path / "t.yaml"
    yol.write_text("ad: t\nprofil: sim\nalgilayici: kusursuz_kutu\n")
    assert ayar_kur(yol)["durum"]["adresler"] == ["127.0.0.1:5610", "127.0.0.1:5614"]
    yol.write_text("ad: t\nprofil: pi\nalgilayici: {tur: dosya, yol: /yok.py}\n")
    assert ayar_kur(yol)["durum"]["adresler"] == ["127.0.0.1:5610"]

"""Vision zinciri (m12) GG7: durum mesaji surum 2 (acik bloklar, K12): yuvalar, gercek,
8 KB."""

import json
import socket
import time

from vision.zincir import ana
from vision.zincir.bloklar import EnGuvenli, KusursuzKutu, KutuDinleyici, OrtatepeM10Yon
from vision.zincir.dongu import Zincir
from vision.zincir.durum import EN_BUYUK_PAKET, DurumYayini, durum_paketi
from vision.zincir.slotlar import SLOT_ANAHTARLARI, SLOTLAR
from vision.zincir.sozlesmeler import Kare, Kutu
from vision.zincir.tarif import ayar_kur, depo_koku

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")
ORTA = Kutu(1102.0, 548.0, 1202.0, 748.0, 1.0)
SURUM_1 = (
    "surum", "t_kare", "kare_no", "profil", "tarif", "kip", "gecis", "bloklar", "kutular",
    "secilen", "yon", "hedef_var", "karar", "seq", "yas_ms", "sureler", "sayaclar", "ayarlar",
    "px4", "kamera", "hata", "son_olay", "kayit",
)  # fmt: skip


def _bos_kapi():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", 0))
    kapi = s.getsockname()[1]
    s.close()
    return kapi


class Kaynak:
    """Frames on demand at 30 a second of the source's clock (the clock is the frames')."""

    def __init__(self):
        self.kamera_bilgisi = None
        self.no = 0
        self.t = 100.0

    def ac(self):
        pass

    def al(self, bekle_s, resim_gerekli):
        self.no += 1
        self.t += 1 / 30
        return Kare(self.t, self.no, 2304, 1296, atlanan=1, t_duvar_gelis=time.monotonic())

    def simdi(self):
        return self.t + 0.02

    def bak(self):
        pass

    def bitti(self):
        return False

    def sayaclar(self):
        return {"atlanan": 0}

    def kapat(self):
        pass


class Algilayici:
    ad = "kutular"
    tur = "dosya"
    kare_gerekli = False

    def __init__(self, n=1, hata=False):
        self.n, self.hata = n, hata

    def algila(self, kare):
        if self.hata:
            raise RuntimeError("bozuk kare " + "x" * 3000)
        return [Kutu(10.0 * i, 0.0, 10.0 * i + 5.0, 5.0, 0.5) for i in range(self.n - 1)] + [ORTA]


def _ayar(tmp_path, ek="", profil="sim"):
    yol = tmp_path / f"t_{_bos_kapi()}.yaml"
    algilayici = "kusursuz_kutu" if profil == "sim" else "{tur: dosya, yol: /yok.py}"
    yol.write_text(
        f"ad: t\nprofil: {profil}\nalgilayici: {algilayici}\n"
        f"durum: {{adresler: ['127.0.0.1:{_bos_kapi()}']}}\n"
        f"komut: {{adres: '127.0.0.1:{_bos_kapi()}'}}\n"
        f"mavlink: {{baglanti: 'udpin:127.0.0.1:{_bos_kapi()}'}}\n" + ek
    )
    return ayar_kur(yol)


def _zincir(tmp_path, ayar, algilayici=None):
    z = Zincir(
        ayar,
        Kaynak(),
        algilayici or Algilayici(),
        EnGuvenli(),
        OrtatepeM10Yon(SITL),
        yaz=lambda s: None,
    )
    z.kayit = ana.Kayit(tmp_path / f"kayit_{_bos_kapi()}", {"tarif": "t"})
    return z


def _slot(paket, ad):
    return next(s for s in paket["yuvalar"] if s["slot"] == ad)


def test_surum_2_eski_alanlar_ve_slot_anahtarlari(tmp_path):
    zincir = _zincir(tmp_path, _ayar(tmp_path))
    try:
        zincir.adim()
        paket = durum_paketi(zincir)
    finally:
        zincir.kapat()
    for alan in SURUM_1:
        assert alan in paket, alan  # every field of version 1 is still there
    assert paket["surum"] == 2
    assert [s["slot"] for s in paket["yuvalar"]] == list(SLOTLAR) == [
        "kare_kaynagi", "algilayici", "hedef_secici", "pikselden_yon", "bozucu", "gonderici",
    ]  # fmt: skip
    for s in paket["yuvalar"]:
        assert set(SLOT_ANAHTARLARI) <= set(s), s["slot"]
        assert s["status"] in ("running", "warning", "no_data", "stopped", "off")
        assert s["metrikler"]["window_s"] == 30
    assert "model" in _slot(paket, "algilayici") and _slot(paket, "gonderici")["mode"] == "shadow"
    assert paket["gercek"] == {"box": False, "direction": False}


def test_secenek_ad_ayar_ve_giren_cikan(tmp_path):
    zincir = _zincir(tmp_path, _ayar(tmp_path), Algilayici(n=3))
    try:
        sonuc = zincir.adim()
        paket = durum_paketi(zincir)
    finally:
        zincir.kapat()
    k = _slot(paket, "kare_kaynagi")
    assert k["option"] == "gz" and k["output"] == {
        "frame": sonuc.kare.kare_no, "t": round(sonuc.kare.t_cekim, 4), "size": [2304, 1296],
        "dropped": 1,
    }  # fmt: skip
    a = _slot(paket, "algilayici")
    assert a["option"] == "dosya" and a["name"] == "kutular"
    assert a["input"] == {"frame": sonuc.kare.kare_no} and a["output"] == {"boxes": 3}
    assert a["ms"] is not None and a["status"] == "running"
    h = _slot(paket, "hedef_secici")
    assert h["option"] == "en_guvenli" and h["output"] == {
        "selected": paket["secilen"], "box": paket["kutular"][paket["secilen"]],
    }  # fmt: skip  # the box itself goes on (blok_io, 12.12)
    y = _slot(paket, "pikselden_yon")
    assert y["option"] == "govde_dogrultusu" and y["name"].startswith("govde_dogrultusu+sitl.yaml@")
    assert y["input"] == {"uv": [1152.0, 648.0]}
    assert abs(y["output"]["down_deg"] - 35.0) < 0.01 and abs(y["output"]["right_deg"]) < 0.01
    b = _slot(paket, "bozucu")
    assert b["option"] == "gecikme_her" and b["status"] == "off"
    assert b["ayarlar"] == {"gecikme_ms": 0.0, "her": 1}
    # the disturber's in and out and the AF_LOS (blok_io, 12.12): off, the same goes through
    t = round(sonuc.kare.t_cekim, 4)
    assert b["input"] == {"t": t, "dir": y["output"]["dir"], "target": True}
    assert b["output"] == {"queued": 0, "dir": y["output"]["dir"], "target": True, "t": t}
    g = _slot(paket, "gonderici")
    assert g["option"] == "af_los" and g["ayarlar"] == {"en_eski_s": 0.5}
    assert g["output"]["seq"] == 1 and g["output"]["target"] == 1
    assert g["output"]["data"][:3] == y["output"]["dir"] and g["output"]["data"][4:] == [1.0, 1.0]


def test_durumlar_bozucu_hata_ve_durdu(tmp_path):
    ayar = _ayar(tmp_path, "bozucu: {gecikme_ms: 40}\n")
    zincir = _zincir(tmp_path, ayar, Algilayici(hata=True))
    try:
        zincir.adim()
        paket = durum_paketi(zincir)
        assert _slot(paket, "bozucu")["status"] == "running"
        a = _slot(paket, "algilayici")
        assert a["status"] == "warning" and "bozuk kare" in a["reason"]
        assert len(a["reason"]) <= 200
        for _ in range(40):  # > 1 s of failed frames on the source's clock
            zincir.adim()
        paket = durum_paketi(zincir)
    finally:
        zincir.kapat()
    assert paket["karar"] == "durdu"
    assert _slot(paket, "algilayici")["status"] == "stopped"
    assert _slot(paket, "gonderici")["status"] == "stopped"
    assert _slot(paket, "hedef_secici")["status"] == "running"


def test_en_kotu_durumda_paket_8_kb(tmp_path):
    zincir = _zincir(tmp_path, _ayar(tmp_path), Algilayici(n=25))
    zincir.algilayici.kart = {
        "classes": [f"sinif_adi_{i:02d}_uzun" for i in range(80)], "classes_n": 80, "class": 0,
        "input": [384, 640],
    }  # fmt: skip
    kapi = _bos_kapi()
    alici = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    alici.bind(("127.0.0.1", kapi))
    alici.settimeout(2)
    yayin = DurumYayini([f"127.0.0.1:{kapi}"])
    try:
        zincir.adim()
        paket = durum_paketi(zincir)
        veri = json.dumps(paket, ensure_ascii=False, separators=(",", ":")).encode()
        assert len(veri) <= EN_BUYUK_PAKET  # 20 boxes and an 80-class model fit without cutting
        assert len(paket["kutular"]) == 20
        assert len(_slot(paket, "algilayici")["model"]["classes"]) == 80
        paket["hata"] = "ç" * 9000  # a long error: cut in the order of the spec
        yayin.gonder(paket)
        gelen = json.loads(alici.recvfrom(65536)[0])
    finally:
        zincir.kapat()
        yayin.kapat()
        alici.close()
    assert len(json.dumps(gelen, ensure_ascii=False, separators=(",", ":")).encode()) <= 8192
    assert len(gelen["kutular"]) == 5 and len(gelen["hata"]) == 200
    assert len(gelen["yuvalar"]) == 6


def test_kusursuz_kutu_sekiz_degerli_mesaji_okur(tmp_path):
    dinleyici = KutuDinleyici()
    kutu = KusursuzKutu(dinleyici, 0.5, 0.01)
    kare = Kare(10.0, 1, 2304, 1296)
    dinleyici.ekle(10.0, [1102.0, 548.0, 1202.0, 748.0, 1.0, 0.82, 0.0, 0.57])
    assert kutu.algila(kare) == [ORTA]  # the first five numbers, also of an 8-number message
    assert dinleyici.yonlu_mu()


def test_pi_profilinde_ground_truth_yok(tmp_path):
    ayar = _ayar(tmp_path, profil="pi")
    zincir = _zincir(tmp_path, ayar)
    try:
        zincir.adim()
        paket = durum_paketi(zincir)
    finally:
        zincir.kapat()
    assert paket["gercek"] == {"box": False, "direction": False}
    assert _slot(paket, "bozucu")["status"] == "off"
    assert "kapalı" in _slot(paket, "bozucu")["reason"]
    assert all(s["gercek"] is False for s in paket["yuvalar"])

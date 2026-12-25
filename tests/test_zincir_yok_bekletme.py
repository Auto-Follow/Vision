"""Vision zinciri (m12): gonderici.yok_bekletme_s — "hedef yok" ancak insan o kadar sure
bulunamayinca gider; varsayilan (anahtar yok ya da 0) bugunku davranis."""

import pytest
from test_zincir_slotlar import Algilayici, _ayar, _zincir

from vision.zincir.sozlesmeler import Kutu
from vision.zincir.tarif import TarifError

ORTA = Kutu(1102.0, 548.0, 1202.0, 748.0, 1.0)
BEKLETME = "gonderici: {yok_bekletme_s: 0.3}\n"


class Sirayla(Algilayici):
    """A box in the frames marked with 1."""

    def __init__(self, dizi):
        super().__init__()
        self.dizi = iter(dizi)

    def algila(self, kare):
        return [ORTA] if next(self.dizi) else []


def _kararlar(tmp_path, dizi, ek=""):
    zincir = _zincir(tmp_path, _ayar(tmp_path, ek), Sirayla(dizi))
    try:
        sonuclar = [zincir.adim() for _ in dizi]
        return [s.karar for s in sonuclar], zincir.golge_gonderici.seq
    finally:
        zincir.kapat()


@pytest.mark.parametrize("ek", ["", "gonderici: {yok_bekletme_s: 0}\n"])
def test_varsayilanda_her_hedefsiz_kare_hedef_yok_gonderir(tmp_path, ek):
    kararlar, giden = _kararlar(tmp_path, [1, 0, 1, 0, 0], ek)
    assert kararlar == ["gonder", "yok", "gonder", "yok", "yok"]
    assert giden == 5


def test_kisa_boslukta_hic_mesaj_gitmez(tmp_path):
    kararlar, giden = _kararlar(tmp_path, [1, 0, 0, 1, 0, 1], BEKLETME)
    assert kararlar == ["gonder", "bekle", "bekle", "gonder", "bekle", "gonder"]
    assert giden == 3  # no message for the frames without a box


def test_sure_dolunca_hedef_yok_gider_ve_surer(tmp_path):
    kararlar, _ = _kararlar(tmp_path, [1] + [0] * 14, BEKLETME)  # 30 frames a second
    ilk = kararlar.index("yok")
    assert ilk in (9, 10)  # 0.3 s after the last frame with a box
    assert set(kararlar[1:ilk]) == {"bekle"} and set(kararlar[ilk:]) == {"yok"}


def test_hic_bulunmadiysa_bekletme_yok(tmp_path):
    assert _kararlar(tmp_path, [0, 0, 1], BEKLETME)[0] == ["yok", "yok", "gonder"]


def test_gecmis_unutulunca_bekletme_de_unutulur(tmp_path):
    zincir = _zincir(tmp_path, _ayar(tmp_path, BEKLETME), Sirayla([1, 0, 0]))
    try:
        assert [zincir.adim().karar for _ in range(2)] == ["gonder", "bekle"]
        zincir._gecmisi_unut()  # the simulation was started again, or a jump in a playback
        zincir.kaynak.t = 5.0
        assert zincir.adim().karar == "yok"
    finally:
        zincir.kapat()


@pytest.mark.parametrize("deger", ["-0.1", "1.5", "evet"])
def test_gecersiz_sure_reddedilir(tmp_path, deger):
    with pytest.raises(TarifError, match="yok_bekletme_s"):
        _ayar(tmp_path, f"gonderici: {{yok_bekletme_s: {deger}}}\n")

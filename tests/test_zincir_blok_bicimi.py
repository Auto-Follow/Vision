"""Vision zinciri (m12) ve arayuz (m20): blok kartlarinin girdi / cikti bicimi.

Bir blogun kodu degisse bile zincirin neden bozulmadigini gosterir. Bir okun bicimi (alanlar,
birimler, siklik, nasil tasindigi) onu ureten blogun output'unda bir kez yazilir; alan blogun
input'u yalniz nereden geldigini soyler (from). Bu testler kartin koddan geri kalmadigini denetler:
her canli yol ve her alan, GERCEK zincirin (sahte kaynak, gercek dongu, m10' oldugu gibi)
yolladigi durum paketinde var; AF_LOS'un alti sayisi gondericinin af_los_verisi'yle ayni; kutunun
alanlari Kutu'nunkiyle ayni sirada.
"""

import dataclasses
import math
import socket
import time

import pytest
import yaml

from vision.zincir import ana
from vision.zincir.bloklar import EnGuvenli, GovdeDogrultusuYon
from vision.zincir.dongu import Zincir
from vision.zincir.durum import durum_paketi
from vision.zincir.gonderici import af_los_verisi
from vision.zincir.katalog import (
    KatalogError,
    bicim_denetle,
    canli_deger,
    kart_oku,
    katalog_klasoru,
    katalog_oku,
)
from vision.zincir.slotlar import SLOTLAR
from vision.zincir.sozlesmeler import Kare, Kutu, kutu_denetle, yon_denetle
from vision.zincir.tarif import ayar_kur, depo_koku

SITL = str(depo_koku() / "config" / "kamera" / "sitl.yaml")
# the slots of Autopilot's catalogue (tez/sim/bloklar/): a Vision input may come from one of them;
# their cards are not read here (rule 7: the repositories do not depend on each other)
AUTOPILOT_SLOTLARI = {
    "takip_modu", "dron", "dunya_insan", "rota", "ground_truth", "kayit", "konum_kaynagi",
}  # fmt: skip
ORTA = Kutu(1102.0, 548.0, 1202.0, 748.0, 0.9)


def _bos_kapi():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", 0))
    kapi = s.getsockname()[1]
    s.close()
    return kapi


class Kaynak:
    """Frames on demand at 30 a second of the source's clock."""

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

    def __init__(self, n=3):
        self.n = n

    def algila(self, kare):
        return [Kutu(10.0 * i, 0.0, 10.0 * i + 5.0, 5.0, 0.5) for i in range(self.n - 1)] + (
            [ORTA] if self.n else []
        )


def _paket(tmp_path, n=3, kare_sayisi=2):
    """The status packet of a real chain after kare_sayisi frames (shadow mode, no PX4)."""
    yol = tmp_path / f"t_{_bos_kapi()}.yaml"
    yol.write_text(
        "ad: t\nprofil: sim\nalgilayici: kusursuz_kutu\n"
        f"durum: {{adresler: ['127.0.0.1:{_bos_kapi()}']}}\n"
        f"komut: {{adres: '127.0.0.1:{_bos_kapi()}'}}\n"
        f"mavlink: {{baglanti: 'udpin:127.0.0.1:{_bos_kapi()}'}}\n"
    )
    bloklar = (Kaynak(), Algilayici(n), EnGuvenli(), GovdeDogrultusuYon(SITL))
    z = Zincir(ayar_kur(yol), *bloklar, yaz=lambda s: None)
    z.kayit = ana.Kayit(tmp_path / f"kayit_{_bos_kapi()}", {"tarif": "t"})
    try:
        for _ in range(kare_sayisi):
            z.adim()
        return durum_paketi(z), z.son_gonderim
    finally:
        z.kapat()


def _kok(paket, slot):
    """The live root of a Vision slot, as the interface makes it: the packet, its slot as "slot"."""
    return {**paket, "slot": next(s for s in paket["yuvalar"] if s["slot"] == slot)}


def _canli(uc, kok):
    """(found, value) of an end's live path; "x.*" is the list at x (a list of records)."""
    yol = uc["live"].removesuffix(".*")
    return canli_deger(kok, yol)


def _uclar():
    """Every end of the Vision cards that has a live path: (slot, side, end)."""
    return [
        (slot, taraf, kart[taraf])
        for slot, kart in katalog_oku().items()
        for taraf in ("input", "output")
        if "live" in kart[taraf]
    ]


# --- the schema -----------------------------------------------------------------------------------


def test_her_cikisin_bicimi_ve_her_girisin_kaynagi_yazili():
    for slot, kart in katalog_oku().items():
        cikti, girdi = kart["output"], kart["input"]
        for anahtar in ("carrier", "hz", "rule", "fields"):
            assert anahtar in cikti, (slot, "output", anahtar)
        assert ("live" in cikti) != ("no_live" in cikti), slot  # live or why not, never both
        assert "from" in girdi and "from" not in cikti, slot
        kaynaklar = [k if isinstance(k, str) else k["slot"] for k in girdi["from"]]
        assert set(kaynaklar) <= set(SLOTLAR) | AUTOPILOT_SLOTLARI, slot
        ilk = girdi["from"][0] if girdi["from"] else None
        kendi = ilk is None or (isinstance(ilk, dict) and "via" in ilk)
        if kendi:  # the chain changes the value on the way, or nothing makes it: own format
            for anahtar in ("carrier", "fields"):
                assert anahtar in girdi, (slot, "input", anahtar)
            assert ("live" in girdi) != ("no_live" in girdi), slot
        for uc in (girdi, cikti):
            for alan in uc.get("fields", []):
                assert alan["unit"], (slot, alan["name"])


def test_vision_icindeki_oklarin_turu_ayni_ya_da_donusumu_yazili():
    katalog = katalog_oku()
    for slot, kart in katalog.items():
        for kaynak in kart["input"]["from"]:
            ad = kaynak if isinstance(kaynak, str) else kaynak["slot"]
            if ad not in katalog:
                continue  # an Autopilot block: the interface checks it with both catalogues
            ayni = katalog[ad]["output"]["kind"] == kart["input"]["kind"]
            assert ayni or (isinstance(kaynak, dict) and "via" in kaynak), (ad, "→", slot)


def test_zincir_sirasi_oklarla_ayni():
    """The pipeline's order is the arrows' order: every Vision block takes from the one before."""
    katalog = katalog_oku()
    for once, sonra in zip(SLOTLAR, SLOTLAR[1:], strict=False):
        ilk = katalog[sonra]["input"]["from"][0]
        assert (ilk if isinstance(ilk, str) else ilk["slot"]) == once, sonra


def _girdili(kart):
    """The card's first option with an input of its own (options[].input): that input."""
    girdi = {"from": ["ground_truth"], "signal": "gerçek kutu", "link": "gz topic /a"}
    kart["options"][0]["input"] = girdi
    return girdi


@pytest.mark.parametrize(
    "bozma, neden",
    [
        (lambda k: k["output"].update(renk="mavi"), "output.renk bilinmeyen anahtar"),
        (lambda k: k["output"].update(**{"from": ["kare_kaynagi"]}), "output.from olmaz"),
        (lambda k: k["input"]["from"].append({"when": "x"}), r"input.from\[2\].slot eksik"),
        (lambda k: k["output"]["fields"][0].pop("unit"), r"output.fields\[0\].unit eksik"),
        (lambda k: k["output"]["fields"][0].update(renk=1), r"fields\[0\].renk bilinmeyen"),
        (lambda k: k["output"].update(no_live="x"), "live ile no_live birlikte olmaz"),
        (lambda k: k["output"].update(hz=0), "hz 0'dan büyük"),
        (lambda k: k["output"].update(live="kutular.*.0"), r"live: \* yalnız sonda"),
        (lambda k: k["output"]["fields"].append(dict(k["output"]["fields"][0])), "iki kez"),
        (lambda k: k["output"].update(signal="x" * 41), "signal en çok 40 karakter"),
        (lambda k: k["output"].update(link=3), "output.link türü yanlış"),
        (lambda k: k["output"].update(lamp_empty="x" * 13), "lamp_empty en çok 12 karakter"),
        (lambda k: k["input"].update(lamp_empty="kutu yok"), "lamp_empty yalnız empty ile"),
        (lambda k: k["output"].update(lamp_note=True), "output.lamp_note türü yanlış"),
        (lambda k: _girdili(k).update(renk=1), r"options\[0\].input.renk bilinmeyen anahtar"),
        (lambda k: _girdili(k).pop("link"), r"options\[0\].input.link eksik"),
        (lambda k: _girdili(k).update(signal="x" * 41), r"options\[0\].input.signal en çok 40"),
        (lambda k: _girdili(k)["from"].append({"when": "x"}), r"options\[0\].input.from\[1\].slot"),
    ],
)
def test_bozuk_uc_turkce_hata(tmp_path, bozma, neden):
    kart = yaml.safe_load((katalog_klasoru() / "algilayici.yaml").read_text(encoding="utf-8"))
    bozma(kart)
    yol = tmp_path / "algilayici.yaml"
    yol.write_text(yaml.safe_dump(kart, allow_unicode=True), encoding="utf-8")
    with pytest.raises(KatalogError, match=neden):
        kart_oku(yol)


def test_eski_kisa_uc_hala_okunur(tmp_path):
    """A card of before (input/output with kind and text only) is still read: the new keys are
    optional for the reader; the tests above ask them of our own cards."""
    kart = yaml.safe_load((katalog_klasoru() / "algilayici.yaml").read_text(encoding="utf-8"))
    kart["input"] = {"kind": "frame", "text": "kare"}
    kart["output"] = {"kind": "boxes", "text": "kutular"}
    yol = tmp_path / "algilayici.yaml"
    yol.write_text(yaml.safe_dump(kart, allow_unicode=True), encoding="utf-8")
    assert kart_oku(yol)["output"] == {"kind": "boxes", "text": "kutular"}


# --- the cards against the real chain -------------------------------------------------------------


def test_her_canli_yol_gercek_durum_paketinde_ve_bicime_uyar(tmp_path):
    paket, _ = _paket(tmp_path)
    uclar = _uclar()
    assert {(s, t) for s, t, _ in uclar} >= {
        ("kare_kaynagi", "output"), ("algilayici", "output"), ("hedef_secici", "output"),
        ("pikselden_yon", "input"), ("pikselden_yon", "output"), ("bozucu", "input"),
        ("bozucu", "output"), ("gonderici", "output"),
    }  # fmt: skip
    for slot, taraf, uc in uclar:
        bulundu, deger = _canli(uc, _kok(paket, slot))
        assert bulundu and deger is not None, (slot, taraf, uc["live"])
        kayitlar = deger if uc["live"].endswith(".*") else [deger]
        assert kayitlar, (slot, taraf)
        for kayit in kayitlar:
            for alan in uc["fields"]:
                if "key" in alan:
                    var, _ = canli_deger(kayit, str(alan["key"]))
                    assert var, (slot, taraf, alan["name"], kayit)
        assert bicim_denetle(uc, deger) is None, (slot, taraf, deger)


def test_kutu_ve_yon_kodun_kendi_denetiminden_gecer(tmp_path):
    """What the card calls a box and a direction is what the chain's own checks take."""
    paket, _ = _paket(tmp_path)
    for kutu in paket["kutular"]:
        kutu_denetle(kutu, 2304, 1296)
    secilen = _kok(paket, "hedef_secici")["slot"]["output"]["box"]
    assert kutu_denetle(secilen, 2304, 1296) == Kutu(*ORTA.demet())
    yon_denetle(_kok(paket, "pikselden_yon")["slot"]["output"]["dir"])
    yon_denetle(_kok(paket, "bozucu")["slot"]["output"]["dir"])


def test_kutunun_alanlari_kutu_sinifinin_alanlariyla_ayni_sirada():
    katalog = katalog_oku()
    alanlar = [f.name for f in dataclasses.fields(Kutu)]
    for slot in ("algilayici", "hedef_secici"):
        uc = katalog[slot]["output"]
        assert [a["name"] for a in uc["fields"]] == alanlar, slot
        assert [a["key"] for a in uc["fields"]] == list(range(len(alanlar))), slot
    kare = {f.name for f in dataclasses.fields(Kare)}
    assert {a["name"] for a in katalog["kare_kaynagi"]["output"]["fields"]} <= kare


def test_af_los_alanlari_gondericinin_gercek_mesajiyla_ayni(tmp_path):
    paket, gonderim = _paket(tmp_path)
    uc = katalog_oku()["gonderici"]["output"]
    veri = _kok(paket, "gonderici")["slot"]["output"]["data"]
    gercek = af_los_verisi(gonderim.yon, gonderim.yas_ms, gonderim.seq, gonderim.hedef_var)
    assert len(veri) == uc["len"] == 6
    assert veri == pytest.approx(gercek[:6], abs=1e-6)  # the first six numbers of the message
    assert all(x == 0.0 for x in gercek[6:])  # the rest are zeros (the card does not list them)
    assert [a["name"] for a in uc["fields"] if "key" in a] == [f"data[{i}]" for i in range(6)]


def test_hedef_yokken_bos_deger_bicime_uyar_ve_bos_yazisi_var(tmp_path):
    paket, _ = _paket(tmp_path, n=0)
    katalog = katalog_oku()
    secici = katalog["hedef_secici"]["output"]
    bulundu, deger = _canli(secici, _kok(paket, "hedef_secici"))
    assert bulundu and deger is None and bicim_denetle(secici, deger) is None
    assert secici["empty"]
    bulundu, deger = _canli(katalog["algilayici"]["output"], _kok(paket, "algilayici"))
    assert bulundu and deger == []
    for slot, taraf in (("pikselden_yon", "input"), ("pikselden_yon", "output")):
        assert katalog[slot][taraf]["empty"], (slot, taraf)
    # the lamp's word beside a message that comes ("yok" alone: no message comes)
    assert secici["lamp_empty"] == katalog["pikselden_yon"]["input"]["lamp_empty"] == "hedef yok"
    assert katalog["pikselden_yon"]["output"]["lamp_empty"] == "yön yok"
    # the block was not called: the slot's input and output are null as a whole, not their uv and dir (the interface's
    # samples take this form)
    yon = _kok(paket, "pikselden_yon")["slot"]
    assert yon["input"] is None and yon["output"] is None
    bozucu = _kok(paket, "bozucu")["slot"]
    assert bozucu["input"]["target"] is False and bozucu["output"]["target"] is False


# --- the data's name and its carrier on every end -----------------------------------------
# The neighbouring blocks are already on the screen; an end names the data instead (signal: a
# MAVLink message, a gz topic, a value) and how it travels (link; link_real when the real flight
# differs), as PX4's architecture diagram labels its arrows.


def _profil(ad):
    return yaml.safe_load((depo_koku() / "config" / "profil" / f"{ad}.yaml").read_text("utf-8"))


def _ilk_kaynak(girdi):
    """The first block an input comes from and whether the chain changes the value on the way."""
    ilk = girdi["from"][0] if girdi["from"] else None
    if ilk is None:
        return None, False
    return (ilk, False) if isinstance(ilk, str) else (ilk["slot"], "via" in ilk)


def test_her_ucta_verinin_adi_ve_tasiyicisi_yazili():
    katalog = katalog_oku()
    bloklar = {k["name"].casefold() for k in katalog.values()} | AUTOPILOT_SLOTLARI | set(SLOTLAR)
    for slot, kart in katalog.items():
        for taraf in ("input", "output"):
            uc = kart[taraf]
            assert isinstance(uc.get("signal"), str) and uc["signal"].strip(), (slot, taraf)
            assert len(uc["signal"]) <= 40, (slot, taraf, uc["signal"])
            assert isinstance(uc.get("link"), str) and uc["link"].strip(), (slot, taraf)
            assert uc.get("link_real", "x").strip(), (slot, taraf)
            assert uc["signal"].casefold() not in bloklar, (slot, taraf)  # the data, not a block


def test_okun_iki_ucunda_ayni_veri_ayni_adla():
    """An arrow the chain does not change on the way has one name at both ends; the input may only
    say more of how it travels (a model detector gets the frame through shared memory)."""
    katalog = katalog_oku()
    for slot, kart in katalog.items():
        kaynak, donusur = _ilk_kaynak(kart["input"])
        if kaynak not in katalog or donusur:
            continue
        uretilen, alinan = katalog[kaynak]["output"], kart["input"]
        assert alinan["signal"] == uretilen["signal"], (kaynak, "→", slot)
        assert alinan["link"].startswith(uretilen["link"]), (kaynak, "→", slot)
        assert alinan.get("link_real") == uretilen.get("link_real"), (kaynak, "→", slot)


def test_degistirilen_okun_iki_ucu_farkli_ad():
    """Where the chain changes the value on the way (via), the input names what it really takes."""
    katalog = katalog_oku()
    for slot in ("pikselden_yon", "bozucu"):
        kaynak, donusur = _ilk_kaynak(katalog[slot]["input"])
        assert donusur, slot
        assert katalog[slot]["input"]["signal"] != katalog[kaynak]["output"]["signal"], slot


def test_af_los_etiketi_gondericinin_koduyla_ayni():
    from vision.zincir import gonderici

    uc = katalog_oku()["gonderici"]["output"]
    kaynak = (depo_koku() / "src" / "vision" / "zincir" / "gonderici.py").read_text("utf-8")
    assert gonderici.AD.decode() in uc["signal"]
    assert "debug_float_array_send" in kaynak and "DEBUG_FLOAT_ARRAY" in uc["link"]
    assert 'os.environ["MAVLINK20"] = "1"' in kaynak and "MAVLink 2" in uc["link"]
    kapi = _profil("sim")["mavlink"]["baglanti"].rsplit(":", 1)[-1]
    assert f"UDP {kapi}" in uc["link"]
    pi = _profil("pi")["mavlink"]
    assert pi["baglanti"].startswith("/dev/tty") and "UART" in uc["link_real"]
    assert "TELEM2" in uc["link_real"] and "MAVLink 2" in uc["link_real"]


def test_kamera_topici_simin_yayinladigi_ad():
    """The camera's gz topic on Kamera's input is the one the chain subscribes to (GzKaynagi)."""
    uc = katalog_oku()["kare_kaynagi"]["input"]
    kaynak = _profil("sim")["kare_kaynagi"]
    konu = kaynak["goruntu_konusu"].format(dunya=kaynak["dunya"], dron=kaynak["dron"])
    yazilan = uc["link"].split("gz topic ", 1)[1].split()[0].rstrip(",;")
    assert konu.endswith(yazilan.removeprefix("…")), (yazilan, konu)
    assert "gz.msgs.Image" in uc["carrier"] and "/camera " not in uc["carrier"] + " "
    assert "libcamera" in uc["link_real"] and "CSI" in uc["link_real"]
    # the message's type is the sim's carrier: the data's name is on the real flight's card too
    assert "gz.msgs.Image" in uc["link"] and "gz" not in uc["signal"]


def test_ayni_programdaki_uclar_kisa_yazili():
    """A value handed on inside the chain's program says so in a few words."""
    katalog = katalog_oku()
    for slot in ("kare_kaynagi", "algilayici", "hedef_secici", "pikselden_yon", "bozucu"):
        assert katalog[slot]["output"]["link"] == "aynı programda", slot


# --- the running option's own input -----------------------------------------


def _secenek(slot, ad):
    return next(s for s in katalog_oku()[slot]["options"] if s["option"] == ad)


@pytest.mark.parametrize(
    "slot, secenek",
    [("algilayici", "kusursuz_kutu"), ("pikselden_yon", "sim_gercek_yon")],
)
def test_ground_truth_secenegi_kendi_girdisini_yazar(slot, secenek):
    """The ground truth options take the box topic's message, not the picture or the pixel: the card
    and the arrow say so while they run, and in a playback that it is read from the record."""
    from vision.zincir import kayittan

    girdi = _secenek(slot, secenek)["input"]
    assert girdi["from"] == ["ground_truth"]
    assert girdi["signal"] != katalog_oku()[slot]["input"]["signal"]
    assert "Float_V" in girdi["signal"]
    assert girdi["link"] == f"gz topic {_profil('sim')['kusursuz_kutu']['konu']}"
    assert kayittan.GERCEK in girdi["link_replay"]


def test_baska_kaynaktan_alan_her_secenek_kendi_girdisini_yazar():
    """A source of an input that only holds for an option ("yalnız ... seçeneğinde") is written on
    that option too: no card names the other source's data while it runs."""
    for slot, kart in katalog_oku().items():
        for kaynak in kart["input"]["from"][1:]:
            assert "when" in kaynak, slot
            yazan = [
                s["name"]
                for s in kart["options"]
                if kaynak["slot"] in s.get("input", {}).get("from", [])
            ]
            assert len(yazan) == 1 and yazan[0] in kaynak["when"], (slot, kaynak["slot"], yazan)


def test_kayittan_okuyan_kaynaklar_topic_yazmaz():
    from vision.zincir import kayittan

    for ad in ("video", "kayittan"):
        girdi = _secenek("kare_kaynagi", ad)["input"]
        assert "from" not in girdi and "gz" not in girdi["signal"] + girdi["link"], ad
    oynatma = _secenek("kare_kaynagi", "kayittan")["input"]["link"]
    assert kayittan.VIDEO in oynatma and kayittan.KARELER in oynatma
    assert "input" not in _secenek("kare_kaynagi", "gz")  # the card's own input is the option's


def test_secenek_girdisi_ortak_kurallara_uyar():
    katalog = katalog_oku()
    bloklar = {k["name"].casefold() for k in katalog.values()} | AUTOPILOT_SLOTLARI | set(SLOTLAR)
    for slot, kart in katalog.items():
        for secenek in kart["options"]:
            if "input" in secenek:
                girdi = secenek["input"]
                assert girdi["signal"].strip() and girdi["link"].strip(), (slot, secenek["option"])
                assert girdi["signal"].casefold() not in bloklar, (slot, secenek["option"])


# --- the format check itself ----------------------------------------------------------------------


def test_bicim_denetimi_neyin_uymadigini_soyler():
    katalog = katalog_oku()
    kutular = katalog["algilayici"]["output"]
    assert bicim_denetle(kutular, [[1.0, 2.0, 30.0, 40.0, 0.5]]) is None
    assert "guven" in bicim_denetle(kutular, [[1.0, 2.0, 30.0, 40.0, 1.5]])
    assert "u0" in bicim_denetle(kutular, [[-3.0, 2.0, 30.0, 40.0, 0.5]])
    assert "v1 yok" in bicim_denetle(kutular, [[1.0, 2.0, 30.0]])
    assert "liste" in bicim_denetle(kutular, {"boxes": 1})
    yon = katalog["pikselden_yon"]["output"]
    assert bicim_denetle(yon, [1.0, 0.0, 0.0]) is None
    assert "uzunluğu" in bicim_denetle(yon, [0.9, 0.0, 0.0])
    assert "3 değer" in bicim_denetle(yon, [1.0, 0.0])
    assert "sayı" in bicim_denetle(yon, [1.0, "x", 0.0])
    assert "sonlu" in bicim_denetle(yon, [math.nan, 0.0, 0.0])
    bozucu = katalog["bozucu"]["output"]
    tam = {"dir": [1.0, 0.0, 0.0], "target": True, "t": 3.2, "queued": 0}
    assert bicim_denetle(bozucu, tam) is None
    assert "yon" in bicim_denetle(bozucu, {**tam, "dir": [1.0, 1.0, 0.0]})
    assert "bekleyen" in bicim_denetle(bozucu, {**tam, "queued": -1})


def test_canli_yol_okuma():
    kok = {"a": {"b": [10, {"c": 3}]}, "n": None}
    assert canli_deger(kok, "a.b.0") == (True, 10)
    assert canli_deger(kok, "a.b.1.c") == (True, 3)
    assert canli_deger(kok, "n") == (True, None)
    assert canli_deger(kok, "a.x") == (False, None)
    assert canli_deger(kok, "a.b.5") == (False, None)
    assert canli_deger(kok, "n.x") == (False, None)

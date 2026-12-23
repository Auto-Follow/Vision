"""Vision zinciri (m12) GG16: kayittan oynatma kaynagi, ground truth kayittan, denemenin
preset'i (spec §20-§22). Sahte deneme klasoru: sahte_deneme.py."""

import time

import pytest
import yaml
from sahte_deneme import ARKADA, KAMERA, T0, N, esik_algilayici, sahte_deneme

from vision.zincir import ana
from vision.zincir.kayittan import (
    DenemeError,
    KayitGercek,
    KayittanKaynagi,
    deneme_oku,
    oynatma_ayari,
    secenek_coz,
)
from vision.zincir.tarif import TarifError, tarif_bul


def _kaynak(klasor, hiz="kare", bitince="cik", duraklat=False):
    k = KayittanKaynagi(
        {"klasor": str(klasor), "hiz": hiz, "bitince": bitince, "duraklat": duraklat}
    )
    k.ac()
    return k


def _hepsi(kaynak, sure_s=20.0, bekle=0.0):
    kareler, son = [], time.monotonic() + sure_s
    while not kaynak.bitti() and time.monotonic() < son:
        kare = kaynak.al(0.05, True)
        if kare is not None:
            kareler.append(kare)
            time.sleep(bekle)
    return kareler


def test_deneme_karti_ve_yayin_gecikmesi(tmp_path):
    d = deneme_oku(sahte_deneme(tmp_path / "a"))
    assert (d.toplam, d.yayin_gecikmesi_ms, d.gecikme_kaynagi) == (N, 60.0, "kart")
    assert d.t_kare(3) == pytest.approx(T0 + 0.3) and d.kamera["fx"] == KAMERA["fx"]
    assert d.px4_kaydi == ["px4.ulg"] and d.gercek_yolu is not None
    d = deneme_oku(sahte_deneme(tmp_path / "b", gecikme_kartta=False))  # a card before sk's 51e
    assert (d.yayin_gecikmesi_ms, d.gecikme_kaynagi) == (60.0, "yayin_varsayilani")
    d = deneme_oku(sahte_deneme(tmp_path / "c", gecikme_kartta=False, video_boyutu="720p"))
    assert (d.yayin_gecikmesi_ms, d.gecikme_kaynagi) == (0.0, "yok")
    (tmp_path / "bos").mkdir()
    with pytest.raises(DenemeError, match="kamera.mkv yok"):
        deneme_oku(tmp_path / "bos")


def test_kare_kare_her_kare_sirayla_ve_her_seferinde_ayni(tmp_path):
    klasor = sahte_deneme(tmp_path)
    kosular = []
    for _ in range(2):
        k = _kaynak(klasor)
        try:
            kareler = _hepsi(k)
        finally:
            k.kapat()
        kosular.append([(x.kare_no, round(x.t_cekim, 6), x.resim.tobytes()) for x in kareler])
        assert k.durum == "bitti" and k.atlanan == 0
    assert kosular[0] == kosular[1]  # frame by frame: the same every time
    assert [no for no, _, _ in kosular[0]] == list(range(1, N + 1))
    assert [t for _, t, _ in kosular[0]] == [round(T0 + i / 10, 6) for i in range(N)]  # -60 ms
    assert kareler[0].resim.shape == (KAMERA["yukseklik"], KAMERA["genislik"], 3)
    assert "büyütüldü" in k.boyut_notu


def test_atlama_duraklatma_oynatma_ve_bastan(tmp_path):
    k = _kaynak(sahte_deneme(tmp_path), bitince="bekle", duraklat=True)
    try:
        ilk = k.al(2.0, True)
        assert ilk.kare_no == 1 and k.durum == "duraklatildi"
        assert k.al(0.3, True) is None  # paused: no more frames
        assert k.git(kare_no=12) == 12 and k.sicrama_no == 1
        kare = k.al(2.0, True)  # the frame after a jump comes once even while paused
        assert (kare.kare_no, kare.t_cekim) == (13, pytest.approx(T0 + 1.2))
        assert k.al(0.3, True) is None
        assert k.git(t=T0 + 0.52) == 5  # the frame nearest to a sim time
        assert k.al(2.0, True).kare_no == 6
        with pytest.raises(ValueError, match="arasında"):
            k.git(kare_no=N)
        k.oynat()
        kalan = _hepsi_bekle(k)
        assert [x.kare_no for x in kalan] == list(range(7, N + 1)) and k.durum == "bitti"
        k.oynat()  # at the end: from the start
        assert k.al(2.0, True).kare_no == 1 and k.sicrama_no == 3
    finally:
        k.kapat()


def _hepsi_bekle(k, sure_s=20.0):
    kareler, son = [], time.monotonic() + sure_s
    while k.durum != "bitti" and time.monotonic() < son:
        kare = k.al(0.05, True)
        if kare is not None:
            kareler.append(kare)
    return kareler


def test_duraklatinca_kare_gelmez_ve_her_resim_kendi_karesinin(tmp_path):
    """Found on the real record (29.11): a pause let the frame already waiting (and one more)
    through at "kare"; at "gercek" a pause while the reader waited for a frame's wall time gave
    every later frame the next frame's picture (given back without seeking) and lost the last."""
    klasor = sahte_deneme(tmp_path)
    k = _kaynak(klasor)
    try:
        resimler = {x.kare_no: x.resim.tobytes() for x in _hepsi(k)}  # every frame, in order
    finally:
        k.kapat()
    assert len(resimler) == N
    for hiz in ("kare", "gercek"):
        for once_s in (0.15, 0.0):  # the next frame ready / the reader waiting for its wall time
            k = _kaynak(klasor, hiz=hiz, bitince="bekle")
            try:
                gelen = [k.al(2.0, True) for _ in range(3)]
                time.sleep(once_s)
                k.duraklat()
                assert k.al(0.4, True) is None, (hiz, once_s)  # paused: nothing more
                k.oynat()
                gelen += _hepsi_bekle(k)
            finally:
                k.kapat()
            for x in gelen:
                assert x.resim.tobytes() == resimler[x.kare_no], (hiz, once_s, x.kare_no)
            sira = [x.kare_no for x in gelen]
            if hiz == "kare":
                assert sira == list(range(1, N + 1)), once_s  # none lost, none twice
            else:
                assert sira[-1] == N and sira == sorted(set(sira)), once_s


def test_gercek_zaman_hizinda_yetisilemeyen_kare_atlanir(tmp_path):
    klasor = sahte_deneme(tmp_path)
    k = _kaynak(klasor, hiz="gercek")
    t0 = time.monotonic()
    try:
        kareler = _hepsi(k, bekle=0.25)  # a slow chain: 4 frames a second of a 10 FPS video
    finally:
        k.kapat()
    sure = time.monotonic() - t0
    assert 1.7 <= sure <= 3.5  # 2 s of video in about 2 s
    assert k.atlanan > 0 and len(kareler) < N
    assert sum(x.atlanan for x in kareler) == k.atlanan


def test_ground_truth_kayittan_en_yakin_satir(tmp_path):
    g = KayitGercek(sahte_deneme(tmp_path) / "gercek_degerler.csv")
    veri = g.bekle(T0 + 0.205)  # the row of T0 + 0.2, 5 ms away
    assert len(veri) == 8 and veri[:4] == [1016.0, 300.0, 1416.0, 1000.0] and veri[4] == 1.0
    assert g.bekle(T0 + ARKADA[0] / 10) == []  # behind the camera: no box (as the topic)
    assert g.bekle(T0 - 5.0) is None and g.bekle(T0 + 0.21) is not None
    assert g.bolum(T0 + 0.3) == ("takip_testi", "duz") and g.bolum(T0 + 1.3)[1] == "donus"
    assert g.taze_mi() and g.yonlu_mu()


def test_denemenin_preseti_tek_slot_ve_kip(tmp_path, capsys):
    klasor = sahte_deneme(tmp_path / "a")  # sim_yon_paylas, no Vision chain in the card
    ayar = oynatma_ayari(klasor)
    assert (
        ayar["oynatma"]["preset"] == "ground_truth"
        and "sim_yon_paylas" in (ayar["oynatma"]["preset_kaynagi"])
    )
    assert ayar["algilayici"]["tur"] == "kusursuz_kutu"
    assert ayar["pikselden_yon"]["tur"] == "sim_gercek_yon"
    assert (ayar["kip"], ayar["kare_kaynagi"]["tur"]) == ("golge", "kayittan")
    assert ayar["durum"]["adresler"] == ["127.0.0.1:5610"]  # not sim_kayit's 5614
    assert ayar["kayit"]["klasor"].endswith("_kayittan_2026-11-28_02-11-31_sahte")
    # the git preset as it is (sim_yon_paylas without --gecikme / --her): its file (spec §29)
    assert ayar["oynatma"]["preset_yolu"] == str(tarif_bul("ground_truth"))
    gecikmeli = sahte_deneme(
        tmp_path / "b",
        kart={"bloklar": {"yon_kaynagi": {"ad": "sim_yon_paylas", "argumanlar": [
            "--gecikme", "130", "--her", "3"]}}},
    )  # fmt: skip
    assert oynatma_ayari(gecikmeli)["bozucu"] == {"gecikme_ms": 130.0, "her": 3}
    assert oynatma_ayari(gecikmeli)["oynatma"]["preset_yolu"] is None  # not the file as it is
    yuvali = sahte_deneme(
        tmp_path / "c",
        kart={"bloklar": {"yuvalar": {
            "algilayici": {"option": "kusursuz_kutu", "ayarlar": {"gorunen_esigi": 0.7}},
            "hedef_secici": {"option": "en_guvenli"},
            "pikselden_yon": {"option": "govde_dogrultusu"},
            "bozucu": {"option": "gecikme_her", "ayarlar": {"gecikme_ms": 20, "her": 1}},
        }}},
    )  # fmt: skip
    ayar = oynatma_ayari(yuvali, degisiklikler={"hedef_secici": "en_guvenli"})
    assert ayar["oynatma"]["preset"] == "kayittaki" and ayar["oynatma"]["preset_yolu"] is None
    assert ayar["algilayici"]["gorunen_esigi"] == 0.7 and ayar["bozucu"]["gecikme_ms"] == 20
    assert ayar["pikselden_yon"]["tur"] == "govde_dogrultusu"
    yol = esik_algilayici(tmp_path)
    ayar = oynatma_ayari(klasor, degisiklikler={"algilayici": str(yol)})
    assert ayar["algilayici"] == {
        "tur": "dosya",
        "yol": str(yol),
        "deneme_s": 10.0,
        "baslama_s": 20.0,
    }
    # only the slot asked for changes (design §1.1: change one box, the rest stays)
    assert ayar["pikselden_yon"]["tur"] == "sim_gercek_yon"
    # the only note: the fake trial's camera is the 2304 x 1296 of before 05.12 (test_kamera_1080)
    assert ayar["oynatma"]["notlar"] == ["kaydın kamerası 2304×1296: kamera profili sitl.yaml"]
    assert ayar["oynatma"]["degisen"] == {"algilayici": str(yol)}
    ayar = oynatma_ayari(klasor, degisiklikler={"algilayici": str(yol)}, taban="coco_onnx")
    assert (
        ayar["algilayici"]["tur"] == "dosya" and ayar["pikselden_yon"]["tur"] == "govde_dogrultusu"
    )
    assert ayar["oynatma"]["preset"] == "coco_onnx"
    assert ayar["oynatma"]["preset_kaynagi"] == "verilen taban: coco_onnx"
    with pytest.raises(TarifError, match="taban preset"):
        oynatma_ayari(klasor, taban="yok_boyle")
    etkin = tmp_path / "etkin.yaml"  # a preset with the active kip: a playback stays in the shadow
    etkin.write_text(yaml.safe_dump({"ad": "etkin", "profil": "sim", "kip": "etkin",
                                     "algilayici": "kusursuz_kutu"}))  # fmt: skip
    kartli = sahte_deneme(
        tmp_path / "d", kart={"bloklar": {"vision_zinciri": {"tarif": str(etkin)}}}
    )
    ayar = oynatma_ayari(kartli)
    assert ayar["kip"] == "golge" and ayar["oynatma"]["notlar"]
    with pytest.raises(TarifError, match="değiştirilemez"):
        secenek_coz("gonderici", "af_los")
    assert ana.main([str(klasor), "--etkin"]) == 2
    assert "PX4'e hiçbir şey gönderilmez" in capsys.readouterr().err
    assert ana.main(["ground_truth", "--oynatma", "kare"]) == 2  # playback flags with a preset


def test_sim_yon_paylas_gorunen_oynatmaya_gecer(tmp_path):
    """r3 O3 (GG25): sim_yon_paylas' --gorunen (the share of the person that makes "target") is
    the ground truth preset's gorunen_esigi; another value is no longer the git file as it is."""
    from vision.zincir.preset import preset_kaynagi

    for ad, argumanlar, esik, bozucu in (
        ("a", ["--dron", "x", "--gorunen", "0.3"], 0.3, {"gecikme_ms": 0, "her": 1}),
        ("b", ["--gorunen=0.9", "--gecikme", "80"], 0.9, {"gecikme_ms": 80.0, "her": 1}),
    ):
        klasor = sahte_deneme(
            tmp_path / ad, kart={"bloklar": {"yon_kaynagi": {"ad": "sim_yon_paylas",
                                                              "argumanlar": argumanlar}}},
        )  # fmt: skip
        ayar = oynatma_ayari(klasor)
        assert ayar["algilayici"]["gorunen_esigi"] == esik
        assert ayar["bozucu"] == bozucu
        assert ayar["oynatma"]["preset_yolu"] is None  # not git's ground_truth.yaml as it is
        assert preset_kaynagi(ayar)[1] == "deneme"
        assert (
            f"görünen kısım eşiği {str(esik).replace('.', ',')}"
            in ayar["oynatma"]["preset_kaynagi"]
        )


def test_kartin_modeli_ucustaki_sha256_ile_denetlenir(tmp_path, monkeypatch):
    """r3 D4 (GG25): the model file of the card's slots must be the one of the flight (the card's
    model.sha256, else the slot name's @sha12): one written again under the same name is not
    played as "the slots of that flight"; the right file by name in the model folder is."""
    import hashlib

    from vision.zincir.kayittan import DenemeError, deneme_oku, denemenin_preseti

    def sha(p):
        return hashlib.sha256(p.read_bytes()).hexdigest()

    ev = tmp_path / "ev"
    monkeypatch.setenv("HOME", str(ev))
    model = tmp_path / "v02_384x640.onnx"
    model.write_bytes(b"the model flown on 28.11")
    ucusta = sha(model)
    model.write_bytes(b"the same name, exported again on 29.11")  # changed since the flight
    kart = {"bloklar": {
        "vision_zinciri": {"tarif": None, "model": {"dosya": str(model), "sha256": ucusta}},
        "yuvalar": {
            "algilayici": {"option": "opencv_onnx", "name": f"{model.name}@{ucusta[:12]}",
                           "ayarlar": {"guven": 0.25}},
            "hedef_secici": {"option": "en_guvenli"},
            "pikselden_yon": {"option": "govde_dogrultusu"},
            "bozucu": {"ayarlar": {"gecikme_ms": 0, "her": 1}},
        },
    }}  # fmt: skip
    deneme = deneme_oku(sahte_deneme(tmp_path / "d", kart=kart))
    with pytest.raises(DenemeError, match="--slot algilayici="):
        denemenin_preseti(deneme)
    # the flight's file kept in the model folder under its name: that one is played
    klasor = ev / "auto-follow-modeller"
    klasor.mkdir(parents=True)
    (klasor / model.name).write_bytes(b"the model flown on 28.11")
    tarif, _, neden = denemenin_preseti(deneme)
    assert tarif["algilayici"]["model"] == str(klasor / model.name)
    assert tarif["algilayici"]["sha256"] == ucusta and "değişmiş" in neden


def test_kare_listesinden_kisa_video_bunu_soyler(tmp_path):
    """r3 D5 (GG25): a video shorter than its kamera_kareler.csv (a recording cut short): the
    playback ends where the video ends and says so (status's oynatma.not)."""
    import csv

    klasor = sahte_deneme(tmp_path, n=20)
    yol = klasor / "kamera_kareler.csv"
    satirlar = list(csv.DictReader(yol.open()))
    for i in range(20, 30):  # 10 more rows than the video has frames
        satirlar.append({"kare_no": str(i), "t_sim": f"{T0 + i / 10 + 0.06:.3f}",
                         "t_duvar": "0", "kopya": "0"})  # fmt: skip
    with yol.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(satirlar[0]), lineterminator="\n")
        w.writeheader()
        w.writerows(satirlar)
    k = KayittanKaynagi({"klasor": str(klasor), "hiz": "kare", "bitince": "cik", "duraklat": False})
    k.ac()
    alinan = []
    try:
        son = time.monotonic() + 20
        while not k.bitti() and time.monotonic() < son:
            kare = k.al(0.5, True)
            if kare is not None:
                alinan.append(kare.kare_no - 1)
    finally:
        k.kapat()
    o = k.oynatma_durumu()
    assert len(alinan) == 20 and o["durum"] == "bitti"
    assert "video 20 karede bitti (listede 30 kare" in (o["not"] or ""), o

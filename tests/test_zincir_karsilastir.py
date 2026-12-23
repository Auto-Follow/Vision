"""Vision zinciri (m12) GG18: Karsilastir, kayittan (spec §24): ayni kayitta iki secenek kare kare,
kare basina CSV, metrikler (bolum bolum), "B'nin kacirip A'nin buldugu" kareler; p1'in
degerlendir.py tanimlari; zincirin compare istegi ayri surecle."""

import csv
import json
import socket
import time

import pytest
from sahte_deneme import ARKADA, GRI, N, esik_algilayici, sahte_deneme

from vision.zincir import kayit_metrikleri as km
from vision.zincir.karsilastir import kos
from vision.zincir.kayittan import secenek_coz
from vision.zincir.tarif import TarifError


def _oku(yol):
    with yol.open(newline="") as f:
        return list(csv.DictReader(f))


def test_secenek_coz_adlar_turler_dosyalar(tmp_path):
    assert secenek_coz("algilayici", "coco_onnx")["tur"] == "opencv_onnx"  # a git preset's section
    assert secenek_coz("algilayici", "kusursuz_kutu") == {"tur": "kusursuz_kutu"}
    assert secenek_coz("pikselden_yon", "sim_gercek_yon") == {"tur": "sim_gercek_yon"}
    assert secenek_coz("bozucu", "ground_truth_gecikmeli") == {"gecikme_ms": 130, "her": 3}
    assert secenek_coz("bozucu", "kapali") == {"gecikme_ms": 0, "her": 1}
    yol = esik_algilayici(tmp_path)
    assert secenek_coz("algilayici", str(yol)) == {"tur": "dosya", "yol": str(yol)}
    model = tmp_path / "m.onnx"
    model.write_bytes(b"x")
    assert secenek_coz("algilayici", str(model)) == {"tur": "opencv_onnx", "model": str(model)}
    assert secenek_coz("hedef_secici", '{"tur": "en_guvenli"}') == {"tur": "en_guvenli"}
    with pytest.raises(TarifError, match="bilinmiyor"):
        secenek_coz("algilayici", "yok_boyle")
    with pytest.raises(TarifError, match="yalnız algılayıcıya"):
        secenek_coz("pikselden_yon", str(model))
    with pytest.raises(TarifError, match="değiştirilemez"):
        secenek_coz("kare_kaynagi", "gz")


def test_kayittan_karsilastir_kareler_metrikler_kacirilanlar(tmp_path):
    klasor = sahte_deneme(tmp_path / "d")
    b = esik_algilayici(tmp_path)
    cikti = tmp_path / "k1"
    sonuc = kos(str(klasor), "algilayici", "kusursuz_kutu", str(b), cikti, cikti / "ilerleme.json")
    kareler = _oku(cikti / "kareler.csv")
    assert len(kareler) == N and [int(k["kare_no"]) for k in kareler] == list(range(N))
    gorunur = N - len(ARKADA)
    a, bb = sonuc["a"]["rota"], sonuc["b"]["rota"]
    assert a["gorunur_kare"] == bb["gorunur_kare"] == gorunur
    assert a["recall"] == 1.0 and bb["recall"] == round((gorunur - len(GRI)) / gorunur, 4)
    assert bb["iou_median"] > 0.9 and a["false_alarm"] == bb["false_alarm"] == 0.0
    assert a["kirilim"]["bolum"]["duz"]["algilama_orani"] == 1.0
    assert bb["kirilim"]["bolum"]["duz"]["algilama_orani"] == 0.7  # 3 of 10 dim frames missed
    assert bb["kirilim"]["bolum"]["donus"]["algilama_orani"] == 1.0
    assert bb["yok_orani_gorunurken"] == round(len(GRI) / gorunur, 4)
    kacirilan = _oku(cikti / "b_kacirdi_a_buldu.csv")
    assert [int(k["kare_no"]) for k in kacirilan] == list(GRI)
    assert {k["section"] for k in kacirilan} == {"duz"}
    assert _oku(cikti / "a_kacirdi_b_buldu.csv") == []
    assert sonuc["ozet"]["b_kacirdi_a_buldu"] == len(GRI) and sonuc["ozet"]["kapsam"] == "rota"
    ilerleme = json.loads((cikti / "ilerleme.json").read_text())
    assert ilerleme["durum"] == "bitti" and ilerleme["kare"] == ilerleme["toplam"] == 2 * N
    assert "Bulma oranı" in (cikti / "ozet.txt").read_text()
    assert (cikti / "a" / "af_los.csv").is_file() and (cikti / "b" / "algilama.csv").is_file()
    # the trial's preset (ground truth) keeps sim_gercek_yon: no direction numbers, a reason
    assert sonuc["a"]["yuvalar"]["pikselden_yon"] == "sim_gercek_yon"  # only the slot changed
    assert a["err_median_deg"] is None and a["yon_hatasi_derece"]["ortanca"] is None
    assert (
        sonuc["b"]["yon_neden"].startswith("uygulanmaz")
        and sonuc["taban"]["preset"] == "ground_truth"
    )
    assert {k["b_yon_hata_deg"] for k in kareler} == {""}
    # a base preset with m10: the direction numbers are there
    tabanli = kos(
        str(klasor),
        "algilayici",
        "kusursuz_kutu",
        str(b),
        tmp_path / "k3",
        taban="ground_truth_govde_dogrultusu",
    )
    assert tabanli["a"]["yuvalar"]["pikselden_yon"] == "govde_dogrultusu"
    assert tabanli["a"]["rota"]["err_median_deg"] is not None and tabanli["a"]["yon_neden"] is None
    assert tabanli["taban"] == {
        "preset": "ground_truth_govde_dogrultusu",
        "kaynak": "verilen taban: ground_truth_govde_dogrultusu",
    }
    # frame by frame: the very same numbers the second time
    kos(str(klasor), "algilayici", "kusursuz_kutu", str(b), tmp_path / "k2")
    assert (tmp_path / "k2" / "kareler.csv").read_text() == (cikti / "kareler.csv").read_text()
    with pytest.raises(TarifError, match="ezilmez"):
        kos(str(klasor), "algilayici", "kusursuz_kutu", str(b), cikti)


def _kosu_yaz(klasor, satirlar):
    """algilama.csv and af_los.csv of a run by hand: (t, boxes, decision, direction)."""
    klasor.mkdir()
    with (klasor / "algilama.csv").open("w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["kare_no", "t_kare", "model_ms", "secilen", "guven", "u_min", "v_min",
                    "u_max", "v_max", "kutular"])  # fmt: skip
        for i, (t, kutular, _, _) in enumerate(satirlar):
            s = kutular[0] if kutular else None
            w.writerow([i + 1, f"{t:.4f}", "10.0", 0 if s else -1, s[4] if s else "",
                        *(s[:4] if s else ("",) * 4),
                        "|".join(" ".join(str(x) for x in k) for k in kutular)])  # fmt: skip
    with (klasor / "af_los.csv").open("w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["t_kare", "karar", "hedef", "los_x", "los_y", "los_z"])
        for t, _, karar, yon in satirlar:
            w.writerow([f"{t:.4f}", karar, int(karar == "gonder"), *yon])


def test_kayit_metrikleri_p1_tanimlariyla(tmp_path):
    gercek = tmp_path / "gercek.csv"
    with gercek.open("w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["t", "box_u_min", "box_v_min", "box_u_max", "box_v_max", "visible", "los_x",
                    "los_y", "los_z", "route", "section", "ground_distance"])  # fmt: skip
        w.writerow([1.0, 0, 0, 100, 100, 1.0, 1, 0, 0, "r", "s1", 12])
        w.writerow([2.0, 0, 0, 100, 100, 1.0, 1, 0, 0, "r", "s1", 12])
        w.writerow([3.0, 0, 0, 100, 100, 0.2, 1, 0, 0, "r", "s2", 30])  # not visible
        w.writerow([4.0, "", "", "", "", "", 1, 0, 0, "r", "s2", 30])  # behind the camera
    ileri, yan = (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)
    _kosu_yaz(
        tmp_path / "k",
        [
            (1.0, [(0, 0, 100, 50, 0.9)], "gonder", ileri),  # IoU 0.5: found
            (2.0, [(200, 200, 300, 300, 0.8)], "gonder", yan),  # IoU 0: missed, a false box, 90°
            (3.0, [], "yok", ileri),
            (4.0, [(0, 0, 10, 10, 0.5)], "gonder", ileri),  # no true box: a false box
            (9.0, [], "yok", ileri),  # no truth row: only in the denominators
        ],
    )
    g = km.Gercek(gercek)
    o = km.kapsamlar(km.kare_sonuclari(tmp_path / "k", g), g)["hepsi"]
    assert (o["islenen_kare"], o["eslesen_kare"], o["gorunur_kare"]) == (5, 4, 2)
    assert o["algilama_orani_iou03"] == o["algilama_orani_iou05"] == o["recall"] == 0.5
    assert o["yanlis_alarm_kare_orani"] == 0.4 and o["false_alarm"] == 0.5  # p1: / 5, live: / 4
    assert o["iou_bulunan"]["ort"] == 0.5 and o["secilen_kutu_insan_orani"] == 0.3333
    assert o["yon_hatasi_derece"]["n"] == 3 and o["yon_hatasi_derece"]["en_cok"] == 90.0
    assert o["yok_orani_gorunurken"] == 0.0
    assert o["kirilim"]["bolum"]["s1"]["algilama_orani"] == 0.5
    assert o["kirilim"]["uzaklik_m"]["10-15"]["gorunur_kare"] == 2


def test_compare_istegi_ayri_surecte_ilerleme_durumda(tmp_path):
    from test_zincir_oynatma import Calisan, _durum_bekle, _oynatma

    ayar = _oynatma(tmp_path, duraklat=True)
    b = esik_algilayici(tmp_path)
    makine, kapi = ayar["durum"]["adresler"][0].split(":")
    alici = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    alici.bind((makine, int(kapi)))
    alici.settimeout(1.0)
    cikti = tmp_path / "karsilastirma"
    with Calisan(ayar) as c:
        cevap = c.iste(komut="compare", yuva="algilayici", a="kusursuz_kutu", b=str(b),
                       cikti=str(cikti), taban="ground_truth_govde_dogrultusu")  # fmt: skip
        assert cevap["tamam"] and cevap["karsilastirma"]["tur"] == "kayittan"
        assert cevap["karsilastirma"]["taban"]["preset"] == "ground_truth_govde_dogrultusu"
        assert not c.iste(komut="compare", yuva="algilayici", a="x", b="y")[
            "tamam"
        ]  # one at a time
        t0 = time.monotonic()
        d = _durum_bekle(
            alici, lambda d: d.get("karsilastirma", {}).get("durum", "calisiyor") != "calisiyor", 90
        )
        k = d["karsilastirma"]
        assert k["durum"] == "bitti", (k, (cikti / "karsilastir.log").read_text())
        assert k["ozet"]["b_kacirdi_a_buldu"] == len(GRI) and k["yuzde"] == 100.0
        assert time.monotonic() - t0 < 90
        assert not c.iste(komut="compare", yuva="kare_kaynagi", a="gz", b="video")["tamam"]
    alici.close()
    assert (cikti / "metrikler.json").is_file()


def test_var_olan_cikti_klasoru_reddedilir_eski_sonuc_yeni_gibi_gorunmez(tmp_path):
    """r3 O4 (GG25): a compare into a folder that holds a comparison is refused before anything
    runs (the old log stays); the status reads only the progress file of its own process."""
    import subprocess
    import sys

    from vision.zincir.karsilastir import KarsilastirmaSureci

    deneme = sahte_deneme(tmp_path)
    cikti = tmp_path / "karsilastirma"
    cikti.mkdir()
    (cikti / "karsilastir.log").write_text("eski log\n")
    (cikti / "metrikler.json").write_text("{}")
    eski = {"tur": "kayittan", "durum": "bitti", "yuva": "hedef_secici", "a": "x", "b": "y"}
    (cikti / "ilerleme.json").write_text(json.dumps(eski))
    with pytest.raises(TarifError, match="karşılaştırma var"):
        k = KarsilastirmaSureci.baslat(
            str(deneme), "bozucu", "kapali", "ground_truth_gecikmeli", str(cikti), str(tmp_path)
        )
        k.kapat()  # the old code started it
    assert (cikti / "karsilastir.log").read_text() == "eski log\n"
    # a progress file that is not its process's own is not its result
    surec = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(3)"])
    try:
        bilgi = {"tur": "kayittan", "yuva": "bozucu", "a": "kapali", "b": "ground_truth_gecikmeli"}
        d = KarsilastirmaSureci(surec, cikti, bilgi).durum()
        assert d["durum"] == "calisiyor" and d["yuva"] == "bozucu", d
    finally:
        surec.kill()
        surec.wait()


def test_compare_goreli_yollar_zincirin_klasorune_gore(tmp_path, monkeypatch):
    """r3 D1 (GG25): relative paths of a compare request are of the chain's folder (the process
    runs there); the folder in the status is absolute (the interface reads it from elsewhere)."""
    from vision.zincir.karsilastir import KarsilastirmaSureci

    deneme = sahte_deneme(tmp_path)
    monkeypatch.chdir(tmp_path)
    k = KarsilastirmaSureci.baslat(
        deneme.name, "algilayici", "kusursuz_kutu", "kusursuz_kutu", "sonuc", str(tmp_path)
    )
    try:
        kod = k.surec.wait(120)
    finally:
        k.kapat()
    assert kod == 0, (tmp_path / "sonuc" / "karsilastir.log").read_text()
    d = k.durum()
    assert d["durum"] == "bitti" and d["klasor"] == str(tmp_path / "sonuc"), d
    assert (tmp_path / "sonuc" / "metrikler.json").is_file()


def test_bozucu_karsilastirmasi_son_kararlar_ve_karar_yasi(tmp_path):
    """r3 D3 (GG25): Gecikme / gürültü compared on a record: the decisions still waiting when the
    record ends are written at their own time (no "missed" frames at the end), and the age of the
    decisions (the only thing a delay changes in an open loop) is in the numbers."""
    klasor = sahte_deneme(tmp_path)
    cikti = tmp_path / "k"
    b = json.dumps({"gecikme_ms": 300, "her": 1})
    sonuc = kos(str(klasor), "bozucu", "kapali", b, cikti, yaz=lambda *_: None)
    assert len(_oku(cikti / "b" / "af_los.csv")) == N  # a decision row for every frame
    assert sonuc["ozet"]["b_kacirdi_a_buldu"] == 0
    a, bb = sonuc["a"]["hepsi"], sonuc["b"]["hepsi"]
    assert a["gonderilen_karar"] == bb["gonderilen_karar"] == N
    assert a["karar_yasi_ms"]["ortanca"] == pytest.approx(0.0, abs=1.0)
    assert bb["karar_yasi_ms"]["ortanca"] == pytest.approx(300.0, abs=1.0)
    ozet = (cikti / "ozet.txt").read_text()
    assert "Karar gecikmesi medyan ms" in ozet and "açık döngü" in ozet


def test_ayni_zamanli_kareler_kendi_kararini_alir(tmp_path):
    """r3 D6 (GG25): af_los.csv carries the frame's kare_no (its last column): frames with the
    same t_kare (bi's trial: three frames at one sim time) each get their own decision."""
    from vision.zincir.kayit import AF_LOS_SUTUNLARI

    assert AF_LOS_SUTUNLARI[-1] == "kare_no"  # added last: readers by name are not touched
    kutu = {"secilen": "0", "u_min": "10", "v_min": "10", "u_max": "50", "v_max": "90",
            "guven": "0.9", "kutular": "10.0 10.0 50.0 90.0 0.900", "model_ms": "5"}  # fmt: skip
    yon = {"los_x": 1, "los_y": 0, "los_z": 0}
    with (tmp_path / "algilama.csv").open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["kare_no", "t_kare", *kutu], lineterminator="\n")
        w.writeheader()
        w.writerow({"kare_no": 11, "t_kare": "67.1000", **kutu})
        w.writerow({"kare_no": 12, "t_kare": "67.1000", **kutu, "secilen": "-1", "kutular": ""})
    with (tmp_path / "af_los.csv").open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["t_kare", "karar", "hedef", *yon, "kare_no"])
        w.writeheader()
        w.writerow({"t_kare": "67.1000", "karar": "gonder", "hedef": 1, **yon, "kare_no": 11})
        w.writerow({"t_kare": "67.1000", "karar": "yok", "hedef": 0, **yon, "kare_no": 12})
    with (tmp_path / "gercek.csv").open("w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["t", "box_u_min", "box_v_min", "box_u_max", "box_v_max", "visible"])
        w.writerow([67.1, 10, 10, 50, 90, 1.0])
    k = km.kare_sonuclari(tmp_path, km.Gercek(tmp_path / "gercek.csv"))
    assert [(x["kare_no"], x["karar"], x["hedef"]) for x in k] == [
        (10, "gonder", True), (11, "yok", False),
    ]  # fmt: skip

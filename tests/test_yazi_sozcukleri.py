"""Words that must not appear in the texts a user reads (m20-adlandirma-duzeni, criterion 1).

Read: the string literals of the interface (QML, C++), the values of the block cards and the
presets, the messages of the chain (src/vision/zincir) and arayuz/README.md. Not read: comments,
docstrings, code names. A text that needs a listed word is an exception below, with its reason."""

import ast
import re
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[1]

# pattern, what to write instead
WORDS = [
    (r"\b(Kurt|Ortatepe|Yusuf|Ahmet|Hüseyin|Claude)\b", "bileşenin adı (takip modu, Vision)"),
    (r"\bk\d'n[iı]n\b|\bAdım \d|\bm\d\d'(te|ta|de|da|nın|nin|ün|un)\b", "iş izi yazılmaz"),
    (r"\bm\d\d yazılınca", "iş izi yazılmaz"),
    (r"\b\d\d\.(11|12)'?(de|den|te|ten)\b", "iş izi yazılmaz"),
    (r"Mission Planner|ArduPilot|(QGC|QGroundControl)('deki)? gibi", "değerin ne olduğu"),
    (r"(?i)\byaş[ıi]?\b", "gecikme"),
    (r"(?i)\bkonu(su|ları|larını|sunu|ya|dan|yu)?\b(?! (açık|edi))", "topic"),
    (r"(?i)\bortanca(sı)?\b", "medyan"),
    (r"\bp95\b", "%95 sınırı ya da açık cümle"),
    (r"(?i)\bkusursuz\b", "ground truth"),
    (r"(?i)\btarif(i|in|ler|leri|inin|ten|te|le|ini|e|lerin)?\b(?!/)", "preset"),
    (r"(?i)\bkip(i|in|te|ine|inde)?\b", "ortam"),
    (r"(?i)\bboru(su|yu|nun)?\b", "GStreamer hattı"),
    (r"(?i)\btohum(u|suz|la|lu)?\b", "tekrar numarası"),
    (r"(?i)\bkalp atışı", "heartbeat"),
    (r"(?i)\btakas\b", "Değiştirince: …"),
    (r"m/sn\b|°/sn\b", "m/s, °/s"),
    (r"\bARMED\b|\bDISARMED\b|(?i:\b(dis)?arm'(lı|da|dayken|lıydı|lıyken)\b)", "Armed, Disarmed"),
    (r"(?i)\bkalkış|\biniş|\bin(ince|erken)\b", "Takeoff, Land"),
    (r"(?i)\bbatarya|\byükseklik|\byüksekliğ", "Battery, Altitude"),
    (r"(?i)\bduvar\b", "gerçek saat"),
    (r"\b(koşar|koşuyor|koşan|koşulan|koşması|koşunca|koşturur)\b", "çalışır"),
    (r"\b(?!yayın|kayın|beyin|şeyin)\w+(mayın|meyin)\b|(?i:\b(siz|sizin)\b)", "sen"),
    (r"\b(açın|kapatın|seçin|geçin|basın|bakın|yazın|kurun|çalıştırın|getirin|bırakın)\b", "sen"),
    (r"\b(başlatın|atlayın|derleyin|bekleyin|deneyin)\b", "sen"),
    (r"\w+(ırsınız|irsiniz|ursunuz|ürsünüz|tığınız|tiğiniz)\b", "sen"),
    (r"\w+(rsanız|rseniz|diyseniz|tıysanız)\b|\b(geldiniz|Hazırsınız|kendiniz)\b", "sen"),
    (r"\b(alın|verin|girin|silin|taşıyın|tıklayın|düzeltin|indirin|değiştirin|edin)\b", "sen"),
    (r"(?i)herkeste aynı\b(?!dır)|\bSenin \(", "Ortak (repoda), Kişisel"),
    (r"\bTakipçi\b|\bDüşüş\b", "Takip modu, Takipten çıkış"),
    (r"\bYarısı görüntüde\b|\bKenar boşluğu\b", "Yarı görünür kare %, Kenara uzaklık"),
    (r"\bSayılar\b", "Değerler"),
    (r"\b(AYNI|FARKLI|RET|YOK|DEĞİL)\b", "cümle içinde büyük harf yok"),
    (r"/home/|Desktop/Follow", "kişisel yol yok"),
]  # fmt: skip

# file name (or *), text, why it stays
ALLOWED: list[tuple[str, str, str]] = [
    ("CameraPanel.qml", "YOK", "the badge, in capitals as KADRAJDA, KISMEN and KAYIP"),
    ("KeyboardContent.qml", "koşar", "the person runs"),
    ("KeyboardContent.qml", "koşuyor", "the person runs"),
    ("*", "/tarifler", "the presets' folder"),
    ("*", "config/tarifler", "the presets' folder"),
    ("README.md", "`kusursuz`", "the presets' file names"),
    ("*", "kamera-konusu", "a command line option"),
    ("*", "--tohum", "an option of sim_konum_paylas"),
    ("ayar.py", "kip etkin|golge", "a word of the command vision_ayar"),
    ("dongu.py", "(durum, ayar, kip, blok", "the names of the requests"),
    ("dongu.py", "kip ", "the event's name in olaylar.txt; vision_status.cpp reads it"),
    ("vision_status.cpp", "kip golge", "the event's name in olaylar.txt"),
    (
        "kayit.py",
        "ekleme kipinde",
        "olaylar.txt's header, the same as Autopilot's sim_kayit writes",
    ),
    ("tarif.py", "[yükseklik, genişlik]", "a picture's height"),
]


def c_strings(source: str) -> list[tuple[int, str]]:
    """The string literals of a QML or C++ source with their lines; comments are skipped."""
    token = re.compile(
        r"//[^\n]*|/\*.*?\*/|R\"\((?P<raw>.*?)\)\"|\"(?P<d>(?:\\.|[^\"\\\n])*)\"|'(?P<s>(?:\\.|[^'\\\n])*)'",
        re.S,
    )
    found = []
    for m in token.finditer(source):
        text = m["raw"] or m["d"] or m["s"]
        if text:
            text = re.sub(r"\\u([0-9a-fA-F]{4})", lambda u: chr(int(u[1], 16)), text)
            found.append((source.count("\n", 0, m.start()) + 1, text))
    return found


def python_strings(source: str) -> list[tuple[int, str]]:
    """The string constants of a Python source with their lines; docstrings are skipped."""
    tree = ast.parse(source)
    docs = {
        id(n.body[0].value)
        for n in ast.walk(tree)
        if isinstance(n, ast.Module | ast.ClassDef | ast.FunctionDef | ast.AsyncFunctionDef)
        and n.body
        and isinstance(n.body[0], ast.Expr)
    }
    return [
        (n.lineno, n.value)
        for n in ast.walk(tree)
        if isinstance(n, ast.Constant) and isinstance(n.value, str) and id(n) not in docs
    ]


def yaml_strings(value: object, key: str = "") -> list[tuple[str, str]]:
    """The string values of a card or a preset; `owner` names the person in charge and stays."""
    if isinstance(value, dict):
        return [x for k, v in value.items() if k != "owner" for x in yaml_strings(v, f"{key}.{k}")]
    if isinstance(value, list):
        return [x for v in value for x in yaml_strings(v, key)]
    return [(key, value)] if isinstance(value, str) else []


def texts() -> list[tuple[str, object, str]]:
    out: list[tuple[str, object, str]] = []
    for path in sorted((ROOT / "arayuz" / "qml").glob("*.qml")) + sorted(
        (ROOT / "arayuz" / "src").glob("*.[ch]*")
    ):
        out += [(path.name, *x) for x in c_strings(path.read_text(encoding="utf-8"))]
    for path in sorted((ROOT / "src" / "vision" / "zincir").glob("*.py")):
        out += [(path.name, *x) for x in python_strings(path.read_text(encoding="utf-8"))]
    for folder in ("bloklar", "tarifler"):
        for path in sorted((ROOT / "config" / folder).glob("*.yaml")):
            out += [
                (path.name, *x)
                for x in yaml_strings(yaml.safe_load(path.read_text(encoding="utf-8")))
            ]
    readme = ROOT / "arayuz" / "README.md"
    out += [
        (readme.name, n, line)
        for n, line in enumerate(readme.read_text(encoding="utf-8").splitlines(), 1)
    ]
    return out


def found_words(items: list[tuple[str, object, str]]) -> list[str]:
    hits = []
    for name, where, text in items:
        if re.fullmatch(r"[a-z0-9_.]+", text):  # a key or a file name of the code, not a text
            continue
        for file, allowed, _why in ALLOWED:
            if file in ("*", name):
                text = text.replace(allowed, "")
        for pattern, instead in WORDS:
            for m in re.finditer(pattern, text):
                around = text[max(0, m.start() - 60) : m.end() + 60]
                hits.append(f"{name}:{where}: '{m[0]}' ({instead}) — {around!r}")
    return hits


def test_the_reader_sees_texts_and_skips_comments() -> None:
    assert c_strings('// "Kurt"\ntext: "a \\"b\\"" /* "c" */ + \'d\'') == [
        (2, 'a \\"b\\"'),
        (2, "d"),
    ]
    assert python_strings('"""doc"""\nx = f"a {1} b"\n') == [(2, "a "), (2, " b")]
    assert yaml_strings({"owner": "Yusuf Kurt", "options": [{"name": "x"}]}) == [
        (".options.name", "x")
    ]
    assert len(found_words([("a.qml", 1, "Kurt'un modu, hız 3 m/sn")])) == 2
    assert len(texts()) > 4000


def test_no_unwanted_word_in_a_text_the_user_reads() -> None:
    hits = found_words(texts())
    assert not hits, f"{len(hits)} yer:\n" + "\n".join(hits)


def test_the_line_the_interface_looks_for_is_the_line_the_chain_prints() -> None:
    """records.cpp reads the chain's log and looks for this very line (a chain that got to run)."""
    line = "Durdurmak için Ctrl+C."
    printed = python_strings((ROOT / "src/vision/zincir/ana.py").read_text(encoding="utf-8"))
    looked_for = c_strings((ROOT / "arayuz/src/records.cpp").read_text(encoding="utf-8"))
    assert line in [text for _, text in printed]
    assert line in [text for _, text in looked_for]

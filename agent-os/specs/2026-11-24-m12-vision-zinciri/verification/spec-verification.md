# Kendi denetimim (spec-verifier'ın yaptığı denetim) — s1, 24.11.2026

Denetlenen: `karar.md` ve üç spec klasörü (`2026-11-24-m12-vision-zinciri`, `2026-11-24-m08-laptop-algilama`,
`2026-11-24-m11-hedef-secici`). Ölçüt: Vision'daki `spec-verifier.md` tanımının 7 denetimi + çatı `CLAUDE.md` kuralları,
`agent-os/standards/`, Vision `CLAUDE.md`, koordinatörün 24.11 "Kendin dene" düzeltmesi.

## Özet

- Genel durum: **Sorunlar bulundu, düzeltildi**; kalanlar bilerek bırakılan sapmalardır (aşağıda, gerekçeli).
- Yeniden kullanım: **geçti** (p1 prototipi, m10, `sim-yon`, Kurt'un alıcısı her spec'te adıyla; yeni kod yazılmayan
  yerler açık: m10'un yönü).
- Test sınırları: **uyumlu** (her uygulama grubu 2–8 test; son gruplar en çok 10 ek test).

## Yapısal denetim (1–2)

| Denetim | m12 | m08 | m11 |
|---|---|---|---|
| `planning/initialization.md`, `planning/requirements.md`, `spec.md`, `tasks.md` | var | var | var |
| `planning/visuals/` | 3 şema (tasarım 2.2, 3.1, 3.3) | 1 (a2 `ornek_kutular.png`) | 1 (tasarım 5.2) |
| `implementation/` (boş) | var | var | var |
| Görseller `requirements.md`'de anılıyor | evet | evet | evet |
| Klasör adı `YYYY-MM-DD-mNN-ad`, dal `ozellik/mNN-ad`, commit öneki klasör adı | evet | evet | evet |

**Requirements doğruluğu.** Bu taslakta canlı soru-cevap turu yapılmadı (görev öyle tanımlandı). Her "Answer" yazılı bir
kaynağa (toplantı notu, Ahmet'in 24.11 cevapları, `kararlar.md`, tasarım belgesi, a2/v1) dayanıyor ve kaynağı yanında;
kaynağı olmayanlar "Claude'un kararı" ya da "Karar bekliyor (H#)" diye ayrı işaretli. Ahmet'in sözleri aynen alıntılı
(Initial Description). Vision'a taşınmadan önce Ahmet bu cevapları gözden geçirmeli: özellikle "Claude'un kararı"
olanlar (m08 Q3, Q4, Q8; m11 Q6–Q8; m12 Follow-up 3–4).

## İçerik denetimi (3–7)

### Görseller
- m12: `01` bloklar → GG2'nin 2.0'ı; `02` takma akışı → GG5'in 5.0'ı; `03` gölge kipi → GG3'ün testi. (İlk sürümde
  görevler görsellere ad vermiyordu: **düzeltildi**.)
- m08: `01` → GG4 4.2 (aynı renklerle yeniden çizim). (**Düzeltildi**.)
- m11: `01` → GG1 kabul kriteri (şemadaki her geçiş en az bir testte).

### İzlenebilirlik (gereksinim ↔ spec ↔ görev)

**m12**

| `requirements.md` işlevi | `spec.md` | `tasks.md` |
|---|---|---|
| Tek program, kısa komutlar | G1 | 1.5, 2.5, 4.4 |
| Tarif ve profiller | G2 | 1.3, 1.4 |
| Sözleşmeler | G3 | 1.2 |
| Kare kaynakları (gz, picamera2, video) | G4 | 2.2 |
| Kusursuz kutu, basit seçici | G5 | 2.3, 2.4 |
| Pikselden yön (m10) | G6 | 2.4 |
| Gönderici, bozucu, gölge/etkin | G7 | 3.2–3.4 |
| Durum JSON, ayar kanalı | G8 | 4.2–4.4 |
| Blok dosyaları, güvenlik | G9 | 5.2–5.5 |
| Kayıt, ölçüm | G10 | 3.5, 6.2–6.5 |

**m08**: karar → G1 → 1.4, 4.5 · `opencv_onnx` → G2 → 1.2, 1.3 · `ultralytics_pt` → G3 → 2.2, 2.3 · Model yükle → G4
→ 3.2–3.4 · güven eşiği → G5 → 3.3, 3.4 · profil kuralları ve tarifler → G6 → 1.5, 2.4, 3.2 · resmî ONNX → G7 → 1.4 ·
ölçüm → G8 → 4.2–4.4.

**m11**: kilitli seçici → G1 → 1.2 · kayıp kuralı → G2 → 1.3, 2.2 · kararın gönderimle ilişkisi → G3 → 2.2 · kenar →
G4 → 1.3, 2.4 · tarifler ve bağlama → G5 → 2.3, 2.4 · testler → G6 → 1.1, 2.1 · simde doğrulama → G7 → 3.2–3.4.

Her görev bir gereksinime dayanıyor; gereksinimi olmayan görev yok.

**Testsiz kalan gereksinimler (ilk sürümde bulundu, düzeltildi):**
- m12 G7 "seri bağlantı koparsa yeniden açılır" ve "etkine geçişte 0,6 s susma, 5 s kalp atışı": GG3 testlerine eklendi.
- m12 G4 "kamera değerleri FARKLI iken etkin kipe geçilmez": GG4 testine eklendi.
- m12 G1 "Ctrl+C / TERM düzgün kapanış, ikinci Ctrl+C": GG6'nın ek test adaylarına yazıldı (sinyal testleri yavaş ve
  kırılgan olabildiği için gruplara değil son gruba).

**Yanlış beklenti (bulundu, düzeltildi):** m12'nin Ölçütler tablosu ve GG6 "Kendin dene"si gölge → etkin geçişinde
"Hold olmaz" diyordu. `sim-yon`'u elle durdurup `vision-ayar kip etkin` yazmak, 0,6 s susma ve 1 Hz kalp atışı
beklemesiyle 1,5 s'yi aşar; Kurt'un modu Hold'a geçer (tasarım 3.5 de bunu bekliyor). Beklenti "Hold olur, QGC'den AUTO
FOLLOW yeniden seçilince zincirle sürer" diye düzeltildi.

### Kapsam dışı iş var mı
- Hiçbir spec m07 (Hailo), m20 (arayüz), m17 (deneme klasörü, özet), m15 (PX4) işine görev koymuyor.
- Sınırda olanlar ve gerekçesi:
  - m12'deki `picamera2` kaynağı ve `pi` profili: görev tanımı ve tasarım (`--profil sim|pi`, "aynı kod") istiyor; Pi'de
    çalıştığı iddia edilmiyor ("Pi'de denenmedi; m23"), yalnız sahte modülle test ediliyor.
  - m12'deki `video` kaynağı ve `her_kare`: testler (CI'da sim yok) ve m08'in iki yol karşılaştırması için gerekli.
  - m12'deki canlı ayar kanalı (5611): görev tanımı "güven eşiğinin canlı değişmesi"ni ve "zincirin sağladığı arayüz"ü
    istiyor; tasarımda yolu yazmıyordu (H15).
  - m12'deki arm kilidi (Pi): tasarım 3.5'in güvenlik kuralı; iki taraflı doğrulama standardına uygun.
- Aşırı mühendislik denetimi: yeni paket yok (m08'in `.pt` yolu hariç, H8); yeni dosya biçimi yalnız tarif (tasarımda
  var) ve durum / ayar JSON'u (önceki simde var). Ayrı bir "kayıt komutu" ya da analiz betiği Vision'a konmadı (4. adımın
  işi); ölçüm p1'in betikleriyle yapılır ve bu açıkça yazılı.

### Test sayıları ve görev sayıları
| Spec | Grup başına test (madde) | Son grup ek test | Grup başına alt görev | Toplam alt görev |
|---|---|---|---|---|
| m12 | 6 · 6 · 7 · 6 · 4 (bazı maddeler parametrize, ~30–40 test) | ≤ 10 | 8 · 8 · 8 · 7 · 8 · 7 | 46 |
| m08 | 7 · 4 · 5 | ≤ 10 | 8 · 7 · 7 · 7 | 29 |
| m11 | 7 · 4 | ≤ 10 | 7 · 7 · 7 | 21 |

Hepsi spec-verifier'ın 2–8 test ve 3–10 alt görev sınırında. `spec.md`'lerde gereksinim sayısı ≤ 10, madde sayısı ≤ 8.

## Kurallara uyum

| Kural | Durum |
|---|---|
| 1 PX4 kilidi | Hiçbir spec PX4 dosyasına dokunmuyor; Kurt'un modu yalnız yerel deney dalında deneniyor |
| 2 Yasak komutlar | Yok; push / amend / rebase / `reset --hard` görevlerde açıkça yasak |
| 3 Branch → PR → onay | Her spec ayrı dal ve PR; push yalnız Ahmet isteyince |
| 4 Sürüm sabitliği | m12, m11 yeni paket yok; m08 `.pt` yolu H8'e bağlı, paket yokken Türkçe ret; `onnx` Vision'a girmiyor (`karar.md` §6a) |
| 5 Gazebo Harmonic | Yalnız `gz_*`; Classic yok |
| 6 `tez-*` tag | Spec'ler tag açmıyor; uçtan uca koşularda commit'ler sonuç belgesine yazılıyor (tag ekibin işi) |
| 7 Çatıya / Autopilot'a bağımlılık yok | `src/` `../` kullanmıyor; `sim_ortak` içe aktarılmıyor; simin adları ve kamera değerleri profilde değer; kusursuz kutu mesajla geliyor |
| 8 Kökte araç ayarı yok | Spec'ler yalnız Vision'a yazıyor |
| 9 Büyük dosya yok | Modeller `~/auto-follow-modeller/`, kayıtlar `~/auto_follow_kayitlar/` |
| 10 Küçük commit | Her görev grubu ayrı commit, önekli; dosyalar adıyla; `main`'de commit yok |
| 11 Numara ve doküman | m12, m08, m11; "Varsayımlar" bölümü üçünde de; ortak spec'e ait konular (eksen, birim, AF_LOS / H12, port, saat, durum JSON / H15, kayıt sütunları) orada |
| İsimlendirme | Adlar "öneri" diye işaretli; işi yapan değiştirebilir |
| Standartlar | Türkçe terminal mesajı, tip ipuçları, `logging`, iki taraflı doğrulama, MAVLink gidiş-dönüş testi, donanım taklidi, "göz kararı test değil" |
| Kendin dene (koordinatör) | Otomatik denetlendi: kod bloklarında `&&`, `;`, `\|`, `/home/ahmet`, `$` yok, hiçbir satır 80 karakteri geçmiyor; `cd` ayrı satırda; kalkışlı her adımda "QGC'yi Claude açar"; standart komutlar (`make px4_sitl gz_x500_kamera_35_duz_alan`, `commander takeoff` / `land`, `sim-yon`, `sim-rota`) |

## Bilerek bırakılan sapmalar (gerekçeli)

1. **Grup sonunda bütün test takımı çalışıyor.** Agent OS "yalnız yeni testler" der; Vision `CLAUDE.md` her commit
   öncesi `ruff format`, `ruff check`, `pytest -q` ister ve takım saniyeler sürer. Proje kuralı geçerli (m10 da böyle).
2. **`spec.md` / `requirements.md` başlıkları İngilizce şablon başlıkları** (Goal, User Stories …); içerik Türkçe.
   Vision'daki tek spec (m10) böyle; spec-verifier yapıyı bu başlıklarla denetliyor. `tasks.md` m10 gibi Türkçe.
3. **`spec.md`'ye şablon dışı bölümler** (Varsayımlar, Bağımlılıklar, Ölçütler, Açık kararlar, Kendin dene kuralları):
   "Varsayımlar" çatı `CLAUDE.md` kural 11'in şartı; ötekiler görev tanımının istediği içerik (ölçütler, kendin dene).
4. **Simde ölçüm `HEADLESS=1 make px4_sitl` yerine p1'in yalıtılmış deneme simiyle** (`GZ_PARTITION`, PX4 `-i 1`,
   penceresiz): Ahmet'in açık simine ve ekranına dokunmamak için (bellek: "pencere açma", "herkeste aynı / -w ile ayrı
   klasör"). Ahmet'in "Kendin dene" adımları ise standart `make` komutuyla.
5. **Ölçüm betikleri repo dışında (p1)** 4. adıma kadar: analiz tek yerde (m17, k1'in tasarımı) olsun diye Vision'a ikinci
   bir analiz kodu konmadı; hangi betiğin hangi sürümüyle ölçüldüğü sonuç belgesine yazılır.
6. **Klasör tarihleri 2026-11-24** (taslağın yazıldığı gün); Vision'a taşınırken değiştirilmez.

## Kalan riskler ve açıklar

- **m10 main'de değil (H14)**: m12'nin 2. grubu ve sonrası buna bağlı. Gecikirse dal m10'un ucundan açılır.
- **Kusursuz kutu yayıncısı yok (A1)**: m06'da yapılmadan m12'nin sim denemeleri yapılamaz.
- **Sim hızı**: p1'in ön ölçümünde modelli zincir 0,88–0,90 (hedef ≥ 0,99). m08 ölçer; çözüm uydurulmadı.
- **v0.2'nin iki yolu arasında %60,7 / %68,6 farkı** (p1 ön ölçüm): m08 GG4 aynı karelerde ölçer.
- **p1'in `olcumler.md`'si gelmedi**: spec'lerdeki "ön değer"ler `ozet.json`'lardan; p1 raporu gelince Ölçütler
  tablolarındaki ön değerler denetlenmeli.
- **picamera2 renk sırası ve `SensorTimestamp`'in saat alanı**: Pi'de doğrulanmadı (m23).
- **m11'in çoklu kişi doğrulaması yalnız sentetik** (simde tek insan): açıkça sınır olarak yazıldı.
- **Durum ve ayar JSON'u (H15)** m20 yazılınca değişebilir; şema sürüm alanı (`surum: 1`) bunun için.

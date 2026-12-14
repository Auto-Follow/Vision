# Görev Listesi: m12 — Vision zinciri ve AF_LOS gönderici

## Genel Bakış

- Spec: `spec.md` · Gereksinimler: `planning/requirements.md` · Görseller: `planning/visuals/` (3 şema).
- Repo: `Vision`, dal `ozellik/m12-vision-zinciri`. Kod yalnız bu repoya yazılır.
- Toplam: 11 görev grubu (28.11: açık bloklar için 7–11 eklendi, K12), 48 + 32 alt görev (27.11: 4. gruba Ö1 ve Ö2 eklendi). Tahmini süre ~3,5 iş günü (GG1 0,5 · GG2 0,75 · GG3 0,75 · GG4 0,5 ·
  GG5 0,5 · GG6 0,5).
- Sıra: m12 → m08 → m11 (`planning/karar.md`). m08 ve m11 bu spec'in sözleşmelerini ve alt süreç düzenini kullanır.

### Başlamadan önce (bağımlılıklar)

- **m10 main'de olmalı** (Görev grubu 2'den önce; H14). Görev grubu 1 m10'suz yapılabilir.
- **m06'da kusursuz kutu yayıncısı** (`sim-kutu`, Autopilot `ozellik/m06-sim-v2`, Ahmet'in Adım 44'ü; A1) Görev grubu
  2'nin sim denemesinden önce. Konu ve biçim `spec.md` "Varsayımlar"da. Aynı commit yerel deney dalına
  (`deney/m06-m15-birlesik`, `~/Desktop/Projects/Autopilot-m15-deneme`) da alınır; push yok.
- Vision `.venv` hazır (`--system-site-packages`); Claude her grubun başında `.venv/bin/pip install -e . --no-deps`
  çalıştırır (giriş noktaları `.venv/bin/`'e girer).

### Uygulama notları (vz, 27.11)

- **Çalışma yeri.** Hüseyin H3'ü onaylayana dek Vision'ın ayrı yerel kopyası `~/Desktop/Projects/Vision-m12-deneme`,
  yerel dal `deney/m12-vision-zinciri`, m10'un ucunun (`91cf65a`) üstünde (karar.md §4). Push kapalı
  (`origin` yerel Vision, push adresi `no_push`). Onaydan sonra Ahmet dalı asıl Vision'a `ozellik/m12-vision-zinciri`
  adıyla alır.
- **m10'a dokunulmaz** (koordinatör kuralı, 27.11): Ortatepe'nin dosyalarında (`src/vision/gorus_dogrultusu.py`,
  `kamera_modeli.py`, `config/kamera/*.yaml`, testleri, spec klasörü) tek satır değişmez; `ruff format` yalnız zincirin
  dosyalarına adıyla uygulanır, `ruff check .` ve `ruff format --check .` bütün depoya (yalnız okur). Her grup sonunda
  m10 dosyalarının `91cf65a` ile aynı olduğu denetlenir.
- **Python.** Bu kopyada asıl Vision'ın `.venv`'i kullanılır, ona `pip install` yapılmaz; giriş noktaları kurulu değil:
  `src/` klasöründen `python -m vision.zincir <tarif>` (ve 4. gruptan sonra `python -m vision.zincir.ayar ...`).
  `pyproject.toml`'a pytest için `pythonpath = ["src"]` eklendi: testler kurulu paketi değil depodaki `src/`'yi sınar.
- **Adlar (değişen).** Giriş noktaları `vision_zinciri`, `vision_ayar` (spec'teki `vision-zinciri`, `vision-ayar`
  yerine): 27.11'in komut adları kararı (K11) "bütün komutlarımız alt çizgili". s2'nin arayüz taslağı da buna göre
  güncellenmeli. Hata sınıfı `TarifError` (`ValueError`'dan; ruff N818 `Error` soneki ister).
- **Profil şeması.** Saatin konusu kare kaynağının içinde (`kare_kaynagi.saat_konusu`); saatin türü kaynaktan gelir
  (gz → sim saati, picamera2 → `time.monotonic`, video → videonun kendi zamanı), spec'teki ayrı "saat türü" alanı yok.
  Konu adlarında `{dunya}` ve `{dron}` doldurulur: yalıtılmış deneme siminde tarif yalnız `kare_kaynagi.dron`'u ezer.
  Türlü bölümler (`kare_kaynagi`, `algilayici`, `hedef_secici`, `pikselden_yon`): tarifteki bölüm profildekinden başka
  türdeyse onun yerine geçer, aynı türdeyse alan alan birleşir; kısa biçim `hedef_secici: en_guvenli`. Kodun
  varsayılanları profilin altında (`tarif.VARSAYILAN`); profiller değerleri yine açıkça yazar.
- **Pi profili.** `renk_sirasi: BGR`: picamera2 belgesine göre "RGB888" bellekte B, G, R sıralıdır, zincir RGB'ye
  çevirir. Pi'de denenmedi (m23); kod iki sırayı da destekler.
- **Terminal.** Blokların ve bağlantının uyarıları `UYARI: ...` diye düz Türkçe satır (`logging`).

### Tüm görev grupları için geçerli kurallar

- Python 3.12 ve 3.13; 3.13'e özgü söz dizimi yok; tip ipuçları ve herkese açık işlevlerde docstring (eksen ve birim
  yazılır). Ruff: satır 100, `E,F,W,I,B,UP,N,ANN`.
- `src/` Autopilot'a ve çatıya başvurmaz (kural 7); `sim_ortak` içe aktarılmaz; simin adları ve kamera değerleri
  profilde değer olarak durur. `gz.*`, `picamera2` ve pymavlink yalnız kendi modüllerinde ve gerektiğinde içe aktarılır.
- `requirements/` değişmez, yeni pip paketi yok. Kodda `if simulation:` yok.
- Adlar (`vision/zincir/...`, `config/profil/`, `config/tarifler/`, `ornek_bloklar/`, giriş noktaları) önerilir;
  değişirse bu dosyaya yazılır.
- "Varsayımlar"daki her şey kodda ve docstring'de "varsayım (m03/m05 yazılınca güncellenecek)" diye işaretlenir.
- Testler: her grupta 2–8 odaklı test, önce yazılır; grup sonunda yalnız o testler, sonra bütün takım. Testler donanımsız,
  Gazebo'suz, ağ olarak yalnız `127.0.0.1` UDP.
- Grup sonu doğrulaması (ayrı satırlar, Vision kökünde): `.venv/bin/ruff format .` · `.venv/bin/ruff check .` ·
  `.venv/bin/pytest -q`.
- Her grup kontroller geçince ayrı commit: `2026-11-24-m12-vision-zinciri: Görev grubu <N> — <ne yapıldı>`. Dosyalar
  adıyla eklenir (`git add -A` / `git add .` yok). Push, amend, rebase, `reset --hard` yok; `main`'de commit yok
  (`git rev-parse --show-toplevel` ile repo denetlenir).
- Kare, video, kayıt, model repoya girmez (kural 9).
- **Kendin dene** (`spec.md` "Kendin dene kuralları"): her satır tek iş, `&&` `;` `|` yok, `~` ile, `cd` ayrı satırda;
  standart komutlar (`make px4_sitl gz_x500_kamera_35_duz_alan`, `commander takeoff` / `land`, `sim-yon`, `sim-rota`);
  kalkışlı adımlarda "QGC'yi Claude açar". Claude grubun sonunda Ahmet'e bir de görsel çıktı verir (terminal görüntüsü,
  grafik ya da kayıttan çizim).

## Görev Listesi

### Temel

#### Görev Grubu 1: Paket iskeleti, sözleşmeler, tarif ve profiller, `vision_zinciri` girişi
**Bağımlılıklar:** Yok

- [x] 1.0 Zincirin iskeletini ve yapılandırmasını kur
  - [x] 1.1 2–8 odaklı test yaz (öneri `tests/test_zincir_tarif.py`, `tests/test_zincir_sozlesmeler.py`)
    - Profil + tarif + komut satırı birleşimi ve öncelik (komut satırı > tarif > profil)
    - Bilinmeyen anahtar ve yanlış tür: alan adını söyleyen `ValueError`
    - Kökünde `vision_zinciri:` olan deneme tarifi okunur; `golge_kipi: false` → `kip: etkin`
    - `kutu_denetle`: sonlu, görüntü içinde, en az 1 px, güven 0..1 (parametrize, tek test)
    - `yon_denetle`: birim uzunluk, NaN / uzunluk 0,9 reddedilir
    - `vision_zinciri` argümansız: tarif listesi, çıkış 0; bilinmeyen tarif: Türkçe hata, çıkış 2
  - [x] 1.2 `src/vision/zincir/` paketini ve `sozlesmeler.py`'yi yaz (`Kare`, `Kutu`, `kutu_denetle`, `yon_denetle`,
    algılayıcı / seçici / yön protokolleri; p1 `bloklar.py`'den taşı)
  - [x] 1.3 Tarif ve profil yükleyicisini yaz (öneri `tarif.py`): şema, öncelik, deneme tarifi uyumu, depo kökünü bulma
    (deponun dışına çıkmaz), `~` açma; m10'un YAML yükleme üslubu
  - [x] 1.4 `config/profil/sim.yaml`, `config/profil/pi.yaml` ve `config/tarifler/kusursuz.yaml`'ı yaz (spec gereksinim 2;
    `pi.yaml`'da Pi değerleri "m04/m23'te doğrulanacak" notuyla)
  - [x] 1.5 `vision_zinciri` girişini yaz (öneri `ana.py`; `pyproject.toml` `[project.scripts]`): argüman ayrıştırma
    (`<tarif>`, `--etkin`, `--profil`, `--kayit`), tarif listesi, Türkçe hata ve çıkış kodları
  - [x] 1.6 Yalnız 1.1'deki testleri çalıştır
  - [x] 1.7 Grup sonu doğrulaması (ruff format, ruff check, pytest)
  - [ ] 1.8 Commit: `2026-11-24-m12-vision-zinciri: Görev grubu 1 — sözleşmeler, tarif ve profiller`

**Kabul Kriterleri:**
- 1.1'deki testler geçer; `.venv/bin/vision_zinciri` tarifleri listeler.
- Profil farkları yalnız YAML'da; kodda `if simulation:` yok.

**Kendin dene** (sim gerekmez; yerel kopyada, kurulu giriş noktası yokken `python -m` ile)
```
cd ~/Desktop/Projects/Vision-m12-deneme/src
~/Desktop/Projects/Auto-Follow/Vision/.venv/bin/python -m vision.zincir
```
Görürsün: `Tarifler: kusursuz` ve `Kullanım: vision_zinciri <tarif>`.
```
~/Desktop/Projects/Auto-Follow/Vision/.venv/bin/python -m vision.zincir yok
```
Görürsün: `HATA: 'yok' adında tarif yok. Tarifler: kusursuz`.
```
cd ~/Desktop/Projects/Vision-m12-deneme
~/Desktop/Projects/Auto-Follow/Vision/.venv/bin/pytest -q
```
Görürsün: en altta `... passed` (kırmızı satır yok).
(Vision'a alındıktan sonra aynısı `cd ~/Desktop/Projects/Auto-Follow/Vision`, `.venv/bin/vision_zinciri`,
`.venv/bin/vision_zinciri yok`, `.venv/bin/pytest -q`.)

### Zincirin içi

#### Görev Grubu 2: Kare kaynakları, kusursuz kutu, m10 yön bloğu, basit seçici; gölgede çalışan döngü
**Bağımlılıklar:** Görev Grubu 1; m10 main'de (H14); m06 `sim-kutu` (A1)

- [x] 2.0 Zinciri gölge kipinde uçtan uca çalıştır (gönderici hariç; bloklar `planning/visuals/01-uc-katman-bloklar.png`'deki sırayla)
  - [x] 2.1 2–8 odaklı test yaz (öneri `tests/test_zincir_kaynaklar.py`, `tests/test_zincir_bloklar.py`)
    - `video` kaynağı: testte üretilen 10 karelik MJPG `.avi` → RGB kareler, artan `t_cekim`; yanında
      `kamera_kareler.csv` varsa zaman oradan; `her_kare: true` ile 10 karenin 10'u işlenir
    - `picamera2` kaynağı sahte modülle: renk sırası profile göre RGB'ye çevrilir, `SensorTimestamp` [ns] → [s]
    - Kusursuz kutu: damga eşleşmesi, 50 ms'de gelmeyen kutu → boş kare ve sayaç, kırpma, `gorunen_esigi`
    - `ortatepe_m10` bloğu `sitl.yaml` ile: ortası (1152, 648) olan kutu → (cos 35°, 0, sin 35°) ± 1e-6
    - `en_guvenli` seçici: en güvenli kutu; boş listede None
    - Ana döngü sahte kaynak + sahte algılayıcıyla gölgede: kutu → `karar: gonder` (sanal sıra artar), kutu yok →
      `karar: yok`; `camera_info` farklıysa "FARKLI"
  - [x] 2.2 Kare kaynaklarını yaz (öneri `kaynaklar.py`, `saat.py`): `gz` (ham abonelik, en yeni kare, gerekirse çözme,
    `RGB_INT8` denetimi, `camera_info` denetimi), sim saati (yalnız dünya yayınlarken abonelik, 0,5 s'de bakış),
    `monotonic` saat, `picamera2`, `video`; p1 `KareKaynagi` ve `SimSaati`'ni taşı
  - [x] 2.3 Kusursuz kutu algılayıcısını yaz (öneri `kusursuz_kutu.py`): profildeki konu, damga tamponu, eşleşme,
    kırpma, eşik, `kare_gerekli = False`; yalnız `sim` profilinde izinli
  - [x] 2.4 Yön ve seçici bloklarını yaz (öneri `yon.py`, `secici.py`): `ortatepe_m10` (m10 işlevleri olduğu gibi),
    dosya yönü (`piksel_to_yon`), `en_guvenli`, dosya seçici (`sec`)
  - [x] 2.5 Ana döngüyü gölge kipinde yaz: kaynak → algılayıcı → seçici → yön → karar; saniyede bir Türkçe satır;
    Ctrl+C / TERM ile düzgün kapanış (gönderici ve kayıt 3. grupta)
    - Uygulandı (vz): `kaynaklar.py` (üç kaynak ve saatleri; ayrı `saat.py` yok: saat kaynağın parçası),
      `bloklar.py` (`KutuDinleyici`, `KusursuzKutu`, `EnGuvenli`, `DosyaSecici`, `OrtatepeM10Yon`, `DosyaYon`; önerilen
      `kusursuz_kutu.py`, `yon.py`, `secici.py` tek dosyada), `blok_dosyasi.py` (`yukle`, `islev_al`; 5. grupta sınama
      eklenir), `dongu.py` (`Zincir`). Kare ile kutu damgayla, en çok 1 ms farkla eşleşir (kareler 33 ms arayla).
      Video kaynağında `kamera_kareler.csv`'nin `kopya = 1` kareleri atlanır (aynı resim, aynı zaman).
  - [x] 2.6 Yalnız 2.1'deki testleri çalıştır
  - [x] 2.7 Grup sonu doğrulaması
  - [ ] 2.8 Commit: `2026-11-24-m12-vision-zinciri: Görev grubu 2 — kare kaynakları, kusursuz kutu, m10 yönü`

**Kabul Kriterleri:**
- 2.1'deki testler geçer; simde zincir gölgede çalışır ve `camera_info` ↔ `sitl.yaml` "AYNI" der.
- İnsan kadrajdan çıkınca "hedef YOK", girince "hedef var".
- Sonuç (vz, 27.11, `implementation/kisa-sim-denemesi-2711.md`): gölgede 30 kare/s, AYNI (0,000 px). "Hedef YOK" simde
  denenmedi (insan kadrajdan çıkmadı), birim testinde var; GG6'da `model_testi sinirlar` ile.

**Kendin dene** (sim açık, dron 9 m'de; zincir gönderMEZ)

1. Birinci terminal:
```
cd ~/Desktop/Projects/Auto-Follow/Autopilot
make px4_sitl gz_x500_kamera_35_duz_alan
```
Görürsün: Gazebo penceresi, terminalde `pxh>`.

2. QGC'yi Claude açar.
3. `pxh>` satırında:
```
commander takeoff
```
Görürsün: dron 9 m'ye çıkar, insan 13 m önünde durur.

4. İkinci terminal (kt'nin `sim-kutu`'su asıl dala girene dek onun klasöründen):
```
python3 ~/Desktop/Projects/Autopilot-insan-boyu/tez/sim/kutu_paylas.py
```
Görürsün: her saniye `t = ... s   kutu u ... v ... px   insanın %...'i görüntüde`.

5. Üçüncü terminal (yerel kopya; Vision'a alındıktan sonra `cd ~/Desktop/Projects/Auto-Follow/Vision` ve
`.venv/bin/vision_zinciri kusursuz`):
```
cd ~/Desktop/Projects/Vision-m12-deneme/src
~/Desktop/Projects/Auto-Follow/Vision/.venv/bin/python -m vision.zincir kusursuz
```
Görürsün: `Kamera değerleri (kaynak ↔ kamera profili): AYNI`, `Gölge kipi: PX4'e hiçbir şey gönderilmez`, sonra her
saniye bir satır: `hedef var   yön 0,0° sağda, 3x,x° aşağıda   yaş .. ms   ...   gölge ...`.

6. Dördüncü terminal:
```
sim-rota model_testi
```
Görürsün: insan yürüdükçe zincir satırındaki açılar değişir; `sinirlar` bölümünde insan kenardan çıkınca `hedef YOK`.

7. Üçüncü terminalde Ctrl+C. Görürsün: `Zincir durdu: ... kare işlendi`. `pxh>` satırında `commander land`.

#### Görev Grubu 3: AF_LOS gönderici, bozucu, gölge/etkin kip, kayıt
**Bağımlılıklar:** Görev Grubu 2

- [x] 3.0 Zinciri PX4'e bağla ve kaydettir
  - [x] 3.1 2–8 odaklı test yaz (öneri `tests/test_zincir_gonderici.py`, `tests/test_zincir_kayit.py`)
    - Gidiş-dönüş (yerel UDP, boş port): ad `AF_LOS`, `data[0..5]` düzeni, sıra 1, 2, 3, `time_usec` = çekim anı
    - Gönderim öncesi denetim: NaN yön, uzunluk 0,9, aynı `t_cekim`, yaş 0,6 s → gönderilmez, sayılır
    - Hedef yok: son geçerli yön; hiç görülmediyse (1, 0, 0); `data[5] = 0`
    - Bozucu sahte saatle: `gecikme_ms 80` → mesaj 80 ms sonra, yaş içerir; `her 2` → iki kareden biri
    - Gölgede soket açılmaz (port boş kalır; `planning/visuals/03-golge-kipi.png`); etkinde port doluysa Türkçe HATA,
      gölgede kalınır; etkine geçişte ilk mesajdan önce ≥ 0,6 s susulur, kalp atışı 5 s'de gelmezse HATA
    - Sahte seri bağlantı hata verince zincir çökmez, artan aralıklarla yeniden açmayı dener
    - Kayıt: klasör ve dört dosya oluşur, var olan dosya ezilmez, CSV başlıkları spec'teki gibi, `tarif.yaml`'da
      sha256 ve commit
  - [x] 3.2 Göndericiyi yaz (öneri `gonderici.py`): biçim, denetim, kalp atışı bekleme, `armed` ve "PX4 bağlı",
    seri bağlantıda yeniden açma; p1 `AfLosGonderici` ve `yon_paylas.py`'nin kuralları
  - [x] 3.3 Bozucuyu yaz: kaynağın saatiyle bekleme kuyruğu, `her N`; profil izin vermiyorsa sıfır / bir dışı değer hata
  - [x] 3.4 Gölge/etkin kipini yaz: `--etkin`, kip değiştirme işlevi (4. grupta ayar kanalı çağıracak), port denetimi,
    5 s kalp atışı, 0,6 s susma, sıra 1'den; etkin → gölge kapanış
  - [x] 3.5 Kaydı yaz (öneri `kayit.py`): klasör adı, `tarif.yaml` (bloklar + sha256 + `git describe --always --dirty`),
    `algilama.csv`, `af_los.csv`, `olaylar.txt`, 1 s'de bir diske yazma; p1 `Kayit`'i taşı
    - Uygulandı (vz): `gonderici.py` (`GolgeGonderici`: aynı denetimler, sanal sıra; `MavlinkGonderici`: kapı denetimi
      `SO_REUSEADDR`'sız bağlanarak, kalp atışı, `armed`, kopunca 0,5 → 8 s artan aralıkla yeniden açma; mesaj biçimi
      yalnız bu dosyada), `bozucu.py`, `kayit.py`, döngüde kip geçişi (`Zincir.kip_iste`, `baslat`).
    - Kararlar (spec'e ek): `karar` değerlerine `atla` (bozucunun `her N`'i), `eski` ve `denetim` (gönderim anındaki
      denetim) eklendi; `gonder` ve `yok` mesaj demektir (`data[5]` 1 / 0). Sıra numarası yalnız başarılı gönderimde
      artar. Zincir hep gölgede açılır; `--etkin` ya da tarifteki `kip: etkin` açılışta PX4'ü süre sınırı olmadan bekler
      (sim-yon gibi; ayar kanalından istenen etkin kip 5 s bekler). Susma 0,6 s kaynağın saatiyle (simde sim saati;
      PX4'ün saati de odur). Kip değişince bozucunun kuyruğu boşaltılmaz: gölgedeki mesajlar zaten susma süresinden
      eskidir, etkinde kalanlar gölgeye düşer.
    - `olaylar.txt` 4. adımın (k2, `deney/m06-kayit`) biçiminde: sekmeyle ayrılmış `t_sim, kaynak, olay, not`, aynı
      başlık, ekleme kipinde `flock` ile (deneme klasöründe öbür programlarla paylaşılır); spec'teki k1 biçiminin yerine.
      CSV sütunları k2'nin `DETECTION_COLUMNS` / `LOS_COLUMNS`'u ile aynı. `--kayit` klasöründe yalnız zincirin üç dosyası
      (`tarif.yaml`, `algilama.csv`, `af_los.csv`) varsa ret; başka dosyalar (deneme klasörü) engel değil.
  - [x] 3.6 Yalnız 3.1'deki testleri çalıştır
  - [x] 3.7 Grup sonu doğrulaması
  - [ ] 3.8 Commit: `2026-11-24-m12-vision-zinciri: Görev grubu 3 — AF_LOS gönderici, bozucu, kayıt`

**Kabul Kriterleri:**
- 3.1'deki testler geçer; PX4 `listener debug_array`'de `AF_LOS` görünür, sıra hep +1.
- Kurt'un modu zincirin AF_LOS'uyla insanı izler.
- Sonuç (vz, 27.11, `implementation/kisa-sim-denemesi-2711.md`): PX4'te `AF_LOS` görüldü; 854 mesaj, sıra hep +1,
  30,3 mesaj/s, yaş ortancası 16 ms. Kurt'un modu bu koşuda yoktu: izleme GG6'da.

**Kendin dene** (Kurt'un modu olan deneme klasöründe; asıl klasördeki sim kapalı olmalı; `sim-yon` çalışMAMALI)

1. Birinci terminal:
```
cd ~/Desktop/Projects/Autopilot-m15-deneme
make px4_sitl gz_x500_kamera_35_duz_alan
```
Görürsün: terminalde `mode 'AUTO FOLLOW' registered`, sonra `pxh>`.

2. QGC'yi Claude açar.
3. `pxh>` satırında, sırayla:
```
param set AF_VEL_MAX 5
param set AF_K_FF 1
commander takeoff
```
Görürsün: dron 9 m'de.

4. İkinci terminal:
```
sim-kutu
```
5. Üçüncü terminal:
```
cd ~/Desktop/Projects/Auto-Follow/Vision
.venv/bin/vision_zinciri kusursuz --etkin
```
Görürsün: `PX4 bulundu: AF_LOS gönderiliyor (etkin kip)`, her saniye `gönderilen ...` sayısı artar.

6. `pxh>` satırında:
```
listener debug_array
```
Görürsün: `name: AF_LOS`, `data[4]` (sıra) her seferinde büyür.

7. QGC'de uçuş modu listesinden AUTO FOLLOW.
8. Dördüncü terminal:
```
sim-rota takip_testi
```
Görürsün: dron insanı arkasından izler (Gazebo'da `insan_izle` → Follow ile izlenebilir).

9. Üçüncü terminalde Ctrl+C. Görürsün: ~1,5 s sonra QGC'de mod Hold. Sonra `pxh>` satırında `commander land`.
Kayıt klasörü (`~/auto_follow_kayitlar/vision/...`) kapanış satırında yazar.

### Arayüzün kullanacağı yüz

#### Görev Grubu 4: Durum JSON (UDP 5610) ve canlı ayar kanalı (`vision_ayar`)
**Bağımlılıklar:** Görev Grubu 3

- [x] 4.0 Zinciri dışarıdan izlenir ve canlı ayarlanır yap
  - [x] 4.1 2–8 odaklı test yaz (öneri `tests/test_zincir_durum_ayar.py`)
    - Durum paketi: spec'teki alanlar, 20 kutu sınırı, < 8 KB, adres listesindeki her adrese gider
    - `durum` isteği: şu anki ayarlar döner
    - `ayar gecikme 80` kabul ve bir sonraki karede geçerli; `her 0`, `gecikme 5000` Türkçe nedenle reddedilir
    - `kip etkin` port doluyken ve kamera değerleri FARKLI iken reddedilir, zincir gölgede kalır
    - Takas kilidi (`pi` profili): `armed` doğru ya da bilinmiyor → `ayar` reddedilir, `kip golge` kabul edilir
    - `vision_ayar` cevapsız zincirde 2 ile çıkar (test için kısa zaman aşımı); kabul ve ret `olaylar.txt`'de
    - `kayit` isteği (Ö1): yeni klasörde dosyalar açılır, eskileri kapanır, sıra numarası kesilmez; zincirin dosyası
      olan klasör reddedilir, eski klasör sürer; `null` → profilin kökünde yeni klasör
    - Gölge karşılaştırması (Ö2): m10 yönüyle 0°, eğimini unutan yön bloğuyla ~35°; kenara taşan gerçek kutuda ve kutu
      gelmeyen karede `null`; 10 s ortancası 1°'yi aşınca `golge_uyari` ve tek olay; `pi` profilinde alanlar yok
  - [x] 4.2 Durum yayınını yaz (öneri `durum.py`): şema sürümü 1, kare başına ve boşta saniyede bir
  - [x] 4.3 Ayar kanalını yaz (öneri `komut.py`): engellemeyen UDP okuma, kare sınırında uygulama, cevabı gönderene,
    olay kaydı, takas kilidi
  - [x] 4.4 Gölge karşılaştırmasını yaz (Ö2; öneri `golge.py`): kusursuz kutu konusunu algılayıcıdan bağımsız dinleme,
    m10 ile gerçek kutu ortasının yönü, açı, 10 s ortancası, 1° uyarısı (terminal, durum, olay)
  - [x] 4.5 `kayit` isteğini yaz (Ö1): kare sınırında kayıt klasörünü değiştirme, ezmeme kuralı, olaylar
  - [x] 4.6 `vision_ayar` girişini yaz (öneri `ayar.py`, `[project.scripts]`): kısa adlar (`gecikme`, `her`, `gorunen`,
    `kip`, `secici`, `yon`, `algilayici`, `kayit`), dosya yolunu mutlak yola çevirme, Türkçe çıktı, çıkış kodları
    0 / 1 / 2
    - Uygulandı (vz): `durum.py` (`durum_paketi`, `DurumYayini`), `komut.py` (`KomutKanali`, `istek_gonder`),
      `golge.py` (`GolgeKarsilastirma`), `ayar.py` (`vision_ayar`); istekleri döngü kare sınırında işler
      (`Zincir.istek_isle`). Durumda spec'in alanlarına ek: `gecis` (etkine geçiş sürüyorsa `baglaniyor` / `susuyor`),
      `kayit` (o anki klasör); `bloklar`'da `kare_kaynagi` da var. İstek `{"komut": ..., "no": ...}`; `no` cevapta
      döner (arayüz cevapları eşlesin diye).
    - Ö2: gölge karşılaştırması zincirin kendi kusursuz kutu dinleyicisini kullanır; karşılaştırma için yön hep
      m10'dan (`ortatepe_m10`), takılı yön bloğu ne olursa olsun. Ortanca için en az 10 değer (`golge.en_az`); daha
      azken uyarı olduğu gibi kalır. Uyarı göndermeyi durdurmaz; etkine geçişin "Tamam" cevabına eklenir.
    - Ö1: `kayit` isteğinde klasör zincirin üç dosyasından birini içeriyorsa ret, eski klasör sürer; `null` profilin
      kökünde yeni klasör. Bozucunun kuyruğundaki mesajların satırları yeni klasöre düşer.
    - Takas kilidi (`pi`): `durum` ve `kip golge` dışındaki her istek PX4 bağlı ve disarm'lı değilse reddedilir.
    - `blok` isteği 5. grupta (sınamayla birlikte); 4. grupta "5. görev grubunda gelir" ile reddediliyor.
  - [x] 4.7 Yalnız 4.1'deki testleri çalıştır
  - [x] 4.8 Grup sonu doğrulaması
  - [ ] 4.9 Commit: `2026-11-24-m12-vision-zinciri: Görev grubu 4 — durum yayını ve vision_ayar`

**Kabul Kriterleri:**
- 4.1'deki testler geçer; çalışan zincirin ayarı terminalden değişir, yanlış değer Türkçe nedenle reddedilir.
- Kayıt klasörü zincir durmadan değişir (Ö1); simde durumda `golge_fark_deg` var, kusursuz kutu + m10 ile ~0° (Ö2).
- Sonuç (vz, 27.11, `implementation/kisa-sim-denemesi-2711.md`): simde `gecikme 80` kabul (yaş 80–84 ms), kapı doluyken
  `kip etkin` ret, sim-yon durunca etkine geçiş ~1,3 s; etkindeyken `kayit` ile klasör değişti, sıra kesilmedi;
  `golge_fark_deg` m10 ile en çok 0,0000°, `yon_egimsiz.py` ile ortanca 32,9° ve 5,0 s sonra UYARI.

**Kendin dene** (sim açık, kalkış gerekmez)

1. Birinci terminal:
```
cd ~/Desktop/Projects/Auto-Follow/Autopilot
make px4_sitl gz_x500_kamera_35_duz_alan
```
2. İkinci terminal (kt'nin dalı asıl dala girene dek):
```
python3 ~/Desktop/Projects/Autopilot-insan-boyu/tez/sim/kutu_paylas.py
```
3. Üçüncü terminal:
```
cd ~/Desktop/Projects/Auto-Follow/Vision
.venv/bin/vision_zinciri kusursuz
```
Görürsün: her saniyelik satırda `fark 0,00°` (Ö2: zincirin yönü m10'un gerçek kutudan bulduğuyla aynı).
4. Dördüncü terminal:
```
cd ~/Desktop/Projects/Auto-Follow/Vision
.venv/bin/vision_ayar
```
Görürsün: kip `gölge`, gecikme 0 ms, her 1, görünen 0,5 ve blokların adları.
```
.venv/bin/vision_ayar gecikme 80
```
Görürsün: `Tamam: gecikme 80 ms (sonraki kareden)`; üçüncü terminaldeki satırda yaş ~80 ms artar.
```
.venv/bin/vision_ayar her 0
```
Görürsün: `HATA: her 1 ile 30 arasında olmalı`; zincir aynen sürer.

5. Beşinci terminal: `sim-yon`. Sonra dördüncü terminalde:
```
.venv/bin/vision_ayar kip etkin
```
Görürsün: `HATA: 14540 kullanımda: sim-yon ya da başka bir gönderici çalışıyor; önce onu kapat; gölgede kalındı`.

6. Kayıt klasörünü değiştir (Ö1), dördüncü terminalde:
```
.venv/bin/vision_ayar kayit ~/auto_follow_kayitlar/deneme_1
```
Görürsün: `Tamam: kayıt artık /home/ahmet/auto_follow_kayitlar/deneme_1`; üçüncü terminalde `Kayıt artık: ...`;
zincir durmadan sürer.

Yerel kopyada (`~/Desktop/Projects/Vision-m12-deneme`, kurulu giriş noktası yok) üçüncü ve dördüncü terminal
`cd ~/Desktop/Projects/Vision-m12-deneme/src` ile açılır; `.venv/bin/vision_zinciri` yerine
`../../Auto-Follow/Vision/.venv/bin/python -m vision.zincir`, `.venv/bin/vision_ayar` yerine
`../../Auto-Follow/Vision/.venv/bin/python -m vision.zincir.ayar` yazılır (asıl Vision'ın Python'u).

#### Görev Grubu 5: Kendi blok dosyaları ve güvenlik kuralları
**Bağımlılıklar:** Görev Grubu 4

- [x] 5.0 Kullanıcının `.py` bloklarını güvenle takılır yap (akış: `planning/visuals/02-blok-takma-akisi.png`)
  - [x] 5.1 2–8 odaklı test yaz (öneri `tests/test_zincir_blok_dosyasi.py`)
    - Ayrı süreçte sınama: sözdizimi hatası, eksik işlev, NaN çıktı, takılan dosya (testte 2 s sınırı), süreci
      öldüren dosya → `HATA` ve neden; çağıran takılmaz
    - Geçerli seçici dosyası `blok` isteğiyle kare sınırında takılır; bozuk dosyada eski blok sürer
    - Dosya algılayıcısı alt süreçte çalışır ve kareyi salt okunur alır
    - 1 s kesintisiz hata → `karar: durdu`; blok değişince gönderim yeniden başlar; alt süreç ölünce aynı kural
  - [x] 5.2 Blok dosyası yükleyici ve sınayıcıyı yaz (öneri `blok_dosyasi.py`; p1 `yukle`, `dene`, `_dene_cocuk`)
  - [x] 5.3 Algılayıcı alt sürecini yaz (öneri `algilayici_sureci.py`; p1 `algilayici.calis`): paylaşılan bellek,
    yalnız en yeni kare, `nice` +5, sinyal yok sayma, açılış süre sınırı, gri karede ısınma; m08'in model türlerinin
    ekleneceği tek yer
  - [x] 5.4 Güvenlik kurallarını ana döngüye bağla: kare hatası, 1 s kuralı, alt süreç ölümü, tek gönderici
  - [x] 5.5 Örnek blok dosyalarını yaz (öneri depo kökünde `ornek_bloklar/`; p1'den): `secici_en_buyuk.py`,
    `yon_pinhole.py`, `yon_bozuk.py` (bilerek bozuk, deneme için); başlarında sözleşme açıklaması
    - Uygulandı (vz): `blok_dosyasi.py` (`dene`: spawn ile ayrı süreç, süre sınırı, çöken süreci hemen görür),
      `algilayici_sureci.py` (`SurecAlgilayici`; m08'in model türleri `TURLER`'e eklenir), döngüde `blok` isteği
      (`Zincir._blok_iste`): sınama ve kurma bir iş parçacığında, kareler bu sırada akar (etkin kipte takip kesilmez);
      sonuç sonraki kare sınırında takılır ve cevap o zaman gider; `yerlesik` tarifin kendi bloğuna döner. Blok
      değişince `durdu` kalkar (gereksinim 9). Tarifteki `.py` bloklar zincir açılmadan aynı yolla sınanır; geçmezse
      Türkçe neden ve çıkış 2.
    - Örnek bloklar depo kökünde `ornek_bloklar/`: `secici_en_buyuk.py`, `yon_pinhole.py`, `yon_bozuk.py` ve p1'den
      `yon_egimsiz.py` (bütün denetimlerden geçen ama 35° yanlış yön: gölge kipinin ve Ö2 uyarısının örneği).
    - `src/vision/zincir/__main__.py`'de `if __name__ == "__main__"` koruması şart: spawn ile açılan süreç bu modülü
      `__mp_main__` olarak yeniden içe aktarır.
  - [x] 5.6 Yalnız 5.1'deki testleri çalıştır
  - [x] 5.7 Grup sonu doğrulaması
  - [ ] 5.8 Commit: `2026-11-24-m12-vision-zinciri: Görev grubu 5 — kendi blok dosyaları ve güvenlik`

**Kabul Kriterleri:**
- 5.1'deki testler geçer; bozuk dosya zinciri hiç durdurmaz, eski blok sürer.

**Kendin dene** (4. gruptaki gibi sim, kutu yayını ve `vision_zinciri kusursuz` açık; dördüncü terminal Vision
klasöründe; yerel kopyada 4. gruptaki `python -m` biçimiyle)
```
.venv/bin/vision_ayar yon ornek_bloklar/yon_bozuk.py
```
Görürsün: `HATA: yön sonlu ve uzunluğu 1 olmalı ...`; zincirin satırları kesilmeden sürer.
```
.venv/bin/vision_ayar yon ornek_bloklar/yon_pinhole.py
```
Görürsün: `Tamam: pikselden yön yon_pinhole.py@... (0,1 s'de sınandı)`; zincirin açıları m10'unkiyle neredeyse aynı.
```
.venv/bin/vision_ayar yon yerlesik
```
Görürsün: `Tamam: pikselden yön ortatepe_m10+sitl.yaml@... (yerleşik)`.
```
.venv/bin/vision_ayar yon ornek_bloklar/yon_egimsiz.py
```
Görürsün: `Tamam` (bütün denetimlerden geçer), ama zincirin satırında `fark 35,..°` ve ~10 s sonra sarı `UYARI: gölgede
yön farkı ortancası ...` (Ö2, K1). Sonra yine `.venv/bin/vision_ayar yon yerlesik`.

### Açık bloklar (K12, 28.11; spec §11–§16; yapım sırası 1–2)

Kopyada yeni yerel dal `deney/m12-acik-bloklar` (`75b80b6`'dan: m12 GG1–5 + m08). Numaralar 7'den başlar: 6. grup (simde
doğrulama) başka belgelerde "GG6" diye anılıyor. 7–11 GG6'dan önce yapılabilir; GG6 yapılırken açık blokların alanları da
ölçülür. Terimler `kararlar.md` K13 (slot, pipeline, metrikler, ground truth, shadow / active mode, confidence).

**Alan adları (Ahmet, 28.11 ~03:08):** durum mesajı sürüm 2'de ve katalog dosyalarında dört alan Türkçe: `slots` →
`yuvalar`, `metrics` → `metrikler`, `ground_truth` → `gercek`, `settings` → `ayarlar` (spec §12, "Varsayımlar"). Dal
`deney/m12-presetler`'de (ps): önce spec, sonra kod + `config/bloklar/` + testler; 7–11. grupların metinleri yeni
adlarla.

#### Görev Grubu 7: Durum mesajı sürüm 2 (slotlar)
**Bağımlılıklar:** Görev Grupları 1–5

- [x] 7.0 Durum mesajına slot başına bilgi ekle (spec §12, şema "Varsayımlar")
  - [x] 7.1 2–8 odaklı test yaz (öneri `tests/test_zincir_slotlar.py`)
    - Sürüm 1'in bütün alanları aynı adla var, `surum` 2; `yuvalar` 6 öğe, sırası spec §11'deki gibi, her öğede şemanın
      bütün anahtarları
    - Seçenek, ad, ayarlar ve `input` / `output` özetleri bir karede doğru (kusursuz kutu + en güvenli + m10; dosya bloğu)
    - Durum: bozucu kapalıyken `off`, gecikmeliyken `running`; 1 s hata kuralında hatalı slot `stopped`; hatalı karede
      `warning`; gönderici gölgede `mode: shadow`
    - En kötü durumda (20 kutu, 80 sınıflı model kartı, uzun hata) paket ≤ 8 KB; sınır aşılınca kırpma sırası
    - Pi profilinde `gercek` `{"box": false, "direction": false}`
  - [x] 7.2 Slot özetini yaz (öneri `vision/zincir/slotlar.py`): sıra, seçenek tabloları, slot başına `status` / `reason`,
    hız (son 2 s), `input` / `output`, `ayarlar`; canlı ayarların sınırları tek tabloda (döngünün `ayar` isteği ve
    katalog testi aynı tabloyu kullanır)
  - [x] 7.3 `durum.py`: `SURUM = 2`, `yuvalar`, `gercek`, 8 KB kırpma sırası; `metrikler` bu grupta yalnız
    `{"window_s", "frames"}` (10. grup doldurur)
  - [x] 7.4 Kusursuz kutu ve gölge karşılaştırması mesajın ilk 5 değerini okusun ("en az 5", spec §16)
  - [x] 7.5 Yalnız 7.1'in testleri, sonra grup sonu doğrulaması; m10 dosyaları `91cf65a` ile aynı
  - [ ] 7.6 Commit: `2026-11-24-m12-vision-zinciri: Görev grubu 7 — status version 2 (slots)`

  - Uygulandı (vb, 28.11): `slotlar.py` (`SLOTLAR`, `SLOT_ANAHTARLARI`, `AYAR_SINIRLARI`, `Hiz`, `slotlar()`,
    `gercek_durumu()`); `durum.py` `SURUM = 2` ve `kirp()` (spec'in sırası); döngüde `KareSonucu.yon_bu`,
    `hata_yuva`, slot hızları, `model_karti()` (m08 GG5'in kartını ölçek ve kenarla tamamlar); blok sınıflarına
    `tur`; kusursuz kutu dinleyicisi `taze_mi()` / `yonlu_mu()`. Görünen eşiğinin sınırı `AYAR_SINIRLARI`'ndan.
    Eski testlerden yalnız `surum` beklentisi 2 oldu. 6 test (`tests/test_zincir_slotlar.py`); takım 192 geçti.

**Kabul Kriterleri:** 7.1'in testleri ve bütün eski testler geçer (yalnız `surum` beklentisi 2 olur); paket ≤ 8 KB.

#### Görev Grubu 8: Blok kataloğu
**Bağımlılıklar:** Görev Grubu 7

- [x] 8.0 `config/bloklar/` altında 6 kart ve okuyucusu (spec §13)
  - [x] 8.1 2–8 odaklı test yaz (öneri `tests/test_zincir_katalog.py`)
    - Zincirin her slotunun kartı var, `slot` ve `order` spec §11'deki gibi
    - Karttaki seçenek adları kodun seçenek tablolarıyla, ayar adları ve sınırları kodun ayar tablosuyla, metrik adları
      metrik kodunun ürettikleriyle aynı (10. gruptan sonra metrikler de)
    - Bilinmeyen anahtar ve eksik alan Türkçe hata; Ortatepe'nin seçeneğinin `owner`'ı Ortatepe, `code`'u onun dosyası
  - [x] 8.2 Katalog okuyucusu (öneri `vision/zincir/katalog.py`): şema, Türkçe hata, `katalog_oku()`
  - [x] 8.3 Altı kart: `kare_kaynagi.yaml`, `algilayici.yaml`, `hedef_secici.yaml`, `pikselden_yon.yaml` (Ortatepe'nin
    m10'unun kartı dahil), `bozucu.yaml`, `gonderici.yaml`
  - [x] 8.4 Yalnız 8.1'in testleri, grup sonu doğrulaması
  - [ ] 8.5 Commit: `2026-11-24-m12-vision-zinciri: Görev grubu 8 — block catalogue`

  - Uygulandı (vb, 28.11): `katalog.py` (`katalog_oku`, `kart_oku`, `KatalogError`); 6 kart. Test kartı kodun
    tablolarıyla (`KAYNAKLAR`, `ana.ALGILAYICILAR` / `SECICILER` / `YONLER`, `slotlar.TEK_SECENEK`,
    `AYAR_SINIRLARI`, tarifin varsayılanları) ve profillerin izinleriyle (`only: sim | pi`) karşılaştırır. Metrik adları
    10. grupta bağlanır. `picamera2` `only: pi` (sim profili izin vermiyor). 9 test öğesi.

**Kabul Kriterleri:** 8.1'in testleri geçer; bir ayarın sınırı kodda değişirse test kırmızı olur.

#### Görev Grubu 9: Blok dosyasının başlık satırları
**Bağımlılıklar:** Görev Grubu 7

- [x] 9.0 `YAZAN`, `NE_YAPAR`, `AYARLAR` (spec §14)
  - [x] 9.1 2–8 odaklı test yaz (öneri `tests/test_zincir_baslik.py`)
    - Üç satır dosya çalıştırılmadan okunur (okunurken yan etkisi olan dosya çalışmaz); satırsız dosya boş başlık
    - Bozuk `AYARLAR` (sözlük değil, sayı değil, varsayılan sınırın dışında) Türkçe nedenle ret
    - `AYARLAR`'lı seçici ve yön dosyası `ayarlar=` ile çağrılır; ayrı süreçteki sınama da; canlı `ayar` isteği
      (`yuva`, `ad`, `deger`) kabul ve sınır dışı ret; durumda `file` ve `ayarlar`
    - Algılayıcı dosyası alt süreçte `ayarlar=` alır ve canlı değişim sonraki kareye geçer
  - [x] 9.2 Okuyucu (öneri `blok_dosyasi.baslik_oku`), dosya bloklarına `ayarlar=`, `ayar` isteğine `yuva`
  - [x] 9.3 `ornek_bloklar/` dosyalarına başlık satırları; `secici_en_buyuk.py`'ye örnek `AYARLAR`
  - [x] 9.4 Yalnız 9.1'in testleri, grup sonu doğrulaması
  - [ ] 9.5 Commit: `2026-11-24-m12-vision-zinciri: Görev grubu 9 — block file header lines`

  - Uygulandı (vb, 28.11): `blok_dosyasi.baslik_oku` (`ast.parse` + `ast.literal_eval`; dosya çalışmaz; Python'un
    açamadığı dosyada boş başlık, nedeni yükleme söyler), `varsayilan_ayarlar`, `ayarli_cagri`; `adim` yoksa
    (en_cok − en_az) / 100. Sınama (`dene`) önce başlığı okur, `AYARLAR` varsa `ayarlar=` ile çağırır. `DosyaSecici`,
    `DosyaYon` ve alt süreçteki `_DosyaAlgilayici` `baslik` ve `ayarlar` taşır; algılayıcı dosyasının ayarları her
    karenin mesajıyla sürece gider. Ayar isteğine `yuva` (slotun kendi ayarı değilse dosyanın `AYARLAR`'ı); cevap
    "hedef seçici en_az_guven 0,1 (sonraki kareden)". `vision_ayar`'a kısa ad eklenmedi (arayüz isteği yollar).
    Örnek bloklar: dördüne `YAZAN` + `NE_YAPAR`, `secici_en_buyuk.py`'ye `AYARLAR` (`en_az_guven`, varsayılan 0:
    davranış eskisi gibi). 10 test öğesi; takım 214 geçti.

**Kabul Kriterleri:** 9.1'in testleri geçer; başlıksız eski dosyalar bugünkü gibi çalışır.

#### Görev Grubu 10: Canlı metrikler (son 30 s)
**Bağımlılıklar:** Görev Grupları 7, 8

- [x] 10.0 Altı slotun metrikleri (spec §15)
  - [x] 10.1 2–8 odaklı test yaz (öneri `tests/test_zincir_metrikler.py`)
    - Bilinen kutular ve ground truth'la recall, false_alarm, iou_median, right_person, target_true elle hesaplanan
      değerlere eşit (p1'in `degerlendir.py`'si ile aynı tanım)
    - Yön hatası takım içinde ve tek başına (m10 ile gerçek yön; eğimini unutan blokla ~35°)
    - Pencere 30 s: eski kareler düşer; gecikme / gürültü ve gönderici sayıları
    - Ground truth yokken (Pi, konu yok, gerçek yön yok) ilgili sayılar `null`, `gercek: false`, ölçüler kalır
    - Katalogdaki metrik adları üretilenlerle aynı (8.1'in testine bağlanır)
  - [x] 10.2 Metrik penceresi (öneri `vision/zincir/metrikler.py`): kare kaydı, en çok 0,5 s'de bir hesap
  - [x] 10.3 Döngüye bağla: karenin ground truth'u (kusursuz kutu dinleyicisi), seçili yön bloğunun "tek başına" çağrısı,
    gönderim kayıtları
  - [x] 10.4 Yalnız 10.1'in testleri, grup sonu doğrulaması
  - [ ] 10.5 Commit: `2026-11-24-m12-vision-zinciri: Görev grubu 10 — live metrics`

  - Uygulandı (vb, 28.11): `metrikler.py` (`Metrikler`, `KareKaydi`, `METRIK_ADLARI`, p1'in `iou` ve `yuzdelik`'i;
    pencere kaynağın saatiyle 30 s, saat geri giderse boşalır; hesap en çok 0,5 s'de bir). Döngü her karede kaydı
    ekler: ground truth kusursuz kutu dinleyicisinden (mesajlar geliyorsa 50 ms beklenir, gelmiyorsa hiç), kameranın
    gecikmesi kare alındığındaki sim saatinden, "tek başına" yön `yon_cagir` ile (gerçek yön, insan görünür ve
    kutunun ortası resimde iken). Gönderim ve retler göndericiden. Paketteki sayılar 4 basamağa yuvarlanır. Gerçek yön
    gelmezken Pikselden yön slotunun `reason`'ı bunu söyler. En kötü paket (20 kutu, 80 sınıf) 5 328 bayt.
    6 test; katalog ↔ `METRIK_ADLARI` testi burada. Takım 220 geçti.

**Kabul Kriterleri:** 10.1'in testleri geçer; kare başına ek iş ölçülür (sim denemesinde döngü süresi).

#### Görev Grubu 11: "Simin gerçek yönü" seçeneği, sözleşme ve kısa sim denemesi
**Bağımlılıklar:** Görev Grupları 7–10; m06 sözleşmeyi uygulayana dek sahte yayıncı

- [x] 11.0 `pikselden_yon: sim_gercek_yon` (spec §16)
  - [x] 11.1 2–8 odaklı test yaz (öneri `tests/test_zincir_gercek_yon.py`)
    - Sahte yayıncı (8 değerli mesaj): seçenek karenin gerçek yönünü verir; yön metriği "tek başına" 0
    - 5 değerli mesaj: kare `bekle`, slot `no_data` ve Türkçe neden; kusursuz kutu yine çalışır
    - Pi profilinde seçenek Türkçe hatayla reddedilir
  - [x] 11.2 Seçeneği yaz (öneri `bloklar.SimGercekYon`), tarif şemasına ve profilin izinlerine ekle; kart (8. grup)
  - [x] 11.3 Sözleşmeyi Follow'a yaz (`Deneme/acik_bloklar_vision/sozlesme_gercek_yon.md`; m06 ajanı uygular)
    - Uygulandı (vb, 28.11): `bloklar.SimGercekYon` (`kare_ister`: döngü kareyi de verir, `dongu.yon_cagir`),
      tarif şemasında `sim_gercek_yon`, profil kuralı (konu yoksa Türkçe hata), `ana.YONLER` dinleyiciyi alır; kartı
      `pikselden_yon.yaml`'da. Sözleşmeyi m06 tarafı (sy ajanı) `Autopilot-birlesim` `deney/m06-acik-bloklar`
      `43c06db656`'da birebir uyguladı (simde AF_LOS'la fark 0, 1394 / 1394 kare: `bb5e1304af`). Katalog şemasına
      m06'nın kartlarının üç eki (isteğe bağlı `row`, seçenekte `params`, `swap`'ta `build` / `sim_restart`) eklendi;
      Vision'ın 6 kartı `row: pipeline`; okuyucu m06'nın 7 kartını da hatasız okur. 1 test. 3 test; takım 223 geçti.
  - [x] 11.4 Kısa sim denemesi (yalıtılmış, penceresiz; `GZ_PARTITION=claude_vb`, PX4 instance 9, ortak kilit; m8'in
    düzeni): `model_testi`, zincir gölgede, durum sürüm 2 kaydı; paket boyu, slot sayısı, metriklerin m8'in çevrimdışı
    sayılarıyla tutarlılığı, RTF (iç içe A/B, `uptime`). Sonuç `implementation/acik-bloklar-sim-2811.md`
  - [x] 11.5 Bütün takım: ruff format (yalnız kendi dosyalar), ruff check, pytest; m10 dosyaları `91cf65a` ile aynı
  - [x] 11.6 Commit'ler: `... Görev grubu 11 — ground truth direction option` ve `... short sim trial of the open blocks`

  - Sonuç (vb, 28.11): `implementation/acik-bloklar-sim-2811.md` ve `implementation/04-acik-bloklar-canli-metrikler.png`:
    6 slotlu sürüm 2 paketleri en çok 4 817 B; recall canlı ↔ kayıttan 14 / 15 noktada aynı, birinde 0,001 fark; COCO %98,5 (m8 %98,6);
    simin gerçek yönü 0,000°; RTF zincirli 0,999–1,000 (bir koşuda test takımının yüküyle 0,992).

**Kabul Kriterleri:** 11.1'in testleri geçer; simde 6 slotlu sürüm 2 paketleri ≤ 8 KB; algılama metrikleri m8'in sayılarıyla
tutarlı; sözleşme dosyası Follow'da.

**Kendin dene** (sim gerekmez)
```
cd ~/Desktop/Projects/Vision-m12-deneme
~/Desktop/Projects/Auto-Follow/Vision/.venv/bin/pytest -q
```
Görürsün: en altta `... passed` (kırmızı satır yok). Sim denemesinin paketleri ve sayıları: Claude raporda gösterir.

### Preset'ler (K12, 28.11; spec §17–§19; yapım sırası 3)

Kopyada yeni yerel dal `deney/m12-presetler` (vb'nin `deney/m12-acik-bloklar` ucu `07361ce`'den; ayrı worktree
`~/Desktop/Projects/Vision-m12-presetler`). Ölçüm Claude'un (ps ajanı): yalıtılmış, penceresiz deneme simi
(`GZ_PARTITION=claude_ps`, PX4 instance 14, ortak kilit), betikler repo dışında
(`~/Desktop/Follow/3_m06_Simulasyon/Deneme/presetler/betikler/`).

#### Görev Grubu 12: Preset dosyaları, açıklama ve "ne değişir"
**Bağımlılıklar:** Görev Grupları 7–11

- [x] 12.0 Preset'leri yaz (spec §17, §18)
  - [x] 12.1 2–8 odaklı test yaz (öneri `tests/test_zincir_presetler.py`)
    - Git'teki her preset yüklenir (`ayar_kur`), shadow mode'da başlar, slotlarının seçenekleri katalogda var
      (sim profilinde `only: pi` olmayan)
    - `kusursuz`'un 6 slotu beklenen: `gz` · `kusursuz_kutu` (0,5) · `en_guvenli` · `sim_gercek_yon` · gecikme 0 / her 1
      · `af_los` (`en_eski_s` 0,5)
    - `kusursuz_gecikmeli` = `kusursuz` + yalnız gecikme 130, her 3; `kusursuz_kutu_m10` = `kusursuz` + yalnız yön
      `ortatepe_m10`
    - `aciklama` her git preset'inde tek satır; `vision_zinciri` argümansız listesinde adın yanında
    - `tarif_farki`: `kusursuz` → `kusursuz_gecikmeli` tek satır `canli`; `kusursuz` → `coco_onnx` iki satır
      `yeniden_baslar`, dördü `ayni`; `en_eski_s` değişimi `tarif`
  - [x] 12.2 `config/tarifler/`: `kusursuz` (yön `sim_gercek_yon`), `kusursuz_gecikmeli`, `kusursuz_kutu_m10` (eski
    `kusursuz`); hepsine `aciklama`
  - [x] 12.3 Tarif şemasına `aciklama`; `vision_zinciri` listesinde açıklamalar
  - [x] 12.4 `tarif_farki` (öneri `vision/zincir/tarif_farki.py`): kataloğun `swap`'ıyla tür
  - [x] 12.5 Yalnız 12.1'in testleri, sonra bütün takım; ruff; m10 dosyaları `91cf65a` ile aynı

  - Uygulandı (ps, 28.11): `kusursuz.yaml` yön `sim_gercek_yon`; yeni `kusursuz_gecikmeli.yaml` (130 ms, her 3) ve
    `kusursuz_kutu_m10.yaml` (eski `kusursuz`); dokuz preset'e `aciklama`. Şemada `aciklama` (boş olmayan tek satır);
    `tarif.tarif_aciklamalari()`; `vision_zinciri` argümansız: "Tarifler:" satırı aynı, altında her preset adıyla
    açıklaması. `tarif_farki.py` (`TURLER`, `tarif_farki()`): slot sırasıyla şimdi / sonra metni (kataloğun seçenek ve
    ayar adlarıyla), tür kataloğun `swap`'ından (`live` → canli, `recipe` → tarif, öbürü ve kartta olmayan ayar →
    yeniden_baslar; seçenek değişince slotun `swap`'ı). `bozucu` seçeneği `only: sim` ama kapalıyken (0 / 1) her
    profilde var: test bunu ayırır. 6 test öğesi (`tests/test_zincir_presetler.py`); takım 230 geçti, 2 atlandı;
    ruff temiz; m10 dosyaları `91cf65a` ile aynı (`git diff --stat` boş).
  - [ ] 12.6 Commit: `2026-11-24-m12-vision-zinciri: Görev grubu 12 — presets`

**Kabul Kriterleri:** 12.1'in testleri ve bütün eski testler geçer; `vision_zinciri kusursuz` aynen çalışır.

#### Görev Grubu 13: Açık döngüde eşitlik (ground truth preset'i ↔ `sim_yon_paylas`)
**Bağımlılıklar:** Görev Grubu 12; m06'nın 8 değerli `sim_kutu_paylas`'ı (`Autopilot-birlesim`, salt okunur)

- [x] 13.0 Aynı rotada, aynı anda iki yol (spec §19)
  - [x] 13.1 Dron 9 m'de Hold; `model_testi` + `takip_testi` boyunca `sim_yon_paylas` → kaydedici ve zincir `kusursuz`
    shadow mode; `model_testi` boyunca `--gecikme 130 --her 3` ↔ `kusursuz_gecikmeli`
  - [x] 13.2 Kare başına (damgayla eşleme): yön farkı, "hedef var / yok" tablosu, gecikme ve gönderme anı farkı,
    "her N"in seçtiği kareler; farkın nedeni (kare eşleme, damga, nişan noktası) bulunur, düzeltilir ya da gerekçelenir
  - [x] 13.3 Sonuç `implementation/presetler-esitlik-2811.md`
  - Uygulandı (ps, 28.11 03:10–03:19; `implementation/presetler-esitlik-2811.md`): `kusursuz` ↔ `sim_yon_paylas`
    9 321 karede "hedef var / yok" 9 321'inde aynı, yön farkı en çok 4,6e-5° (kaydın 6 basamağı); `kusursuz_gecikmeli`
    ↔ `--gecikme 130 --her 3` 1 551 karede aynı, en çok 4,8e-5°. Fark: gecikmesizde zincir aynı kareyi ~28 ms sonra
    gönderir (resmin kendisini bekler; `sim_yon_paylas` `camera_info`'dan öğrenir) — gerekçeyle bırakıldı; "her 3"ün
    fazı iki programda ayrı.
  - [ ] 13.4 Commit: `2026-11-24-m12-vision-zinciri: Görev grubu 13 — open-loop equality of the ground truth preset`

**Kabul Kriterleri:** yön farkı < 0,01° ve "hedef var / yok" aynı (tasarım §5.7); aksi durumda neden ölçülerek
gösterilmiş.

#### Görev Grubu 14: Kapalı döngüde eşitlik (Kurt'un AUTO FOLLOW'u)
**Bağımlılıklar:** Görev Grubu 13; `Autopilot-m15-deneme` derlemesi (salt okunur)

- [x] 14.0 `takip_testi`, `AF_VEL_MAX` 5, `AF_K_FF` 1 (spec §19)
  - [x] 14.1 (a) `sim_yon_paylas` ↔ `kusursuz --etkin`, (b) `sim_yon_paylas --gecikme 130 --her 3` ↔
    `kusursuz_gecikmeli --etkin`; her biri ≥ 2 koşu, iç içe sıra, her koşu taze sim, iki yolda aynı süreçler
  - [x] 14.2 Hold anı, görüntüde %, kayıp geçişi, en büyük eğim, RTF ve yük (g1'in `ozet.py`'si); g1'in sayılarıyla
    karşılaştırma
  - [x] 14.3 Sonuç `implementation/presetler-esitlik-2811.md`'ye; Follow'da `Deneme/presetler/rapor.md`
  - Uygulandı (ps, 28.11 03:24–04:32; `implementation/presetler-esitlik-2811.md`): (a) `sim_yon_paylas` 114,9 /
    117,6 / 114,9 s, zincir `kusursuz` 77,0 / 88,5 / 77,0 s; denetim `sim_yon_paylas --gecikme 20` 88,5 / 77,8 s: fark
    zincirin Kamera slotundaki ~20 ms'den. (b) `sim_yon_paylas` 69,9 / 34,6 s, zincir `kusursuz_gecikmeli` 35,0 /
    34,7 s (g1 34,8–35,0): ani durma bıçak sırtı (kadraj dışı 0,90–1,26 s, `AF_LOST_T` 1 s). Uçarken kararlar dört
    koşunun her karesinde aynı.
  - [ ] 14.4 Commit: `2026-11-24-m12-vision-zinciri: Görev grubu 14 — closed-loop equality with Kurt's mode`

**Kabul Kriterleri:** (b)'de iki yolun Hold anları g1'inkiyle aynı bölgede (~35 s); (a) ve (b)'de iki yolun sayıları yan
yana; farklar gerekçeli.

### Kayıttan oynatma ve Karşılaştır (K12, 28.11; spec §20–§26; yapım sırası 5)

Kopyada yeni yerel dal `deney/m12-kayittan` (ps'nin `deney/m12-presetler` ucundan; ayrı worktree
`~/Desktop/Projects/Vision-m12-kayittan`). Uygulayan ve ölçen Claude (ko ajanı); deneme kayıtları salt okunur, ölçüm
betikleri repo dışında (`~/Desktop/Follow/3_m06_Simulasyon/Deneme/kayittan_oynatma/betikler/`). Arayüz tarafı (ar)
bu grupların istek ve mesaj biçimini okur.

#### Görev Grubu 15: Durum mesajının ikinci adresi (`sim_kayit`, 5614)
**Bağımlılıklar:** Görev Grubu 7

- [x] 15.0 `sim` profiline 5614 (spec §25)
  - [x] 15.1 2 test: `sim` profilinin adresleri 5610 + 5614 (sırayla), `pi`'ninki yalnız 5610; paket iki adrese de gider
    (bugünkü test zaten iki adresle)
  - [x] 15.2 `config/profil/sim.yaml` `durum.adresler`; açıklama satırı (ilk adres arayüzün)
  - [x] 15.3 Testler, ruff; commit `2026-11-24-m12-vision-zinciri: Görev grubu 15 — status also to sim_kayit (5614)`
  - Uygulandı (ko, 28.11): kod değişmedi (durum zaten bir adres listesine gidiyor); `sim.yaml`'da iki adres, `pi.yaml`
    aynı. Test `test_sim_profili_durumu_sim_kayita_da_yollar` (`tests/test_zincir_durum_ayar.py`; paketin iki adrese
    de gittiğini bugünkü `test_durum_paketi_alanlari_ve_adresler` sınıyor). m10 dosyaları `91cf65a` ile aynı.

#### Görev Grubu 16: "Kayıttan" kaynağı, ground truth kayıttan, denemenin preset'i
**Bağımlılıklar:** Görev Grupları 12, 15

- [x] 16.0 Deneme klasöründen oynatma (spec §20–§22)
  - [x] 16.1 2–8 test (öneri `tests/test_zincir_kayittan.py`; sahte deneme klasörü: 2 s'lik kısa video, CSV'ler, kart)
    - kart okunur: yayın gecikmesi kartta / kartta yok + `yayin` → 60 / `720p` → 0; kare sayısı; klasörde video yoksa
      Türkçe hata
    - kare kare: her kare sırayla, `t = t_sim − 0,060`, iki koşu aynı; sonda `cik` ile biter
    - `seek` (kare_no ve t), `pause` (duraklatılmışken kare gelmez, atlamadan sonra bir kare gelir), `play`; atlama sayacı
    - gerçek zaman hızında: 10 FPS'lik video ~duvar süresinde biter; yavaş tüketicide kare atlanır
    - ground truth kayıttan: en yakın satır ≤ 11 ms, boş kutu `[]`, 8 değer; aralık dışında `None`; bölüm
    - denemenin preset'i: kartın `tarif`'i / `yuvalar`'ı / `sim_yon_paylas` (+ `--gecikme`, `--her`) → `kusursuz`;
      `--yuva` ile tek slot; kip hep shadow; `--etkin` ret
  - [x] 16.2 `vision/zincir/kayittan.py`: `deneme_oku`, `KayittanKaynagi`, `KayitGercek`, `oynatma_ayari`,
    `secenek_coz`; tarif şemasında `kare_kaynagi: kayittan`; `ana.py`'de deneme klasörü argümanı, `--hiz`, `--yuva`,
    `--duraklat`; zincirde atlamadan sonra sıfırlama
  - [x] 16.3 Kataloğa (`kare_kaynagi.yaml`) `kayittan` seçeneği; `sim` profilinin `izinli_kaynaklar`'ına
  - [x] 16.4 Testler, bütün takım, ruff; m10 dosyaları `91cf65a` ile aynı; commit
    `... Görev grubu 16 — playback source, ground truth from the record`
  - Uygulandı (ko, 28.11): `kayittan.py` (`Deneme`, `deneme_oku`, `KayitGercek`, `KayittanKaynagi`, `oynatma_ayari`,
    `secenek_coz`, `denemenin_preseti`); okuyucu iş parçacığı OpenCV'yi tek başına kullanır, atlama
    `CAP_PROP_POS_FRAMES` ile; `tarif.py`'de `kare_kaynagi: kayittan` türü, `ayar_kur_veriden` / `veri_denetle` (kodda
    kurulan tarif aynı şemayla) ve `kayit.karsilastirma` kökü (GG18 kullanır); `kaynaklar.KAYNAKLAR["kayittan"]`;
    `ana.py`'de `DINLEYICILER` (kayıttan oynatmanın ground truth'u kayıttaki dosya), deneme klasörü argümanı, `--hiz`,
    `--yuva`, `--duraklat` (`--etkin` ret, 2). Katalogda `kayittan` (`only: sim`), `sim` profilinin
    `izinli_kaynaklar`'ında. 6 test
    (`tests/test_zincir_kayittan.py`, sahte deneme `tests/sahte_deneme.py`: 20 kare FFV1, 1/8 boy); takım 237 geçti,
    2 atlandı; ruff temiz; m10 dosyaları `91cf65a` ile aynı.

- [x] 16.5 Düzeltme (ana oturum, 28.11): ilk sürümün "İnsanı bul değişince yön kendiliğinden m10'a geçer" kararı geri
  alınır (bir slot değişince başka slot habersiz değişmez, spec §22); yerine isteğe bağlı taban preset
  (`--taban`, `compare`'in `taban`'ı). 1–2 test: yalnız istenen slot değişir; taban preset'le öbür slotlar tabanınki,
  durumda ve kayıtta taban yazar. Commit `... Görev grubu 16 — only the slot asked for changes; a base preset`
  - Uygulandı (ko, 28.11): `oynatma_ayari`'ndan kendiliğinden yön değişimi çıktı; `oynatma_ayari(..., taban=)` ve
    `denemenin_preseti(deneme, taban)` (yoksa Türkçe ret), `vision_zinciri <deneme> --taban <preset>`; preset adı ve
    "verilen taban: …" `oynatma.preset` / `preset_kaynagi`'nda ve `tarif.yaml`'da. Test öğeleri
    `test_denemenin_preseti_tek_slot_ve_kip`'te (yalnız istenen slot; taban `coco_onnx` → yön m10; bilinmeyen taban).
- [x] 16.6 Düzeltme (ko, 29.11; GG20'nin gerçek kayıttaki denemesinde bulundu): `pause` iki hızda da "işlenen kare
  biter, sonra kare gelmez" olmalı (spec §23).
  - Bulgu: kare kare oynatmada `pause` hazırda bekleyen kareyi ve okuyucunun elindeki bir kareyi daha geçiriyordu
    (bi'nin denemesinde cevap "kare 631", durum 633). Gerçek zaman hızında, okuyucu bir karenin duvar zamanını
    beklerken gelen `pause` kareyi geri veriyor ama videoda geri sarmıyordu: ▶'dan sonra her kare bir sonraki karenin
    resmiyle geliyordu (ground truth 1 kare kayık) ve son kare kayboluyordu (sahte denemede 20 karenin 14'ü).
  - Düzeltme (`kayittan.py`): okuyucu videonun konumunu ayrıca tutar, geri verilen bir kareye gelince kare kesin
    atlar (`CAP_PROP_POS_FRAMES`); `duraklat()` zincirin almadığı kareyi geri verir (atlamadan sonraki tek kare
    dışında); okuyucu duraklatılmışken kare vermez. Test `test_duraklatinca_kare_gelmez_ve_her_resim_kendi_karesinin`
    (iki hız × iki an: sıradaki kare hazırken / okuyucu duvar zamanını beklerken; her karenin resmi kare kare
    koşunun aynı karesiyle bayt bayt aynı): eski kodda başarısız, yenide 3/3 geçti; takım 250 geçti, 2 atlandı.

#### Görev Grubu 17: Oynatma istekleri, durum, PX4'e 0 mesaj
**Bağımlılıklar:** Görev Grubu 16

- [x] 17.0 Ayar kanalı ve durum (spec §22–§23)
  - [x] 17.1 2–8 test
    - `play`, `pause`, `seek` (kare_no / t / aralık dışı), `speed` istekleri ve cevapları; canlı zincirde ret
    - durumda `oynatma` (kare_no, toplam, t, hız, durum, preset kaynağı); göndericinin slotu `off`
    - **PX4'e 0 mesaj:** preset `kip: etkin` + `kip etkin` isteği + MAVLink adresinde dinleyen yerel UDP soketi: 0 paket,
      bağlantı hiç açılmaz, `af_los.csv`'de `gonderildi` hep 0
    - kayıttan oynatma yalnız ilk durum adresine yollar
    - `vision_ayar oynat | duraklat | git <n> | git t=<s> | hiz <hız> | karsilastir ...` → istekler
  - [x] 17.2 `dongu.py`: istekler, oynatmada kip kilidi; `durum.py`: `oynatma`; `slotlar.py`: göndericinin durumu;
    `ayar.py`: sözcükler
  - [x] 17.3 Testler, ruff; commit `... Görev grubu 17 — playback requests, status, nothing to PX4`
  - Uygulandı (ko, 28.11): `dongu.py`'de `oynatma` (kaynağın `oynatma` bayrağı), `play` / `pause` / `seek` / `speed`
    (`_oynatma_iste`; cevapta `oynatma`), atlamadan sonra sıfırlama (`_sicrama_sonrasi`: kaynağın `sicrama_no`'su
    değişince; `golge.sifirla`), oynatmada `kip etkin` reddi ve MAVLink'in hiç açılmaması (`_baglanti_ac`, `baslat`),
    kayıt sonunda bir satır; `durum.py`'de `oynatma` alanı (sürüm 2 kalır); `slotlar.py`'de göndericinin `off` +
    `PX4_YOK`, duraklatılmışken Kamera uyarısız; `ayar.py`'de `oynat`, `duraklat`, `git <n>` / `git t=<s>`, `hiz`,
    `karsilastir ...` sözcükleri. 4 test (`tests/test_zincir_oynatma.py`): istekler + durum, PX4'e 0 paket (preset ve
    istek active mode istese de; `udpout` ile dinleyen yerel "PX4" soketine 0 paket, `af_los.csv`'de `gonderildi` 20 / 20
    satırda 0), canlı zincirde ret, `vision_ayar` sözcükleri; takım 241 geçti, 2 atlandı; ruff temiz.

#### Görev Grubu 18: Karşılaştır, kayıttan
**Bağımlılıklar:** Görev Grubu 17

- [x] 18.0 `compare <slot> <A> <B>` (spec §24)
  - [x] 18.1 2–8 test
    - `secenek_coz`: preset adı, yerleşik tür, `.py` / `.onnx` / `.pt`, `kapali`, bilinmeyen → Türkçe ret
    - sahte denemede `kusursuz_kutu` ↔ bilinen karelerde kaçıran bir `.py` algılayıcı: `kareler.csv` satır sayısı,
      recall'lar, `b_kacirdi_a_buldu.csv` tam o kareler, bölüm bölüm
    - `kayit_metrikleri` p1'in `degerlendir.py` tanımlarıyla (elle hesaplanmış küçük örnek)
    - aynı karşılaştırma iki kez: `kareler.csv` aynı
    - oynatan zincirde `compare` isteği: ayrı süreç, durumda ilerleme, bitince `ozet` ve klasör
    - Pikselden yön `sim_gercek_yon` iken yön metrikleri `null` + `yon_neden`; `taban` ile m10 yönünde sayılar var
  - [x] 18.2 `vision/zincir/kayit_metrikleri.py`, `vision/zincir/karsilastir.py` (komut `vision_karsilastir`); zincirde
    süreç ve ilerleme
  - [x] 18.3 Testler, ruff; commit `... Görev grubu 18 — compare on a record`
  - Uygulandı (ko, 28.11 taslak, 29.11 commit): `kayit_metrikleri.py` (p1'in `degerlendir.py` tanımları: en yakın
    satır ≤ 11 ms, görünür ≥ 0,5, IoU ≥ 0,3 / 0,5, yanlış kutu IoU < 0,1, p1'in yüzdeliği; m8'in kırılımları
    `uzaklik_m`, `gorunurluk`, `bakis` + `bolum`; canlı metriklerin adları `recall`, `false_alarm`, `iou_median`,
    `err_median_deg`); `karsilastir.py` (`kos`: iki koşu kare kare, `oynatma_ayari(..., degisiklikler={slot: A|B},
    taban=)`; yalnız istenen slot değişir; `metrikleri_yaz`; `KarsilastirmaSureci`: zincirin `compare` isteğinde ayrı
    süreç, ilerleme `ilerleme.json`'dan durumun `karsilastirma`'sına; `vision_karsilastir <deneme> <slot> <A> <B>
    [--cikti] [--taban]`, `pyproject.toml`'da giriş noktası). Bir koşunun Pikselden yön'ü `sim_gercek_yon` ise o
    koşunun yön sayıları `null` + `yon_neden` (spec §24). `dongu.py`'de `compare` (kayıttan; `dur: true`; aynı anda
    tek), `ayar.py`'de `karsilastir <slot> <A> <B> [taban=<preset>]`. 3 test (`tests/test_zincir_karsilastir.py`) +
    1 öğe (`test_vision_ayar_oynatma_sozcukleri`): takım 245 geçti, 2 atlandı; ruff temiz; m10'un 16 dosyası `91cf65a`
    ile aynı. `ozet.txt`'nin "görünürken hedef yok" satırı zincirin `yok` kararını sayar (p1'in `degerlendir.py`'si
    saymıyordu: m8'in tablosunda hep 0; `kayit_metrikleri.py`'nin baş yorumu).

#### Görev Grubu 19: Canlı shadow karşılaştırması (ucuz slotlar)
**Bağımlılıklar:** Görev Grubu 17

- [x] 19.0 `compare {tur: canli}` (spec §24b)
  - [x] 19.1 2–6 test: `pikselden_yon` B (1° kayık `.py`) → fark ≈ 1°; `hedef_secici` B → aynı seçim payı; `bozucu` B →
    gönderim sayıları; `algilayici` / `gonderici` ret; `b: null` durdurur; B'nin hatası A'yı etkilemez
  - [x] 19.2 `vision/zincir/canli_karsilastirma.py`; durumda `karsilastirma`
  - [x] 19.3 Testler, ruff; commit `... Görev grubu 19 — live shadow comparison of the cheap slots`
  - Uygulandı (ko, 28.11 taslak, 29.11 commit): `canli_karsilastirma.py` (`CanliKarsilastirma.kur`: istek hemen
    denetlenir, B bir iş parçacığında kurulur, `.py` önce ayrı süreçte sınanır; döngü B'yi hiç beklemez). Her karede
    A'nın blokları bittikten sonra B aynı girdiyle: `hedef_secici` aynı kutulardan seçer, yönü A'nın yön bloğuyla;
    `pikselden_yon` aynı seçilen kutudan; `bozucu` iki kopya kuyruk (A'nın ayarıyla ve B'ninkiyle) aynı kararlarla.
    Son 30 s'nin metrikleri (spec §24b'nin adları + `b_errors`), son karenin iki çıktısı ve farkı durumun
    `karsilastirma`'sında; atlamada pencere sıfırlanır. B'nin hatası o karede `null` ve sayılır, A'yı etkilemez.
    İnsanı bul'un canlı B'si **sonra** (Türkçe ret: "kayıttan karşılaştır"). Dosya taslağında 1° kayık blok yerine
    sabit yön `(1, 0, 0)` veren blok: beklenen fark m10'un o kutudaki yönünden hesaplanır (aynı sınama, kesin
    değerle). 4 test (`tests/test_zincir_canli_karsilastirma.py`); takım 249 geçti, 2 atlandı; ruff temiz.

#### Görev Grubu 20: Gerçek kayıtta doğrulama
**Bağımlılıklar:** Görev Grupları 16–19

- [x] 20.0 spec §26
  - [x] 20.1 m8'in 411 karesinin kayıtlarıyla `kayit_metrikleri` ↔ m8'in tablosu
  - [x] 20.2 bi'nin denemesinde oynatma (iki hız), `seek`; `kusursuz` ile ground truth eşlemesi
  - [x] 20.3 `compare algilayici coco_onnx v02_onnx`; `degerlendir.py` ile hücre hücre; süre
  - [x] 20.4 Oynatmada PX4'e 0 mesaj: `strace` + `af_los.csv`
  - [x] 20.5 `implementation/kayittan-oynatma-2811.md`; commit `... Görev grubu 20 — the trial on a real record`
  - Uygulandı (ko, 29.11; sim açılmadı): m8'in 7 koşusunda 532 / 532 sayı aynı; bi'nin denemesinde gerçek komut ve
    bütün istekler (`strace`: 14540'a 0, 5614'e 0 çağrı; karşılaştırma süreci hiç ağ çağrısı yapmadı; `gonderildi`
    hep 0); `compare algilayici coco_onnx v02_onnx` 667 s, rota recall 0,993 / 0,950, `degerlendir.py` ile 90 / 90
    aynı, yön `null` (taban `kusursuz`); `--taban coco_onnx` ile 504 s, algılama kare kare aynı, yön 0,27° / 0,30°,
    152 / 152 aynı; kare kare 24,6 s, gerçek zaman 120,9 s (video 120,8 s), m10 ground truth kutusunda 0,145°.
    Bulgular: 16.6 (düzeltildi), kaydın başında aynı `t_sim` (m06), coco'nun insan ve dron gölgesi kutuları.
    Ayrıntı `implementation/kayittan-oynatma-2811.md`.

### Yeni blok şablonları ve preset'i kaydetmek (K12, 29.11; spec §27–§32; yapım sırası 7)

Ajan y7 (29.11), dal `deney/m12-yeni-blok` (ko'nun `285c3bb`'sinden). Testler sahte HOME ile (Ahmet'in
`~/auto_follow_bloklar/`, `~/auto_follow_kayitlar/` klasörlerine yazılmaz). Arayüz tarafı m20 GG5D (ar3).

#### Görev Grubu 21: Şablonlar ve şablonu kopyalamak
**Bağımlılıklar:** Görev Grupları 5, 9

- [x] 21.0 spec §27, §28
  - [x] 21.1 Testler önce: üç şablon `dene`'den geçer; zincirde bir şey üretir (koyu dikdörtgenin kutusu, "hedef var",
    m10'la < 0,01° aynı yön); kopya: varsayılan ad, doluysa `_2`, verilen ad doluysa ret + öneri, üstüne yazmaz, kötü
    ad, `template` isteği ve `vision_ayar sablon` (zincirsiz)
  - [x] 21.2 `ornek_bloklar/sablonlar/{algilayici,hedef_secici,pikselden_yon}.py`, `vision/zincir/sablon.py`,
    `template` isteği, `vision_ayar sablon`
  - [x] 21.3 Testler, ruff; commit `... Görev grubu 21 — block templates and copying one`
  - Uygulandı (y7, 29.11): 8 test (`tests/test_zincir_sablon.py`, sahte HOME); önce 2'si (istek ve `vision_ayar
    sablon`) başarısızdı. Yön şablonu simin kamerasında m10'la 1e-14° aynı (bozulma yok), `egim_duzeltme_deg` 3 →
    3,00°; seçici şablonu önce en güvenli, sonra en yakın kutu; algılayıcı şablonu 2304 × 1296 karede koyu
    dikdörtgeni IoU > 0,95 buluyor, düz karede `[]`; üçü birden zincirde `gonder`. Takım 258 geçti, 2 atlandı; ruff
    temiz.

#### Görev Grubu 22: Preset'in durumu ve kayıtta sha256
**Bağımlılıklar:** Görev Grubu 21

- [x] 22.0 spec §29, §30'un preset dosyası alanları ve "Deneme kaydı"
  - [x] 22.1 Testler önce: açılışta `degisti: false`; `blok` → Pikselden yön satırı `yeniden_baslar`; `gecikme` →
    Gecikme / gürültü `canli`; dosyanın `AYARLAR` değeri → `canli`; preset dosyasında dosya bloğunun `ayarlar` ve
    `sha256`'sı (sınır dışı / bilinmeyen ad Türkçe hata, farklı sha256 uyarı); olay satırında tam sha256; durumun
    `file.sha256`'sı; 8 KB sınırı
  - [x] 22.2 `vision/zincir/preset.py` (slotların şimdiki bölümleri, `PresetDurumu`), `ayarlar.preset`, tarif şeması,
    blokların `ayarlar` / `sha256`'sı, `tarif_farki`'nın dosya ayarları
  - [x] 22.3 Testler, ruff; commit `... Görev grubu 22 — the state of the preset; sha256 in the record`
  - Sonuç (y7, 29.11): `tests/test_zincir_preset_durumu.py` 14 test; takım 272 geçti, 2 atlandı (sahte HOME); ruff
    temiz. Oynatmanın preset dosyası `ayarlar.oynatma.preset_yolu` (kayittan.py) ile bilinir; `blok takıldı` olayı
    slot + tam yol + tam sha256 yazar; durumun `file`'ında `sha256`.

#### Görev Grubu 23: Farklı kaydet, Kaydet, Geri al, preset listesi
**Bağımlılıklar:** Görev Grubu 22

- [x] 23.0 spec §30, §31
  - [x] 23.1 Testler önce: Farklı kaydet (ad denetimi, git adı reddi, `ustune_yaz`, dosyanın içeriği, kaydet → yeniden
    aç → aynı slotlar ve ayarlar), Kaydet (git'e ret, kendi preset'in üstüne, değişiklik yokken dokunmaz), Geri al
    (blok, canlı ayar, dosyanın `AYARLAR`'ı, kapanmış algılayıcının yeniden kurulması), liste (iki grup, çakışmada git
    önce, gizli), `vision_ayar` sözcükleri, kayıttan oynatmadan kaydetmek (Kamera yazılmaz)
  - [x] 23.2 `save_as`, `save`, `revert`, `presets`; `tarif_bul`'un sırası, `preset_listesi`, `vision_zinciri`'nin
    listesi ve çakışma uyarısı
  - [x] 23.3 Testler, ruff; commit `... Görev grubu 23 — save as, save, revert and the list of presets`
  - Sonuç (y7, 29.11): `tests/test_zincir_preset_kaydet.py` 10 test; takım 282 geçti, 2 atlandı (sahte HOME); ruff
    temiz. `vision_ayar presetler` zincirsiz; Geri al'da algılayıcı yeniden kurulursa bütün slotlar birlikte döner.

#### Görev Grubu 24: Kısa deneme (kayıttan, simsiz)
**Bağımlılıklar:** Görev Grupları 21–23

- [x] 24.0 spec §32
  - [x] 24.1 Şablon → bir satır → `blok` → shadow mode'da fark → Farklı kaydet → o preset'le yeniden aç (kare kare
    iki koşunun yönleri aynı) → Geri al; her adımın istek / cevabı
  - [x] 24.2 `implementation/yeni-blok-2911.md`; Follow'da `Deneme/yeni_blok/rapor.md`; commit
    `... Görev grubu 24 — the short trial of a new block and a saved preset`
  - Sonuç (y7, 29.11): `implementation/yeni-blok-2911.md`. Kayıttan (bi'nin denemesi), kendi kapılarıyla, sahte
    HOME: bütün adımlar geçti; shadow mode farkı ortancası 0,15° → 1,95° (şablon +2°) → 2,92° (+3°, canlı); kaydet →
    yeniden aç: 528 / 528 karede aynı yön; Geri al üç slotu döndürdü; değişmiş dosyada uyarı. Kaydedilen YAML'da satır
    kırılması kaldırıldı.

### Bağımsız incelemenin bulguları (r3, 30.11)

r3 ajanı GG15–24'ün kodunu (`e17bc07..be3f09b`) bağımsız inceledi: 5 orta, 7 düşük bulgu ve 1 şüphe (rapor
`~/Desktop/Follow/3_m06_Simulasyon/Deneme/inceleme_vision_2911/rapor.md`, kanıt betikleri `betikler/k1–k14`). Ajan rg
düzeltir; dal `deney/m12-r3-duzeltme` (`be3f09b`'den; worktree `~/Desktop/Projects/Vision-m12-r3`). r3'ün "temiz"
bulduğu üç şey bozulmaz: oynatmada PX4'e hiçbir şey gitmez, kare sırası, 60 ms yayın gecikmesi.

#### Görev Grubu 25: r3'ün bulguları
**Bağımlılıklar:** Görev Grupları 15–24

Her bulgu için önce eski kodda başarısız olan test, sonra düzeltme; birbirine bağlı olmayan düzeltmeler ayrı commit
(`2026-11-24-m12-vision-zinciri: Görev grubu 25 — <ne>`). Durum mesajının ve isteklerin var olan alanları değişmez
(m20 okuyor); eklenen alanlar "Varsayımlar"da.

- [x] 25.1 **O2** (orta) — canlı B, A'nın kararını geciktiriyor (spec §24b "A'yı hiç etkilemez")
  - Düzeltme: B, A'nın kararı gönderildikten (ve af_los satırı yazıldıktan) sonra çağrılır. Kullanıcının `.py`
    dosyası olan B kendi sürecinde çalışır: döngü girdiyi bekletmeden yollar, cevabı bekletmeden alır; B meşgulken
    gelen kare B için atlanır (`b_skipped`); B 1 s içinde cevap vermezse süreci kapatılır (`durum: hata`, Türkçe
    neden). Yerleşik B'ler (`en_guvenli`, `ortatepe_m10`, `sim_gercek_yon`, Gecikme / gürültü) aynı süreçte, A'nın
    kararından sonra (kare başına < 1 ms).
  - Test: gerçek zaman hızında oynatma, kare aralığından yavaş bir B (uyuyan ve işlemciyi meşgul eden iki dosya):
    A'nın karar yaşı ve işlenen kare sayısı B'siz koşuyla aynı (eski kodda yaş + B'nin süresi); takılan B kapatılır.
- [x] 25.2 **O1** (orta) — canlı B'nin dosya bloğu bölümün `ayarlar`'ı olmadan kuruluyordu
  - Düzeltme: B, zincirin kendi kurma yoluyla kurulur (`ana.SECICILER` / `ana.YONLER`, dosyada `DosyaSecici` /
    `DosyaYon` + `ayarlar`); `.py` sınaması da `ayarlar` ile (sınır dışı değer zincirdeki gibi Türkçe ret).
  - Test: B = `ayarlar`'lı kendi preset'in; B'nin seçimi / yönü zincirdeki aynı bloğunkiyle aynı; sınır dışı değer ret.
- [x] 25.3 **D8** (şüphe, önce doğrulanır) — canlı Hedefi seç'in B'si A'nın yön bloğunun aynı nesnesini çağırıyordu
  - Doğrulama testi: A'nın yön bloğu durum tutan bir dosya; B başka kutu seçince A'nın yönü değişiyor mu.
  - Düzeltme (kanıtlanırsa): B'nin yönü, A'nın yön bloğunun aynı bölümden kurulan kendi kopyasıyla; B, A'yla aynı
    kutuyu seçtiyse A'nın yönü kullanılır (yeniden çağrı yok). A'nın yön bloğu değişirse karşılaştırma durur (neden
    Türkçe); yalnız `AYARLAR` değerleri değişirse kopyaya geçer.
- [x] 25.4 **D7** (düşük) — canlı Gecikme / gürültü karşılaştırmasının "A"sı başlangıçtaki ayarda kalıyordu
  - Düzeltme: A (slottaki) her karede izlenir: ayarı ya da bloğu değişince adı güncellenir, 30 s'lik pencere sıfırlanır;
    Gecikme / gürültü'de A'nın kopya kuyruğu yeni ayarı alır. Test: karşılaştırma sürerken `gecikme` isteği.
- [x] 25.5 **O3** (orta) — `sim_yon_paylas --gorunen` oynatmaya geçmiyordu
  - Düzeltme: `--gorunen` (ve `--x=v` biçimi) → `algilayici.gorunen_esigi`; dosyadakinden farklıysa preset `deneme`
    kaynaklı ve `preset_kaynagi` farkı söyler. Spec §22 madde 3. Test: `--gorunen 0.3` → eşik 0,3, kaynak `deneme`.
- [x] 25.6 **O4** (orta) — var olan çıktı klasörüne `compare`
  - Düzeltme: `baslat` süreci başlatmadan önce klasörde karşılaştırma dosyası (`a/`, `b/`, `kareler.csv`,
    `metrikler.json`, `ilerleme.json`, `karsilastir.log`) varsa Türkçe ret (yeni klasöre sessizce geçmez: istenen
    klasör açıkça verilmiştir; `cikti` verilmezse zaten yeni klasör açılır); log "yalnız yoksa" (`x`) açılır;
    `ilerleme.json` sürecin kimliğini (pid) taşır, durum yalnız kendi sürecininkini okur.
  - Test: aynı `cikti`'ya ikinci istek → ret, ilk log ve sonuç yerinde, durum eski sonucu yeni gibi göstermez.
- [x] 25.7 **D1** (düşük) — göreli yollu `compare`
  - Düzeltme: çocuk süreç zincirin klasöründe çalışır (`python -P -m ...`: o klasör `sys.path`'e girmez); `klasor`
    mutlak (arayüz kendi klasöründen okur). Test: göreli `cikti` ve `deneme` ile istek.
- [x] 25.8 **O5** (orta) — Kaydet, açıldıktan sonra elle değişen kendi preset'ini sessizce eziyordu
  - Düzeltme: zincir preset dosyasının açılıştaki sha256'sını ve üst anahtarlarını saklar (`ayar_kur` önce sha256'yı
    alır, sonra okur). Kaydet'te dosya değişmişse Türkçe ret (`degismis: true`, `zaman`) ve seçenekler: dosyadaki hâli
    için zinciri yeniden aç, zincirdekini başka adla için Farklı kaydet, üstüne yazmak için Kaydet + `ustune_yaz: true`.
    Kaydedilen dosyanın üst anahtarları ve açıklaması açılıştaki dosyadan (zincirin çalıştırdığı), elle değişen
    dosyadan değil: açıklama içerikle çelişmez.
  - Test: dosyayı elle değiştir → Kaydet ret, dosya elle yazılan hâliyle; `ustune_yaz` ile yazar, açıklama açılıştaki.
- [x] 25.9 **D2** (düşük) — değiştirilmiş oynatma preset'inden Farklı kaydet tabanın üst anahtarlarını düşürüyordu
  - Düzeltme: oynatmanın taban dosyası (`oynatma.taban_yolu`: preset dosyası, kartın slotlarında / `sim_yon_paylas`
    argümanlarında `kusursuz.yaml`) üst anahtarları verir. Test: varsayılan olmayan `gonderici`'li taban + `--yuva`.
- [x] 25.10 **D3** (düşük) — kayıttan Gecikme / gürültü karşılaştırması
  - Düzeltme: kare kare koşunun sonunda kuyrukta bekleyen kararlar kendi zamanlarında yazılır (kayıt bittikten sonra
    saat akar; açık döngü); `metrikler.json` / `ozet.txt`'e karar yaşı (ortanca, p95) ve gönderilen karar sayısı;
    Gecikme / gürültü'de `ozet.txt` "açık döngü" notu. Test: `kapali ↔ 300 ms`: sondaki kareler kaçırılmış sayılmaz,
    B'nin yaşı 300 ms.
- [x] 25.11 **D4** (düşük) — kartın model dosyası sha256 denetimsiz kullanılıyordu
  - Düzeltme: kartın `model.sha256`'sı (yoksa slot adındaki `@sha12`) tutmazsa doğru sha'lı dosya model klasöründe
    adla aranır; yoksa Türkçe ret ("`--yuva algilayici=<dosya>` ile seç"), bölüme `sha256` yazılır. Test: aynı adla
    yeniden yazılmış model.
- [x] 25.12 **D5** (düşük) — kare listesinden kısa video sessizce "bitti"
  - Düzeltme: okuma listeden önce biterse durumun `oynatma.not`'u ve terminal "video N karede bitti (listede M)".
    Test: 20 karelik video, 30 satırlık liste.
- [x] 25.13 **D6** (düşük) — aynı `t_kare`'li kareler son karenin kararını alıyordu
  - Düzeltme: `af_los.csv`'ye en sona `kare_no` sütunu; `kayit_metrikleri` kararı onunla eşler (sütunsuz eski
    kayıtlarda `t_kare` ile). Test: aynı zamanlı iki kare, kararları `gonder` ve `yok`.
- [x] 25.14 Kanıt ve belge: r3'ün k1–k14'ü düzeltilmiş kodla (kopyaları `SP/rg/`'de), bi'nin gerçek denemesinde
  kayıttan oynatma + karşılaştırma (ko'nun sayılarıyla), Follow'da `duzeltme_rapor.md`; bütün takım, ruff; m10'un 16
  dosyası `91cf65a` ile aynı.
- Uygulandı (rg, 30.11; dal `deney/m12-r3-duzeltme`, sahte HOME). Her bulguda test önce yazıldı ve eski kodda kaldı:
  - O1 `bf951db`: B `canli_karsilastirma.blok_kur` ile (`ana.SECICILER` / `ana.YONLER`), `dene` `ayarlar`'la. Testler
    `test_b_bolumun_ayarlariyla_zincirdeki_gibi_kurulur` (eski: B 0,5 confidence'lı kutuyu seçti),
    `test_b_nin_sinir_disi_ayari_zincirdeki_gibi_reddedilir` (eski: 1,5 kabul edildi). O2'den önce commit edildi: O2'nin
    B süreci bu kurma yolunu kullanıyor.
  - O2 `9ce767b`: `dongu.kare_isle` B'yi A'nın kararından (`_gonderimler` / af_los) sonra çağırır; `.py` B
    `_BSureci`'nde (spawn, SIGINT yok sayılır, nice +5, `Pipe`; cevap beklenmez, meşgulken `b_skipped`, 1 s'de cevap
    yoksa öldürülür, kapatma döngüyü bekletmez). Testler `test_yavas_b_ayin_karar_yasini_ve_karelerini_degistirmez`
    (uyuyan / meşgul 150 ms B; eski: 20 karenin 15'i), `test_takilan_b_kapatilir_a_surer` (eski: zincir durdu). Ölçüm
    (gerçek zaman, 40 kare, 10 FPS): eski kodda A'nın karar yaşı ortancası B'siz 1,2 ms, 80 ms'lik B'yle 82,3 ms,
    150 ms'lik uyuyan / meşgul B'yle 162 / 159 ms ve 28 / 40 kare; yeni kodda dördünde 0,7 ms, 40 / 40.
  - D8 `59bfbfd`: şüphe doğrulandı (sayan bir A yön dosyası 96. karede 116 kez çağrılmıştı). B'nin yönü A'nın yön
    bloğunun aynı bölümden kurulan kopyasıyla; aynı kutuda A'nın yönü; A'nın yön bloğu değişirse `hata` + neden.
    Test `test_hedef_secici_b_a_nin_yon_blogunun_durumuna_karismaz`.
  - D7 `0d7aca3`: `a_kimligi` / `_a_izle`: A'nın bölümü (canlı ayarlarıyla) değişince ad, pencere, A'nın kopya kuyruğu.
    Test `test_bozucu_a_degisince_karsilastirma_yeni_a_yi_izler` (eski: "gecikme 0 ms", yaş 0,49 ms).
  - O3 `f89a96c`: `SIM_YON_PAYLAS_ARGUMANLARI` (`--gecikme`, `--her`, `--gorunen`; `--x=v`). Test
    `test_sim_yon_paylas_gorunen_oynatmaya_gecer` (eski: 0,5).
  - O4 + D1 `232d6db` (ikisi `baslat`'ın başında): `onceki_karsilastirma` reddi, log `x`, `ilerleme.json`'da `pid`;
    çocuk `python -P -m ...` zincirin klasöründe, `klasor` mutlak. Testler
    `test_var_olan_cikti_klasoru_reddedilir_eski_sonuc_yeni_gibi_gorunmez`, `test_compare_goreli_yollar_zincirin_klasorune_gore`.
  - O5 + D2 `7568500` (ikisi `PresetDurumu.taban`'ı paylaşır): `ayar_kur` `dosyalar.tarif_sha256`'yı okumadan önce
    alır; `PresetDurumu.taban` / `dosya_sha256` / `degismis()`; Kaydet reddi `degismis: true`, `save` + `ustune_yaz`,
    `vision_ayar kaydet ustune_yaz`; oynatmada `oynatma.taban_yolu`. Testler `test_kaydet_elle_degisen_dosyayi_ezmez`,
    `test_oynatmadan_farkli_kaydet_tabanin_ust_anahtarlari_kalir` (eski: `gonderici` 0,5).
  - D3 `e3b9ff2`: `Zincir.kayit_sonu` (kuyruk kendi zamanlarında), `kayit_metrikleri` `gonderilen_karar`,
    `karar_yasi_ms`; `ozet.txt` satırları ve "açık döngü" notu. Test
    `test_bozucu_karsilastirmasi_son_kararlar_ve_karar_yasi` (eski: 17 / 20 satır).
  - D4 `df13c58`: `_ucustaki_model` (kartın sha256'sı, yoksa `@sha12`; model klasöründe adla; yoksa Türkçe ret).
    Test `test_kartin_modeli_ucustaki_sha256_ile_denetlenir`.
  - D5 `ba85b86`: `video_sonu`, `kisa_video_notu`, `Zincir.oynatma_sonu` (oynatmanın sonu tek yerde). Test
    `test_kare_listesinden_kisa_video_bunu_soyler`.
  - D6 `649fc81`: `AF_LOS_SUTUNLARI`'nın sonuna `kare_no`; eşleme onunla (sütunsuz kayıtta `t_kare`). Test
    `test_ayni_zamanli_kareler_kendi_kararini_alir`. m06'nın `deneme_klasoru.LOS_COLUMNS`'ı (yalnız sahte deneme
    üretiyor) sona `kare_no` almalı; m06'nın okuyucuları sütunları adla okuyor (kırılmaz); m20 `af_los.csv` okumuyor.
  - Takım 298 geçti, 2 atlandı (başlangıç 282 / 2; modeller sahte HOME'da varken 299 / 1: ONNX'in gerçek model testi
    de koşar); ruff temiz; m10'un 16 dosyası `91cf65a` ile aynı. r3'ün k1–k14'ü yeni kodla doğru sonucu veriyor
    (k1, k10, k14 yeni yapıya uyarlanmış kopyalarla). bi'nin denemesi: kare kare 3 662 / 0 atlanan, recall 1,0; taban
    `kusursuz_kutu_m10` ile yön hatası 0,1447° / p95 0,3687°; gerçek zaman 121,0 s; PX4'e 0 (`gonderildi` hep 0);
    `compare algilayici coco_onnx v02_onnx` 565 s, rota recall 0,993 / 0,950, B'nin kaçırıp A'nın bulduğu 125, tersi
    15: ko'nun sayılarıyla aynı. Ayrıntı Follow'da `Deneme/inceleme_vision_2911/duzeltme_rapor.md`.

### Doğrulama

#### Görev Grubu 6: Test gözden geçirme ve simde doğrulama
**Bağımlılıklar:** Görev Grupları 1–5; A1; Kurt'un deney dalı

- [ ] 6.0 Zincirin m12 doğrulamasını yap ve belgele
  - [ ] 6.1 1–5. grupların testlerini gözden geçir (~30–40 test); yalnız bu spec'in eksik kalan kritik akışları için en
    çok 10 ek test yaz (aday: kayıtlı video + sahte algılayıcı + yerel UDP "PX4" ile uçtan uca gölge → etkin;
    Ctrl+C / TERM'de kayıtların kapanması ve paylaşılan belleğin bırakılması; ikinci Ctrl+C)
  - [ ] 6.2 Gölge ölçümü (Claude, yalıtılmış ve penceresiz deneme simi, p1'in `olcum/sim.sh` düzeni): dron 9 m'de Hold,
    `model_testi`, `gercek_degerler.py` ile birlikte; yön farkı, "hedef var" uyuşması, yaş, RTF zincirli / zincirsiz,
    işlemci
  - [ ] 6.3 Etkin ölçümü (Kurt'un deney dalı, `takip_testi`, `AF_VEL_MAX 5`, `AF_K_FF 1`): gönderilen ve PX4'te
    alınan hız, PX4'ün gördüğü gecikme, kabul / ret sayıları, KAYIP_BEKLE, takip ölçüleri; `sim-yon`'un `hizli`
    koşusuyla yan yana
  - [ ] 6.4 Takas denemesi: AUTO FOLLOW'da `sim-yon` uçururken `sim-yon` durdurulur, `vision_ayar kip etkin`; AF_LOS'suz
    geçen süre (susma 0,6 s + kalp atışı bekleme ≤ 1 s + elle geçiş), Hold'a geçiş anı, QGC'den AUTO FOLLOW yeniden
    seçilince zincirle takibin sürdüğü; uçarken bozuk `.py` takılınca eski bloğun sürdüğü
  - [ ] 6.5 `implementation/sim-dogrulama.md`'yi yaz: "Ölçütler" tablosunun ölçülen değerleri, kullanılan commit'ler
    (Vision, Autopilot, deney dalı), sürümler, ölçüm betiklerinin yeri ve sürümü, sınırlar; Ortatepe'ye H16 notu
    (m10'un SITL ölçümü); adlar değiştiyse bu dosyada güncelle
  - [ ] 6.6 Bütün takım: ruff format, ruff check, pytest; `git status` temiz
  - [ ] 6.7 Commit: `2026-11-24-m12-vision-zinciri: Görev grubu 6 — test gözden geçirme ve simde doğrulama`

**Kabul Kriterleri:**
- Bu spec'in bütün testleri geçer (yaklaşık 30–50); en çok 10 ek test.
- PX4'te alınan AF_LOS'un frekansı ve gecikmesi ölçülmüş ve belgelenmiştir (m12'nin doğrulaması).
- Gölge → etkin geçişinde AF_LOS'suz süre ve Hold'a geçiş ölçülmüştür; Hold'dan sonra zincirle takibin sürdüğü
  gösterilmiştir.

**Kendin dene** (uçtan uca, AUTO FOLLOW'dayken `sim-yon`'dan Vision zincirine geçiş)

1. Birinci terminal:
```
cd ~/Desktop/Projects/Autopilot-m15-deneme
make px4_sitl gz_x500_kamera_35_duz_alan
```
2. QGC'yi Claude açar.
3. `pxh>` satırında, sırayla:
```
param set AF_VEL_MAX 5
param set AF_K_FF 1
commander takeoff
```
4. İkinci terminal: `sim-yon`. QGC'de AUTO FOLLOW.
5. Üçüncü terminal: `sim-kutu`
6. Dördüncü terminal:
```
cd ~/Desktop/Projects/Auto-Follow/Vision
.venv/bin/vision_zinciri kusursuz
```
Görürsün: gölge satırları; yön `sim-yon`'unkiyle aynı.
7. Beşinci terminal: `sim-rota takip_testi`
8. Rota yürürken ikinci terminalde Ctrl+C (`sim-yon` durur), hemen altıncı terminalde:
```
cd ~/Desktop/Projects/Auto-Follow/Vision
.venv/bin/vision_ayar kip etkin
```
Görürsün: `Tamam: etkin kip; AF_LOS gönderiliyor`. Geçiş elle yapıldığı için arada 1,5 s'den uzun AF_LOS gelmez:
QGC'de mod Hold olur (beklenen; Kurt'un modu Hold'dan kendiliğinden dönmez).
9. QGC'de yeniden AUTO FOLLOW. Görürsün: dron bu kez Vision zincirinin yönüyle izler.
10. Bitince `pxh>` satırında `commander land`.

Claude bu grubun sonunda Ahmet'e iki görsel verir: gölge koşusunda zincirin yönü ile gerçek yönün zaman grafiği ve
etkin koşunun üstten görünüşü (`sim-yon` koşusuyla yan yana).

## Uygulama Sırası

1. Görev Grubu 1 (m10'suz başlanabilir)
2. Görev Grubu 2 (m10 main'de, `sim-kutu` hazır)
3. Görev Grubu 3
4. Görev Grubu 4
5. Görev Grubu 5
6. Görev Grupları 7, 8, 9, 10, 11 (açık bloklar; 28.11, K12)
7. Görev Grupları 12, 13, 14 (preset'ler ve ground truth preset'inin sınaması; yapım sırası 3)
8. Görev Grupları 15–20 (kayıttan oynatma ve Karşılaştır; yapım sırası 5)
9. Görev Grupları 21–24 (yeni blok şablonları ve preset'i kaydetmek; yapım sırası 7)
10. Görev Grubu 25 (r3'ün bağımsız incelemesinin bulguları; 30.11)
11. Görev Grubu 6 (simde doğrulama; açık blokların alanları da)

## Ekip denemesi için kurulum sabitlendi (01.12.2026; dal `deney/m12-paket-sabit`)

- Vision'ın README laptop kurulumu boş `~/.local`'lı yeni bir kullanıcıda denendi (vs ajanı): eksik paket yok, pytest 298 geçti / 2 atlandı.
  Ahmet'te `pymavlink` vb. `~/.local`'dan geliyordu (`--system-site-packages` venv kullanıcı paketlerini görür); yeni kullanıcıda pip hepsini venv'e kurar.
- `requirements/laptop.txt`'e MAVProxy, pymavlink ve pytest'in 14 dolaylı paketi, 01.12'de boş `~/.local`'la inen sürümleriyle eklendi (var olan sürümler
  aynı; `common.txt` / `pi.txt` değişmedi, Pi için cp313/aarch64 denetlenmedi). Yeni boş ortamda `pip check` temiz, `pip freeze --local`'daki 21 paketin
  hepsi sabit (`971cb59`). Sistemden gelen beş paket (packaging, pygments, pillow, pyparsing, python-dateutil) sabitlenmedi.
- `vision_ayar --help` / `-h` kullanım satırını çıkış 0 ile verir (önce çıkış 2; `test_vision_ayar_yardim` eski kodda kaldı) (`c8d2517`).
- README: dal değişince `.venv/bin/pip install -e . --no-deps` yeniden koşulur; pybind11 "invalid metadata" ve PyYAML "Can't uninstall" zararsız (`99b6123`).
- pytest 299 geçti / 2 atlandı; ruff temiz. Rapor: `Follow/3_m06_Simulasyon/Deneme/vision_paket/rapor.md` (kurulum denemesi: `Deneme/vision_kurulumu/`).
- **Açık:** Pi'de `lxml` ve `fastcrc` sabit değil; CI'de `lxml`, `fastcrc`, `iniconfig`, `pluggy` sabitsiz; çatıdaki sürüm belgelerinin bu paketleri anıp anmayacağı
  PR'da ekiple konuşulur.

### 06.12.2026 — Pi'ye göre iki tarif (Ortatepe'nin m00-pi-deploy incelemesinden)
- Ortatepe'nin Pi'deki ön/son işlemesi (lores 640×360, letterbox, sınıf başına NMS 0,2 / IoU 0,7, eşik 0,4) laptopta onun fonksiyonlarıyla kuruldu; aynı ONNX ile 250 sim karesinde zincirle ortanca IoU 0,977 (en düşük 0,92). Yeni blok gerekmedi. Rapor: `Follow/3_m06_Simulasyon/Deneme/ortatepe_yeni_0612/rapor.md`.
- [x] `coco_onnx_pi_esigi`: coco_onnx + Pi'nin eşiği 0,4 (adı `pi_` ile başlamaz: `pi_` tarifleri Pi'de koşar). INT8 ve Pi'deki 640×640 giriş yok, açıklamada yazılı (`804dd77` testler, `1225d0e`).
- [x] `kusursuz_pi_zamanlamasi`: kusursuz + 45 ms, her kare (Pi 30 kare/s, ~43 ms; laptop zinciri ~13 kare/s, ~110 ms) (`1225d0e`).
- pytest 316 geçti / 1 atlandı; ruff temiz.
- [x] Simde başsız kısa koşu: `kusursuz_pi_zamanlamasi` ile bozucu 30 Hz'e yetişiyor mu, ölçülen yaş ~45 ms mi.
  Bitti (07.12, pi_zaman_0712): yetişiyor, 30,3 AF_LOS/s (kamera 30,3 kare/s), atlanan kare 0, PX4'te 3076/3076, Kurt'ta red yok;
  yaş ortanca 48 / %95 52 / en çok 60 ms (simin 4 ms'lik adımı), birikme yok. kusursuz 30,3 Hz 8 ms, kusursuz_gecikmeli 10,1 Hz
  132 ms. Zincir ~%28 çekirdek. Rapor `Follow/3_m06_Simulasyon/Deneme/pi_zaman_0712/rapor.md`.

### 06.12.2026 — KARAR (Ahmet): gerçek uçuşta Pi'de Ortatepe'nin `insan_tespiti`'si koşar
- Uçuşta Pi'de Ortatepe'nin `insan_tespiti` programı (ozellik/m00-pi-deploy) her şeyi yapar: Hailo ile algılama, video + tespit kaydı, m10 yönü, AF_LOS (m10 ve AF_LOS'u Ortatepe ekler). Simde bu zincir koşar ve onu taklit eder (aynı m10, tarifler `coco_onnx_pi_esigi`, `kusursuz_pi_zamanlamasi`, aynı AF_LOS biçimi). Zincire Hailo bloğu eklenmez.

### 06.12.2026 — gz-transport kuyruk sınırı (hwm, ram_0612'nin kalıcı düzeltmesi)
- [x] Zincirin tek gz düğümü (`kaynaklar.gz_dugumu`) oluşmadan önce `GZ_TRANSPORT_SNDHWM` ve `GZ_TRANSPORT_RCVHWM` kullanıcı koymadıysa 50: zincir terminalden tek başına açılınca da yetişemediği kareler bellekte 1000'e kadar birikmez (en yeni kare zaten alınıyor). (hwm, 06.12; ölçüm: `Follow/3_m06_Simulasyon/Deneme/hwm_0612/rapor.md`: arayüzün açtığı gibi açılan 11 dk'lık başsız oturumda PX4 ve gz sunucusu 50/50, bellek düz (gz sunucusu 841→842 MB), PX4'te uçuş boyunca EKF/zaman aşımı/lockstep/gz_bridge uyarısı yok, takip eski oturumla aynı; yavaş abone: bizim betik 339 MB + gz sunucusu ~980 MB (önce 5 GB + 4,8 GB), makine en çok 4,97 GiB; commit'ler 6d365a2, 6b2218f; Vision pytest 319 geçti, 1 atlandı)

### 14.12.2026 — Sim yeniden açılınca zincir
- [x] Önce testler (eski kodda düşmeli):
  - `379e920`: `test_zincir_sim_saati.py`, 20 test, eski kodda 10 düştü. Biri yeni: yeni simin aynı kamerası da denetlenir.
  - `30eff7d`: `scenario_chain_mode_return`, port 420, eski kodda 10 denetim düştü.
- [x] Zincir: yeni simi fark eder, shadow mode'a geçer (`1cced60` gecikme kuyruğu, `65d2526`). Bugünkü kamera denetimine uyarlandı: uyarlamasız hâlde koruma testi 2 / 2 düşüyor.
- [x] Arayüz: kendiliğinden active → shadow geçişinde Olaylar satırı (`d05e5b4`, `feb089a`'dan; 13.12'nin `LIVE_MS`'i korundu).
- [x] Vision pytest 477 geçti, 2 atlandı. ctest 265 / 265. ruff temiz, derleme uyarısı 0.
- [x] Gerçek simde deneme (simyeniden, 14.12, örnek 44, `Deneme/2026-12-14-sim-yeniden-baslatma/`):
  - Zincir açıkken sim kapatıldı ve açıldı.
  - Yeni sim 1,2. sn'de fark edildi; 2 ret, sonra 0.
  - Shadow'da 741 karar; active yeniden seçilince 1034 gönderildi, 0 ret; AUTO FOLLOW 30 sn Hold'suz.
  - Olaylar'da bir sarı satır.
  - Sim 1'de olağan davranış değişmedi (735 gönderildi, 0 ret).
- [x] Kılavuz notu: "simi kapatmadan zinciri durdur" artık gerekmiyor; Bölüm 6 için hazır satır raporda. Kılavuzu ana oturum günceller.
- [x] Bağımsız inceleme: engel yok, ORTA 1 (gölge uyarısıyla active seçilince çöküş). Önce testler 9f9832d (eski kodda 2 düştü, TypeError), düzeltme 588edf0; pytest 479 geçti, 2 atlandı; ruff temiz.
- [ ] Kılavuza: active mode'u yeni simde kamera görüntüsü geldikten sonra seç.
- [ ] Ahmet'in denemesi ("Kendin dene").

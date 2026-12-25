# Görev Listesi: m20 — Genel arayüz (simde ve gerçek uçuşta)

## Genel Bakış

- Spec: `spec.md` · Gereksinimler: `planning/requirements.md` · Görseller: `planning/visuals/` (9 ekran, u1'den) ·
  Kararlar: `planning/karar.md`.
- Repo: H5'e bağlı. Bu dosya önerilen cevaba göre yazıldı: **Vision**, kod `arayuz/`, dal `ozellik/m20-genel-arayuz`.
  Autopilot cevabında yollar ve komutlar `planning/karar.md` §3'e göre değişir (`arayuz/` → `tez/arayuz/`, `derle.sh` →
  `kur.sh`, numara m06).
- Toplam: 8 görev grubu, 58 alt görev (28.11: GG5 açık bloklara göre yeniden yazıldı, GG5B ve GG5C (SİM satırı canlı) eklendi). Tahmini süre ~8,5 iş günü (GG1 1 · GG2 1 · GG3 1 · GG4 1,5 · GG5 1,5 · GG6 0,75
  · GG7 0,75 · GG8 1).
- Sıra yapım sırasının 5. adımıdır (K9): 3. adım (Vision zinciri) ve 4. adım (kayıt) asıl dallara girdikten sonra.
  Onay beklenirken GG1–GG4 ayrı bir yerel deney dalında hazırlanabilir (K9: "hazırlık paralel, asıl dala sırayla").
- **Komut adları (27.11, `kararlar.md` K11):** bütün komutlarımız alt çizgili, Türkçe harfsiz; eski adlara takma ad yok.
  Bu belgede: `af_arayuz`, `vision_zinciri`, `vision_ayar`, `sim_rota`, `sim_dur`, `sim_kayit`, `sim_yon_paylas`,
  `sim_konum_paylas`, `sim_kutu_paylas` (eskiden `af-arayuz`, `vision-zinciri`, `sim-yon`…). Dal adları
  (`deney/m06-sim-kutu`) ve Hüseyin'in alıntılanan sözleri ("neden sim-ac") değişmedi.
- **Hazırlık yeri (27.11):** Vision'ın yerel kopyası, worktree `~/Desktop/Projects/Vision-m20-arayuz`, dal
  `deney/m20-genel-arayuz` (asıl dal adı onaydan sonra `ozellik/m20-genel-arayuz`). Uygulama sırasındaki sapmalar
  aşağıda "Uygulama notları"nda.

### Başlamadan önce (bağımlılıklar)

- **H5 cevaplanmış** ve tasarım belgesi onaylanmış olmalı. Vision'a yazmak Ahmet'in onayıyla (tasarım 10.4).
- **GG1'den önce sürümler:** `VERSIONS.md`'ye eklenecekler `planning/karar.md` §7'de (kural 4: kullanılmadan önce).
- **Sim denemeleri için Autopilot'ta:** `sim_kutu_paylas` (kt, `deney/m06-sim-kutu`), `INSAN_BOYU` ve `/model/insan/boy` (b1,
  `deney/m06-insan-boyu`), `sim_kayit` / `ozet` / `karsilastir` (k2, `deney/m06-kayit`) asıl dala alınmış ve `kur.sh`
  çalışmış olmalı (Claude yapar). Alınmamış olanın adımı "Kendin dene"de atlanır, nedeni yazılır.
- **Vision zinciri** (m12 → m08 → m11): GG5 sahte sunucuyla yazılır; zincirli deneme zincir Vision'a girince.
- **A2 (rota kataloğu) ve A4 (sim bağlantısı, `.post`)** m06'nın işi, Ahmet'in kararı; yokken yedek yollar çalışır.
- **QGC yönlendirmesi (H17):** QGC'de bir kez açılır (GG2'nin "Kendin dene"si).

### Tüm görev grupları için geçerli kurallar

- C++17 + QML (Qt Quick 5.15.13). Kod içi adlar İngilizce, ekrandaki her yazı Türkçe (ondalık virgül, birim). Biçim
  u1'deki gibi: sekme girinti, satır en çok 140, tek satırlık `if` gövdesinde de süslü parantez. Derleme `-Wall -Wextra
  -Werror` uyarısız. Herkese açık sınıf ve işlevlerde kısa yorum (birim, eksen, neden).
- Arayüz hiçbir sürecin sahibi değildir: başlattığını `setsid` ile başlatır, günlüğe yazar; pencere iş parçacığında
  hiçbir dış veri beklenmez (spec gereksinim 10).
- Kural 7: `arayuz/` Autopilot'a dosya yoluyla başvurmaz; Autopilot komutları adıyla (`PATH`), simi açmak için
  ayarlardaki klasör. Kural 9: kayıt, video, model, ekran görüntüsü repoya girmez (yalnız küçük sınama baytları).
- Adlar (`af_arayuz`, `arayuz/`, sınıf ve dosya adları, port 14620/14630) önerilir; değişirse bu dosyaya yazılır.
- "Varsayımlar"daki her şey kodda "assumption (update when m05/m24 is written)" yorumuyla işaretlenir.
- Testler: her grupta 2–8 odaklı test, önce yazılır (QtTest birimleri ve ekran dışı senaryolar, `ctest`'e kayıtlı);
  donanımsız, simsiz, ağ yalnız `127.0.0.1`. Grup sonunda önce yalnız o testler, sonra bütün takım.
- Grup sonu doğrulaması (Vision kökünde, ayrı satırlar): `arayuz/derle.sh` · `ctest --test-dir arayuz/build` ·
  `.venv/bin/ruff format --check .` · `.venv/bin/ruff check .` · `.venv/bin/pytest -q` (Vision'ın kendi kuralı).
- Her grup kontroller geçince ayrı commit: `2026-11-27-m20-genel-arayuz: Görev grubu <N> — <English summary>`. Önce
  `git rev-parse --show-toplevel` ile repo denetlenir; dosyalar adıyla eklenir (`git add -A` / `.` yok); `main`'de commit
  yok; push, amend, rebase, `reset --hard` yok. Commit mesajının sonunda sistemin verdiği `Co-Authored-By` satırı.
- Sim gereken denemeleri Claude yalıtılmış deneme simiyle yapar (kendi `GZ_PARTITION`'ı, `GZ_IP=127.0.0.1`, kendi PX4
  örneği, `HEADLESS=1`, sim kilidi, `nice -n 19` ağır derlemelerde); Ahmet'in simi ya da QGC'si açıkken açmaz.
- **Kendin dene** (`spec.md` "Kendin dene kuralları"): her satır tek iş, `&&` `;` `|` yok, `~` ile, `cd` ayrı satırda,
  ~80 karakter; standart komutlar; kalkışlı adımlarda "QGC'yi ana oturum açar". Claude grubun sonunda Ahmet'e bir görsel
  çıktı da verir (ekran dışı çekilmiş ekran görüntüsü ya da ölçüm grafiği).

## Görev Listesi

### Temel

#### Görev Grubu 1: Taşıma, iskelet, paneller ve düzen, sürümler
**Bağımlılıklar:** Yok (H5 cevabı ve tasarım onayı dışında)

- [x] 1.0 u1 iskeletini repoya taşı ve panel düzenini tamamla
  - [x] 1.1 2–8 odaklı test yaz (öneri `arayuz/tests/test_layout.cpp`, `arayuz/tests/scenarios/*.json`)
    - Düzen kip başına kaydedilir ve geri yüklenir; "Varsayılan düzene dön" o kipin varsayılanına döner
    - Varsayılan açık/kapalı panel listesi (spec gereksinim 3) simde ve gerçekte
    - Gerçek kipte sime özgü paneller ve düğmeler görünmez (gizli, soluk değil)
    - Senaryo: × ile kapatılan panel yeniden açılışta kapalı gelir, adı kenar çubuğunda görünür
    - Senaryo: 1366 × 768'de bütün paneller açıkken hiçbir öğe pencereden taşmaz
  - [ ] 1.2 (BEKLİYOR: Autopilot'a bu hazırlıkta yazılmaz; ana oturum) Sürümler (kural 4): Autopilot'ta yalnız `tez/env/VERSIONS.md`'yi değiştiren dal
    `ozellik/m20-genel-arayuz` (`planning/karar.md` §7'deki satırlar; Qt satırının adı "genel arayüz"); ayrı commit ve PR
    (`[M20] Genel arayüz: sabit sürümler`), Vision PR'ına bağlı. Çatı `docs/02-...` için not (Hüseyin / ana oturum)
  - [x] 1.3 u1'in `src/`, `qml/`, `kaynak/`, `araclar/`, `CMakeLists.txt`, `kaynaklar.qrc`'sini `arayuz/`'a taşı; sınıf,
    dosya, özellik ve QML kimlik adlarını İngilizceye çevir (ekran yazıları Türkçe kalır); "binding loop" uyarısını gider
    (reuse: u1 iskeleti)
  - [x] 1.4 `arayuz/derle.sh`: CMake + Ninja ile `arayuz/build/`'e derler, `~/.local/bin/af_arayuz` bağını kurar, sonunda
    "Hazır: …" yazar; `.gitignore`'a `arayuz/build/`. A3 kabul edildiyse `.desktop` simgesi (yoksa yazılmaz)
  - [x] 1.5 Panel çatısı (reuse: u1 `Panel`, `KenarCubugu`, `PanellerMenusu`, `AltYuva`, `Duzen`): üst şerit iskeleti
    (ad, kip, Durum yeri, Paneller, Yardım), kenar çubuğu, menü, ×, alt yuva sekmeleri, Hız ölçümü katmanı (Ctrl+D),
    kip başına düzen (`~/.config/Auto-Follow/arayuz.ini`), Varsayılan düzene dön
  - [x] 1.6 Ayarlar penceresi (Paneller menüsünün altında): Autopilot klasörü, QGC ve PlotJuggler dosyaları (önce
    `~/Applications`, `~/Desktop`'ta aranır), portlar ve adresler, gerçek kipin görüntü kaynağı
  - [x] 1.7 Yardım (F1): lambaların anlamı, kısayollar, kısa terminal eşdeğerleri (spec gereksinim 1); senaryo sürücüsünü
    (`--senaryo <dosya>`, ekran dışı) ve QtTest'i `ctest`'e bağla; H18 kabul edildiyse Vision CI'ye `arayuz` işi
  - [x] 1.8 Yalnız 1.1'deki testleri çalıştır, sonra grup sonu doğrulaması; commit
    `2026-11-27-m20-genel-arayuz: Görev grubu 1 — move the u1 skeleton, panels and layout`

**Kabul Kriterleri:**
- 1.1'deki testler geçer; derleme uyarısız; `af_arayuz` pencereyi açar, `--senaryo` ekran dışı çalışır.
- `VERSIONS.md` PR'ı kodla aynı anda hazır (kullanılmadan önce).
- Görünüş `planning/visuals/01-sim-varsayilan.jpg` ve `08-paneller-menusu.jpg` ile aynı (Mod ▾ ve Ayarlar… ek).

**Kendin dene** (sim gerekmez)
```
cd ~/Desktop/Projects/Auto-Follow/Vision
arayuz/derle.sh
```
Görürsün: en sonda `Hazır: …/arayuz/build/af_arayuz`.
```
af_arayuz
```
Görürsün: pencere; kamera, Sayılar, Üstten görünüm, Rota açık; kenar çubuğunda Kayıtlar, Olaylar, Klavye soluk (Bloklar
yerinde 28.11'den beri pipeline, GG5).
Sayılar'ı × ile kapat, pencereyi kapat, `af_arayuz` ile yeniden aç: Sayılar kapalı gelir. "☰ Paneller" → "Varsayılan
düzene dön": ilk hâli. Üst şeritte "Gerçek uçuş"a tıkla: Rota ve Klavye kaybolur. F1: Türkçe yardım.
```
ctest --test-dir arayuz/build
```
Görürsün: `100% tests passed`.

#### Görev Grubu 1B: Görünümler — sekme düzeni A (29.11, ar3; spec gereksinim 3b, kararlar K14)
**Bağımlılıklar:** Görev Grubu 1 (paneller ve düzen), 6B (zaman çizgisi kamera panelinde)

- [x] 1B.0 Sol çubukta Uçuş / Bloklar / Kayıtlar / Kurulum
  - [x] 1B.1 2–8 odaklı test yaz
    - Açılışta Uçuş; Uçuş'ta kamera, Üstten, Sayılar, Rota açık; pipeline ve blok ayrıntısı görünmez
    - Görünüm değiştirmek (çubuk, Ctrl+1…4, Ctrl+Tab): her görünümün panelleri; kip × görünüm düzeni ayrı hatırlanır,
      yeniden açılışta gelir, görünüm hatırlanmaz; "Varsayılan düzene dön" yalnız o görünümü döndürür
    - Başka görünümün panelini açan iş o görünüme geçer (`openBlock` → Bloklar; Ayarlar… → Kurulum; oynatma → Uçuş)
    - ☰ Paneller yalnız o görünümün panellerini listeler; Kurulum'da Ayarlar sayfası (alan denetimi ve kayıt eskisi gibi)
    - Kamera topic'i Kayıtlar ve Kurulum'da dinlenmez
    - 1366 × 768'de dört görünüm taşmasız; görünüm değişiminde pencere gecikmesi < 20 ms (ölçüm)
  - [x] 1B.2 `main.qml`: görünüm, görünümün panelleri, düzen anahtarları kip × görünüm, kısayollar
  - [x] 1B.3 `SideBar.qml` görünüm çubuğu; Kurulum simgesi
  - [x] 1B.4 Kurulum sayfası: Ayarlar (pencereden sayfaya) + Kurulum denetiminin yeri (içi Görev Grubu 4B)
  - [x] 1B.5 ☰ Paneller o görünümün panelleri; eski senaryolar görünümle güncellenir
  - [x] 1B.6 Testler, grup sonu doğrulaması, kasmama, resimler (gerçek arayüz); commit
    `2026-11-27-m20-genel-arayuz: Görev grubu 1B — views: Uçuş, Bloklar, Kayıtlar, Kurulum`

**Kabul Kriterleri:** 1B.1'deki testler geçer; dört görünümün resmi (1920 × 1080 ve 1366 × 768); görünüm değişiminde
pencere gecikmesi < 20 ms.

### Veri

#### Görev Grubu 2: Veri kaynakları, süreç bulucu, Durum lamba grubu, Olaylar
**Bağımlılıklar:** Görev Grubu 1

- [x] 2.0 Arayüzün okuduğu her şeyi bağla ve Durum'da topla
  - [x] 2.1 2–8 odaklı test yaz
    - MAVLink çözücü: pymavlink'le bir kez üretilip repoya konan küçük bayt dosyaları (v1, v2, imzalı, bozuk CRC) →
      `HEARTBEAT`, `AVAILABLE_MODES`, `SYS_STATUS`, `RADIO_STATUS`, `STATUSTEXT` alanları (reuse: u1 `MavlinkKaynagi`)
    - Kalp atışı 3 sn gelmezse PX4 "yok"; mod adı `AVAILABLE_MODES`'tan, numara koda gömülü değil
    - Durum JSON çözücü: m12 G8 alanları; eksik alan "bilinmiyor"; 8 KB'tan büyük paket atılır
    - Durum toplayıcı: hepsi iyi → tek yeşil; biri kötü → onun adı + "+n"; sim hızı son 10 sn ortalaması < 0,95 sarı
    - Süreç bulucu (sahte `/proc` ağacıyla): PX4'ün örnek numarası ve klasörü, `GZ_PARTITION` süzgeci, `sim_*`,
      `vision_zinciri` (+ tarif), Kurt'un göndericisi, QGC
  - [x] 2.2 MAVLink kaynağı: QGC yönlendirmesini (`localhost:14445`) kendi iş parçacığında dinler; pencereye 5/sn özet;
    `STATUSTEXT` Olaylar'a
  - [x] 2.3 (`boy` ve `kutu` onları kullanan GG3/GG4'te) gz kaynakları (reuse: u1 `SimDurumu`, `SahneKaynagi`): stats, clock, pose/info, `/model/insan/bolum`,
    `boy`, `kutu`; dünya adı ayardan; saate yalnız dünya yayınlarken abone olunur (m06 Adım 33 kuralı)
  - [x] 2.4 Vision durum kaynağı (reuse: u1 `DurumKaynagi`) m12 G8 alanlarına göre; `golge_fark_deg` varsa okunur
  - [x] 2.5 Süreç bulucu: `/proc`'u saniyede bir ayrı iş parçacığında tarar; değişimler (başladı / durdu / düştü)
    Olaylar'a
  - [x] 2.6 Durum lamba grubu (reuse: u1 `DurumLambasi`): spec gereksinim 2'nin kalemleri; ayrıntıda satır düğmeleri
    (QGC'yi aç: ayarlardaki dosyayı `setsid` ile; öbürleri GG4'te bağlanır)
  - [x] 2.7 Olaylar paneli: son 500 olay, simde sim saatiyle, gerçekte duvar saatiyle
  - [x] 2.8 Yalnız 2.1'deki testleri çalıştır, sonra grup sonu doğrulaması; commit
    `2026-11-27-m20-genel-arayuz: Görev grubu 2 — data sources, process finder, status lamp`

**Kabul Kriterleri:**
- 2.1'deki testler geçer. Durum, `planning/visuals/02-durum-ayrinti.jpg`'deki gibi açılır, satır düğmeleriyle.
- Yalıtılmış deneme siminde (Claude) Sim, PX4, Uçuş modu, Motorlar, Kamera kalemleri gerçek değerleri gösterir.

**Kendin dene** (QGC'yi ana oturum açar)

Bir kez (H17): QGC'de Uygulama Ayarları → MAVLink → "MAVLink yönlendirme"yi aç, adres `localhost:14445`; QGC'yi kapatıp
yeniden aç (ana oturum açar). Simi her zamanki gibi aç:
```
cd ~/Desktop/Projects/Auto-Follow/Autopilot
make px4_sitl gz_x500_kamera_35_duz_alan
```
İkinci terminalde:
```
af_arayuz
```
Görürsün: Durum yeşil; üstüne gelince "Sim çalışıyor · hız 1,00", "PX4 bağlı", uçuş modu QGC'dekiyle aynı ad.
Üçüncü terminalde `sim_yon_paylas` yaz: "Hedef bilgisi: sim_yon_paylas çalışıyor". Ctrl+C ile durdur: "yok" olur, Olaylar'da
"sim_yon_paylas durdu". QGC'yi kapat: PX4 kalemi sarı, "QGC kapalı ya da yönlendirme kapalı", yanında "QGC'yi aç".

#### Görev Grubu 3: Kamera, Sayılar, Üstten görünüm
**Bağımlılıklar:** Görev Grubu 2

- [x] 3.0 Görüntü ve sayıları gerçek kaynaklardan göster
  - [x] 3.1 2–8 odaklı test yaz
    - Sahte kamerayla (reuse: u1 `sahte_kamera.cpp`): hızlı gelen 3 kareden yalnız sonuncusu çizilir, atlanan sayılır;
      panel kapalıyken abonelik bırakılır
    - "Modelin gördüğü" kutuları tam çözünürlükten (2304 × 1296) panel boyuna doğru ölçeklenir
    - Rozet: görünen pay 1,0 / 0,7 / 0,3 → KADRAJDA / KISMEN / KAYIP (+ çıktığı kenar)
    - "Tahmin": 9 m, yön 35° aşağı, tutum 0, hedef noktası 0,86 m → yerdeki uzaklık 11,62 m (± 0,01)
    - Sayılar'ın "Düzenle" seçimi düzenle birlikte kaydedilir
  - [x] 3.2 (gerçek kipin H.264 kaynağı GG7 7.2'de) Kamera kaynağı (reuse: u1 `KameraKaynagi`, `KameraOgesi`): simde gz (yarım boy, ayrı işçi), seçenek H.264;
    gerçekte ayardaki kaynak; kaynak yokken "Görüntü gelmiyor: <kaynak>"
  - [x] 3.3 Katmanlar: "Modelin gördüğü", "Yardımcı çizgiler" (kapalı başlar), rozet (simde `/model/insan/kutu`'nun
    görünen payı, gerçekte algılama), sağ altta gecikme ve kare/sn
  - [x] 3.4 Sayılar (reuse: u1 `SayilarPaneli`): 4 gösterge + "✎ Düzenle" ile `panel.md`'nin 12 göstergesi; simde
    konumlardan ve `sim_kutu_paylas`'dan, gerçekte "(tahmin)"
  - [x] 3.5 Üstten görünüm (reuse: u1 `UsttenPaneli`, Canvas en çok 30/sn); gerçekte insan "tahmin"
  - [x] 3.6 `sim_kutu_paylas` çalışmıyorsa Sayılar'da ve rozette "sim_kutu_paylas çalışmıyor" ipucu (GG5'te Bloklar'dan başlatılır)
  - [x] 3.7 Yalnız 3.1'deki testleri çalıştır, sonra grup sonu doğrulaması; commit
    `2026-11-27-m20-genel-arayuz: Görev grubu 3 — camera, numbers and top view`

**Kabul Kriterleri:**
- 3.1'deki testler geçer. Görünüş `planning/visuals/01-sim-varsayilan.jpg` ve `07-butun-paneller-acik.jpg` gibi;
  "Kadrajda mı" yerine "Görünen kısım".
- Yalıtılmış simde (Claude) kamera canlı, gecikme ~1 kare, rozet insanın yürüdüğü bölümlerde doğru.

**Kendin dene** (sim açık, `sim_kutu_paylas` asıl dala alınmışsa)
```
af_arayuz
```
Başka terminalde:
```
sim_kutu_paylas
```
Bir terminalde daha:
```
sim_rota takip_testi
```
Görürsün: kamera canlı; insan yürürken rozet KADRAJDA → KISMEN → KAYIP (kenarda ok); Sayılar'da "Görünen kısım"
değişir; Üstten görünümde insan noktası yürür. "✎ Düzenle" ile "Dronun yüksekliği"ni ekle: yeniden açılışta durur.

### Sim denetimi

#### Görev Grubu 4: Simi aç / kapat, yetim Gazebo, ▶ ❚❚ ▸|, Kalkış / İniş / Mod, Rota, Klavye
**Bağımlılıklar:** Görev Grubu 2, 3 (A4 için m06'da `.post` dosyası)

- [x] 4.0 Simi ve uçuşu arayüzden yönet (yalnız sim kipi)
  - [x] 4.1 2–8 odaklı test yaz
    - Simi aç komutu: boy 1,72 → önek yok; 1,85 → `INSAN_BOYU=1.85` (Türkçe yerelde de nokta); aralık dışı reddedilir;
      seçilen klasörde `Makefile` ve `tez/sim` yoksa Türkçe ret
    - Yetim Gazebo kararı (sahte süreç tablosuyla): arayüzün açtığı simde PX4 yok + Gazebo 5 sn sonra var → kapat;
      dışarıdan açılmış simde → yalnız uyarı; başka `GZ_PARTITION`'daki Gazebo'ya dokunulmaz
    - Mod eşlemesi: AUTO FOLLOW → `mode ext1`, Hold → `mode auto:loiter`; Follow Target → `COMMAND_LONG` baytları
      (komut 176, param 1 / 4 / 8, hedef sistem, CRC doğru); bu bağlantıdan hiç `HEARTBEAT` gitmez
    - Klavye: fiziksel tuş → yön (W + D çapraz, W + S sıfır), basılıyken ≥ 10 Hz, bırakınca hız 0, odak kaybında 0
    - Rota isteği metni `"<rota> <bölüm>"`
  - [x] 4.2 "Simi aç" penceresi ve terminal: Ubuntu'nun terminali (`gnome-terminal`, "PX4 SITL" başlığı; sınamada
    ayarlardaki sahte terminal komutu), içinde standart `make`; açılan PX4 ve Gazebo süreç bulucuyla izlenir;
    ▶ ❚❚ ▸\| `/world/<dünya>/control` (reuse: u1 `SimDurumu`)
  - [x] 4.3 "Simi kapat" (PX4'e SIGINT), yetim Gazebo koruması (spec gereksinim 5), "Gazebo penceresini aç"
  - [x] 4.4 Kalkış / İniş / Mod ▾ onay pencereleriyle (reuse: u1 `Px4Komutu`): `px4-commander` çalışan PX4'ün
    klasöründen, `--instance <n>`; mod listesi `AVAILABLE_MODES`'tan; QGC kapalıyken uyarı; "QGC'yi aç"
  - [ ] 4.5 (BEKLİYOR: K12 "arayüz MAVLink açmaz", Follow Target PX4 köprüsünden, H27) Sim bağlantısı (Follow Target): `14630+n`'e bağlan, `DO_SET_MODE 1 4 8` gönder, `COMMAND_ACK`'i 3 sn bekle
    (sonuç Olaylar'a ve onay alanına); bağlantı cevap vermezse "QGC'den seçin" (reuse: k2 `pilot.py`'nin komut biçimi).
    A4 kabul edildiyse m06'nın `.post` dosyası Autopilot'ta ayrı adım olarak (m06'nın `tasks.md`'si; bu dalda değil);
    ilk koşuda `mavlink status` ile kanalın ve portun açıldığı, `make` hedef listesindeki `.post` artığı denetlenir
  - [x] 4.6 Rota paneli (reuse: u1 `RotaIcerigi`): katalog `/model/insan/rotalar`'dan (Ö3) ya da ayarlardaki klasörden;
    bölüme tıkla, Baştan başlat, Durdur, ilerleme; insanın boyu bilgi olarak
  - [x] 4.7 Klavye paneli: `panel.md` "Klavyeyle yönetme" kuralları, `/model/insan/cmd_yon`, yürüme / koşu hızı ayarı
  - [x] 4.8 Yalnız 4.1'deki testleri çalıştır, sonra grup sonu doğrulaması; commit
    `2026-11-27-m20-genel-arayuz: Görev grubu 4 — open and close the sim, flight buttons, route, keyboard`

**Kabul Kriterleri:**
- 4.1'deki testler geçer. Onay pencereleri `planning/visuals/09-kalkis-onayi.jpg` gibi pxh> karşılığını söyler.
- Yalıtılmış simde (Claude): kalkış, iniş, Hold, AUTO FOLLOW (Kurt'un deney dalında), Follow Target (A4 varsa) kabul
  edilir; terminal kapanınca Gazebo 5 sn içinde kapanır; `sim_yon_paylas` ve zincir Follow Target komutundan etkilenmez.

**Kendin dene** (QGC'yi ana oturum açar; Ahmet'in simi kapalıyken başlar)
```
af_arayuz
```
▶'e bas: "Simi aç" penceresi. İnsanın boyunu 1,85 yap, "Aç": "PX4 SITL" başlıklı bir terminal açılır, içinde
`make px4_sitl gz_x500_kamera_35_duz_alan` çalışır, Gazebo penceresi gelir, Durum yeşile döner. Kalkış → onay: dron 9 m'ye
çıkar. Rota panelinde `takip_testi` → "duz"a tıkla: insan yürür. Klavye panelini aç, W'ye basılı tut: insan uzaklaşır;
bırak: durur. Mod ▾ → Follow Target (A4 yapıldıysa): QGC'de de "Follow Target" görünür. İniş. Son olarak "PX4 SITL"
penceresini × ile kapat: 5 sn içinde Gazebo da kapanır, Olaylar'da "Gazebo arkada kalmıştı: kapatıldı".

AUTO FOLLOW için aynı adımlar, "Simi aç"ta Autopilot klasörü olarak `~/Desktop/Projects/Autopilot-m15-deneme` seçilerek;
Mod ▾ → AUTO FOLLOW (onay "pxh> satırında `commander mode ext1` ile aynı" der).

### Bloklar (açık bloklar, K12; 28.11'de yeniden yazıldı)

#### Görev Grubu 5: Pipeline, blok ayrıntısı, preset'ler
**Bağımlılıklar:** Görev Grubu 2, 3; Vision m12'nin durum sürüm 2'si ve kataloğu (`deney/m12-acik-bloklar`, şema
`e1dc8a6`; kod gelene dek sahte durum paketleri ve sahte katalog dosyalarıyla, `tests/samples/`)

- [ ] 5.0 Bütün süreci pipeline'da göster, kutunun içini aç, preset'le değiştir (tasarım §7.2'nin 1–3. adımları, A5)
  - [x] 5.1 2–8 odaklı test yaz (kare eşleme ve kilit testleri 5.4b / GG7 ile)
    - Durum sürüm 2 çözücü: 6 slotun `status` / `hz` / `ms` / `input` / `output` / `settings` / `metrics`; slotu eksik
      paket → o kutu "zincir bildirmiyor"; sürüm 1 paketi → kutular genel alanlarla; 8 KB üstü atılır (GG2'nin kuralı)
    - Katalog okuyucu: Vision `config/bloklar/<slot>.yaml` + Autopilot `tez/sim/bloklar/`; bilinmeyen anahtar → Türkçe
      uyarı (kart yine gösterilir); kartı olmayan slot → "kart yok"
    - Pipeline modeli: 8 kutunun satırları (ad, seçenek, canlı özet, durum noktası, sahip rengi, metrikler satırı),
      oklar (akmıyorsa kesik), gerçek kipte SİM satırı ve Gecikme / gürültü gizli, metrikler "ground truth yok"
    - Senaryo: 1366 × 768'de pipeline + blok ayrıntısı açıkken taşma yok, kamera ≥ 480 px; sığmazsa 4 + 4
    - Senaryo: kutuya tıkla → blok ayrıntısı; kamera katmanında yalnız o bloğun çıktısı (İnsanı bul: kutular +
      confidence, ground truth kutusu mor kesik)
    - Kare eşleme: `t_kare`'si eşleşen kare seçilir (son ~1 sn, canlı boy: 02.12 nk); eşleşen yoksa en yakını ve "eşleşmedi" sayacı
    - Confidence kaydırıcısı: sürüklerken ≤ 5 istek/sn, bırakınca son değer; görünen değer cevaptaki ayar (sahte UDP
      sunucusuyla); 15 sn cevapsız → "zincir cevap vermiyor"
    - Kilit: gerçek kipte arm'lı ya da arm bilinmezken istek düğmeleri kapalı
  - [x] 5.2 Durum sürüm 2 çözücü (`VisionStatus` genişler; sürüm 1 alanları aynen) ve katalog okuyucu (yeni ayar: Vision
    klasörü; Autopilot klasörü zaten ayarda)
  - [x] 5.3 Pipeline paneli: üstte, varsayılan açık (eski "Bloklar" yer tutucusunun yerine); 8 kutu, oklar, SİM satırı,
    konum hattı, döngü çizgisi; zincir yokken gri ve "Preset seç → Başlat"
  - [x] 5.4 Blok ayrıntısı + kamera katmanı: önce İnsanı bul (A5): ne yapar, giren / çıkan (canlı), seçenekler, ayarlar
    (confidence eşiği canlı, `ayar` isteği), durum, kodun yeri ve sahibi, metrikler (◆, "nasıl hesaplandı ▸"); "modelin
    gördüğü kare"; kare eşleme ve "En yeni kare"
  - [x] 5.5 Öbür kartlar: Kamera, Hedefi seç, Pikselden yön (tek başına ↔ takım içinde), Gecikme / gürültü, PX4'e gönder
    (shadow / active, onaylı; 14540'ta tek gönderici); Takip modu ve Dron köprü yokken QGC yönlendirmesinin standart
    mesajlarıyla (mod, eğim, hız isteği, STATUSTEXT), iç durum "PX4 köprüsü gelince"
  - [x] 5.6 Preset'ler: liste, "ne değişir", Başlat / Durdur (`vision_zinciri <preset>`, `setsid`), Kaydet / Farklı kaydet /
    Geri al; Model yükle… / Kendi .py dosyam… (reuse: u1 `PortalFileChooser`, `ModelChecker`; `model` / `blok` istekleri)
  - [ ] 5.7 Yalnız 5.1'deki testleri çalıştır, sonra grup sonu doğrulaması; commit
    `2026-11-27-m20-genel-arayuz: Görev grubu 5 — pipeline, block details and presets`

**Kabul Kriterleri:**
- 5.1'deki testler geçer. Görünüş `planning/visuals/10-pipeline.jpg`, `11-insani-bul.jpg`, `14-preset.jpg` gibi.
- Zincirle (m12'nin sürüm 2'si gelince, yalıtılmış simde, Claude): canlı kutular, İnsanı bul kartı, confidence eşiği canlı,
  preset değişimi; pipeline açıkken pencere gecikmesi < 20 ms.

**Kendin dene** (sim açık; zincir sürüm 2'yle çalışınca)
```
af_arayuz
```
Görürsün: üstte 8 kutu. "Preset" → `coco_m10` → Başlat: altı Vision kutusu yeşil, oklarda "kare 30 FPS", "1 kutu". İnsanı
bul'a tıkla: solda kart, kamerada yeşil kutu ve mor kesik ground truth kutusu. Confidence eşiğini %40'a çek: "canlı" yazar.

#### Görev Grubu 5C: SİM satırı canlı (m06 Adım 51'in durum mesajı; 28.11, 5B'den önce yapıldı)
**Bağımlılıklar:** Görev Grubu 5; m06'nın `/auto_follow/sim_durum`'u (sk, Autopilot `deney/m06-sim-kutulari`
`f01675b9cd`, m06 gereksinim 13) ve SİM kartları (`tez/sim/bloklar/`)

- [x] 5C.0 SİM satırının beş kutusu ve konum hattı açık kutu olur (spec gereksinim 6 "SİM satırı ve konum hattı canlı")
  - [x] 5C.1 2–8 odaklı test yaz
    - Okuyucu: slot başına son mesaj; JSON olmayan, `slot`'suz ve 8 KB üstü mesaj atılır ve sayılır; 2 sn mesajsız
      slot "bilgi yok: `<betik>` çalışmıyor"; `status` → nokta (`off` "kapalı")
    - Çiplerin satırları sk'nin kaydettiği gerçek mesajlarla (`tests/samples/sim/`): Ground truth, Kayıt, Konum
      kaynağı; Dünya ve insan ile Rota sahneden; uyarılı kayıt sarı ve ilk uyarı
    - Giren → çıkan cümleleri; Kayıt'ın dosya listesi (✓ ad · MB / —), süre, RTF
    - Konum kaynağının paylaşılan ve ground truth konumu dronun eksenine (önünde / sağında [m])
    - gz: aynı konuya yayınlanan `StringMsg` okuyucuya gelir (kendi `GZ_PARTITION`'ında)
    - Senaryo: SİM satırı çipleri, Kayıt kartında dosyalar ve uyarı, Konum kaynağı kartı ve Üstten görünüm, mesaj
      kesilince "bilgi yok"; 1366 × 768'de taşma yok
  - [x] 5C.2 `SimBlocks` (okuyucu + çiplerin satırları, C++) ve gz aboneliği (`/auto_follow/sim_durum`)
  - [x] 5C.3 Pipeline'ın SİM satırı çip olur (nokta, ad, canlı özet; konum hattı → Follow Target); blok ayrıntısında
    SİM kutularının giren → çıkan, ayarlar, metrikler, durum; Kayıt'ta dosyalar ve uyarılar
  - [x] 5C.4 Üstten görünümde paylaşılan ↔ ground truth konumu; Ground truth kartı açıkken kamerada ground truth kutusu
  - [x] 5C.5 Testler, grup sonu doğrulaması; commit `2026-11-27-m20-genel-arayuz: Görev grubu 5C — the SİM row live`

**Kabul Kriterleri:**
- 5C.1'deki testler geçer; sahte mesajlarla ekran dışı resimler (Follow `Deneme/arayuz_kod/25_…`); pipeline + blok
  ayrıntısı açıkken pencere gecikmesi < 20 ms.

**Kendin dene** (sim açık, `sim_kutu_paylas`, `sim_konum_paylas` ve `sim_kayit` çalışırken; m06 Adım 51 asıl dala
alındıktan sonra)
```
af_arayuz
```
Görürsün: pipeline'ın altında SİM satırında yeşil noktalı çipler ("Ground truth: görünen %100 · 12,8 m", "Kayıt: 00:17 ·
13,6 MB"). Kayıt çipine tıkla: solda dosyalar ✓ ve MB'leri. `sim_kutu_paylas`'ı Ctrl+C ile durdur: çip 2 sn içinde gri
"kapalı".

#### Görev Grubu 5B: Takip modu kartı, kayıttan oynat, karşılaştır, yeni blok
**Bağımlılıklar:** Görev Grubu 5; m06'nın PX4 köprüsü (Takip modu kartı, Follow Target), k2'nin kayıt klasörü (GG6),
m12'nin oynatma istekleri (`oynat`, `dur`, `git`)

- [ ] 5B.0 Tasarım §7.2'nin 4–7. adımları
  - [ ] 5B.1 2–8 odaklı test yaz (köprünün JSON'u, oynatma zaman çizgisi, karşılaştırma sonucunun okunması, şablonun
    kopyalanması; ayrıntı bu grup başlarken)
    - Köprünün okuyucusu (28.11, m06 gereksinim 14): slot başına son mesaj, 1 sn mesajsız "köprü çalışmıyor", bozuk /
      8 KB üstü atılır; `series`'ten son 10 sn (sim saati geri giderse sıfırlanır) ve durum geçişlerinin sayısı
    - Dört adımın ve durumun Türkçe satırları (KABUL / RET nedeni, radyan → derece, sayaçlar), yol C'de "canlı akış yok"
    - Pipeline'ın 7. ve 8. kutusu köprünün mesajından; köprü yokken bugünkü gibi QGC yönlendirmesinden
    - Follow Target isteği: istek kanalına giden JSON, `accepted` / `rejected` cevabı, 5 sn cevapsız (sahte köprü)
    - Senaryo: sahte köprü mesajlarıyla Takip modu kartı (adımlar, durum makinesi, grafik, parametre değerleri,
      metrikler) ve Dron kartı; Mod ▾'de Follow Target köprü varken seçilebilir
    - 29.11: köprünün ve kartların testleri yazıldı (`test_px4_bridge`, `scenario_follow_card`); oynatma, karşılaştırma ve
      şablon testleri 5B.3–5B.5 ile
  - [x] 5B.2 Takip modu kartı (köprünün JSON'undan: dört adım, durum makinesi, son 10 sn grafik; ayarlar
    `parameters.json`'dan); Mod ▾'deki Follow Target köprü üstünden (H27)
    - 28.11: köprünün şeması m06 Adım 52a'da; ayrıntı spec gereksinim 7 "Takip modu kartı" (28.11 eki). Dron kartı ve
      Üstten görünümde modun tahmini de burada. `parameters.json`'un sınırları sonraya.
  - [ ] 5B.3 Kayıttan oynat → 29.11: Görev Grubu 6B
  - [ ] 5B.4 Karşılaştır → 29.11: Görev Grubu 6B
  - [ ] 5B.5 Yeni blok → 29.11: Görev Grubu 5D
  - [ ] 5B.6 Testler, grup sonu doğrulaması; commit
    `2026-11-27-m20-genel-arayuz: Görev grubu 5B — follow mode card, replay, compare, new block`

### Kayıt

#### Görev Grubu 6: Kayıt düğmesi ve Kayıtlar paneli
**Bağımlılıklar:** Görev Grubu 2 (k2'nin komutları asıl dalda: 29.11 var, `842159e805`); spec gereksinim 8 (29.11 eki)

- [x] 6.0 Denemeyi kaydet, incele, karşılaştır
  - [x] 6.1 2–8 odaklı test yaz (29.11, ar3: `test_records` + `scenario_records`)
    - Deneme listesi (repo içindeki küçük sahte klasörlerle, `tests/samples/denemeler/`): tam klasör, `ozet.json`'suz,
      bozuk `deneme.yaml` → "—" ve neden, çökmez; yeni üstte; `aktif` bağı ayrı satır değil, o satır "kayıt sürüyor";
      okuma pencere iş parçacığında değil
    - Karşılaştır yalnız 2–3 seçiliyken etkin; komut `karsilastir <klasör1> <klasör2>` (tam yollar); günlüğün
      `Yazıldı:` satırından çıktı klasörü; daha önceki karşılaştırmanın klasörü (53g adı ve eski ad) bulunur
    - Disk: sahte boyutlarla 20 GB eşiği (`denemeler/` + Gazebo kayıtları; sabit bağ bir kez)
    - Kayıt düğmesi: ad penceresi → `sim_kayit <ad>` (sahte komut, günlükte argümanlar); ikinci basış SIGINT; durum
      `denemeler/aktif` bağından
    - Özeti aç / Klasörü aç / Raporu aç / Yan yana / PlotJuggler: ekran dışında hiçbir program açılmaz, kurulan komut
      Olaylar'da doğru
  - [x] 6.2 Kayıt düğmesi: ad penceresi (varsayılan preset'in adı), `sim_kayit <ad>` (`setsid`), süre sim saatiyle, ikinci
    basış SIGINT; zincir çalışıyorsa `kayit` isteği (Ö1) ya da "zinciri yeniden başlat" uyarısı; gerçek kipte gizli
  - [x] 6.3 Kayıtlar paneli: liste ayrı iş parçacığında okunur, klasör değişince yenilenir; sütunlar spec gereksinim 8
  - [x] 6.4 Düğmeler: Özeti aç, Klasörü aç, Karşılaştır (geçen süre), Raporu aç, Yan yana videoyu aç, PlotJuggler'da aç
    (ayarlardaki AppImage, `-n -l plotjuggler_karsilastir.xml`) (reuse: k2'nin çıktı adları); açmak `xdg-open`
  - [x] 6.5 Disk uyarısı (5 dk'da bir, ayrı iş parçacığında); arayüz hiçbir şey silmez
  - [x] 6.6 Yalnız 6.1'deki testleri çalıştır, sonra grup sonu doğrulaması; commit
    `2026-11-27-m20-genel-arayuz: Görev grubu 6 — record button and records panel`

**Kabul Kriterleri:**
- 6.1'deki testler geçer. Yalıtılmış simde (Claude): iki deneme kaydedilir, Kayıtlar'da görünür, karşılaştırılır;
  rapor, yan yana video ve PlotJuggler düzeni açılır (PlotJuggler'ın penceresi Ahmet'le).

**Kendin dene** (sim açık, QGC'yi ana oturum açar)
```
af_arayuz
```
Kalkış. Kayıt → ad `deneme_a` → Rota: `takip_testi` "duz" → 30 sn sonra Kayıt'a yeniden bas. Kayıtlar panelinde
`deneme_a` görünür → "Özeti aç". Güven eşiğini değiştirip `deneme_b`'yi aynı biçimde kaydet. İkisini seç →
"Karşılaştır" → bitince "Raporu aç" ve "Yan yana videoyu aç": iki deneme yan yana.

#### Görev Grubu 6B: Kayıttan oynat ve Karşılaştır ekranı (29.11, ar3; 5B.3 ve 5B.4'ün yerine)
**Bağımlılıklar:** Görev Grubu 6; Vision m12'nin oynatma ve karşılaştırma istekleri (ko, `deney/m12-kayittan`
`285c3bb`; spec gereksinim 8b)

- [ ] 6B.0 Uçulmuş bir denemeyi zincirde yeniden oynat, iki seçeneği aynı karelerde karşılaştır
  - [x] 6B.1 2–8 odaklı test yaz (29.11: `test_replay`; 29.11 akşam: `test_pipeline` oynatma kutuları, `scenario_replay`)
    - Deneme dosyalarından zaman çizgisi: bölümler (`olaylar.txt`), mod değişimleri, kayıp aralıkları (görünen < 0,5),
      `t` → o anın satırı (uçuş modu, dron hızı, eğim, uzaklık), kare ↔ zaman
    - `kamera.mkv`'nin istenen karesi (sahte, küçük H.264 MKV `tests/samples/denemeler/`): sırayla ve atlayarak doğru kare
    - Oynatma istekleri: ▶ ❚❚ hız, zaman çizgisine tıklama → `seek t`, işarete tıklama → `seek kare_no` (sahte zincir)
    - Karşılaştırma: `compare` isteğinin JSON'u; durumdaki ilerleme (yüzde, kalan süre); bitince `metrikler.json`'dan tablo
      ve bölüm bölüm oranlar, `yon` `null` → "uygulanmaz"; `b_kacirdi_a_buldu.csv`'den kırmızı işaretler
    - Senaryo: sahte oynatma durumuyla pipeline (Kamera "kayıttan", PX4 kutuları gri), zaman çizgisi, karşılaştırma tablosu;
      1366 × 768'de taşma yok
  - [x] 6B.2 `ReplayVideo` (GStreamer, ayrı iş parçacığı) ve kamera panelinin "kayıttan" hâli
  - [x] 6B.3 `TrialTimeline` (dosyalar ayrı iş parçacığında) ve zaman çizgisi (▶ ❚❚ ▸| hız, bölümler, kayıplar, modlar,
    işaretler, "Oynatmayı bitir")
  - [x] 6B.4 Pipeline ve kartlar oynatmada (Kamera kayıttan, PX4'e gönder gönderilmez, Takip modu / Dron o uçuşun kaydı)
  - [x] 6B.5 Karşılaştır (kartta A ↔ B, kayıttan ve canlı, ilerleme, sonuç tablosu, bölümler) — "A | B" yan yana kare
    bekliyor (aşağıdaki notta)
  - [ ] 6B.6 Testler, grup sonu doğrulaması, kasmama (oynatma ve karşılaştırma sürerken); commit
    `2026-11-27-m20-genel-arayuz: Görev grubu 6B — replay and compare`

**Kabul Kriterleri:**
- 6B.1'deki testler geçer. ko'nun zinciriyle (Vision `deney/m12-kayittan`) gerçek bir denemede: oynat, duraklat, sar,
  kare kare; karşılaştırma ilerler ve tablo dolar; pencere gecikmesi < 20 ms.

#### Görev Grubu 5D: Yeni blok ve preset'i kaydetmek (29.11, ar3; 5B.5 ve 5.6'nın kalanı; y7'nin biçimi gelince)
- [x] 5D.0 Spec gereksinim 12 (y7'nin raporundan; 29.11 akşam, ar3; y7'nin gerçek zinciriyle uçtan uca: aşağıdaki not): Şablondan başla, Kendi .py dosyam (portal + sürükle-bırak, dosyanın
  kartı, `AYARLAR` kaydırıcı, sınama reddi kırmızı), preset "değişti" + Kaydet / Farklı kaydet / Geri al, "herkeste aynı"
  / "senin", "ne değişecek"; Model yükle'de sürükle-bırak ve Son kullanılanlar. Testler y7'nin örnekleriyle.

#### Görev Grubu 4B: Kurulum denetimi ve Rota (29.11, ar3; k6'nın biçimi gelince)
- [x] 4B.0 (29.11 akşam; "yayın" satırı bekliyor) Spec gereksinim 13 (k6'nın raporundan): Yardım → Kurulum denetimi (`--json`, yalnız çalıştırır), Rota kartı
  (satırlar, şu anki satır, kendi rota dosyası, rota denetiminin hataları), Kamera kartında "yayın" satırı. Testler
  k6'nın kaydedilmiş JSON'uyla.

#### Görev Grubu 9: Sağlık göstergeleri (29.11, ar3; sa'nın araştırması gelince; ÖNCELİKLİ)
- [ ] 9.0 Spec gereksinim 11: telemetri bağlantı kalitesi, Titreşim, EKF durumu
  - [x] 9.1 Testler: `test_health` (sa'nın `test_saglik_ref.py`'sinin durumları; Python başvuru uygulamasının ürettiği
    örnek dizilerde aynı yüzde / kayıp; çözücüde tanınmayan kimlikler, bozuk CRC, v1 RADIO_STATUS ayrı gönderen) ve bir
    senaryo (gösterge, Durum kalemleri, Sağlık sekmesi, veri yok / bayat)
  - [x] 9.2 `health.*`: `LinkQuality` (Mission Planner master), `QgcLoss`, titreşim / EKF / telsiz görünümleri,
    `IntervalTracker`, bayatlık
  - [x] 9.3 Çözücü: her tam çerçeve kimlik süzgecinden önce sayılır; VIBRATION, ESTIMATOR_STATUS, EXTENDED_SYS_STATE,
    RADIO_STATUS çözülür; soket tamponu 1 MB; `MavlinkSource.health` 5/sn
  - [x] 9.4 Üst şeritte gösterge + ayrıntı, Durum'da Bağlantı ve Sağlık; Uçuş'un alt yuvasında Sağlık sekmesi (üç kutu,
    yaş, "nasıl hesaplandı ▸")
  - [x] 9.5 Yalıtılmış simde sa'nın kayıplı aracıyla (%0 / %5 / %20 / %50) uçtan uca; resimler; kasmama; commit
    `2026-11-27-m20-genel-arayuz: Görev grubu 9 — health: link quality, vibration, EKF

#### Görev Grubu 10: ar3'ün bekleyenleri (29.11 gece, ar4; spec gereksinim 14)
**Bağımlılıklar:** Görev Grupları 1B, 4B, 5D, 6B, 9; m06 Adım 53q (rd, asıl dal); Vision `deney/m12-yeni-blok` `be3f09b`

- [x] 10.0 Kasmama düzeltmesi önce, sonra dört bekleyen
  - [x] 10.1 Ölçüm: geciken her ölçüm adımında o arada çalışan işlerin adı (`Metrics`, uygulamanın `notify`'ı);
    senaryoda değerleri JS'siz okuyan `sample` adımı; ana zamanlayıcılara ad. Test: kasıtlı 30 ms'lik bir olay adıyla
    bulunur; `sample` bir özelliği ve iç içe bir eşlemeyi okur
  - [x] 10.1b Program başlatırken donma (14a'): `Launcher` ve Gazebo penceresi programın tam yolunu çatallamadan önce
    bulur. Test: başka bir iş parçacığı `qgetenv("PATH")` döngüsündeyken 200 başlatma takılmadan biter (eski hâliyle
    ilk başlatmada takılır); commit
  - [x] 10.2 Nedeni ölç (Sağlık açık, gerçek SITL; görünüm değişimi derlemeden hemen sonra), düzelt (14a), iç içe A/B
    ile kanıtla (≥ 80 000 ölçüm, en kötü < 20 ms); commit
  - [x] 10.2b Görünüm değişimi (14a''): düzen dosyası ayrı iş parçacığında. Test: üç yazma bir dosya yazması, kapanışta
    yazılmamış olan da yazılır; görünüm değişimi A/B'si
  - [x] 10.3 Oynatmada Üstten görünüm ve Sayılar kayıttan (14b). Test: kaydın satırından sahne değerleri (ileri / sağ,
    uzaklık, yükseklik, eğim, hızlar, kutu); senaryo: oynatmada iki panel kaydın değerini, bitince canlıyı gösterir
  - [x] 10.4 Kamera kartında "yayın" satırı (14c). Test: canlı Kayıt mesajı (yayin ve 720p), deneme kartı, kartsız;
    "ölçülmüyor" yazıları, "%0" yok
  - [x] 10.5 Kamera panelinde "A | B" (14d). Test: canlı karşılaştırmanın `son`'uyla iki yarı, A / B kutuları ve yön
    noktaları; düğme; kasmama ölçümü
  - [x] 10.6 Dosya başına blok kartı okuyucusu (14e). Test: çalışan dosya okunduktan sonra başka dosya okunurken
    kaydırıcılar kalır
  - [x] 10.7 Uçtan uca (arka uçlar gerçek), resimler 77'den, grup sonu doğrulaması; commit'ler
    `2026-11-27-m20-genel-arayuz: Görev grubu 10 — <ne>`

**Kabul Kriterleri:**
- 10.1–10.6'daki testler ve bütün takım geçer; kasmama ölçümleri (Sağlık açık gerçek SITL, görünüm değişimi derlemeden
  sonra, oynatma, A | B) en kötü < 20 ms; sayılar ve koşullar aşağıdaki uygulama notunda.

#### Görev Grubu 11: İki bağımsız incelemenin bulguları (r4, r5) ve Vision zincirinin değişikliği (rg) (30.11, rh)
**Bağımlılıklar:** Görev Grubu 10 (`ba1b12d`); incelemeler `Deneme/inceleme_arayuz_3011/rapor_r4.md` (dron ve sim
tarafı) ve `rapor_r5.md` (görüntü, kayıt, dosya), ikisi de `71e433f`'i inceledi; Vision zincirinin r3 düzeltmesi (rg,
`deney/m12-r3-duzeltme` `ff7ba6e`, `inceleme_vision_2911/duzeltme_rapor.md` "Arayüze etkisi"). Dal
`deney/m20-r45-duzeltme` (worktree `Vision-m20-r45`); ar4'ün `ba1b12d`'den sonraki commit'leri bitince cherry-pick.
Her bulgu: önce test (ya da r5'in senaryo sürücüsüyle senaryo), testin eski kodda KALDIĞI gösterilir, sonra düzeltme.
r4'ün ve r5'in adları çakışıyor (ikisinde de "D1"): bu grupta `r4-D1`, `r5-D1` diye yazılır.

- [x] 11.0 Bulguları düzelt (öncelik sırası)
  - [x] 11.1 **r4 O1 + O2 (PX4'e giden komut):** `Px4Command` hiçbir isteği sessizce atmaz: istemci çalışırken gelen
    istek sıraya girer (pxh>'te olduğu gibi biri bitince öbürü; en çok 4, dolunca söylenir); her istek, sıraya girişi ve
    istemcinin sonucu ("bitti: Tamam" / "Hata (n): …" / "çalıştırılamadı") Olaylar'a (hata sarı); "Tamam" PX4'ün kabulü
    değildir (PX4 reddederse 0 döner): kabul ya da red Durum'daki mod / motorlardan ve Olaylar'daki "PX4: …"
    satırından. Onay penceresi sim duraklatılmışken "komut sim sürünce işlenir", komut beklerken "sıraya girer" der.
    O2 düzeltmeden önce yalıtılmış gerçek SITL'de doğrulanır (❚❚ → Kalkış → İniş → ▶), düzeltmeden sonra aynısı.
    Test: `test_px4_command` (sahte istemci: hata kodu ve çıktısı, uyuyan istemcide ikinci ve üçüncü istek sırayla,
    izinsiz sözcük, dolu sıra, istemci yok)
  - [x] 11.2 **r4 O3 (gerçek kipte Batarya ve Telsiz):** MAVLink bağlantısı yokken iki kalem gri, "son değer %64 · n sn
    önce"; Batarya'ya PX4'ün uyarı düzeyi (`BATTERY_STATUS.charge_state`: düşük sarı, kritik / acil / arızalı kırmızı;
    gelmezse arayüzün kendi eşikleri). Test: `test_mavlink` (BATTERY_STATUS), `scenario_real_mode` (sessizlikten sonra
    düzey gri)
  - [x] 11.3 **r5 A (eski karşılaştırma başka denemede):** karşılaştırmanın sonucu ve işaretleri bir denemeye aittir
    (`metrikler.json`'un `deneme`'si); başka deneme oynarken ya da seçiliyken gösterilmez ("bu sonuç <deneme>'nin"),
    yeni denemenin yüklenmesi eski işaretleri siler. Test: `test_replay` + `scenario_replay`
  - [x] 11.4 **r5 B1 (oynatmada mor kutu canlıdan):** oynatmada ground truth kutusu kaydın o anından (`sceneNow`); kutu
    çizilmiyorsa "mor kesik" yazısı da yok. Test: senaryo (`camera_truth_box` kaydın kutusunun yerinde)
  - [x] 11.5 **r5 B4 + B5 (kare eşlemede ground truth kutusu ve yön noktaları):** sahne kaynağı kutuyu damgasıyla son ~1 sn
    tutar; kare eşleme açıkken mor kutu gösterilen karenin damgasına en yakın kutu; Pikselden yön kartında da eşleme.
    Test: `test_view` (damgalı kutular, eşlenen damga → eski kutu)
  - [x] 11.6 **r5 G (confidence ve preset eski cevaptan):** kaydırıcı ve preset rozeti zincirin durum paketinden (her
    pakette taze); ayar kanalının son cevabı yalnız "deneniyor…" ve ret için, zincir durunca / yeniden başlayınca silinir.
    Test: senaryo (cevap 0,5 → yeni zincir 0,30 → kaydırıcı 0,30)
  - [x] 11.7 **r5 E (PlotJuggler'a yanlış ULog):** oynatmanın anını içeren ULog (`olaylar.txt`'nin kayıt başı /
    "PX4 kaydedicisi yeniden başlatıldı" zamanları sırayla `px4_kaydi`'ye). Test: `test_replay` (iki ULog'lu deneme)
  - [x] 11.8 **r5 C1 + C2 (Raporu aç başka çiftin raporu):** önceki karşılaştırma yalnız klasör adlarıyla (ve m06'nın
    uzun adlarda kısalttığı `…_<sha1[:10]>` adıyla) aranır, deneme adıyla aranmaz; bulunamayınca düğmeler dosyaların
    gerçekten varlığına bakar. Spec 8'in kuralı düzelir. Test: `test_records` (aynı adlı iki deneme + `deneme__deneme`;
    uzun adlar)
  - [x] 11.9 **rg'nin notları:** (1) durdurulan karşılaştırma `"durduruldu"`; (2) Kaydet'in retinde `degismis: true` →
    "dosya açtıktan sonra elle değişmiş (<zaman>): üstüne yazılsın mı?" → `{komut: save, ustune_yaz: true}`;
    (3) karşılaştırma tablosunda "Gönderilen karar" ve "Karar yaşı (ortanca)"; (4) canlı karşılaştırmada `b_skipped`
    ("B'nin atladığı kare"); (5) `oynatma.not` (denetle). Test: `test_replay`, `scenario_new_block`, senaryo
  - [x] 11.10 **Düşükler ve şüpheler:** r4-D1 (mod listesi unutulmuyor, `ext1`), D2 (50 / 100 karakterlik
    STATUSTEXT), D3 (iki otopilot), D4 (başarısız Simi aç'tan sonra "bizim sim"), D5 (Simi kapat'ın onay metni), D6
    (RTF 0,00), D7 (`notify`'da veri yarışı); r5 L, PR, P, K, KA, T, S, N, AY; r5-D1 (ar4 `1fc7ec4`'te: doğrula);
    şüpheler V, R, M, Y önce doğrulanır (kanıtlanırsa düzeltilir, kanıtlanmazsa gerekçesiyle "bulgu değil"). Her biri
    testiyle; yetişmeyenler gerekçesiyle "bekleyen"
  - [x] 11.11 ctest hepsi, `-Werror`; kasmama eski ↔ yeni (Sağlık açık, oynatma, görünüm değişimi; kilitle, her
    ölçümde `uptime`); r5'in kanıt senaryoları ve r4'ün kanıt programı yeni kodla (eski ↔ yeni); görsel değişikliklerin
    ekran dışı resimleri; commit'ler `2026-11-27-m20-genel-arayuz: Görev grubu 11 — <ne> (r4 O1)`
  - [x] 11.12 **Bloklar'ın ilk gösteriminin takılması (14a'''):** nedeni ölçülür (Qt'nin kare günlüğü, Mesa'nın shader
    dökümü), düzeltilir; test `scenario_first_show` (Bloklar'a ilk tıklamadan sonra hazırlanan shader yok). ar4'ün
    **ikinci** gösterimde ölçtüğü 26,3 ms ayrı bir konu: nedeni açık (uygulama notu 11.12)

**Kabul Kriterleri:**
- Her düzeltilen bulgunun testi eski kodda kalır, yeni kodda geçer; bütün takım geçer; kasmama ölçümlerinde en kötü
  < 20 ms (ya da kalanın nedeni); r4'ün PX4 komutu düzeltmeleri gerçek SITL'de görülür; r5'in "temiz bulunanlar"ı ve
  r4'ünkiler bozulmaz. Sayılar, sapmalar ve kalanlar aşağıdaki uygulama notunda ve
  `Deneme/inceleme_arayuz_3011/duzeltme_rapor.md`'de.

### Gerçek uçuş

#### Görev Grubu 7: Gerçek uçuş kipi ve kayıttan oynatmalı sınama
**Bağımlılıklar:** Görev Grupları 3, 5

- [ ] 7.0 Gerçek kipi kur ve oynatmayla sına
  - [ ] 7.1 2–8 odaklı test yaz
    - Gerçek kipte gizlenecek her öğe görünmez; sekmeler ve düzen bozulmaz
    - Batarya ve Telsiz kalemleri sahte `SYS_STATUS` / `RADIO_STATUS` ile; renkler PX4'ün uyarı düzeyinden
    - Kilit: arm'lı → kilitli; bilgi yok → kilitli; disarm → H19 bayrağına göre
    - Güvenlik: gerçek kipte arayüz hiçbir UDP paketi göndermez (sahte soket sayacı: H19 kapalıyken 5611 dahil 0)
    - Görüntü kaynağı yokken "Görüntü gelmiyor"; örnek kare gösterilmez
  - [ ] 7.2 Gerçek kip kaynakları: görüntü (ayardaki H.264 UDP portu), Vision durumu (ayardaki adres ve port), "(tahmin)"
    etiketleri
  - [ ] 7.3 Batarya ve Telsiz kalemleri
  - [ ] 7.4 Oynatma düzeni (`arayuz/sinama/`): bir deneme klasörünün `kamera.mkv`'sini GStreamer ile H.264/RTP yayınlayan,
    sahte MAVLink (arm, mod, batarya, telsiz) ve sahte durum JSON'u gönderen tek kısa betik; argümansız en yeni denemeyi
    kullanır
  - [ ] 7.5 Yalnız 7.1'deki testleri çalıştır, sonra grup sonu doğrulaması; commit
    `2026-11-27-m20-genel-arayuz: Görev grubu 7 — real flight mode and replay test`

**Kabul Kriterleri:**
- 7.1'deki testler geçer. Görünüş `planning/visuals/05-gercek-ucus.jpg` ve `06-gercek-bloklar-kilitli.jpg` gibi; kaynak
  yokken örnek kare yerine "Görüntü gelmiyor".
- Bench ve uçuş doğrulaması bu spec'te değil (m24, m25); sonuç belgesinde açıkça "yalnız oynatmayla sınandı" yazar.

**Kendin dene** (sim gerekmez)
```
cd ~/Desktop/Projects/Auto-Follow/Vision
arayuz/sinama/gercek_oynat.sh
```
İkinci terminalde:
```
af_arayuz
```
"Gerçek uçuş"a tıkla. Görürsün: kayıttaki video akıyor; Durum'da Batarya ve Telsiz; Rota, Klavye, ▶ ❚❚ ▸|, Kalkış yok;
sayılar "(tahmin)"; Bloklar turuncu kenarla kilitli ("Motorlar çalışıyor"). Betiği Ctrl+C ile durdur: "Görüntü gelmiyor".

### Doğrulama

#### Görev Grubu 8: Kasmama ölçümü, sağlamlık, uçtan uca doğrulama
**Bağımlılıklar:** Görev Grupları 1–7

- [ ] 8.0 Ölçütleri ölç ve m20'nin yol haritası doğrulamasını yap
  - [ ] 8.1 GG1–GG7'nin testlerini gözden geçir; en çok 10 ek test: `kill -9` sonrası yeniden açılışta durumun konulardan
    ve `/proc`'tan bulunması, 1366 × 768'de Bloklar açıkken kameranın en az 480 px kalması, sahte zincirle uçtan uca
    senaryo (durum → kutular → Sayılar → Durum), gölge → etkin → gölge
  - [ ] 8.2 Kasmama, ekran dışı (reuse: u1 `olc.sh`, `sahte_kamera`): boş / kamera / kamera + sürükleme / bütün paneller
    / zorla çizimsiz; pencere gecikmesi, kare işi, kamera → ekran
  - [ ] 8.3 Gerçek simle (yalıtılmış, kilitle): aynı bölümler + sim hızı iç içe A/B (arayüz yok / gz / H.264; zincirli ve
    zincirsiz), Gazebo'nun işlemci zamanı, her pencerede `uptime` (reuse: u1 `sim_olc_ab2.sh`, `gz_islemci.sh`)
  - [ ] 8.4 Tuş → hareket: tuş anından `cmd_yon`'a ve insanın konumundaki ilk değişime (sim saati), 20 basış
  - [ ] 8.5 `kill -9` kabul denemesi: sim, dron (havada, AUTO FOLLOW), zincir ve kayıt sürer; yeniden açılışta aynı durum
  - [ ] 8.6 Uçtan uca (m20'nin doğrulaması; H20): Kurt'un deney dalında zincir etkin, AUTO FOLLOW, `takip_testi`, kayıt;
    arayüzde görüntü, kutular, yön ve durum canlı; ekran dışı resimler
  - [ ] 8.7 `implementation/olcumler.md` (sayılar, koşullar, betiklerin sürümü) ve `implementation/sim-dogrulama.md`
    (Vision ve Autopilot commit'leri, sürümler, sınırlar: gerçek kip yalnız oynatmayla); kılavuza QGC yönlendirme adımı
    notu; Autopilot `panel.md`'ye "yerini m20 aldı" notu (m06 dalında, ana oturum)
  - [ ] 8.8 Yalnız bu spec'in testlerini çalıştır, sonra grup sonu doğrulaması; commit
    `2026-11-27-m20-genel-arayuz: Görev grubu 8 — measurements, robustness and end to end check`

**Kabul Kriterleri:**
- Bu spec'in testleri geçer (GG1–GG7'nin ~35 testi + en çok 10).
- "Ölçütler" tablosunun her satırı sayıyla `implementation/olcumler.md`'de; tutmayan ölçüt sınır olarak yazılır, çözüm
  uydurulmaz.
- Uçtan uca koşu tekrarlanabilir: komutlar ve commit'ler sonuç belgesinde.

**Kendin dene** (sim açık, QGC'yi ana oturum açar)
```
af_arayuz
```
Ctrl+D'ye bas: kameranın sol üstünde "Hız ölçümü". Sağ yuvanın kenarını birkaç saniye sürükle: "Pencere gecikmesi (en
kötü)" 20 ms'nin altında kalır (senin ekranındaki gerçek sayı). Sonra kalkış, Mod → AUTO FOLLOW, rota başlat ve
arayüzü zorla kapat:
```
pkill -9 af_arayuz
```
Görürsün: Gazebo'da dron insanı izlemeyi sürdürür. Arayüzü yeniden aç (`af_arayuz`): Durum, mod ve rota bölümü aynı.

## Uygulama sırası

1. Görev Grubu 1 (taşıma, iskelet, sürümler)
2. Görev Grubu 2 (veri, Durum)
3. Görev Grubu 3 (kamera, sayılar)
4. Görev Grubu 4 (sim denetimi)
5. Görev Grubu 5 (pipeline, blok ayrıntısı, preset'ler; zincirin sürüm 2'si gelmediyse sahte paketlerle), sonra 5C (SİM satırı), 5B
   (PX4 köprüsü ve kayıt klasörü gelince)
6. Görev Grubu 6 (kayıt)
7. Görev Grubu 7 (gerçek kip)
8. Görev Grubu 8 (ölçüm ve doğrulama)

## Uygulama notları

Hazırlık dalı `deney/m20-genel-arayuz` (Vision'ın yerel kopyası, worktree; push yok). Sapmalar ve kararlar burada.

### Bekleyen: "açık bloklar" tasarımı (27.11 19:39, koordinatör) — 28.11'de ONAYLANDI (K12), aşağıya bakın
Blokların tasarımı yeniden yazılıyor (Ahmet'in onayladığı "açık bloklar": her aşama arayüzde görünür, tıklanıp
değiştirilir). Onaylanana kadar bloklara bağlı işler yapılmaz; Bloklar paneli yerinde yalnız yer tutucu durur:
- GG5'in tamamı (süreç yuvaları, zincir, Model yükle, güven eşiği, gölge ↔ etkin, Tarifi kaydet).
- GG2 2.4 ve 2.6: durum JSON'u genel okunur (bilinmeyen alan saklanır, eksik alan "bilinmiyor"); "Hedef bilgisi"
  kalemi yalnız "durum geliyor mu, kare/sn, yaş" gösterir, blok/kip ayrıntısı yok.
- GG3 3.3: "Modelin gördüğü" yalnız genel kutu listesi (blok adı yok); 3.6'daki "Bloklar'dan başlat" yok.
- GG6: "yön kaynağı ve model" sütunu `deneme.yaml`'dan genel okunur.
- GG7 7.1: "Bloklar kilitli" bekliyor. GG8 8.1 (gölge → etkin, sahte zincirle uçtan uca) ve 8.6 bekliyor.
- u1'in `BlocksPanel`, `SettingLabel`, `ModelChecker`, `RecipeWriter`'ı ürün kodundan çıkarıldı (yer tutucu
  `qml/BlocksPlaceholder.qml`); düzen ve 1366 × 768 sınaması için Bloklar'ın yeri korunur.

### Görev Grubu 1
- 1.2 (sürümler, Autopilot `VERSIONS.md` PR'ı) bu hazırlıkta YAPILMADI: bu dal Autopilot'a ve çatıya yazmaz. Gereken
  satırlar `planning/karar.md` §7'de; asıl dala alınırken ana oturum yapar. Derlemede yeni paket yok: Qt 5.15.13,
  gz-transport13, gz-msgs10, GStreamer 1.24 sistemde kuruluydu (u1 ile aynı).
- 1.7: H18 (Vision CI'ye `arayuz` işi) cevaplanmadığı için CI'ye iş eklenmedi; testler yerelde `ctest` ile.
- 1.4: A3 (uygulama menüsü simgesi) K11'de kabul edildi; `derle.sh` `~/.local/share/applications/auto-follow-arayuz.desktop`
  ve simgeyi yazar. Yalnız sahte `HOME` ile denendi (gerçek HOME'a yazılmadı); ikinci koşu aynı üç dosyayı yeniler,
  `~/.local/bin/af_arayuz` bağ değil de dosyaysa dokunmaz. `desktop-file-validate` temiz (`Categories=Development;`).
- Senaryo adımlarının adları İngilizce (`wait`, `expect`, `click_item`, `shot`...); komut satırı seçenekleri ve ekran
  yazıları Türkçe (`--senaryo`, `--kip`, `--duzen`).
- u1'den taşırken bulunup düzeltilenler: görüntüsüz kamerada çizim iş parçacığı çökmesi (dokusuz düğüm), dizgi adlı
  sinyal, Ayarlar'da binding loop; QML uyarıları (binding loop, TypeError, ReferenceError) artık senaryoyu düşürür.
- Kasmama (ekran dışı, sahte kamera 30 kare/sn, u1 yöntemi): en kötü pencere gecikmesi 7,9 ms (kenar sürüklerken),
  ölçüt < 20 ms; sayılar Follow `Deneme/arayuz_kod/olcum/`.

### Görev Grubu 2
- Testler: `test_mavlink` (pymavlink'in yazdığı baytlar `tests/samples/mavlink/`, üreticisi
  `tests/samples/make_mavlink_samples.py`), `test_status` (durum JSON'u, Durum başlığı, 10 sn hız ortalaması),
  `test_processes` (sahte `/proc` ağacı, `setsid` başlatıcı), `test_gz_clock`; senaryolar `status_connected`,
  `status_no_qgc` (yeni senaryo adımı `send_udp`: bir dosyanın baytlarını sınama portuna yollar). Sınama verisinin klasörü
  `tests/samples/` (Vision'ın `.gitignore`'u `data/`'yı dışarıda tutuyor, kural 9).
- **Saat kuralı (2.3) bir hatayı düzeltti:** u1'den gelen kamera kaynağı `/world/<dünya>/clock`'a açılışta abone oluyordu.
  PX4 Gazebo'yu yalnız `gz topic -l`'de hiç `/world/*/clock` yokken açar ve abone tek başına konuyu listeye koyar
  (`test_gz_clock` bunu ayrı bir `GZ_PARTITION`'da gösterdi). Yani arayüz simden önce açıksa `make px4_sitl` Gazebo'yu
  açmazdı. Artık saate yalnız dünyanın istatistiği gelirken abone olunur, gelmeyince bırakılır.
- Mod adları: numara koda gömülü değil; dış modun adı `AVAILABLE_MODES`'tan, yoksa "Dış mod <n>". **Sınır:** PX4 v1.17
  `AVAILABLE_MODES`'u yalnız istenince gönderir (sürekli akan `AVAILABLE_MODES_MONITOR`); istek QGC'den gider ve
  yönlendirme cevabı arayüze de getirir. Arayüz QGC'den sonra açılırsa ad, QGC listeyi yeniden isteyene (yeniden bağlanma,
  mod kaydı) kadar "Dış mod 1" görünür. Simde GG4'ün sim bağlantısından (A4) istenebilir; açık soru.
- Süreç bulucu "düştü"yü "durdu"dan ayıramaz (başkasının başlattığı sürecin çıkış kodu görünmez); ikisi de "durdu".
  Arayüzün kendi başlattıklarında (GG4) günlükten ayrılabilir.
- "Hedef bilgisi" kalemi bloktan bağımsız: hangi gönderici çalışıyor (süreç bulucu), Vision durumu geliyor mu, paket/sn,
  yaş. PX4'e (14540) iki gönderici aynı anda çalışırsa kırmızı (zincir yalnız durumunda `kip: etkin` diyorsa sayılır).
- Durum satır düğmeleri: şimdilik "QGC'yi aç" (ayardaki dosya, `setsid`, günlük `~/auto_follow_kayitlar/arayuz/gunluk/`);
  ekran dışı çalıştırmada hiçbir program açılmaz. "Simi aç/kapat", "Gazebo'yu kapat" GG4'te; Disk kalemi GG6'da.
- Yalıtılmış simle kabul denemesi (Sim, PX4, Uçuş modu, Motorlar, Kamera gerçek değerler) GG3/GG4 ile birlikte tek sim
  oturumunda yapılır (rapor.md).

### Görev Grubu 3
- Testler: `test_view` (rozet 1,0 / 0,7 / 0,3 ve çıkış kenarı, kutuların panele ölçeklenmesi, "tahmin" 9 m / 35° / 0,86 m
  → 11,62 m ve burun 10° yukarıyken 25°, en yeni kare yuvası: 3 kareden yalnız sonuncusu, 2 atlanan),
  `test_gz_topics` (eski `test_gz_clock`; kamera konusu panel kapalıyken listeden çıkar), senaryolar `numbers_1/2`
  (görüntü yokken "Görüntü gelmiyor: <kaynak>", Düzenle seçimi ve sırası kip başına kaydedilir, Varsayılan düzene dön).
- Kamera: u1'de görüntü yokken de "ÖRNEK KARE" etiketi çıkıyordu (örnek kare verilmemişken bile): artık etiket yalnız
  örnek kare varken (ekran dışı sınama), yoksa karanlık alan ve "Görüntü gelmiyor: <kaynak>". Gerçek kipte Gazebo kamerası
  hiç dinlenmez; Pi'nin H.264 kaynağı GG7'de (o zamana dek "Görüntü gelmiyor: Pi'den H.264, UDP <port> (aktarım m24'te)").
- Kamera konusuna yalnız simde kamera paneli açıkken abone olunur (tam boy kare Gazebo'ya zaman yedirir).
- "Yardımcı çizgiler": u1'in üçte bir çizgileri yerine spec'teki gibi yerde 10/20/30 m uzaklık yayları (kameranın 35°
  eğimi ve açılarıyla izdüşüm) ve orta işareti.
- Rozet simde `sim_kutu_paylas`'ın `/model/insan/kutu`'sundan (Float_V `[u_min, v_min, u_max, v_max, görünen]`, kt'nin
  dalı); çalışmıyorsa rozet yok, yerine "sim_kutu_paylas çalışmıyor" (kayıp sayımı o sürede pozlardan kaba denetimle).
- Sayılar: `panel.md`'nin 12 göstergesi + seçmeli "Sim hızı"; "Hedef konumu hatası" yok (PX4'ün hedef tahmini arayüze
  gelmiyor; açık soru). Simde konumlardan ve kutudan; gerçekte "(tahmin)" (zincirin yönü + PX4'ün yatış/yunuslaması ve
  yüksekliği, düz zemin; `ViewGeometry::estimate`). Gerçekte insanın hızı bilinmiyor ("—"); dronun hızı
  `GLOBAL_POSITION_INT` vx/vy'den.
- Gerçek kipteki "tahmin" artık dronun tutumunu da hesaba katıyor (u1'de yalnız yükseklik ve yön vardı).

### GG2 ve GG3'ün yalıtılmış sim kabulü (28.11, Claude)
- Düzen: Autopilot ana klasörü yalnız okunarak (etc kopyası, model, dünya, eklenti), Gazebo `claude_ar` bölümünde
  penceresiz, PX4 örnek 10, yer istasyonu bağlantısı 24560'a; QGC yerine küçük bir betik (kalp atışı, mod listesini bir
  kez ister, her paketi QGC'nin yönlendirmesi gibi arayüzün portuna aktarır); `sim_kutu_paylas` kt'nin dalından yalnız
  çalıştırıldı. Betikler Follow `Deneme/arayuz_kod/betikler/` (sim.sh, qgc_yerine.py, sim_dene.sh).
- Sonuç: Sim (hız 1,00, 10 sn ortalaması 1,00), PX4 (örnek 10, klasör), Uçuş modu (Hold; mod listesi PX4'ten 26 mod),
  Motorlar (çalışıyor · 8,5 m), Kamera (29–30 kare/sn) gerçek değerler; gecikme 12 ms (sim saatiyle), atlanan kare 0;
  rozet KADRAJDA (13,2 m, 2° solda) → KISMEN %52 (üst) → KAYIP (üst), kayıp sayısı 1; kalkış ve iniş onay
  penceresinden `px4-commander --instance 10`. Kasmama (gerçek simle, kamera açık): en kötü pencere gecikmesi 2,5 ms
  (havada), 9,1 ms (kenar sürüklerken).
- **Bulunup düzeltilen:** Gazebo (ruby) kendi başlığını yeniden yazdığı için `/proc/<pid>/cmdline`'ı boşluklu tek bir
  dizgi; süreç bulucu onu tanımıyordu (simde "Gazebo sunucusu" bulunamadı). Böyle tek parçalı satır boşluktan bölünüyor;
  test eklendi. Üstten görünümde "kameranın yerde gördüğü alan" yazısı uzaktaki insanın yazısıyla çakışıyordu: yakın
  kenara alındı.

### Görev Grubu 4
- Testler: `test_sim_control` ("Simi aç" komutu: 1,72 → önek yok, 1,85 → `INSAN_BOYU=1.85` Türkçe yerelde de nokta, aralık
  dışı ve yanlış klasör Türkçe ret; yetim Gazebo: bizim simde 5 sn sonra SIGINT, 5 sn sonra SIGTERM, başkasınınkinde 10
  sn sonra yalnız uyarı, başka bölümdeki Gazebo hiç görünmez, sahte ağacın numaralarına sinyal gitmez; klavye: W, W + D
  çapraz, W + S sıfır, Shift koşu; mod sözcükleri; rota isteği metni), senaryolar `sim_controls` (▶ → "Simi aç", sahte
  terminal `true`, Mod menüsü PX4'ün listesinden, klavye basılı tutma ≥ 10 komut/sn, bırakma, odak kaybı) ve
  `sim_orphan`. Senaryo sürücüsüne `key_press` / `key_release`.
- **Sapma (K12, 28.11):** Ahmet'in onayladığı açık bloklar tasarımında "arayüz MAVLink açmaz; Follow Target isteği PX4
  köprüsünden" (H27 Hüseyin'e soruluyor). Bu yüzden 4.5'in sim bağlantısı (14630+n'e `COMMAND_LONG`) ve 4.1'in
  `COMMAND_LONG` bayt testi YAPILMADI; Mod menüsünde Follow Target "PX4 köprüsü gelince (H27); şimdilik QGC'nin mod
  listesinden" diye seçilemez durur.
- "Simi aç": `gnome-terminal --title "PX4 SITL" --working-directory <klasör> -- bash -c "<komut>"`, `setsid` ve günlükle.
  Terminal programı ayarda (`terminal`, komut satırında `--terminal`); ekran dışı çalıştırmada gerçek terminal hiç
  açılmaz. Arayüzün açtığı sim "bizim" sayılır (PX4 görünene dek de); sim tamamen kapanınca bu işaret düşer.
- Kalkış / İniş / Mod: `px4-commander` çalışan PX4'ün klasöründen ve örneğinden (süreç bulucu), yoksa ayardaki klasör ve
  `--px4-ornek`. AUTO FOLLOW yalnız PX4'ün mod listesinde seçilebilirse sunulur. QGC kapalıyken kalkış onayında uyarı ve
  "QGC'yi aç".
- Durum'un Sim satırında duruma göre tek düğme: "Simi aç", "Simi kapat" (onaylı, PX4'e SIGINT; 10 sn'de kapanmazsa not),
  "Gazebo'yu kapat" (onaylı; SIGINT, 5 sn sonra SIGTERM).
- Rota paneli: insanın boyu (`/model/insan/boy`, yoksa simi açarken seçilen); rota kataloğu konusu (Ö3) m06'da olmadığı
  için Autopilot klasöründeki `rotalar/` okunuyor.
- Klavye: tuşlar X11 tuş kodlarıyla (Türkçe Q / F'de aynı yer); `gz.msgs.CmdVel2D` (hız, dünyadaki yön), yön tuşlar
  değişince dronun o anki yönünden; basılıyken 10/sn, bırakınca ya da pencere / odak gidince hız 0; gerçek kipte kapanır.
- Yalıtılmış sim kabulü (28.11): kalkış, Mod → Hold ("Tamam"), AUTO FOLLOW bu derlemede yok (menüde seçilemez, doğru),
  W ile insan 1,6 m/sn yürüdü (3 sn'de 30 komut), bırakınca durdu, iniş, "Simi kapat" → PX4 kapandı, arayüzün açtığı
  sayılan simde Gazebo 6,9 sn sonra kendiliğinden kapatıldı. AUTO FOLLOW (Kurt'un deney dalı) ve "Simi aç"ın gerçek
  terminali denenmedi: ilki Kurt'un klasöründe ayrı derleme ister, ikincisi ekranda pencere açar ve asıl klasörde
  `make` çalıştırır (Ahmet'in "Kendin dene"si).

### Açık bloklar onaylandı (28.11, K12 ve K13)
- Spec'in gereksinim 6 ve 7'si (eski Bloklar paneli, Model yükle ve güven eşiği) tasarıma göre yeniden yazıldı: sabit
  sıralı 8 kutulu pipeline (varsayılan açık), blok ayrıntısı ve kamerada yalnız o bloğun çıktısı, preset'ler, karşılaştır
  (varsayılanı kayıttan), kayıttan oynat, yeni blok, Takip modu kartı; arayüz MAVLink açmaz, Follow Target PX4 köprüsünden
  (H27). Durum sürüm 2 ve kataloğun şeması m12 spec'inde (`deney/m12-acik-bloklar`, `e1dc8a6`). GG5 buna göre yeniden
  yazıldı, GG5B eklendi; tasarımın taslak resimleri `planning/visuals/10–16`.
- Bekletilenlerden artık yapılabilir olanlar GG5 / GG5B'ye girdi; GG7 7.1'in "Bloklar kilitli"si pipeline'ın kilidi olur,
  GG8 8.1'in "sahte zincirle uçtan uca" senaryosu sürüm 2 paketleriyle yazılır.
- Terimler (K13): spec ve ekran yazılarında pipeline, slot, preset, confidence, shadow / active mode, ground truth,
  metrikler, RTF, FPS; kod, dosya ve komut adları değişmedi.

### Görev Grubu 5 (1/2): pipeline ve İnsanı bul'un ayrıntısı (28.11)
- Testler: `test_pipeline` (sürüm 2 paketinden 8 kutunun satırları, sürüm 1 / zincirsiz / gerçek kip, oklar, katalog,
  ayar kanalının hız sınırı ve zaman aşımı), senaryolar `pipeline` ve `pipeline_small` (1366 × 768'de iki sıra, taşma yok,
  kamera ≥ 480 px). Sınama verisi: `tests/samples/vision/durum_v2.json` (m12 spec'inin örneğinden, 6 slot),
  `tests/samples/catalog/vision/` (şemaya uygun örnek kart + bilinmeyen anahtarlı bir kart).
- Pipeline üstte, varsayılan açık (eski Bloklar yer tutucusu kaldırıldı); kutuların satırları C++'ta (`Pipeline`),
  saniyede 5 kez yenilenir (durum akışı paneli yeniden kurmaz). Takip modu ve Dron kutuları köprü gelene dek QGC
  yönlendirmesinden (uçuş modu, eğim, yükseklik).
- Blok ayrıntısı her kutu için aynı kart (katalog varsa metinleri, yoksa yerleşik kısa metin + canlı değerler); İnsanı
  bul'da canlı confidence eşiği (ayar kanalı, ≤ 5 istek/sn, bırakınca son değer, görünen değer zincirin cevabı). Kamerada
  yalnız seçili bloğun çıktısı: İnsanı bul / Hedefi seç kutular + ground truth kutusu mor kesik (`/model/insan/kutu`),
  Pikselden yön girdi noktası.
- **Sapma:** katalog YAML'ı C++'ta okunamıyor (yaml-cpp kurulu değil, paket kurulmaz): sistemin `python3` + PyYAML'ı
  (`python3-yaml` 6.0.1, Autopilot `VERSIONS.md`'de kayıt için zaten sabit) ayrı süreçte JSON'a çeviriyor. m12'nin
  katalog dosyaları henüz yazılmadı (m12 GG8): kartlar şimdilik yerleşik metinle.
- Bekleyen (5.4b–5.6): kare eşleme (`t_kare`, son ~1 sn'nin canlı boy kareleri (02.12 nk)), "modelin gördüğü kare", "En yeni kare";
  shadow / active düğmesi; preset listesi ve Başlat / Durdur; Model yükle…; kilit senaryosu.
- Kasmama (pipeline açık, ekran dışı, makine yükü 5,4): en kötü pencere gecikmesi 13,9 ms (kenar sürüklerken), < 20 ms.
- Blok ayrıntısında her metrik ve ayar okunur adıyla (katalogda varsa oradan, yoksa arayüzdeki eşleme; bilinmeyen
  anahtar alt çizgisiz yazılır) ve "Giren → Çıkan" cümle olarak ("Giren: kamera karesi 4812 (renkli, 2304×1296) →
  Çıkan: 2 kutu (u0, v0, u1, v1, confidence)"). Küçük kare önizlemeleri (tasarım r2) 5.4b'de.
- **Alan adları (Ahmet, 28.11 ~03:08):** durum sürüm 2'de ve katalogda dört ad Türkçe: `yuvalar` (eski `slots`),
  `metrikler`, `gercek` (üstteki `{box, direction}` ve yuvadaki bool), `ayarlar`; öbürleri İngilizce. Arayüzün okuyucusu,
  pipeline modeli, kart, örnek paket ve örnek kart buna göre (m12 `deney/m12-presetler` `e75dbcc`, m06
  `Autopilot-birlesim` `c506f08797`). Kartlardaki `row` (pipeline / sim / konum) tanınıyor.
- Yerleşik kısa metinler kaldırıldı: kart yalnız katalogdan (vb'nin 6 + sy'nin 7 kartı hatasız okundu); kart yoksa bunu
  söyler. SİM satırındaki beş kutu (Dünya ve insan, Rota, Ground truth, Kayıt, Konum kaynağı) tıklanınca kendi kartını
  açar; Takip modunun kartında çalışan modun PX4 parametreleri (katalogdaki bir satırlık açıklamalarıyla).
- Preset'ler (5.6): Vision `config/tarifler/` + `~/auto_follow_kayitlar/tarifler/` (python3 + PyYAML ile); "Preset ▾"
  listesi (açıklama, shadow/active başlangıcı, çalışan işaretli), seçilince "ne değişir" (yuva, şimdi → sonra, takas türü;
  yalnız ayar taşıyan bölümler — bozucu, gonderici — seçenek değiştirmez), Başlat / "Zinciri bununla yeniden başlat"
  (AUTO FOLLOW'da active iken onaylı), Durdur (SIGINT). Komut ayarda (`chainCommand`, varsayılan `vision_zinciri`); ekran
  dışı çalıştırmada gerçek zincir hiç başlamaz. Kaydet / Farklı kaydet / Geri al BEKLİYOR.
- PX4'e gönder kartında Shadow mode / Active mode (`kip` isteği); active onaylı; 14540'ta başka gönderici varsa önce onu
  durdurmayı önerir. İnsanı bul kartında "Model yükle…" (portal; ön denetim: uzantı ve ilk baytlar, `.hef` simde ret;
  `model` isteği). Sürükle-bırak, Son kullanılanlar ve "sınıf belirsiz"de sınıf seçimi BEKLİYOR.
- Kare eşleme ve "En yeni kare" (5.4b, `9adadc6`); İnsanı bul kartında iki küçük önizleme (tasarım r2): "Giren: bu kare"
  ve "Modelin gördüğü" (model kartının giriş boyu, ölçeği ve gri kenarıyla; kutular modelin koordinatlarında). Kare,
  arayüzün görüntü sağlayıcısından (`image://kamera`), saniyede iki kez.

### Görev Grubu 5C: SİM satırı canlı (28.11, ar2)
- Okuyucu `SimBlocks` (`src/sim_blocks.*`): `/auto_follow/sim_durum`'a bir kez abone olur (gz-transport geri çağırması
  yalnız metni kuyruğa koyar, pencere iş parçacığı saniyede 5 kez çözer); slot başına son mesaj ve geliş anı; JSON
  olmayan, `slot`'suz, 8 KB üstü atılır ve sayılır. 2 sn mesajsız slot "bilgi yok: `<betik>` çalışmıyor"; `off` "kapalı:
  <neden>", `no_data` "veri yok: <neden>". Dünya ve insan ile Rota'nın satırı sahneden (`SceneSource`).
- Pipeline'ın SİM satırı çip oldu (nokta, kısa ad, canlı özet; Ground truth mor kenar ve ◆; konum hattı Follow Target
  değilken soluk; Follow Target çipi Takip modu kartını açar). 1366 × 768'de çipler eşit pay alır, yazı kısalır,
  "↺ dron dönünce…" yazısı iki sıralı pipeline'da gizlenir; üstüne gelince tam metin, metrikler, neden ve komut.
- Blok ayrıntısı SİM kutularında: giren → çıkan (`SimBlocks::flowText`), ayarlar (kartın adı, birimi, sınırları, takas
  türü; "ne? ▸" kartın açıklamasını açar), metrikler (birimi `pay` olan % olarak; "◆ ground truth'a göre" başlığı yalnız
  ◆'lı metrik varsa), durum; Kayıt'ta dosyalar (✓ ad · MB / — yok), süre (sim ve duvar), RTF, klasör, uyarılar (sarı).
- Katalog okuyucu YAML'daki ayar ve metrik sırasını `__order__` ile taşır (Qt'nin JSON nesnesi anahtarları sıralıyor);
  kartta ayar ve metrikler dosyadaki sırayla (Vision kartlarında da).
- Üstten görünüm: `sim_konum_paylas` çalışırken paylaşılan konum (turuncu) ve aynı mesajın ground truth konumu (mor
  halka), arada kesik çizgi ve "paylaşılan konum ↔ ◆ ground truth 2,6 m" (dar panelde kısa yazı, 320 px'ten alçakta
  yalnız işaret). Dronun dünya konumu için `SceneSource`'a `droneX`, `droneY`. Ground truth kartı açıkken kamerada
  ground truth kutusu.
- Senaryo sürücüsüne `sim_status` adımı (kaydedilmiş mesaj satırlarını Gazebo'nun vereceği gibi okuyucuya verir).
- Testler: `test_sim_blocks` (7 işlev: okuyucu, 2 sn kuralı, çipler sk'nin kosu2 kaydından, kapalı / veri yok / uyarı,
  giren → çıkan ve dosyalar, dronun ekseni, gz üstünden gelen mesaj), `scenario_sim_blocks` (çipler, Kayıt / Konum
  kaynağı / Ground truth kartları, uyarı, "kapalı", 2 sn sonra "bilgi yok", gerçek kipte SİM satırı yok);
  `scenario_pipeline_small` SİM mesajlarıyla 1366 × 768'de taşma yok. Örnekler `tests/samples/sim/` (sk'nin kaydından 3
  dosya + uyarılı kayıt), SİM kartları `tests/samples/catalog/autopilot/` (m06 `f01675b9cd`'den kopya). 39 ctest geçti.
- Resimler (Follow `Deneme/arayuz_kod/25–29_gg5c_*.jpg`) sahte gz sahnesiyle (`betikler/sahte_sim_sahnesi.py`: konumlar,
  kutu, rota, üç SİM mesajı; kendi bölümünde). Kasmama (pipeline + SİM kartı açık, kamera 30 FPS, sahne ve SİM mesajları
  akarken; yük ort. ~2,3–2,9): en kötü pencere gecikmesi 9,4 ms (kenar sürüklerken), kartlar açıkken 2,2–7,3 ms.
- Simle deneme yapılmadı: m06 Adım 51 yalıtılmış simde zaten denendi (sk); arayüz aynı biçimi kaydedilmiş gerçek
  mesajlarla ve gz üstünden okuyor.


### Görev Grubu 5B, ilk kısım: Takip modu ve Dron kartları (28–29.11, ar2)
- Okuyucu `Px4Bridge` (`src/px4_bridge.*`): köprünün mesajı (UDP 5613, m06 gereksinim 14, Adım 52a); slot başına son
  mesaj, 1 sn mesajsız "köprü çalışmıyor"; JSON olmayan, slot'suz, 8 KB üstü atılır ve sayılır. `output.series`'in her
  örneği son 10 sn için tutulur (PX4'ün saati geri giderse sıfırlanır), durum makinesinin her geçişi sayılır. Kurt'un
  dört adımı Türkçe satırlara çevrilir (alan adları onun yazdığı gibi; radyan → derece). Pencere iş parçacığında
  okunur; `changed` saniyede en çok 5.
- Pipeline'ın 7. ve 8. kutusu köprü varken ondan; yol C sarı; köprü yokken simde "canlı akış yok: PX4 köprüsü
  çalışmıyor", gerçek uçuşta "iç durum: uçuştan sonra ULog'dan" (uçuş modu ve eğim QGC yönlendirmesinden).
- Takip modu kartı: kaynak satırı, Mod satırı, dört adım kutusu, durum makinesi ve geçiş sayıları, son 10 sn grafiği
  (hız isteği turuncu, eğim beyaz, KAYIP_BEKLE / HOLD bant), PX4 parametrelerinin değerleri (kataloğun sırasıyla;
  `__order__.params`), metrikler (`%` birimi zaten yüzde). Dron kartı: istenen ↔ ölçülen hız ve farkı, eğim, açısal hız,
  MPC_* değerleri, aynı grafik. Üstten görünüm: modun tahmini turuncu çarpı ↔ ground truth, hız isteği oku (2 sn'lik
  uçuş uzunluğu); yerel eksen varsayımı ekranda yazılı.
- Follow Target: Mod ▾ ve kart köprünün istek kanalına (UDP 5612) yollar; cevap Olaylar'a ve onay penceresine; 5 sn
  cevapsız "köprü cevap vermiyor"; köprü mesaj yollamıyorken seçilemez. Ayarlar `bridgePort`, `bridgeRequestAddress`;
  seçenekler `--kopru-port`, `--kopru-istek`.
- Kartın listeleri saniyede 5 kez baştan kurulmaz: anahtar listeleri metinleri değişince, değer listeleri sayı üstünden
  Repeater (aynı koşuda A/B, yük ~7: Takip modu kartı en kötü 16–21 → 9–16 ms, işlemci %77–85 → %51–58; Kayıt kartıyla
  aynı). Bütün kartlara (Kayıt'ın dosyaları dahil) yarar.
- Testler: `test_px4_bridge` (6 işlev), `scenario_follow_card`; sahte mesajlar `tests/samples/kopru/`
  (`make_bridge_samples.py`), Takip modu ve Dron kartları `tests/samples/catalog/autopilot/` (m06'nın kataloğundan
  kopya). 42 ctest geçti; `ruff check .`, `ruff format --check .` temiz.
- Resimler (Follow `Deneme/arayuz_kod/30–36_gg5b_*.jpg`) sahte gz sahnesi ve sahte köprüyle (`betikler/
  sahte_sim_sahnesi.py --kopru`); Ahmet'in denemesi için `betikler/kartlari_dene.sh` (kendi bölümü, test portları).
- Uçan moda göre (29.11, gerçek simde görülen): AUTO FOLLOW'da (ya da takip modu yokken) Kurt'un dört adımı; Follow
  Target'ta PX4'ün kendi konuları (`follow_target_estimator`, `follow_target_status`; köprü yollamıyorsa "akışta yok")
  ve "Giren: insanın paylaşılan konumu"; Hold'da bir satır. Üstten görünüm uçan modun tahminini çizer (Follow Target'ta
  tahmincinin `pos_est`'i); 7. kutu "Follow Target (PX4) · konum tahmini geçerli | eski | geçersiz | yok".
- Kapanışta çökme (29.11, gerçek simle bulundu: "double free or corruption"): gz-transport işleyicileri kilit dışında
  çağırdığı için abonelik kalktıktan sonra da geri çağırma çalışabiliyor (valgrind: `SceneSource::posesArrived` silinmiş
  nesneyi okuyor). `src/gz_guard.h`: her gz geri çağırması `shared_ptr`'li bir kapıdan; yok edici önce kapıyı kapatır
  (`SimBlocks`, `SimStatus`, `SceneSource`, `CameraSource`). Stres testleri `test_sim_blocks` ve `test_gz_topics`'te
  (eskisiyle 3/3 çöktü, kapıyla 8/8 + 8/8; valgrind 79 → 0 geçersiz okuma).
- Gerçek simle deneme (yalıtılmış, `claude_ar2`, PX4 örneği 19; Follow `Deneme/arayuz_kod/betikler/gercek_sim_ar2.sh`,
  QGC yerine `gcs_ileten.py`): Kurt'un AUTO FOLLOW'u ve kb'nin köprüsüyle kart, Dron kartı ve karttan Follow Target
  (PX4 kabul etti); resimler 37–40. Follow Target'ın konuları köprüde gelmiyor (PX4 `add_optional_topic`; m06'ya bilgi).
- Kasmama (kilit altında, başka sim yokken, yük 4–6): Takip modu kartı + grafik en kötü 7,3 ms; kenar sürüklerken
  11–19 ms. Yük 8+ iken kenar sürüklemede her kartta tek tük 20 ms aşımı (kartla ilgisiz).

**Kendin dene** (köprü Ahmet'in Autopilot'una alınmadan, sahte mesajlarla; sim gerekmez): `kartlari_dene.sh` (çalışma arşivi: `arayuz_kod`)
Görürsün: 7. kutu "TAKİP · 12,6 m · hız isteği 1,4 m/sn"; kutuya tıkla: dört adım, durum makinesi, son 10 sn grafiği;
"Follow Target (PX4)" → onay → Olaylar'da "PX4 kabul etti".

### Görev Grubu 6: Kayıt düğmesi ve Kayıtlar paneli (29.11, ar3)

- `src/records.*` (`Records`): liste, karşılaştırmalar, `aktif` bağı ve disk tek bir işçi iş parçacığında (`std::thread`;
  bir okuma sürerken gelen istek arkasından bir kez); `deneme.yaml` sistemin `python3 -I` + PyYAML'ıyla tek süreçte
  (bütün kartlar bir çağrıda), `ozet.json` Qt'nin JSON'uyla. Klasör izleyici (`QFileSystemWatcher`, 0,5 sn yatıştırma)
  yeni klasörü ve `aktif` bağını kendiliğinden görür. Disk 5 dk'da bir; sabit bağ bir kez (`st_dev:st_ino`).
- Panelin başlattığı programlar (`sim_kayit`, `ozet`, `karsilastir`) `Launcher`'la (`setsid`, ayrık) başlar; `Records`
  pid'i 0,5 sn'de bir yoklar (ayrık süreç çocuğumuz değil: zombi olmaz), bitince günlüğün son 64 KB'ından sonuç
  (`karsilastir`: `Yazıldı:` satırı; `HATA` / `Traceback` başarısız).
- Kayıt düğmesi: kayıt `sim_kayit` süreci (süreç bulucu), `aktif` bağı ya da arayüzün başlattığı program sürerken
  "sürüyor"; şeritteki saat SİM satırının Kayıt mesajının `duration_s`'i. Durdurmak önce süreç bulucunun `sim_kayit`'ine,
  bulunamazsa arayüzün başlattığına SIGINT.
- Ayarlara (yalnız ini ve komut satırı): `recordCommand`, `summaryCommand`, `compareCommand`, `recordsDir`; komut
  satırında `--kayit-klasoru`, `--gazebo-kayitlari`, `--disk-siniri`, `--kayit-komutu`, `--ozet-komutu`,
  `--karsilastir-komutu`. Senaryolar artık hep `samples/kayitlar`'ı okur (kullanıcının kayıtları hiç okunmaz) ve
  sahte komutları (`samples/bin/sahte_*`) kullanır.
- Seçim dosya yöneticisindeki gibi: tık bir satırı seçer, Ctrl+tık ya da kutu bir satır ekler.
- Testler: `test_records` (7 işlev: liste ve sütunlar, işçi iş parçacığı, `aktif` ve yeni klasör, disk ve sabit bağ,
  önceki karşılaştırma, başlatılan programın izlenmesi + sahte `sim_kayit`'e Ctrl+C, ad temizleme), `scenario_records`
  (Özeti aç, özetsizde önce `ozet`, Klasörü aç, Raporu aç, PlotJuggler'ın komutu, Karşılaştır → bitti → çıktı
  klasörü, Kayıt → ad → `sim_kayit deneme_a` → ■ → Ctrl+C → bitti, gerçek kipte Kayıt yok). 45/45 test.

### Görev Grubu 6B (1/2): kayıttan oynatmanın arka ucu (29.11, ar3)

- `src/replay_video.*` (`ReplayVideo`): denemenin `kamera.mkv`'si arayüzde çözülür (GStreamer; önce ayrıştırıcının
  caps'inden boy ve FPS, sonra `decodebin ! videoscale ! yarım boy (1280 px üstü) ! videoconvert ! RGBA ! appsink`,
  `max-buffers 2`, düşürmeden). İşçi iş parçacığı istenen kareyi çeker: sonraki 45 kareye kadar sırayla, ötesi ve
  geri doğru (`FLUSH | ACCURATE`, kare süresinin içine 2 ms); karenin numarası PTS × FPS'ten. Pencere iş parçacığı
  yalnız istenen numarayı yazar. Gerçek denemenin videosu (2304 × 1296, 4:4:4, 3 662 kare) bu bilgisayarda yarım boya
  ~60 kare/sn çözüldü (`gst-launch`, ~2,4 çekirdek, yük altında).
- `CameraSource`: oynatma kipi (`setReplay`, `showReplayFrame`): canlı kameranın kareleri gösterilmez, panel
  "kayıttan: <deneme>"; duraklatılmışken de "canlı" (aynı kare kalır); boy videonun kendi boyu.
- `src/trial_timeline.*` (`TrialTimeline`): `olaylar.txt` (bölümler, modlar), `gercek_degerler.csv` (görünen pay →
  kayıplar ≥ 0,3 sn, hız, eğim, uzaklık), `kamera_kareler.csv` (kare ↔ sim zamanı) işçi iş parçacığında; bir anın
  değerleri (`valuesAt`), kare ↔ zaman. Karşılaştırmanın klasöründen `metrikler.json` (tablo, bölüm bölüm, `null` yön
  sayıları `null` kalır + neden) ve `b_kacirdi_a_buldu.csv` (işaretler, önceki / sonraki).
- Sınama verisi: 48 karelik 64 × 36 H.264 4:4:4 MKV (2,7 KB; n. karenin parlaklığı 20 + 4n, çözülen karenin numarası
  resimden okunur), ko'nun gerçek `metrikler.json`'u. `test_replay` (4 işlev). Arayüz kısmı (zaman çizgisi, kartlar,
  Karşılaştır ekranı) 29.11 01:53'te Ahmet'in "sekmeli düzen" isteği yüzünden bekliyor (yerleşim iki kez yapılmasın).

### Görev Grubu 6B (2/2): zaman çizgisi, oynatmada kutular ve kartlar, Karşılaştır (29.11 akşam, ar3)

- Yerleşim Ahmet'in seçtiği sekme düzenine (K14, Seçenek A) uyacak biçimde: zaman çizgisi **kamera panelinin içinde**,
  görüntünün altında (`ReplayBar.qml`; kamera Uçuş görünümünde), Karşılaştır **blok kartında** (`CompareBox.qml`; kart
  Bloklar görünümünde). İkisi de panele bağlı, görünüme değil: A yerleşimi gelince yerleri değişmez.
- `main.qml`: oynatma durumdaki `oynatma` alanından; klasör değişince `TrialTimeline.load`, `ReplayVideo.open`
  (`deneme.yaml`'ın `kayitlar.video.dosya`'sı, yoksa `kamera.mkv`), `CameraSource.setReplay`; `kare_no` değişince
  `ReplayVideo.show`. Oynatma bitince (durum gelmez) kamera canlıya döner. İstekler (`play`, `pause`, `speed`, `seek t`,
  `seek kare_no`) `askChain` ile: Olaylar'a "İstek: …", zincirin cevabı "Zincir (…): …". Oynatmada köprünün canlı
  `takip_modu` / `dron`'u kullanılmaz (aynı anda sim açık olabilir); rozet kaydın görünen payından (`badgeOfShare`).
- `Pipeline::replayBoxes` / `replayArrows`: Kamera "kayıttan: kamera.mkv · kare n / toplam" (+ oynuyor/duraklatıldı,
  gerçek zaman/kare kare, atlanan), zincirin kutuları üstte mavi çizgi ("yeniden işliyor"), PX4'e gönder gri
  "gönderilmez (kayıttan oynatma)", Takip modu / Dron gri "o uçuşun kaydı" (mod `olaylar.txt`'den; hız, eğim, uzaklık,
  görünen pay `gercek_degerler.csv`'nin o anki satırından). Kart: "O UÇUŞUN KAYDI" + "PlotJuggler'da aç" (ULog, `-d`);
  mod düğmeleri oynatmada gizli.
- Zaman çizgisi: ▶ / ❚❚ (bittiyse baştan), ▸| (bir kare), Gerçek zaman | Kare kare, bölümler, kayıplar (turuncu),
  modlar (mavi), karşılaştırma işaretleri (kırmızı; tıklayınca o kare), "◀ önceki fark / sonraki fark ▶", tıklama /
  sürükleme bırakılınca `seek t`, "Oynatmayı bitir" (SIGINT).
- Karşılaştır: A = çalışan seçenek, B = kataloğun öbür seçenekleri + zincirin kendi türleri (ko'nun listesi); "Kayıttan
  karşılaştır" (oynayan deneme, yoksa Kayıtlar'da tek seçili deneme: `"deneme"`), "Canlı karşılaştır" (yalnız Hedefi seç,
  Pikselden yön, Gecikme / gürültü), Durdur; ilerleme çubuğu (yüzde, kalan süre, evre); bitince `metrikler.json`'dan
  tablo (A, B, B − A; daha iyi yeşil, kötü turuncu; `null` → "uygulanmaz" + neden), bölüm bölüm çubuklar, "B'nin kaçırıp
  A'nın bulduğu kare" (zaman çizgisinde kırmızı). Yeni karşılaştırma sürerken eski sonuç "Önceki sonuç" başlığıyla kalır.
- Sınama altyapısı: senaryoların `send_udp`'sine `"replace"` (örnek durumdaki `@KAYIT@` → sınama klasörü) ve
  `--ayar-adresi` seçeneği; senaryolar artık ayar kanalını gerçek 5611'e değil 386xx'e gönderir (önceden `model` / `kip`
  istekleri 5611'e gidiyordu; açık bir zincir onları alabilirdi).
- Üst şeridin ❚❚ düğmesi "…" diye kesiliyordu (yedek yazı tipinin geniş glifi, 10 px kenar): kenar 4 px.
- **Uçtan uca (29.11 20:14, ko'nun zinciri):** Vision `deney/m12-kayittan` `a08c1dc`'nin SP'deki kopyası (profil test
  portlarına çevrildi, sahte HOME), bi'nin gerçek denemesi (3 662 kare, 2304 × 1296; dosyalar kalıcı kopyadan bağla).
  Arayüz ekran dışında (`betikler/e2e_oynatma.sh`, senaryo `sim_senaryolari_ar3/e2e_oynatma.json`): ilk karede
  duraklatılmış açıldı; gerçek zaman ▶ 15 sn: kare 445, gösterilen 445, atlanan 0; ❚❚; `seek t = 110` → kare 1309
  (ko'nun ölçtüğüyle aynı); ▸| → 1310; Pikselden yön karşılaştırması (sim_gercek_yon ↔ ortatepe_m10) ~40 sn'de bitti,
  tablo doldu (işaret 0: iki seçenek de aynı kutuyu kullanır). Pencere gecikmesi en kötü: oynatma 8,2 ms, sarma ve kare
  kare 9,8 ms, karşılaştırma sürerken 18,7 ms (yük 4–10); resimler 54–58, ölçüm `olcum/olcum_gg6b_oynatma.json`.
  Bulunan ve düzeltilen: ground truth preset'inde zincir `guven: null` söylüyor (kart uyarı veriyordu); oynatmada
  Takip modu kartının canlı bölümleri (Kurt'un adımları, durum makinesi, grafik) gizli.
- **Bekleyen:** kamera panelinde "A | B" (aynı kare iki seçeneğin kutularıyla yan yana, `kareler.csv`'den); canlı
  karşılaştırmanın son karesi düz metin (JSON) gösteriliyor, biçimli gösterim ko'nun canlı çıktısı gerçek koşuda görülünce;
  Üstten görünüm oynatmada kayıttaki konumları çizmiyor (Gazebo'yu dinler; kayıtta `gercek_degerler.csv` var).

### Görev Grubu 1B: görünümler — sekme düzeni A (29.11 akşam, ar3; K14)

- `main.qml`: `view` (açılışta hep `ucus`), `viewPanels` (Uçuş: kamera, Üstten, Sayılar, Rota, Olaylar, Klavye; Bloklar:
  pipeline, blok ayrıntısı, kamera; Kayıtlar: Kayıtlar; Kurulum: panel yok, `SetupPage`), `isShown` görünüme bakar,
  `setPanelOpen` başka görünümün panelini açarken o görünüme geçer (`openBlock`, SİM çipleri, oynatma → Uçuş, Ayarlar →
  Kurulum). Düzen anahtarı `layout/<kip>/<görünüm>/…`; Sayılar'ın seçimi ve ölçüm katmanı kip başına (`layout/<kip>/…`).
  "Varsayılan düzene dön" `resetLayout("<kip>/<görünüm>")`: yalnız o görünüm (Uçuş'ta Sayılar'ın dört göstergesi de).
  Eski görünümsüz anahtarlar okunmaz (Ahmet'in düzeni bir kez varsayılana döner). Kısayollar Ctrl+1…4, Ctrl+Tab,
  Ctrl+Shift+Tab, Ctrl+, (Kurulum).
- `SideBar.qml` görünüm çubuğu (yeri ve görünüşü aynı; seçili görünüm mavi çizgi + açık zemin); yeni simge
  `resources/icons/setup.svg`. Blok ayrıntısının varsayılan genişliği 470 → 560 px (Bloklar'da sağ yuva yok).
- `SettingsDialog.qml` → `SettingsContent.qml` (pencere değil, Kurulum sayfasında kart; alanların davranışı aynı);
  `SetupPage.qml`: solda Ayarlar, sağda Kurulum denetiminin yeri (içi 4B). Bulunan tuzak: sayfanın `settings` adlı
  özelliği alt bileşende `AppSettings`'i gölgeliyordu (QML'in bağlam zinciri) → adı `settingsForm`.
- ☰ Paneller yalnız o görünümün panellerini listeler; Yardım metni görünümleri anlatır.
- Testler: `scenario_views_1` / `_2` (açılış Uçuş, çubuk, Ctrl+1…4, Ctrl+Tab ileri/geri, `openBlock` → Bloklar,
  Kayıtlar ve Kurulum'da kamera dinlenmez, görünüm başına düzen, yeniden açılış, yalnız o görünümün varsayılanı); 13 eski
  senaryo görünümle güncellendi (kenar çubuğunun panel düğmeleri yerine ☰ Paneller ya da `setView`). 51/51 test.
- Kasmama (`betikler/olc_ar3.sh`; sahte kamera 30/sn, sahte sim sahnesi, sahte MAVLink + Vision; yük 2–3): görünüm
  değiştirirken pencere gecikmesi en kötü 19,1 ve 16,5 ms (iki koşu); her değişim ayrı ölçülünce en kötü 17,7 ms;
  durağan Uçuş 7,7–8,2 ms, Bloklar 13,2–15,4 ms. Derlemeden sonraki ilk koşuda tek bir 47 ms (QML'in ilk derleme
  önbelleği; sonraki koşularda yok). Ölçümler `olcum/olcum_gg1b_*.json`.
- Resimler (gerçek arayüz): 59 Uçuş, 60 Bloklar, 61 Kayıtlar, 62 Kurulum, 63–64 küçük ekran (1366 × 768).

### Görev Grubu 9: Sağlık göstergeleri (29.11 akşam, ar3; sa'nın araştırması, ana oturumun kararları)

- `src/health.*`: sa'nın `saglik_ref.py`'sinin C++ karşılığı: `LinkQuality` (Mission Planner master; sayaçlar `float`,
  maske `uint64`, 8 bit sıra farkı, 5 sn'de × 0,8, 64'lük geç paket penceresi, 10 sn zaman aşımı), `QgcLoss`,
  `vibrationView`, `ekfView`, `radioView` / `sikDbm` (Python'un `round`'u gibi yarımda çifte: `nearbyint`),
  `IntervalTracker`, `isStale`.
- Çözücü: her tam çerçeve **kimlik süzgecinden önce** sayılır (kimliği tabloda olanın CRC'si tutmalı; olmayan QGC'nin
  denetiminden geçmiş sayılır); bozuk CRC çerçeve sayılmaz. VIBRATION (241, 90), ESTIMATOR_STATUS (230, 163),
  EXTENDED_SYS_STATE (245, 130) eklendi (CRC_EXTRA'lar PX4 v1.17'nin üretilen başlıklarından), RADIO_STATUS'un bütün
  alanları; PX4'ün "clipping, not safe to fly" yazısı yakalanır. Soketin alım tamponu 1 MB. `MavlinkSource.health`
  pencereye 5/sn (bağlantı, titreşim, EKF, telsiz; düzeyler, yaş, bayatlık; `t` = sabit saat).
- Arayüz: üst şeritte Durum'un sağında `LinkIndicator` (3 çubuk + %, %0'da kırmızı çarpı, veri yokken gri "—"; üstüne
  gelince ayrıntı, tıklayınca Sağlık); Durum'da **Bağlantı** ve **Sağlık** kalemleri ("Sağlık'ı aç"); Uçuş'un alt
  yuvasında **Sağlık** sekmesi (`HealthContent.qml`: Titreşim, EKF durumu, Telemetri bağlantısı; her kutuda yaş ve
  "nasıl hesaplandı ▸"; dar ekranda üçüncü kutu alta). Açılınca alt yuva 340 px'e (küçük ekranda 300) büyür.
- Sınama: `test_health` (7 işlev): (1) sa'nın başvuru uygulamasının ürettiği 12 dizide (36 971 çerçeve: rastgele
  %5 / %20 / %50 kayıp, geç ve tekrar paket, 256'dan uzun kesintiler, iki gönderen, sessizlik, PX4'ün yeniden açılması)
  her denetim noktasında `lost` / `not_lost` (float, bit bit), boşluk sayısı, son sıra, yüzde (şimdi, +9,9 sn, +10,1 sn)
  ve QGC'nin sayaçları **aynı**; 60 titreşim, 80 EKF, 256 telsiz, 10 aralık durumu aynı; (2) `test_saglik_ref.py`'nin
  davranışları; (3) pymavlink'in yazdığı akışta (`samples/make_health_mavlink.py`) tanınmayan kimlikli çerçeveler araya
  girince kayıp 0, yüzde 100; her 10. çerçeve düşünce 29 kayıp (sonuncusunun ardından çerçeve yok); bozuk CRC sayılmaz;
  SiK'in v1 RADIO_STATUS'u ayrı gönderen. `scenario_health`. 54/54 test.
- Resimler: 65 (Sağlık, 1920), 66 (1366 × 768), 67 (10 sn paket yok: %0 + çarpı, Durum'da "Bağlantı yok", değerler
  bayat ve soluk).

### Görev Grubu 5D: yeni blok ve preset'i kaydetmek (29.11 akşam, ar3; y7'nin biçimi: Vision `deney/m12-yeni-blok` be3f09b)

- Pipeline başlığında preset rozeti (durumun `ayarlar.preset`'i: ad, "herkeste aynı" / "senin" / ..., `degisti` iken
  turuncu "● değişti"; üstüne gelince değişen satırlar "önce → şimdi" ve Geri al'ın türü), **Kaydet** (`kaydet: true`
  iken; soluksa nedeni ipucunda; Ctrl+S), **Farklı kaydet…** (`SaveAsDialog`: ad, açıklama; ret mesajı ve öneri pencerede
  kalır; `var: true` → "Üstüne yazılsın mı?" → `ustune_yaz: true`; Ctrl+Shift+S), **Geri al** (`degisti` iken; cevap
  gelene dek "Geri alınıyor…"; kilitte soluk).
- Preset ▾ listesi iki grup: "Herkeste aynı (git)" ve "Senin (~/auto_follow_kayitlar/tarifler/)"; git'teki adla aynı
  kendi dosyası soluk, "git'teki aynı adlı preset açılır" (`PresetList::tagSources`).
- Kartta **YENİ BLOK** (İnsanı bul, Hedefi seç, Pikselden yön; `NewBlockBox.qml`): "Şablondan başla" (`template` →
  kopyanın yolu, kartı, "Klasörü aç"), "Kendi .py dosyam…" (Ubuntu'nun dosya penceresi ya da kutuya sürükle-bırak;
  dosyanın başı zincirin kendi okuyucusuyla çalıştırılmadan okunur: `BlockFileReader`, Vision'ın `.venv`'i, ayrı süreç),
  "Tak" (`blok`; cevap gelene dek "Sınanıyor…", ret kırmızı + zincirin Türkçe nedeni + "eski blok çalışmayı sürdürüyor"),
  "Preset'in kendi bloğuna dön" (`yol: yerlesik`); çalışan dosya bloğunun `AYARLAR`'ı kaydırıcı (sınırlar dosyanın
  kartından, değer durumdan; bırakınca `ayar`).
- Model yükle: kutuya sürükle-bırak ve **Son kullanılanlar** (en yeni 5, düzen dosyasında).
- Altyapı: `SettingsChannel::answer` (cevabın bütün alanları); cevabı beklenen isteklerin türü (`chainKinds`); cevap
  hiç gelmezse (15 sn) bekleyen düğmeler bırakılır.
- Testler: `test_pipeline` (preset grupları, gizli; dosya kartı ve ret nedeni), `scenario_new_block` (rozet, değişti,
  Kaydet / Farklı kaydet / Geri al istekleri, git preset'inde Kaydet soluk, şablon, olmayan dosya, Tak → cevapsız →
  kırmızı, son kullanılanlar). 56/56 test.
- **Uçtan uca (29.11 21:03, y7'nin gerçek zinciri):** Vision `deney/m12-yeni-blok` `be3f09b`'nin SP kopyası (profil
  test portlarına, Vision'ın `.venv`'i bağlı, sahte HOME), bi'nin denemesi kayıttan, git'teki `kusursuz` ile;
  `betikler/e2e_yeni_blok.sh` + `sim_senaryolari_ar3/e2e_yeni_blok.json`, ilk koşuda bütün denetimler geçti: rozet
  "kusursuz · herkeste aynı"; Şablondan başla → `~/auto_follow_bloklar/yon_benim.py`; Tak → "0,1 s'de sınandı",
  "● değişti"; dosyanın kartı zincirin okuyucusuyla (YAZAN, NE_YAPAR, egim_duzeltme_deg −10…10, adım 0,5); kaydırıcı 3 →
  durumda 3; Farklı kaydet `yon_denemesi` → "senin", değişti yok; −4 → değişti + Kaydet etkin, ipucunda "3 → −4 (canlı)";
  Geri al → 3; aynı adla Farklı kaydet → "zaten var (21:03:30)" → "Üstüne yazılsın mı?" → üstüne yazıldı; yüklenirken
  hata veren blok (`yon_bozuk.py`) → kırmızı "Takılmadı: RuntimeError: …", eski blok (`yon_benim.py`) sürdü.
  Resimler 68–73. Bekleyen: tek okuyucu (`blockFile`) var: kendi dosyan okunurken çalışan dosyanın kaydırıcıları kartta
  gizlenir (değer AYARLAR bölümünde görünür); Tak'tan sonra yeniden okunur.

### Görev Grubu 4B: Kurulum denetimi ve Rota (29.11 akşam, ar3; k6'nın biçimi, m06 Adım 54)

- `src/setup_check.*` (`SetupCheck`): m06'nın iki denetimini ayrı süreçte çalıştırır ve JSON'unu verir (pencere
  beklemez; çıkış 1 normal): `kur.sh --denetle --json`, `sim_rota --denetle <rota | tam yol> --json`.
- Kurulum sayfasının sağ kartı: görünüm ilk açılınca bir kez, sonra "Yeniden denetle"; sayılar, depo (worktree turuncu),
  grup başlıklı satırlar (✓ / uyarı / HATA), "ne yapılmalı" + seçilebilir komutlar + "Kopyala".
- Uçuş'un Rota sekmesinde "Kendi rota dosyam…": önce denetim; HATA'lı dosya gönderilmez (satır numaralı neden sekmede ve
  Olaylar'da); hatasız dosyanın tam yolu insana. Bloklar'daki Rota kartında rotanın satırları, yürünen satır vurgulu.
- Sınama kopyaları: `samples/autopilot/tez/sim/kur.sh` ve `komutlar/sim_rota` k6'nın 29.11'de sahte HOME'la kaydettiği
  gerçek çıktıları basar (`denetim/*.json`; yollar `/home/kullanici`'ya çevrildi). `scenario_setup_route`. 58/58 test.
- Bekleyen: Kamera kartında "yayın" satırı (rd'nin Adım 53'ü).
- **Uçtan uca (29.11 20:51 ve 21:02, gerçek PX4 SITL):** instance 22, `claude_ar3`, ortak kilit; PX4'ün GCS bağlantısı
  sa'nın kayıplı aracından (`kayipli_ara.py`, bilinen kayıp) arayüze (`betikler/saglik_e2e.sh`). Arayüzün gösterdiği yüzde
  sa'nın başvuru uygulamasının aynı çerçevelerle verdiğiyle 330 / 330 (45 sn'lik evreler) ve 397 / 400 (90 sn'lik
  evreler; kalan 3'ü ±1) aynı. 90 sn'lik evrelerin son 10 sn'sinde gerçek geçen orana fark: %5 0,0, %20 −0,1, %50 −0,4
  puan (Ölçüt ±3: geçti); patlamada ortalama +1,2. 45 sn'lik evrelerde +2,2 / +5,0: Mission Planner'ın ~22 sn'lik belleği
  önceki evreyi taşıyor (algoritmanın kendisi; başvuru da aynısını verdi).
- Kasmama: Sağlık sekmesi açık, 156 475 çerçeve: pencere gecikmesi p99 1,1 ms, en kötü 20,2 ms (82 508 ölçümde bir kez);
  kare işi en kötü 5,9 ms. Bekleyen: 5/sn'lik özet bütün `mavlink` bağlarını yeniden değerlendiriyor; `health`'i ayrı bir
  sinyale bölmek.

### Görev Grubu 10: ar3'ün bekleyenleri (29.11 gece – 30.11, ar4)

- **10.1 ölçüm katmanı** (`16f992a`): `Metrics` uygulamanın `notify`'ını sarar; 8 ms'den çok geciken her ölçüm adımı
  için o aradaki en uzun olay (alıcının sınıfı / adı, olay türü), olayların toplamı ve sayısı yazılır; 4 ms'lik ve
  uzun olaylar adıyla toplanır. Senaryonun `sample` adımı değerleri C++'ta okur (QML ifadesi derlenmez).
- **10.1b `test_records`'un 21 dk takılması (29.11 21:14) — neden ve düzeltme (30.11).** Önceki oturumun dökümünde ctest
  testi 60 sn'de "Timeout" saydı; ama `test_records` adlı bir süreç 21 dk sonra hâlâ vardı, üst süreci `systemd --user`
  (yetim). Qt 5.15'in `startDetached`'ı yalın adı (`setsid`) çatallanan çocukta `QStandardPaths::findExecutable` ile
  arar; o `qgetenv`'in kilidini alır. Kayıtlar'ın okuyucu iş parçacığı aynı anda `QProcess::start("python3")` ile aynı
  aramayı yapıyorsa kilit çocukta sahipsiz kalır: çocuk (testin kopyası, ayrı oturumda) sonsuza dek bekler, çağıran onun
  borusunu beklediği için pencere iş parçacığı donar. Testte `Records` kurulur kurulmaz `Launcher::start` çağrıldığı için
  pencere dar ama gerçek. Kanıt (`SP/ar4/tr/repro`, ayrı küçük program): bir iş parçacığı `qgetenv` döngüsündeyken
  `startDetached("setsid")` 5 / 5 koşuda İLK başlatmada takıldı (kalan sürecin `wchan`'ı `futex_do_wait`, üstü
  `systemd --user`: 29.11'deki izin aynısı); `"/usr/bin/setsid"` ile 3 × 3 000 başlatmada takılma yok (en yavaş 3 ms).
  Yükte `test_records` 160 kez yeniden koşuldu: 0 hata (pencere çok dar; 29.11'de yükte bir kez denk geldi).
  Düzeltme: `programPath()` adı çatallamadan önce tam yola çevirir (`Launcher`'ın `setsid`'i, `Px4Command::openGazebo`'nun
  `gz`'si; bulunamazsa başlatılmaz). Yeni test `startsWhileAnotherThreadReadsTheEnvironment`: `qgetenv` döngüsü sürerken
  200 başlatma; düzeltmesiz kodla "1 / 200 başlatma 20 sn'de, 1 takılı" (takılan kopya öldürülür, yetim kalmaz), düzeltmeyle
  geçer. 59 / 59.
- **10.2 Sağlık açıkken kasma — neden (ölçüldü) ve düzeltme (`6162852`).** qmlprofiler (ayrı, `QT_QML_DEBUG`'lı bir
  derleme; PX4'e benzer sahte akış: titreşim, EKF, 115 çerçeve/sn) ve ölçüm katmanı: `mavlink_refresh` olayı Durum'un
  `statusItems` bağını ve Sağlık'ın bütün bağlarını birlikte yeniden değerlendiriyordu. En pahalısı **dizi modelli
  Repeater'lar**: Durum lambasının ayrıntı satırları (her satırda bir AfButton) ve Sağlık'ın EKF çubukları / bayrakları
  her özet geldiğinde (5–25 kez/sn) baştan kuruluyordu (`statusItems` zinciri ortalama 2,3 ms, en kötü 7,4 ms, boş
  makinede; EKF'li Sağlık 2,0 / 6,0 ms). Düzeltme: modeller sayı, her satır kendi öğesini okur; Telemetri satırları sabit
  etiket + tek değer bağı; `health` kendi olayında (`healthChanged`, 100 ms kaydırılmış: tek olay ikisini birden
  yapmaz). Sonra: `statusItems` zinciri 0,99 / 3,2 ms. ar3'ün önerisi (ayrı `health` sinyali) yapıldı ama tek başına
  az etkili; asıl kazanç Repeater'lardan.
  - Sahte A/B (124 sn × 4, iç içe, yük 2–6,6): eski A1 9,28 ms, **A2 24,25 ms** (yük 6,6; `mavlink_refresh` 181 kez
    ≥ 4 ms, en kötüsü 25,7 ms: ar3'ün 20,2'sinin aynısı) ↔ yeni B1 4,63, B2 4,96 ms (aynı yükte; `mavlink_*` hiç ≥ 4 ms
    değil).
  - Gerçek SITL A/B (30.11 01:38–02:08; instance 22, `claude_ar4`, sa'nın aracı kayıpsız, PX4 havada, Sağlık açık,
    4 × 410 sn iç içe A1 B1 A2 B2, her biri ≥ 84 405 ölçüm; A = `4b1d15a`, B = `6162852`):

    | | A1 | B1 | A2 | B2 |
    |---|---|---|---|---|
    | pencere gecikmesi en kötü [ms] | 12,51 | 10,75 | 19,14 | 9,90 |
    | p99 [ms] | 2,29 | 1,62 | 1,11 | 1,23 |
    | `mavlink_*` olayı ≥ 4 ms | 650 | 4 | 400 | 3 |
    | 8 ms'den geç adım | 20 | 6 | 9 | 1 |
    | yük (başta → sonda) | 3,6 → 4,3 | 4,3 → 1,7 | 2,3 → 0,6 | 0,5 → 2,1 |

    A1'in ilk ~80 sn'si bir ctest koşusuyla çakıştı: 90 sn'den sonrası da aynı (A1 12,5 ms). B'de en uzun olaylar artık
    `pipeline_refresh` (en kötü 12,4 ms, yükte) ve pencerenin kare olayı (ekran dışı çizim pencere iş parçacığında).
- **10.2b Görünüm değişimi (14a'').** ar3'ün "derlemeden sonraki ilk koşuda 47 ms"i boş QML önbelleğiyle (ayrı
  `XDG_CACHE_HOME`) yeniden ölçüldü, 47 ms çıkmadı; görünüm değişiminin kendisi 20–24 ms'ydi (eski `4b1d15a`'da da
  20,19). Qt Quick Compiler'lı derleme (C) derleyicisizle (D) iç içe: D 21,18 / 21,81, C 23,81 / 22,56 ms: etkisiz,
  eklenmedi. Tanı derlemesi (`metrics.nowMs()` ile `setView`'ın parçaları): `saveLayout()` 10–24 ms, kalan < 2 ms.
  Neden: `LayoutStore::write` her yazmada `QSettings::sync()` (bütün dosya, pencere iş parçacığında); görünüm
  değişimi üç bölücünün durumunu yazıyordu. Düzeltme: yazma bellekte; dosya `SettingsWriter`'ın iş parçacığında 100 ms
  sonra tek kez (Qt bir dosyanın kopyasını programda paylaşır: oradaki QSettings'in `sync`'i hepsini yazar); QSettings'in
  kendi pencere-iş-parçacığı isteği süzülür; kapanışta yazılmamış olan yazılır. `test_layout` +1. A/B (boş önbellek,
  yük 3,4–5,8): eski D3 20,82 / D4 38,12 ms → yeni E1 11,08 / E2 10,83 ms (görünüm değişimi bölümü). Kalan:
  `pipeline_refresh` ortalama ~3 ms (`pipeline.boxes()` 1,0, `chipsOf` 0,6–1,1: ikisi de bütün kataloğu JS'e ve geri
  çevirir); yükte tek tük 10–30 ms'lik sıçramaları adım adım ölçüldü: rastgele bir adımda, işletim sisteminin iş
  parçacığını bekletmesi (kataloğu C++'ta tutmak ~1 ms kazandırır: bekleyen).
- **10.3 Oynatmada Üstten görünüm ve Sayılar kayıttan.** `TrialTimeline` gercek_degerler.csv'nin satırlarını sahne
  için de tutar (`SceneRow`, işçi iş parçacığında, bir kez); `RecordedScene` sahne kaynağının aynı adlı özelliklerini
  oynatmanın `t`'sine en yakın satırdan verir (önde / sağda / yer uzaklığı / açı SceneSource'un aynı hesabıyla;
  yükseklik, eğim, hızlar, kutu, rota metni), en çok 10 değişim/sn. `root.sceneNow` oynatmada kaydı, yoksa canlıyı
  gösterir; iki panelin alt başlığı "kayıttan · o uçuşun kaydı". Canlıya bağlı parçalar (paylaşılan konum, modun
  tahmini, hız isteği) çizilmez; RTF "kayıttan oynatmada yok (canlı simin hızı)". Sınama kopyasının konum sütunları
  tutarlı bir sahneyle dolduruldu (dron 9,2 m doğuya bakıyor, insan 8 m önde 4,12 m sağda; başka sütun değişmedi).
  `test_replay` +2 işlev, `scenario_replay` +5 denetim (oynatmada kaydın değerleri, bitince canlı).
- **10.4 Kamera kartında "yayın" satırı.** Records her denemenin satırına kartın yayın bilgisini koyar (`stream`:
  gecikme ve kaynağı, boyut, kodlama, kare, kopya kare, Gazebo'nun karesi, eksik; `null` olduğu gibi). `SimBlocks::
  streamLines` canlıda Kayıt kutusunun mesajından (`output.stream`, `metrikler.missing_frames`) + kaydedilen denemenin
  kartından, oynatmada oynayan denemenin kartından beş satır yazar; yayında kopya kare "yok (ölçülmez)", ölçülmeyen
  "ölçülmedi", gecikme "60 ms, sabit (her denemede ölçülmez; k2'nin 27.11 ölçümü)", hiçbiri yoksa "kayıt sürerken
  ölçülür". Eski kartta (53q'dan önce) gecikme oynatmanın durumundan. `test_sim_blocks` +1 (rd'nin gerçek kartıyla),
  `test_records` +1 denetim, `scenario_replay` +1.
- **10.5 Kamera panelinde "A | B".** `CameraItem.split`: aynı doku bir kez yüklenir, iki düğümle yan yana çizilir
  (`secondArea`). Canlı karşılaştırma (`karsilastirma.tur canli`, Hedefi seç ya da Pikselden yön) başlayınca açık,
  başlıktaki "A | B" ile kapanır (aynı karşılaştırmada kapalı kalır, sonrakinde yine açılır). Solda A'nın, sağda B'nin
  çıktısı: Hedefi seç'te seçtiği kutu (`a_kutu` / `b_kutu`), Pikselden yön'de aynı kutudan iki yönün resimde gösterdiği
  nokta (`ViewGeometry::pixelOf`: yardımcı çizgilerin kamera modeli; örnek durumda A'nın yönü kutunun ortasına 1–3 px
  düşer); altta son karenin farkı (yön farkı, IoU, aynı / farklı kutu, B'nin hatası). `scenario_compare_ab` (örnek kare).
- **10.6 Dosya başına blok kartı okuyucusu.** `BlockFileReader` her dosyanın kartını, okunuyor durumunu ve hatasını
  ayrı tutar (`cardOf`, `readingOf`, `errorOf`, `revision`); NewBlockBox çalışan dosyanın kaydırıcılarını onun kartından
  alır, seçilen dosyanınkini kendi yolundan. `test_pipeline` +1 (zincirin okuyucusunun yerine 1,5 sn'lik sınama
  okuyucusu: öbür dosya okunurken çalışanın kartı duruyor).
- **10.7 Uçtan uca ve gerçek zamanlı oynatmada kasma (30.11 akşam).** ko'nun ve y7'nin zinciri (Vision
  `deney/m12-yeni-blok` `be3f09b`'nin SP kopyası, sim profili test portlarına) bi'nin gerçek denemesini oynatırken
  (3 662 kare, 30 durum/sn, 5,2 KB'lık durum): Üstten görünüm ve Sayılar kaydın satırını gösterdi (t 66,78 / 109,99 /
  125,13'te arayüzün önde, sağ, yer uzaklığı, yükseklik, eğim, hızları CSV'den ayrıca hesaplananla ve m06'nın
  `ground_distance` sütunuyla 3 basamak aynı); Kamera kartının yayın satırı eski kartla "kartta yok / ölçülmedi /
  kopya kare yok (ölçülmez)" yazdı; `secici_en_buyuk.py` Tak'la çalışırken şablon dosyası okunurken kaydırıcısı kaldı;
  Pikselden yön canlı karşılaştırmasında (A: denemenin `sim_gercek_yon`'u, B: `yon_egimsiz.py`) A | B açıldı, fark
  34–37°. Resimler 77–81.
  - Gerçek zamanlı oynatmada pencere gecikmesi eski kodda da yüksekti (`4b1d15a`: 39,5 / 15,1 ms, işlemci ~%94):
    her durum paketi (30/sn) `vision.packet`'i okuyan 4 bağı (oynatma, karşılaştırma, preset, tarif) yeniden
    değerlendiriyor, her okuma 5 KB'lık bütün paketi iki kez çeviriyordu (QJsonObject → QVariantMap → JS). Düzeltme:
    `VisionStatusSource`'un küçük parçaları (`replayPart`, `comparisonPart`, `presetPart`, `recipe`); `refreshPipeline`
    paketi bir kez okur, katalog bir JS nesnesi olarak tutulur (`catalogCards`). Ölçüm (25 sn oynatma, iç içe, yük
    4,9–16 — öbür ajanların simleri): soket olayı ≥ 4 ms 164 / 220 → 30 / 29; `pipeline_refresh` ≥ 4 ms 88 / 91
    (toplam 777 / 631 ms) → 66 / 52 (472 / 286 ms); en kötü 42,6 / 33,3 → 25,7 / 8,95 ms; p99 6,8 / 5,7 → 5,8 / 4,2 ms.
    Yük 10–16'da tek tük 20 ms'yi aşan olay kalıyor (en uzunu `pipeline_refresh`); bekleyen: kataloğu C++'ta tutmak,
    Bloklar görünmüyorken pipeline'ı seyrek güncellemek.
- **10.8 Kanıt ölçümleri sim kilidi tutularak (30.11 19:54–20:08; ana oturumun isteği: aynı makinede iki inceleme
  ajanı derleme / test koşuyordu, kilit tutulunca onlar bekler; her bölümde `uptime` + `top`, `olcum/ar4/kanit_kilitli/`).**
  Eski = görünümde `71e433f` (D), oynatmada `1fc7ec4` (E); yeni = `ba1b12d` (G).

  | Ölçüm (pencere gecikmesi en kötü [ms]) | eski | yeni |
  |---|---|---|
  | Görünüm değişimi, boş QML önbelleği (16 değişim / koşu) | 26,36 · 24,17 · 23,25 | 22,57 · 10,12 · 11,03 · 12,48 |
  | Gerçek zamanlı oynatma, ko + y7 zinciri, 25 sn | 11,78 · 11,67 (p99 7,3 · 7,4) | 8,82 · 10,73 (p99 4,3 · 4,0) |
  | A \| B açık, 30 kare/sn + 30 durum/sn, 30 sn × 3 | — | 3,74 · 4,24 · 13,00 (aynı koşuda tek kare: 5,59 · 8,95 · 4,59) |

  Yeni görünüm değişiminde 4 koşudan birinde tek olay 20 ms'yi aştı (G3, 22,57 ms): ikinci kez açılan Bloklar
  görünümünün ilk çiziminde pencerenin polish + sync olayı 26,3 ms (metinlerin dizilmesi ve düğümlerin yeniden kurulması;
  ekran dışında da threaded render loop ve gerçek GPU kullanılıyor, `QSG_INFO`). Eski koddaki düzen dosyası yazması
  artık yok; bu kalan, görünmez yapılan büyük panellerin yeniden gösterilme bedeli (bekleyen: Bloklar'ın kartını
  görünürken ısıtmak ya da görünüm değişiminde panelleri gizlemek yerine yerinde bırakmak).

### Görev Grubu 11: r4 / r5'in bulguları ve rg'nin notları (30.11 akşam, rh)

Kaynak raporlar `Deneme/inceleme_arayuz_3011/rapor_r4.md`, `rapor_r5.md`; rh'nin raporu aynı klasörde
`duzeltme_rapor.md` (bulgu başına eski ↔ yeni, sapmalar, Kendin dene). Her düzeltmenin testi eski kodda (ba1b12d)
kaldı, yenisinde geçti; eski kodla derlenemeyen testlerin (yeni işlev) yerine eski ikiliyle senaryo ya da r4 / r5'in
kanıt programı koşuldu.

- **11.1 r4 O1 + O2 (PX4'e giden komut).** `Px4Command` sıralı (FIFO, en çok 4) ve sesli: her istek, sıraya girişi,
  istemcinin cevabı Olaylar'a (`report` sinyali); "Tamam" PX4'ün kabulü sayılmaz, kalkıştan 5 sn sonra motorlar
  çalışmıyorsa uyarı. **O2 gerçek SITL'de doğrulandı** (instance 28, `claude_rh`, kilitli, 20:26 ve 20:29): duraklatılmış
  simde `commander takeoff` sim sürene dek bitmiyor (sim saati 36,13'te durdu, istemci çalışır); ayrıca sim duraklayınca
  PX4'ün kalp atışı da durur: 3 sn sonra "PX4 bağlantısı yok" ve İniş / Mod düğmeleri soluk (ikinci komut yalnız ilk 3 sn'de
  basılabiliyor). ❚❚ → Kalkış → İniş → ▶: eski kod "Komut gönderildi: commander land" yazdı ama İniş PX4'e gitmedi, dron
  2,5 m'ye kalkıp Hold'da kaldı; yeni kod "İstek sırada: commander land…", Kalkış bitince İniş gitti, PX4 "Landing at
  current position", mod Land, dron yerden kalkmadan disarm. Onay penceresi "Sim duraklatılmış: … komut sim sürünce
  işlenir" der. Kuyruk mu, her komuta ayrı istemci mi: pxh>'teki gibi sıra seçildi (ayrı istemcilerle Kalkış'ın iki adımı
  — NAV_TAKEOFF'un cevabı, sonra ARM — İniş'le karışabilir).
- **11.2 r4 O3.** Çözücü `BATTERY_STATUS`'u (147, CRC 154; `charge_state` 40. bayt, uzantı) okur; Batarya PX4'ün düzeyi ile
  arayüzün eşiklerinin kötüsü; bağlantı yokken ya da 5 sn bilgi gelmezse Batarya / Telsiz gri, "son değer %71 · n sn önce".
  Test `test_mavlink::batteryWarningLevel`, senaryo `scenario_real_battery` (pymavlink'in örnekleri). `test_health`'in
  "çözülen çerçeve < 120" sınırı artık 123 (30 BATTERY_STATUS da çözülüyor).
- **11.3 r5 A.** Karşılaştırma sonucu `metrikler.json`'un `deneme`'sine bağlı (klasör ADIYLA eşlenir: zincir yolu bağ
  üzerinden çözebilir, r5 Y); kırmızı işaretler yalnız o deneme yüklüyken, kart başka denemede "Son karşılaştırma başka
  bir denemenin" der. Örnek `metrikler.json`'un `deneme`'si tam_deneme'nin yolu oldu (eskiden sınama notuydu).
- **11.4–11.5 r5 B1, B4, B5.** Oynatmada mor kutu `sceneNow`'dan (kayıt); canlıda kare eşleme açıkken `SceneSource`'un
  `BoxHistory`'si (son 1 sn, kutunun kendi damgası) gösterilen karenin damgasına en yakın kutuyu verir (50 ms'den uzaksa
  kutu yok). Pikselden yön kartında da kare eşleme açık; artı işareti hâlâ 5/sn yenilenir (bekleyen).
- **11.6 r5 G.** Kaydırıcı durum paketinin `ayarlar.guven`'ini gösterir; ayar kanalının cevabı yalnız bırakıştan sonraki
  1,5 sn (paket yetişene dek); zincir durunca / preset değişince `channel.forget()`. Preset rozeti yalnız paketten.
- **11.7 r5 E (+ T, L, R, rg 5).** `TrialTimeline` olaylar.txt'nin "PX4 kaydedicisi yeniden başlatıldı" satırlarından
  hangi ULog'un o anı içerdiğini bulur (satır sayısı = dosya sayısı ya da bir eksiği; değilse "bilinmiyor", ilki); kartta
  hangi dosya olduğu yazar. Oynatmada Son kayıp / Kayıp sayısı kaydın kayıplarından (r5 L); CSV'si olmayan denemede şerit
  "denemede eksik: …" der ve süre zincirin `t_bas` / `t_son`'undan (r5 T); 100 ms'den uzak ground truth satırı "yok"
  (r5 R); zincirin `oynatma.not`'u kamera başlığında (rg 5). Senaryo `scenario_review_replay`.
- **11.8 r5 C1, C2, KA, Y.** Önceki karşılaştırma yalnız klasör adlarıyla ve m06'nın 200 baytı aşan adı kısaltma kuralıyla
  (`Records::comparisonDirName`); bu oturumun karşılaştırması listedeki klasörüyle (`comparisonAt`), düğmeler dosya varsa.
  Kayıt adının başındaki `-` `_` olur; argparse'ın `usage:` / `error:` satırı iş hatası sayılır. `Records::trial` klasör
  adıyla da bulur (bağ). Testler `test_records`.
- **11.9 rg.** (1) `durduruldu`; (2) Kaydet'in `degismis` retinde "Dosya elle değişmiş … Üstüne yazılsın mı?" →
  `{save, ustune_yaz: true}`; (3) tabloda "Gönderilen karar" ve "Karar yaşı (ortanca)"; (4) `b_skipped` "B'nin atladığı
  kare"; (5) yukarıda.
- **11.10 Düşükler.** r4 D1 (yeni sistem / 3 sn kalp atışsızlık / başka uzunlukta liste eski mod listesini siler; AUTO
  FOLLOW yalnız EXTERNAL1 ise sunulur), D2 (parçalı metin 1 sn sonra biter), D3 (ilk otopilotta kalır, Durum'da "İki
  araç"), D4 (`c7a0241`, sonra `58f823f`: açılmayan sim 15 dk sonra, ilk görüldüğü anda da, "bizim" değil; sıfırdan PX4
  derlemesi 5–10 dk sürdüğü için 3 dk değil), D5 ("Simi kapat" başka yerden açılmış simin Gazebo'sunu da
  kapatır: onay metni doğru olur), D6 (yeni simde RTF), D7 (`notify`'da önce iş parçacığı). r5 S ("%100" yalnız tam 1),
  K (`kayit` / `kip` / `model` cevapları Olaylar'a), AY (Autopilot klasörü "yeniden açınca geçerli"), N (şablonun kartı
  dosyadan okunur, Tak'ta yeniden), P (preset klasörleri izlenir, Kaydet'ten sonra liste yeniden okunur), PR (aynı türde
  başka model dosyası "değişir"). Şüpheler: M bulgu değil (zincir her kutuyu 5 sayıyla yazar, `durum.py:60`), V
  doğrulanmadı (bekleyen), r5-D1 `1fc7ec4`'te doğrulandı (yazma ayrı iş parçacığında).
- **11.11 Testler ve kanıtlar (30.11 23:46–23:49, dalın ucu `d4c05ec`).** Sıfırdan derleme 108/108, uyarı 0 (`-Wall
  -Wextra -Werror`); ctest 68/68 (15 birim testi, 28 senaryo, 25 temizlik adımı; `ba1b12d`'de 61, bu grupta 7 yeni).
  Eski kodda kalan testler `kanit_rh/eski_kod/`. r4'ün kanıt programı (kaynağın SP kopyası; tek fark 27. satırdaki çalışma
  klasörünün yolu) yeni kodla k1b, k3, k4, **k6**, k7 KALDI (hata yok); r5'in dört senaryosu eski kodda bütün
  denetimleriyle geçti (hata var), yenide 13 hata kanıtı KALDI. Kullanıcının `~/auto_follow_*` klasörlerinin listesi
  (33 satır; yol, boyut, değişme zamanı) 20:49, 21:20 ve 23:49'da aynı.
- **11.12 Bloklar'ın gösteriminde takılma: iki ayrı konu.**
  - **İlk gösterim: düzeltildi (`e09f4ed`, yorum düzeltmesi `d4c05ec`).** Neden ölçüldü. Qt'nin kare günlüğü: ilk
    Bloklar karesinde çizim iş parçacığının render'ı 13–17 ms, 8–9 ms'si iki yeni shader'ın derlenmesi ("material shaders
    prepared"); pencere iş parçacığı o kareyi 14–18 ms bekliyor. O karede hazırlanan glyph yok: açılışta glyph ısıtma
    denemesi bu yüzden yararsızdı ve ürüne konmadı (yama `kanit_rh/kasma/`). Mesa'nın shader dökümü: ikisi de çerçeveli
    yazının (`Text.Outline`; kameranın üstündeki etiketler, ilk kez Bloklar'da çizilir). Küçük denemeler: yazı rengi
    çerçeve renginden farklıysa iki shader, aynıysa bir. Düzeltme: üst şeridin altında, sayfa renginde tek çerçeveli
    nokta; iki shader pencerenin ilk karesinde hazırlanır. Test `scenario_first_show` düzeltmeden önce kaldı (ilk
    tıklamadan sonra 2 shader), iki rengi aynı olan ilk denemede de kaldı (1 shader), sonra geçti. 28 senaryonun hepsinde
    8 shader açılışta hazırlanıyor, 1,2 sn'den sonra hazırlanan yok.
  - **Ölçüm (30.11 21:52–22:26):** kilit tutularak, sürümler iç içe, çift turlarda sıra ters, her koşudan önce anlık
    işlemci kullanımı 3 çekirdeğin altında; Ahmet'in Chrome'u açık (koşu boyunca 0,01–2,0 çekirdek, dokunulmadı);
    1920 × 1080, ekran dışı, threaded render loop, gerçek GPU. Sayılar ham dosyalardan (`kanit_rh/kasma/ozet_son.py`).

    | Ölçüm: en kötü değer, koşulardaki aralık [ms] | pencere gecikmesi | en uzun pencere olayı | kare işi |
    |---|---|---|---|
    | Görünüm değişimi, boş önbellek: eski `ba1b12d` (4 koşu) | 10,1–17,3 | 13,9–19,1 | 15,8–24,5 |
    | aynı: `58f823f`, nokta yok (4) | 8,8–13,7 | 13,5–18,6 | 13,0–21,0 |
    | aynı: `fec6e69` + glyph ısıtma, 20:47'nin ikilisi (4) | 11,3–18,0 | 16,2–32,1 | 18,4–21,7 |
    | aynı: yeni `e09f4ed` (4) | 9,8–12,5 | 12,7–16,1 | 6,5–18,0 |
    | Görünüm değişimi, dolu önbellek: eski (3) | 9,3–11,0 | 12,3–13,2 | 7,1–8,1 |
    | aynı: yeni (3) | 10,7–11,7 | 11,7–13,0 | 5,7–6,7 |
    | Gerçek zamanlı oynatma, 25 sn: eski (2) | 7,8–8,7 | 8,1–8,4 | 5,2 |
    | aynı: yeni (2) | 8,3–8,7 | 8,0–8,6 | 6,4–7,0 |
    | Sağlık açık, 62 sn: eski (2) | 5,0–5,2 | 4,0–4,7 | 1,7–2,1 |
    | aynı: yeni (2) | 2,1–2,6 | ≤ 4,0 | 1,7–2,8 |

    Üç ölçü ayrıdır:
    - **Pencere gecikmesi** (5 ms'lik zamanlayıcı; spec sınırı en kötü < 20 ms): 30 koşunun 30'unda tuttu (en yüksek 18,0).
    - **Kare işi** (çizim iş parçacığı; spec sınırı %99 < 16,7 ms): %99 en yüksek 3,5, 30 koşunun hepsinde tuttu. En
      kötü tek kare için spec'te sınır yok; görevin "hiçbir kare > 20 ms değil" okumasında, boş önbellekte eskide 4
      koşunun 2'sinde, `58f823f`'te 1'inde, ısıtmalıda 2'sinde 20 ms aşıldı, yenide 4 koşunun hiçbirinde (6,5–18,0).
    - **En uzun pencere olayı** (tek olayın süresi): ısıtmalıda 32,1 ms'ye çıktı, öbürlerinde en çok 19,1, yenide 16,1.

    Yeni kod, iki 20 ms okumasını da (pencere gecikmesi ve en kötü kare işi) boş önbellekte 4/4, dolu önbellekte 3/3
    koşuda tuttu. Sürüm başına 2–4 koşu az: yeni ↔ `58f823f` farkı bu sayılarla kesin sayılmaz, doğrudan kanıt
    `scenario_first_show`'dur. **20:50'deki "yeni kod daha kötü" (kare işi 17,9–26,6) gerileme değildi:** o ölçümün
    "yeni" ikilisi glyph ısıtma denemesini içeriyordu; commit'li kod (`58f823f`) eskisiyle aynı aralıkta, ısıtmalı kareleri
    en ağır olan sürüm. Dolu önbellekte (günlük kullanım) ilk gösterim takılması eski kodda da yok (shader 0 ms); boş
    önbellek ilk kurulumda, çekirdek ya da ekran kartı sürücüsü güncellenince olur.
    Noktanın bedeli, boş önbellekte açılışın ilk çizim karesi 92 → 99 ms (ortanca, 6'şar açılış; 6 → 8 shader), dolu
    önbellekte fark yok (54 ms). Nokta görünmüyor: 12 noktalı ↔ noktasız resim çiftinde (sim, gerçek, 1366 × 768; 4
    görünüm) üst şeritte 0 farklı piksel, öbür farklar yalnız "arayüz … FPS" yazısı; nokta öne alınıp beyaz yapılınca
    yöntem 11 piksel buldu.
  - **İkinci gösterim (ar4'ün G3'teki 26,3 ms'si): nedeni açık, düzeltilmedi.** Shader açıklamıyor: ikinci gösterimde
    13 koşunun 13'ünde 0 shader; yüksüz 5 koşuda pencerenin polish + sync'i ≤ 6 ms. Dış yük şüphesi yapay yükle sınandı
    (dolu önbellek, eski ve yeni kod, 2'şer tur): 8 meşgul süreçle (toplam ~10 çekirdek) ≤ 6 ms, yani çıkmadı; 24
    süreçle işlemci tam doluyken (16 iş parçacığı, 16,0 çekirdek) polish + sync 17–26 ms, ikinci gösterimde en uzun
    pencere olayı 23,3–27,2 ms ve olayları 1 ms'den kısa, yani programda iş yokken 11–53 ms geç kalan adımlar (koşu
    başına kaydedilen en geç 25 adımda, 4 koşuda 17 tane): G3'ün deseni, iki kodda da. Ama G3'ün yük ortalaması (4,2–4,8)
    doygunluk göstermiyor; yük bu deseni yaratabiliyor, G3'te ne olduğu kesin değil. İşlemci tam doluyken pencere
    gecikmesi eskide 31,5–70,9, yenide 29,8–48,5 ms: < 20 ms sınırı orada ikisinde de tutmuyor.
- **Bekleyenler:** ar4'ün ikinci gösterimi; r5 V; r5 B5'in kalanı (artı 5/sn); r4 O3'ün ve D3'ün kalanı; N ve K'nin
  uçtan uca senaryosu yok.

### Görev Grubu 12: Görev Grubu 11'in kalanları (01.12 gece)

- [ ] 12.0 Grup 11'in bekleyenleri (ana oturum 12.1; ajanlar ayrı dallarda 12.2–12.5, sonuçları burada birleştirilir)
  - [x] 12.1 **r4 O3'ün kalanı (Telsiz):** Durum'un Telsiz kalemi iki yönün kötü payından (spec 9, 01.12). Önce test: yer
    tarafı iyi, dron tarafı zayıf (`v2_radio_remote_weak.bin`)
    - **Eski kod (`339896d`):** `scenario_real_radio`'nun 4 denetimi kaldı: payı 4 dB (sarı), −1 dB (kırmızı) ya da bilinmeyen
      (gri) dron tarafı bu renkleri vermedi, satırda pay yoktu. Mesajlar doğru okunuyordu (koşullar sağlandı).
    - **Yeni kod (`3e8b55f`):** sıfırdan ayrı klasörde derleme, uyarı 0; bütün ctest **70/70** (03:26). Ardından yalnız satırın
      sözleri değişti ("yerel / uzak" yerine "yerde / dronda"); telsiz, batarya, gerçek kip, MAVLink ve sağlık testleri
      yeniden geçti (10/10). Sınır değerleri (5 / 4,5 / 0,5 / 0 / −5 dB, bilinmeyen yön) `test_health`te.
    - Kullanılmayan yüzde (`MavlinkDecoder::radio`, `MavlinkSource.radio`) kaldırıldı. **Gerçek telsizle ölçülmedi** (Varsayımlar).
  - [x] 12.2 **r5 B5'in kalanı (ya; dal `deney/m20-arti-ve-px4`, `a57e663`, `7e64625`, `2462157`):** artı ve A | B her durum paketiyle,
    kendi karesinde (tek görünüm, A | B, oynatma); `vision.frameTime` QML'de (r5 B4'ün açığı); oynatmada canlı kare gösterilmez.
    Eski kodda 25 senaryo denetimi ve 1 birim testi kaldı; yenide ctest 78/78. Kasmama eski ↔ yeni iç içe (canlı 6'şar, oynatma 2'şer
    koşu): pencere gecikmesi hepsi < 20 ms (en çok 5,4 / 9,4 ms), kare işi %99 en çok 3,9 ms; fark aralıkların içinde.
    Rapor `Deneme/arayuz_arti/rapor.md`
  - [x] 12.3 **r4 D3'ün kalanı (ya, `17d2971`):** "Başka araç" (spec 2, 01.12); `scenario_px4_other` eski kodda kaldı, `px4_hand_set`
    (yanlış alarm yok) ikisinde geçti
  - [x] 12.4 **r5 V (kz; dal `deney/m20-oynatma-kapanis`, `34e7c73`, `932d03c`):** gerçekti; yavaş disk olmadan da kapanış 119–129 ms,
    geç dosyada 1,4 sn → en kötü 0,02 ms (spec 10, 01.12). Eski kodda `test_replay`'in 6 testi kaldı, yenide 21/21; ASan bellek hatası 0,
    TSan'da kendi alanlarında yarış 0 (kütüphanenin uyarıları ayrı). Kalan: hiç cevap vermeyen dosya art arda açılırsa her açılış bir
    iş parçacığı bırakır (sınır yok). Rapor `Deneme/arayuz_kapanis/rapor.md`
  - [x] 12.5 **Senaryolar (se; dal `deney/m20-senaryolar`, `fd5ec46`, `8e5d00b`, `77a6ee5`, `625d27d`):** sahte zincir; r5 K (`model`,
    `kip`; 35), r5 N (Tak'ta; 36), mor kutunun yeri 2304 × 1296 piksel denetimiyle (37; kontrol: 12 px kaymış kutu reddedilir). Eski
    kodda (`ba1b12d`) K 4, N 3 denetimde, mor kutu B1 yüzünden kaldı; art arda 10'ar koşu temiz; ctest süresi +2,7 sn.
    Rapor `Deneme/arayuz_senaryo/rapor.md`. **Bulduğu:** H1 (`chainRunning` / `chainSends` hiç güncellenmiyor) ve N2 (şablon kartı
    Tak'tan önce eski) → zb
  - [x] 12.8 **H1, `recording`, `chainRecordAsked`, N2 (zb; dal `deney/m20-zincir-baglama` = se'nin dalı + `a7918e9`, `0b68a67`, `b8c4261`):**
    `ProcessFinder.kinds` (izlenen özellik) → `chainRunning`, `chainSends`, `recording` (terminalden başlatılan `sim_kayit` görünür, bitince
    kayıt durur); se'nin şüphesi GERÇEKTİ: terminalden ikinci kayıtta `kayit` isteği gitmiyordu → `chainRecordFolder`; N2 dosya izleme.
    Eski kodda 5 test kaldı (`chain_answers` 6, `record_terminal` 4, `record_second` 7 denetim, `block_template`'in N2 denetimi,
    `aSavedFileIsReadAgain`); yenide ctest 81/81, yeni 6 test 10'ar kez temiz. Kalan: `runningPreset`'in dar açığı (terminalde zincir 1 sn
    içinde başka preset'le yeniden açılırsa durum paketi gelene dek eski ad). Rapor `Deneme/arayuz_zincir/rapor.md`
  - **12.4'e not (r7 B3):** kz'nin `closingAtEveryStage`, `openAndCloseManyTimes`, `endingLeavesNoThread` testleri **koruyucu**: varsayılan ctest'te eski
    kodda da geçer (`closingAtEveryStage` yalnız gerçek kayıtla, `AF_GERCEK_DENEME`, kaldı). r5 V'nin gerilemesini `LateFile`'lı dört test,
    `resultsOfAClosedVideoAreDropped` ve `workersOutliveTheirObjects` yakalar. 12.6'ya not: `scenario_replay_no_row` eski kodda kaldı ama yalnız
    sahnenin kimliği ve başlıklar yüzünden; canlı simin çizildiğini test ortamı (Gazebo dinlenmiyor) göstermez, gösterim r6'nın J düzeneğinde.
  - [x] 12.9 **r6 N3 (ia; dal `deney/m20-iki-arac`, `9738e8e` örnekler, `a2e900c` K3, `e052799` K2):** spec "Modlar" (01.12). Eski kodda
    `aSilentVehicleStaysShown` (sistem 2, Position, batarya 71) ve `aVehicleOpenedAfterTheOldOneClosedIsShown` (batarya 71, yükseklik 9,2) kaldı;
    K2 testleri eski kodla derlenmez (r6'nın çıktısında eski davranış). Yeni ctest 72/72, `test_mavlink` 19/19. Yanlış alarm 0: iki bağlantılı tek
    araç (1062 çerçeve), kötü telsiz (451), `health_dropped.bin` (271), duraklatılan sim (498). r6'nın ve ia'nın kanıt programları izin sistemince
    reddedildi (derleme yalnız `derle_sina` kuralı), koşulmadı. **Bekleyen:** Durum'un PX4 kalemi için ia'nın metni ("Aynı numarada iki araç",
    "Sistem N sessiz", Olaylar satırı; rapor "QML metni"): birleştirmeden sonra (kalem ya / rb'nin dalında da değişti). Rapor `Deneme/arayuz_iki_arac/rapor.md`
  - [x] 12.10 **r6 N8, N9, N10 (nd; dal `deney/m20-dusukler`, `e90fdd7`'den: `7245332` testler, `0d0add1` N9, `af9bb87` N10 testi, `e220cb5` N10,
    `e3869d7` N8):** üçü de gerçekti (N8 ve N10 şüpheydi). N8: Kalkış denetimi (spec, 01.12; sahte `px4-commander` ve disarm kalp atışıyla
    `scenario_takeoff_watch`). N9: deneme yokken "başka bir denemenin" yazısı çıkmaz (`scenario_compare_no_trial`). N10: eksik dosya yazısı bölüm şeridi
    doluyken de kendi satırında, Takip modu kartı da söyler (`scenario_replay_missing_file`; eksik dosyalı iki deneme test anında kopyalanır).
    Eski kodda 2 + 1 + 4 denetim kaldı (son testlerle `e90fdd7`'nin QML'leri yeniden koşulunca da); yeni ctest 84/84, yeni testler 10/10. Kalan: N8
    gerçek SITL'de görülmedi; N10'un 16 px'lik satırı yalnız 1920 × 1080'de görüldü. Rapor `Deneme/arayuz_dusukler/rapor.md`
  - [x] 12.11 **r7'nin B1, B2, B6 ve test düzeneği (rb; dal `deney/m20-r7-duzeltme`, ya'nın `17d2971`'inden: `8715912` düzenek, `d8530c3` B1,
    `4d4ee70` B2, `3262f21` B6):** B1 oynatmada kutular ve mor kutu ekrandaki karenin (`scenario_boxes_replay`: eski kodda 8 denetim kaldı, kare 12
    ekrandayken kare 20'nin kutusu). B2 şüpheydi, GERÇEKTİ (`test_processes::aParameterFileBeingWrittenKeepsTheSystemId`, `scenario_px4_half_file`: eski
    kodda kaldı). B6 `v2_px4_sistem29.bin`'in üreticisi (14 `.bin` bayt bayt aynı). Düzenek: her senaryo koşusu `tests/fresh_layout.sh` ile düzen
    dosyasız başlar, `reopen_2`/`numbers_2`/`views_2` `af_scenario_after` ile öncekinin dosyasının kopyasından; bütün ctest `--repeat until-fail:3`
    80/80, yeni 13 test 10'ar kez. **Birleşmede dikkat:** `af_scenario`'nun COMMAND satırını se/zb (`AF_RUNNER`) ve rb (`fresh_layout.sh`) ayrı
    değiştirdi; doğrusu `COMMAND sh …/fresh_layout.sh ${AF_WORK}/${ini} ${from} ${AF_RUNNER} $<TARGET_FILE:af_arayuz> …`.
    Rapor `Deneme/arayuz_r7_duzeltme/rapor.md`
  - [x] 12.12 **İkinci dalganın incelemesi (r8, yalnız okudu; `Deneme/inceleme_arayuz_0112c/rapor.md`):** ana dal `6c8ac04` + kz + zb + rb + nd + ia geçici klonda
    birleşti; bütün ctest 109/109, `--repeat until-fail:2` 109/109 (218 geçiş); birleşik örnek üreticisi bütün örnekleri bayt bayt aynı yazıyor. Bulgular:
    C1 (orta, olasılığı düşük, kesin) ia'nın "3 sn susmuşken başka PX4'e geç" istisnası gerçek uçuşta da çalışıyor → ak; C2 (şüphe) iki mesaj türünün ortak
    dönüş sayacı yanlış `duplicateSysId` → ak (Python taslağında tek takılmada bile kalıcı yanlış alarm görüldü); C3 (şüphe) zincir `aktif` bağından sonra
    görünürse kayıt isteği gitmez → zk; C4 `merge=union` `af_scenario`'da iki COMMAND bıraktı (git çakışma saymıyor) → `birlestir.sh` denetimi; elle
    düzeltme `kanit/elle_duzeltme_CMakeLists.diff` (rb'nin satırı kalır, `${AF_RUNNER}`'ı içerir)
  - [x] 12.13 **İki bağlantıda Bağlantı (ia'nın bulgusu) ve Batarya eşiği (r6 N7) (bb; dal `deney/m20-baglanti-batarya`, ia'nın `e052799`'undan: `17325de`
    örnekler, `6a491cc` bağlantı, `bf00d5e` batarya):** eski kodda 3 test kaldı (iki bağlantılı tek PX4'te kalite %3, USB çekilince %5; seyrek batarya 6 sn'de
    gri); yenide ctest 76/76, iki bağlantılı tek PX4 %99 (ayrı ayrı %99 / %95, 0,42 sn'de "iki bağlantı"), yeni testler 10'ar kez. ia'nın
    `oneAutopilotOverTwoLinksIsOne` denetimi "boşluk + geç > 300" → "links == 2" (eski sayaç karışık akışı artık göstermiyor). **Birleşmede:**
    `batteryItem()` ana dalın N7'siyle (`cd7805b`) çakışır; bb'ninki onu kapsar. **Bekleyen:** Bağlantı kaleminin metni iki bağlantıyı söylemiyor
    (rapor §5'teki QML önerisi, birleştirmeden sonra). Rapor `Deneme/arayuz_baglanti/rapor.md`
  - [x] 12.14 **r8 C3 ve `runningPreset` (zk; dal `deney/m20-zincir-kalan`, zb'nin `b8c4261`'inden: `a935eeb`, `38cec0d`; birleşme `ae3939e`):** ikisi de
    gerçekti (spec 10, 01.12). Eski kodda `scenario_record_late_chain` (istek hiç gitmedi) ve `scenario_preset_restart` (2 denetim) kaldı. İlk taslağın
    açıkları da üretilip kapatıldı: eski zincirin bekleyen paketi, çökmüş kayıttan kalan `aktif` bağı, oynatma zinciri (`scenario_record_ask_guards`). Yenide
    ctest 87/87; yeni üç test ve 35, 60, 61 10'ar kez. Rapor `Deneme/arayuz_zincir_kalan/rapor.md`
  - [x] 12.15 **Kapanışta yıkıcılar (yk; dal `deney/m20-yikicilar`, `31baccb`'den: `bc7a5cf`, `7fd7f8c`, `c82dd51`, `05c0b6e`, `104285f`; birleşmeler `bf5049d`,
    `b0e1ec0`):** K5'in aynısı üç sınıfta daha vardı (eski kodda ASan: heap-use-after-free). Kamera yarışı eski kodda 20 / 20 koşuda SEGV (5'inde yığın
    `publishFrame`'i gösteriyor, 15'inde yığın yok), yenide 0 / 20; 101 kare için kuyruktaki çağrı 101 → 1. `104285f`'te olağan ve ASan'lı ctest 83/83.
    **Açık:** kamera değişikliğinin pencere gecikmesi ölçülmedi. Rapor `Deneme/arayuz_yikicilar/rapor.md`
  - [x] 12.16 **r8 C1 ve saat şüphesi (ak; dal `deney/m20-arac-kurali`: `da695a7`, `2a3c130`, `1d06503`, `0488e96`; birleşme `b662e34`):** susan aracın yerine
    geçme yalnız sim kipinde (senaryo 90, 91; 91 eski kodda yalnız `simMode` özelliği olmadığı için kaldı, davranış kanıtı değil). Saat şüphesi gerçekti:
    eski kod 6 kaydın 5'inde yanlış "aynı numarada iki PX4" dedi. Sınırlar spec "Modlar"da (01.12). Rapor `Deneme/arayuz_arac_kurali/rapor.md`
  - [x] 12.17 **Metinler ve gri bağlantı (ana oturum, `106cefe`, `67c6430`):** Durum ve Olaylar aynı numarada iki PX4'ü, susan aracı ve iki bağlantıyı
    söyler (eski metinlerle `scenario_two_vehicles`'ın 7, `scenario_two_links`'in 1 denetimi kaldı). Eski bağlantı kalitesi 3 sn'den %0'a dek gri (sabit
    değerli özellik ve eski renklerle `scenario_link_silent`'ın 2 denetimi kaldı)
  - [x] 12.18 **Birleşme (dal `deney/m20-grup12-birlesim`, `b662e34`):** Grup 12'nin 11 dalı; derleme uyarısız, bütün ctest 134/134 (01.12)
  - [x] 12.19 **Birleşik kodun incelemesi (r9, yalnız okudu, `106cefe`; `Deneme/inceleme_arayuz_0112d/rapor.md`) ve düzeltmeler (ana oturum, `ccd4cc3`):**
    - Düzeltilenler: B1 (yeniden açma önerisi), B2 (kilit ve Olaylar), B3 (SITL'in yeri), B4 (gri), B6 (metin), B7 (sabit "3 sn"; `MAV_SYS_ID` yalnız yerde);
      spec 2, 6, 11, 01.12.
    - Eski kod (`b662e34`; `linkUnsure` yerine sabit `false`): `two_vehicles` 9, `two_links` 1, `px4_other` 1 yeni denetimde kaldı, öbür denetimler geçti.
      Gri denetimi tek başına da kaldı. Yeni kod: üçü ve `link_silent` geçti, uyarı 0; resimlere bakıldı (yazılar sığıyor). Kanıt
      `Deneme/arayuz_birlesim/kanit/`
    - **Bekleyenler, ilk gerçek uçuştan önce:** B5 (USB çekilince takılı "iki bağlantı", haksız yeşil), B8, B9, B10. Aynı numarada iki araç varken Durum'da
      "Uçuş modu" ve "Motorlar" noktaları da yeşil kalıyor (en üstte kırmızı uyarı var)
  - [x] 12.20 **Zincir komutunun bulunması (ana oturum; Cumartesi denemesi için):** Vision'ın README'siyle kurulan `vision_zinciri` yalnız `.venv/bin`'dedir,
    arayüz ise `PATH`'te arıyordu; `setsid` yine de başladığı için "Zincir başlatılıyor" yazılırdı. Eski kodda `launcherSaysWhenTheProgramIsMissing`
    (−1 yerine bir süreç numarası) ve `launcherFindsTheCommandOfTheFoldersOwnVenv` (`setsid: failed to execute`) kaldı (kanıt
    `Deneme/arayuz_birlesim/kanit/ctest_komut_eski.log`). Yeni kod: derleme uyarısız, bütün ctest 134/134 (`ctest_komut_yeni.log`; 12.19'un
    düzeltmeleri de içinde). Spec 1, 01.12. Kurulum adımları: `arayuz/README.md`. 3. adım (`arayuz/derle.sh`) temiz bir
    klonda, kendi ev klasörüyle denendi (01.12, `31ef0fe`: ~30 sn, uyarı 0, kısa komut ve menü simgesi kuruldu, `--help` çalıştı; PX4'ün `ubuntu.sh`'ının paketleri
    kuruluydu); Python adımı (2) henüz denenmedi. Kanıt `Deneme/temiz_klon_0112/9_arayuz_derle.log`
  - [x] 12.21 **Kapanış Kayıtlar'ın okumasını beklemez (yk'nin kalanı; kd; dal `deney/m20-kalanlar`, `106cefe`'den: `a4885e0` `late_file.h`, `dd29f94`):**
    spec 10 (01.12). Eski kodda iki kapanış testi kaldı (29 974 / 4 005 ms), yenide 11–23 / 2000–2005 ms. İncelemede bulundu: bırakılan işçi, dosya
    program kapanırken cevap verirse silinmiş `DIR_NAME`'i kullanıp çöküyordu (ilk düzeltmenin hatası; ASan'lı test düzeltmeden önce kaldı, sonra geçti;
    Release'te atlanır). Dalında: ctest Release 124/124; 12 test ve hazırlık adımı 10'ar kez 130/130; ASan: kapanış + kayıt + oynatma 27/27, üç yeni test 10'ar
    kez 30/30. Birleşince (`492d786`): bütün ctest 137/137, uyarı 0; ASan'lı kapanış + kayıt + oynatma
    28/28, bellek hatası 0 (program sonu testi orada koştu). Kalan: `TrialTimeline`'da aynı tür statik kalıp (şüphe, denenmedi). Rapor `Deneme/arayuz_kalanlar/rapor.md`
  - [x] 12.22 **Vision'ın CI'si (ruff; ana oturum):** CI her push'ta ruff'ı bütün depoda koşar; arayüz dalının 5 test betiği (`tests/samples`: üç örnek
    üretici, `saglik_ref.py`, `bin/parametre_yaziliyor.py`) 233 hata veriyordu. Ortak ruff ayarı değişmedi: `ruff format`, 100 sütun, tür bilgileri.
    `ruff format`tan sonra beş dosyanın da AST'si aynıydı; sonunda üreticilerin 43 çıktısı git'tekilerle bayt bayt aynı (`parametre_yaziliyor.py`'de yalnız biçim)
  - [x] 12.23 **Arayüz gerçek simle uçtan uca (01.12, ua; dal `deney/m20-uctan-uca`, PX4 34, ekran dışı):** açılış, Simi aç, kalkış, Follow Target (köprü),
    zincir shadow / active, AUTO FOLLOW, iki kayıt, kapatma ve `kill -9`'dan sonra sürme, karşılaştırma, kayıttan oynatma, Simi kapat çalıştı (tek koşu,
    çalışma arşivi: `arayuz_uctan_uca`). Düzeltildi: liste gelmemişken mod menüsü ve Durum nedenini ve çaresini söyler (`7cd4fac`,
    senaryo 105; ENGEL 1, kökü için mk ajanı köprüden listeyi istiyor); kartta tarif sözlükse preset adı okunur (`9576b3a`, `TestRecords::chainRecipeAsMap`;
    ENGEL 2, m06 tarafı Adım 61). Uçuş yükünde pencere gecikmesi en kötü 19,2 ms (3 koşu, ölçüt 20 ms). 139/139 test. Açık: O1 (Durum penceresi fare
    düğmeye inerken kapanır), O2, O3, oynatmada mor kutu (dp ajanı).
  - [x] 12.24 **Sim yardımcılarını arayüz başlatır** (01.12, yb; dal `deney/m20-yardimci-baslat`, Vision-yardimci).
    - Kod: `src/sim_helpers.{h,cpp}` (SimHelpers + HelperWatch).
      - "Simi aç" → `startAll`.
      - Saniyede bir çalışan zamanlayıcıda `watchSim`, OrphanWatch'tan önce.
      - Dört kartın DURUM bölümünde Başlat / Durdur.
      - Süreç bulucuya `px4_kopru.py`.
    - Commit'ler:
      - önce eski kodda kalan testler: `cdf2f37` (4/4 kaldı);
      - sonra kod: `4022555`;
      - metin: `c7b5815`, `666236e` (QGC 5.1.4 yolu "Application Settings → Telemetry → MAVLink Forwarding": Yardım,
        README, Ayarlar notu).
    - Testler: senaryo 110–112, `test_sim_helpers` (9 durum), `test_processes::findsThePx4Bridge`.
    - Sonuçlar:
      - bütün ctest 141/141;
      - ASan (closing, processes, launcher, sim_helpers, helpers) 15/15;
      - gerçek sim (örnek 35, claude_yb): üçü simle başladı, köprü 9 sn'de canlı, Follow Target seçilebilir, karttan
        Durdur/Başlat çalıştı, Simi kapat ile üçü 2 sn'de durdu, artık süreç yok.
    - Birleşik dalda (`e17cedc` = ua + yb + vp): derleme uyarısız, bütün ctest **143/143** (ana oturum, 01.12 ~21:55).
  - [x] 12.25 **Durum penceresi, süreç bulucu (01.12, dp; dal `deney/m20-durum-penceresi`):** Durum penceresi menü gibi (ua O1:
    fare düğmeye inerken açık, 0,4 sn gecikmeyle kapanır; tıklama sabitler; Esc, dışarı tıklama, ikinci tıklama kapatır) — senaryo
    115, `c11704c`; eylem düğmesi pencereyi kapatır (O2) — senaryo 116, `aa98332`; `sim_kayit` olayları bir kez, durması gri (O3:
    neden `kayit.py`'nin çocuğu `gercek_degerler.py`, exec değil) — `TestProcesses::aRecorderAndItsChildAreOneProcess`, `5e39b68`.
    Oynatmada mor kutu tasarım gereği yalnız Bloklar'da kart açıkken (kılavuza yazıldı). 143/143; ASan 15/15.
  - [x] 12.26 **Son rötuşlar (01.12, sr; dal `deney/m20-son-rotus`):** m06 kısa komutları `~/.local/bin`'de de (`22c29f4` → `aec5814`;
    senaryo 125, 126); köprü çalışırken "mesaj yok" metni (`14fe8c5` → `8fd852c`; 127); r10 D2 / D3 metinleri (`86b18ea`); r10 D4,
    PX4 5 sn yoksa durdur (`b553fae` → `7a452a2`; `TestSimHelpers::aMissedScanStopsNothing`). Eski kodda üç senaryo ve D4 testi
    kaldı; 146/146. Cumartesi kılavuzunun resimleri 1, 2b, 2c, 5b, 6b (gerçek sim, PX4 38, ekran dışı).
  - [x] 12.27 **Simde mod listesi köprüden (01.12, mk; dal `deney/m20-kopru-modlar`; m06 Adım 62; ua'nın ENGEL 1'inin kökü):** arayüz
    QGC'den sonra açılınca liste köprüden gelir (`a33d4c8`). Senaryo 120 `bridge_modes` (eski kodda kaldı), 121, 122;
    `TestMavlink::bridgeModesOnlyInTheSimForTheShownPx4WithoutQgcsList`, `TestPx4Bridge::availableModesFromTheDronMessage`. Gerçek
    simde (PX4 37) AUTO FOLLOW yeniden açılan arayüzden adıyla seçildi (789 ms). Birleşik dalda `scenario_bridge_modes` ara sıra
    kaldı: testin zamanlaması (tek köprü mesajı 1 sn'de düşüyor, geri gelmesi 94–213 ms); senaryo sürücüsüne sürekli gönderim
    (`every_ms`, `stop_udp`), 120–122 gerçek köprü gibi gönderiyor (`d8036a6`; ana oturumun `337705b` adımı yetmemişti).
    Birleşik dalda (`3ff802b` = ua + yb + vp + dp + sr + mk) bütün ctest 3 kez arka arkaya **156/156**. Sınır: gerçek uçuşta
    (köprü yok) QGC'den sonra açılan arayüze liste yine gelmez; çare QGC'yi kapatıp açmak (`7cd4fac`'nin notu). 690–693'teki açık
    soru böylece simde kapandı.
  - [x] 12.28 **Hedef bilgisi Follow Target'ın konumunu da sayar (01.12, hk; dal `deney/m20-hedef-bilgisi`; Ahmet'in denemesi):** simde
    `sim_konum_paylas` da sayılır; takipte etkin modun eksiği turuncu; gerçek kip değişmedi (`e5d02c8`). Senaryolar 130–133 (`b95b7d4`,
    `83063ca`): eski kodda 130–132 kaldı, 133 (gerçek kip, bekçi) geçti; yenide 8/8. Bütün ctest 164/164, uyarı 0.
  - [x] 12.29 **Kural 9 (02.12, k9; dal `deney/m20-kural9`):** testlerin yapay videosu (`kamera.mkv`) ve 14 telemetri kaydı (`.tlog`) git'ten
    çıktı; ctest'in iki hazırlık testi (`make_mavlink_samples`, `make_sample_records`) onları her koşuda `<build>/tests/samples_made/`
    içinde üretir (`47620f6`, `1131a1b`, `27ec70b`). `.tlog`'lar eskileriyle bayt bayt aynı; `kamera.mkv`'nin H.264 akışı ve 48 karesi
    eskisiyle aynı, kabı her koşuda aynı 2680 bayt. ctest 156 → 158, hepsi geçti. Gerekenler: ffmpeg 6.1.1, `python3` + pymavlink
    2.4.50 (kurulumda var).
  - [x] 12.30 **Gazebo penceresi kutusu ve NVIDIA (02.12, gp; dal `deney/m20-gazebo-penceresi`):** "Simi aç"ta "Gazebo penceresi" kutusu,
    her açılışta boş: `HEADLESS=1 make px4_sitl …` (`1e6f521`); simin terminali `bash -i -c` (`3ac198d`); Paneller → Gazebo penceresini
    aç da `setsid bash -i -c` (`d39667f`). Senaryo 140 `sim_open_gazebo_window` eski kodda kaldı (9 denetim). Bütün ctest eski 156/156,
    yeni 157/157. Gerçek simde (PX4 39, sözde terminal, sahte HOME): `.bashrc` işareti eski kodda PX4'e ve Gazebo'ya ulaşmadı, yenide
    ulaştı; `gz sim -g` yenide istenmedi; Ctrl+C'yle PX4 0,19 sn, Gazebo 0,37 sn'de kapandı, artık süreç yok. **Kanıtlanmadı:**
    NVIDIA'nın gerçekten kullanıldığı (bu laptopta NVIDIA yok; 05.12'de `nvidia-smi` ile bakılacak).
  - [x] 12.31 **Kare eşlemede net görüntü (02.12, nk; dal `deney/m20-net-kare`; Ahmet'in denemesi):** saklanan kare canlı kadar net: çeyrek boy
    kopya yerine canlı yarım boy kare (paylaşılır, kopyalanmaz). Eski kodda kalan test `TestGzTopics::aMatchedFrameIsAsSharpAsTheLiveOne`
    (`f7787b6`), değişiklik `5077c93`. Ölçüm (gerçek sim, zincir `kusursuz`, eski ↔ yeni iç içe 3+3 koşu): bellek +65 MB, işçi kare başına
    ~0,4 ms daha az. **Pencere gecikmesi en kötü eski 23,3 / yeni 27,8 ms: 20 ms ölçütü iki kodda da aşıldı;** nedeni kare işi değil, QML
    zamanlayıcıları ve makine yükü (`Deneme/net_kare/rapor.md`; tz'nin işi). Bütün ctest 156/156, ASan kamera testleri 6/6.
  - [x] 12.32 **Arayüz ölçeği (02.12, ol; dal `deney/m20-arayuz-olcegi`; Ahmet; QGC UI Scaling gibi):** `ui_scale.{h,cpp}`, Uygula ile yeniden
    açılış, `--olcek` (`95d8c05`); en küçük pencere ekrana sığar (`9fb11e5`); %175 / %200 uyarısı (`7a855b9`). Senaryolar 150–153 eski
    kodda kaldı, yenide geçti; ctest 171/171. En kötü pencere gecikmesi %100 / 125 / 150'de 16,3 / 18,3 / 18,8 ms (gerçek sim, 3'er koşu).
    **Denenmedi:** Uygula'nın gerçek pencerede yeniden açılışı (Ahmet'in denemesi). Cumartesi dalının ucu `1aaf7ac`: ctest 172/172, uyarı 0.
  - [x] 12.33 **Arayüz eksikleri 1 (02–03.12, ar1; dal `deney/m20-eksikler-1`; kaynak eks'in öneri 1–3):** Konum kaynağı kartında "Konum hatası"
    (`0f64dce`; senaryo 160, `test_sim_helpers`'ta 4 durum), kayıt penceresinde "Amaç" (`8bffe2a`, `ad049c5`; senaryo 161), Kayıtlar'da
    "Kurt'un analizini aç" (`94ffb6e`; senaryo 162, `test_records`). Önce testler (`12d27ff`, `b3dc1ba`, `4e31a3d`, `7fe2758`): eski kodda üç
    senaryo da kaldı. Derleme uyarısı 0; bütün ctest 173/175, kalan ikisi (`make_mavlink_samples`, `test_mavlink`) ayrılmış HOME
    `pymavlink`'i gizlediği için; paketin yeri verilip yeniden koşulunca 2/2. **Denenmedi:** gerçek sim, ASan, kasma ölçümü. Cumartesi
    dalına birleşti (`2fa55ca`). Rapor `Deneme/arayuz_eksik_ar1/rapor.md`.
  - [ ] 12.34 **Pencere gecikmesi (02–03.12, tz; dal `deney/m20-zamanlayicilar`; Cumartesi'ye ALINMADI):** uçuş yükünde en kötü gecikme 20 ms'yi
    aşabiliyor (eski kod: yük 11,65'te 24,4 ms, yük 5,6'da bir an 80,8 ms). Kaynak `pipeline_refresh` ve çöp toplama. Daldaki iki düzeltme
    (`91edb94`, `2385752`) JavaScript çöpünü 2,0 → 0,89 MB/sn indirir, ama en kötü gecikmede kazancı kanıtlanmadı ve `cross_replay`,
    `boxes_replay`, `cross_compare` senaryolarını bozar (ctest 164/167; üçü eski kodda geçti). Sıradaki: duyuru sırası (olası neden,
    denenmedi), 167/167 ctest, 3 + 3 A/B. Rapor `Deneme/zamanlayicilar/rapor.md`.
  - [x] 12.35 **Ölçek ekrana sığar (03.12, olc; dal `deney/m20-olcek-sigma`; Ahmet'in denemesi):** en küçük pencere boyu ölçekle büyüyordu ve başlık
    çubuğunu saymıyordu; ekranı aşınca pencere yöneticisi küçültmüyordu (eski kod: 60 durumun 40'ı taştı). Düzeltme `14c760e`, `6aeea12`,
    README `341eea7`. Başsız gerçek mutter'da 128/128 durum sığdı (8'i Uygula ile). Testler `ui_scale_fits_1920`, `ui_scale_fits_1366`,
    `ui_fit`: eski kodda kaldı. **Denenmedi:** Ahmet'in gerçek ekranı, iki ekran (iki ekran 12.38'de ele alındı; gerçek iki
    ekranla yine denenmedi).
  - [x] 12.36 **Yazılar %100'de okunur (03.12, olc; Ahmet resimlere bakıp onayladı):** en küçük yazı 9 → 13, gövde 14 piksel (`cccac9a`, `a5a1b2e`,
    `ed77d99`, `aa6b1ef`, `5b785a8`; geri alınırsa beşi birlikte); soluk gri açıldı, kapalı düğmeler aynı (`8e82552`). Test `font_check` eski
    kodda kaldı (223 satır). Dalda ctest 182/182 (`aa6b1ef`). Takip modu kartındaki grafik 110 → 62 piksel. **Bilinen kusur:** küçük
    pencerede üstten görünümde "10 m" ile "kameranın yerde gördüğü alan" üst üste biner (eskiden de; 12.39'da giderildi). Simle, uçuş yüküyle
    denenmedi.
    Rapor `Deneme/olcek_sigma/rapor.md`.
  - [x] 12.37 **Konum hatası kartı çalışan betiği gösterir (04.12, kon; dal `deney/m20-konum-ekran`; r11 O1, K1; r12 K1, K5):** düğmeler çalışan
    `sim_konum_paylas`'ın yayınladığı hatayı gösterir (`49929a6`); onay yalnız Follow Target'ta (`9c6082f`); ilk mesaja dek "bekleniyor",
    5 sn sonra "bilinmiyor" (`f90007a`). Senaryo 185 `position_error_running` eski kodda 14 denetimde, `test_sim_helpers` 2 testte kaldı.
    Dalda ctest 184/184 (12.38 ile birlikte). Gerçek simde yalnız ilk hâli (`49929a6`) denendi: prova `8cd14b0`, kart yedi durumda
    doğru. Son hâliyle (`7cb3ad3`) kart dört sim açılışında
    "Gerçekçi" gösterdi (pr2). **Denenmedi:** Follow Target'taki onay ve "bekleniyor" yazısı gerçek simde; kartın "bilinmiyor" ve "~N m"
    yazıları (yalnız testte). Küçük kusurlar:
    Durdur'a basınca ~1 sn "bilinmiyor" görünebilir; "bekleniyor" iken düğmeye basmak doğru ayardaki betiği de yeniden başlatır.
    Rapor `Deneme/konum_ekran_0412/rapor.md`.
  - [x] 12.38 **Birden çok ekran (04.12, kon; aynı dal; r11 O2; r12 K-a, K-c):** ölçek en küçük ekrana sığar (`6a004a8`); arayüz en çok bir kez
    yeniden açılır, yeri olmayan ekran sayılmaz (`f6cc7b7`); en küçük pencere her ekranda aynı (`9067ff7`: sınırdaki titreme 5 sn'de 24 → 1).
    Eski kod ilk
    ölçümde 20 satırın 14'ünde taştı; yeni kod (başsız gerçek mutter) 1920 + 1366 ve 1366 + 1920'de 17'şer durumda 0. Tek ekranda 120
    ölçüm satırı eskisiyle aynı. Testler: `test_ui_scale` (yeni), `ui_scale_fits_1920`, `ui_scale_fits_1366`, `ui_fit`. `9067ff7`'nin
    `main.qml` satırını ctest sınamaz, yalnız ölçüm. **Denenmedi:** gerçek iki ekran, fareyle sürükleme, açıkken ekran takıp çıkarma,
    Ubuntu ölçeği %200. Cumartesi'den önce iki gerçek ekranla 2 dakikalık elle deneme önerilir (r12, r13). 04.12 06:30 (`3787bc6`): Ahmet arayüzü kendi
    bilgisayarında açtı, pencere ekrandan taşmıyor; ikinci ekranla denenip denenmediği bilinmiyor.
  - [x] 12.39 **Üstten görünümde yazılar üst üste binmiyor (04.12, ust; dal `deney/m20-ust-gorunum`; 12.36'nın bilinen kusuru):** alan yazısı köşede
    (`b9c4141`), panel sahneyi özellikten okur (`01948ed`), yazı en yakın boş satıra kayar (`23ac1ed`). Senaryolar 180, 181
    `top_view_labels` eski kodda 3 / 1, 183, 184 `top_view_overlap` (karşılaştırma `01948ed` ile) 18 / 17 denetimde kaldı. Dalda ctest
    187/187 (12.40 ile birlikte). Gerçek simde 12 ana gözle bakıldı (prova `8cd14b0`). Kalan: işaret yazıya değebilir; küçük pencerede iki uzun yazı
    sağdan kesilir. **Pencere gecikmesi:** ilk provada dört koşunun
    ikisi 20 ms'yi geçmişti (22,4 ve 20,3). gec'in ölçümünde tekrarlanmadı: `5d9c337` ile `7cb3ad3` arasında dört karşılaştırmada da fark yok
    (görünüm değişimi ikisinde ort. 15,1 ms; en çok 20,1 eski, 18,7 yeni). 1–2 ms'lik fark kesin dışlanamaz. Rapor `Deneme/gecikme_0412/rapor.md`.
    Rapor `Deneme/ust_gorunum_0412/rapor.md`.
  - [x] 12.40 **Küçük yazılar (04.12, ust; aynı dal):** hız isteğinin sayısı okun altında (`32109f3`; `follow_card` 1 denetim kaldı); F1'deki
    klavye panelinin adı menüdekiyle aynı (`742de6e`; `help_settings` 1 kaldı); "takas takibi keser" yalnız AUTO FOLLOW'da (`f9596f0`;
    senaryo 182 `active_mode_text` 1 kaldı); `sim_helpers.h` yorumu (`1cf4fa7`; testi yok). Gerçek simde: Follow Target'ta onay yalnız
    "Zincirin yönü PX4'e (AF_LOS) gider." dedi (pr2, `7cb3ad3`).
    Okun sayısı 9,9'a kadar tek satır; 10 ve üstü "10,2 m/" + "sn" diye bölünür, okunur (sek, simsiz ölçüm).
  - [x] 12.41 **Oynatmada mor kutu yayın gecikmesini düşer (04.12, mor; dal `deney/m20-mor-kutu`):** kutu `oynatma.yayin_gecikmesi_ms` kadar eski
    ana göre çizilir (test `68569fb`, düzeltme `a313685`). Senaryo 175 `truth_box_delay` eski kodda 4 denetimde kaldı; koda sabit 60 yazılınca
    6. Dalda ctest 183/183. Gerçek zincirle oynatma (prova `8cd14b0`, sim kapalı): dört hızlı karede kutu insanın üstünde, eski kodda
    91–116 piksel kayık. `bi_deneme`'de iki merkez arasındaki ortanca fark 10,7 → 4,3 piksel. Birleşik hâlde (`7cb3ad3`) bakılan 8 karede
    (sek) ve 16 karede (pr2, C ve B) kutu yerinde. Kalan: insan alttan çıkarken kutu siyah şeridin ve
    oynatma çubuğunun üstüne taşıyor (pr2); hızlı anda ortanca ~5 piksel; oynatma çubuğunun
    başı (`ReplayBar.qml`) 60 ms geride. Rapor `Deneme/mor_kutu_0412/rapor.md`.
  - [x] 12.42 **r11'in küçükleri (04.12, kuc; dal `deney/m20-kucuk-r11`):** Amaç'ın terminal satırı (`f615aaf`; senaryo 190
    `record_purpose_terminal`, satırlar gerçek bash'e verilir, eski kodda kaldı); başarısız Kurt analizinde düğme yok (`a50c974`;
    `kurtAnalysisOnlyWhenItSucceeded`, eski kodda kaldı). K4 değmez: açılış klasörü silinmişken de yeniden açılıyor (denendi).
    Dalda ctest 183/183. **Denenmedi:** sim, zsh, başarısız analizli gerçek kayıt. Gösterilen satır fareyle seçilemiyor.
    Rapor `Deneme/kucuk_r11_0412/rapor.md`.
  - [x] 12.43 **Kalan küçük yazılar ve ipuçları (04.12, kuc2; dal `deney/m20-kucuk-2`, `8cd14b0`'ın üstünde):** Mod ▾ / Preset ▾ ipucu
    (`b450485`; senaryo 195
    `menu_tips`); onaylarda Hold yalnız AUTO FOLLOW'da (`a7fdbf1`; 196 `replay_preset_text`); "betik her başladığında aynı hata dizisi"
    (`0a6502b`; `position_error`); takipçi adı (`25caaef`; 197 `record_tips`); insan boyu (`43b1f4c`; 198, 199 `route_height_tip`): hepsi eski kodda
    kaldı. `top_view_overlap` yazıların çizildiğini de denetler (`7cd2d98`; bozuk kopyada eski test geçti, yenisi kaldı).
    `<b>`'nin Amaç ipucunda kaybolduğu iddiası doğru değil (kod değişmedi). Dalda ctest 196/196. **Denenmedi:** sim, gerçek pencere ve fare.
    Rapor `Deneme/kucuk_2_0412/rapor.md`.
  - [x] 12.44 **7 → 8 okunda hız isteği (04.12, hiz; dal `deney/m20-hiz-istegi`, `8cd14b0`'ın üstünde; prova KÜÇÜK 1):** Follow Target, Hold,
    kalkış ve inişte yanlış
    0,0 yazıyordu (Kurt'un o an boş alanı okunuyordu). Artık uçan modun isteği (`470cc89` test, `b3016c3`); ilk hâl ekrana ulaşmıyordu
    (r14 O1), `fd90bd7` düzeltti; köprü `stopped` iken sayı yok (`b725d01`). Senaryolar 200 ve 202 eski kodda kaldı, 201 koruma
    testi (`821c3cf`). Dalda ctest 194/194. Kayıtlardan: Kurt'un alanı Follow Target'ta %100 boş; AUTO FOLLOW'da `trajectory_setpoint` ile
    farkı 0,000.
    **Gerçek simde denendi** (sek, `7cb3ad3`, Follow Target): 14 anın 12'sinde sayı vardı (1,3–7,1) ve Dron kutusuyla aynıydı; kalan ikisinde
    iki yer de boştu.
    AUTO FOLLOW'da üstten görünümün oku gerçek simde çalıştı (pr2, C).
    **Denenmedi:** AUTO FOLLOW'da 7 → 8 okunun sayısı gerçek simde; 10 m/sn üstü simde. Rapor `Deneme/hiz_istegi_0412/rapor.md`.
  - [x] 12.45 **Boş değer 0 görünmez (04.12, bos; dal `deney/m20-bos-deger`, `b3016c3`'ün üstünde):** köprünün kartları ve adımları, üstten
    görünümdeki
    tahmin çarpısı (`01a0a9c` test, `159c590`); zincirin kutuları, okları, kartları (`cb0232b` test, `7b74ab6`); `dd01d4a` yalnız bir yorum
    satırını kısaltır (ruff). Örnek köprü mesajları
    gerçeğe uyduruldu. Eski kodda 5 + 1 test kaldı; 14 yerin hepsi tek tek ölçülmedi (bir test ilk hatada durur). Dalda ctest
    191/191 (`7b74ab6`). Küçük (r15): active modda mesaj gitmiyorsa okta "AF_LOS" yazar (eskiden "0/sn"). Ekran senaryosu: 220 (12.47).
    Gerçek simde (pr2, C; AUTO FOLLOW, insan
    kayıpken) Takip modu kartı "Giren: —" yazdı, uydurma 0 görülmedi. **Denenmedi:** 14 yerin hepsi gerçek simde.
    Rapor `Deneme/bos_deger_0412/rapor.md`.
  - [x] 12.46 **Kayıt bitince zincir denemeden çıkar (04.12, zkl; dal `deney/m20-kayit-sonu`, `8cd14b0`'ın üstünde):** `askChainLeave`
    (`214d5e0` testler, `1fe9066`
    düzeltme). Senaryolar 205 `record_end` (eski kodda kaldı), 206 `record_end_closed` (koruma), 207 `record_end_silent`; düzeltme
    bozulunca 205 ve 206 kaldı. Zincir kodu değişmedi. Dalda ctest 197/197. Autopilot `90895f6117` (m06 Adım 61a) ile birlikte alınır.
    **Gerçek simde, gerçek zincirle denendi** (zgd; r15'in koşulu): art arda üç kayıtta zincir 2–3 sn'de çıktı (sim saatiyle 2,1–2,2 sn);
    dosya ezilmedi, satır kaybolmadı (3855 = 3855). Fazla 49, 51 ve 53 satırı özet saymadı; kayıt yeniden özetlenince 0 fark. Altı
    karşılaştırma bitti.
    Active mode'da tam rota (pr2, B): bir istek, bir cevap; 5353 satırın 5303'ü sayıldı. **Beklenmeyen (K1, KÜÇÜK):** sim kapanınca zincir
    kapanmıyor, istek yine gidiyor, boş bir klasör oluşuyor; zarar görülmedi. Öbür KÜÇÜK'ler: kayıt sürerken zincir yeniden başlarsa kaydın
    kalanında
    zincir satırı yok (sarı satır söyler); sim kayıt sürerken kapanırsa ilk özet 7–8 / 22–23 satır eksik (yeniden özetlenince düzelir).
    **Zincir açık bırakılıp sim yeniden açılınca (zgd 2. bölüm):** zincir doğru klasöre yazıyor, dosyalar sağlam; ama yön göndermiyor
    (12.50). Bu işin
    hatası değil: zincirin kodu (`src/`) `5d9c337`'den beri aynı. **Denenmedi:** modelle, iki arayüzle, `sim_kayit` çökerken; sarı satır
    (zincir cevap vermezse) gerçek simde. Raporlar `Deneme/kayit_sonu_zincir_0412/`, `Deneme/zincir_gercek_0412/`.
  - [x] 12.47 **Ekrandan sınayan dört senaryo (04.12, tst; dal `deney/m20-test-bosluk`, `3612513`'ün üstünde; r17'nin üç test boşluğu):** 220
    `estimate_missing` (AUTO FOLLOW'da boş tahmin: çarpı, yer ve uydurma uzaklık yok; `e4ef35d`), 221 `bridge_stopped_screen` (köprü
    "stopped" iken bütün ekran; `ee6ee7c`,
    son hâli `91fe3b0`), 222 `record_end_mode` (kayıt biterken kip değişir; `4863796`), 223 `replay_exit_arrow` (oynatmadan çıkınca ok
    sayısı; `704270c`).
    Dördü de iki turda bozulan 10 satırda kaldı. Birleşik hâlde ctest **210/210** (222,5 sn). Köprü ve zincir verisi gerçek UDP kapısından;
    220 ve 221'de dronun yeri testten.
    Küçük (r18): 220–222'de süreye bağlı üç bekleme çok yüklü bilgisayarda yanlış alarm verebilir. **Denenmedi:** gerçek sim, köprü, zincir
    ve duraklatma; art arda çok koşu.
    Rapor `Deneme/test_bosluk_0412/rapor.md`, inceleme r18: girebilir.
  - [x] 12.48 **Sim duraklayınca üstten görünümde eski hız oku kalmıyor (04.12, tst; `91fe3b0`; r17 K1):** takip modu mesajı `stopped` ise ok
    ve sayı
    çizilmez; çarpı kalır. Tek koşul (`TopViewPanel.qml`). 221 düzeltmesiz kodda kaldı. Kalan: Takip modu ve Dron kutuları son sayıyı yazar,
    yalnız renk "durdu".
    **Denenmedi:** gerçek duraklatma. Bu commit bölünmez: 221'in yeni hâli ve düzeltme birlikte.
  - [x] 12.49 **README ve bir ipucu (04.12, tst; `1a26c80`, `f6bd01d`; r17 K2, K3):** README başarısız analizde düğmenin gizlendiğini söyler;
    Konum hatası
    ipucu, betik zaten o ayardaysa yeniden başlamadığını söyler. Testi yok; dalda ctest 210/210.
  - [x] 12.52 **Kolay kapatma (05.12; Ahmet: "Bu kapatma işlemini daha kolay bir şekilde yapabilir miyiz, sürekli arka planda bir
    şeyler kalıyor"):** spec 1'in 05.12 maddesi. Neden: kılavuzun Kapatma'sı 10 adım; bir adım atlanınca zincir, yardımcılar ya da
    sim arkada kalıyor (04.12'de zincir 45 dk; 05.12 05:13'te `v01_onnx` zinciri sim kapandıktan sonra). Dal `ozellik/m20-kolay-kapatma` (`deney/ekip-denemesi`
    0e43dc0'dan). Commit'ler: 5edde2a (önce testler), 6efb951 (kurallar ve sinyaller), e7bdcd5 (pencere), 1ee743f (belgeler);
    inceleme sonrası 073a296 (önce testler), 62c00bb (kurallar), f3c8307 (pencere). `src/stop_all.{h,cpp}` (StopPlan: kurallar,
    uydurma saatle sınanır; StopAll), `src/signal_watch.{h,cpp}` (socketpair + QSocketNotifier; ikinci sinyal = SIGHUP olmayan ve
    ilkinden ≥ 0,5 sn sonra gelen; SIGPIPE'e boş işleyici), `qml/StopDialog.qml`. Süreler: zincir 5, PX4 10, yardımcılar 5 sn, sonra
    SIGTERM; kayda SIGTERM yok, 120 sn sonra dokunmadan geçilir; Gazebo OrphanWatch kuralıyla. 19 senaryo (`scenario_stop_*`, kapı
    250–267, her biri kendi GZ_PARTITION'ında; başka bölüm, QGC ve yön göndericisi sinyal almıyor) + `test_stop_all`. Tam ctest
    282/282 (17:25, f3c8307), uyarı 0.
    - [x] Simi kapat: onay penceresi listesi; kayıt → zincir → PX4 sırası.
    - [x] Arayüzün simi kendiliğinden kapanınca simden beslenen zincir de durur (yalnız sim kipinde).
    - [x] Arayüzü kapatırken "Arkada çalışanlar" penceresi, adım adım ilerleme.
    - [x] SIGHUP / SIGINT / SIGTERM: sormadan Hepsini durdur ve kapat (terminal kapanınca gelen iki SIGHUP tek sayılır).
    - [x] Açılışta simsiz kalanlar: Olaylar satırı ve Durdur / Bırak (PX4 gelirse soru kapanır).
    - [x] Bağımsız inceleme (14.12): 1 ENGEL, 2 ORTA, 6 KÜÇÜK; ENGEL, ORTA'lar, K1 K3 K4 K6 ve K5'in yarısı düzeldi, K2 ve
      K5'in ikinci yarısı not.
    - [ ] Ahmet'in simde denemesi (terminal penceresini kapatma dahil); kılavuzun Kapatma bölümü sadeleşir.
  - [x] 12.51 **Tanıtım turu (04.12, tur; Ahmet: "ilk yükleyip açan birisi için ekrandaki şeylerin ne olduğunu açıklayan, İleri
    diyerek geçilen pop-up"; inceleme r22: girebilir):** `IntroTour.qml`: pencere kararır, anlatılan öğe vurgulanır, yanında kutu
    (başlık, 1–3 cümle, "n / 12", Turu kapat, Geri, İleri / Bitir; → Enter ← Esc). Simde 12 adım (Hoş geldiniz, Kip, Durum, ▶ ❚❚ ▸|,
    Kalkış · İniş · Mod ▾, ● Kayıt, ☰ Paneller ve Yardım, Sol çubuk, Kamera, Üstten görünüm ve Sayılar, Rota, Hazırsınız), gerçek uçuşta 8.
    İlk açılışta bir kez, yalnız simde ve yalnız pencerede kendiliğinden açılır (`arayuz.ini`'de `tour/seen`, açıldığı anda yazılır);
    Yardım (F1) ve Kurulum → Ayarlar'dan yeniden açılır. Tur açıkken alttaki arayüze tıklama, üstüne gelme ve kısayol geçmez (iki katlı:
    modal pencere ve kısayollarda `!tourOpen`; r22'nin mutantları). Kapalı panelin adımı ortada, "☰ Paneller'den açılır". Kutu her zaman
    pencerenin içinde; vurgu pencere boyunu izler; sürekli zamanlayıcı yok. Ekran dışında tur yalnız `--tanitim-turu` ile açılır (öbür
    testler etkilenmez). Testler: 11 senaryo (ilk açılış, ikinci açılış, gerçek uçuş, tıklama engeli, 4 boyda bütün adımlar, kayıtlı ölçek
    %95 ve %135, her adımın resmi); senaryo sürücüsüne `rect_of`. Eski kodda 11/11 kaldı; yenide ctest **222/222**, uyarı 0.
    Commit'ler `8322098` (testler), `65e3b51`, `03b12cd`, `46a794f`, `67bae31`. **Denenmedi:** ekranda gerçek pencere, tekerlek, iki ekran.
    **Küçük (r22):** Rota adımında önde başka sekme varsa vurgu yanlış içeriği gösterir (K1) ve 6 küçük daha. Raporlar
    `Deneme/tanitim_turu_0412/rapor.md`, `Deneme/inceleme_r22_0412/rapor.md`.
  - [ ] 12.50 **Açık (04.12; pr2 ve zgd'nin gerçek simli denemeleri, `7cb3ad3`):** Cumartesi'yi durduran yok.
    - **ORTA (zgd O1; m12'nin işi):** zincir açıkken sim kapatılıp açılırsa zincir yön göndermez (shadow 744 / 744, active 609 / 609 ret),
      AUTO FOLLOW
      2–3 sn'de Hold'a döner; arayüz uyarmaz (zgd K6). Çare denendi: Durdur → Başlat → Active mode. Kılavuz, simi kapatmadan zinciri
      durdurtur. Aday düzeltme `deney/m12-sim-saati` (`e36746f`; testler geçti, simde denenmedi) Cumartesi'ye alınmadı.
    - **KÜÇÜK (pr2):** Takip modu kartı önceki simin cevabını ("Follow Target: PX4 kabul etti") yeni simde de gösteriyor; oynatmada
      Hedef bilgisi uzun klasör yolunu yazıyor; Gecikme kartı hedef yokken "Giren: yön" diyor; mor kutunun taşması (12.41).
    - **KÜÇÜK (tst, r18):** sim duraklayınca iki kutu son sayıyı yazar (12.48); 220–222'de süreye bağlı üç bekleme (12.47).
  - [ ] 12.7 **Açık (01.12 akşamı):** uçuştaki yükte kasmama ve ar4'ün 26,3 ms'si (ik; ekip denemesinden sonra), kamera değişikliğinin pencere gecikmesi
    (12.15), cevap vermeyen dosya art arda açılınca biriken iş parçacıkları (12.4), r7'nin B4'ü (şüphe: oynatmada `visible` sütunu boşsa insan noktasının
    rengi canlı simden) ve B5'i (deneme okunana dek ~0,1 sn "kayıtta yok"), 12.19'un bekleyenleri. Ana dala alma Ahmet'in onayıyla
  - [x] 12.6 **r6'nın kesin bulguları (`Deneme/inceleme_arayuz_0112/rapor.md`) N1 = K1, N2 = K4, N4 = K5** (ana oturum, 01.12)
    - K1 (`f1c6e90`): aynı PX4'ün kalp atışı kesilince mod listesi silinmez; 1. modundan başlayan liste eskisinin yerine geçer
      (spec "Modlar", 01.12). Eski kodda `aPauseKeepsTheModeList` ("Dış mod 1") ve `aNewListOfTheSameLengthReplacesTheOld` (5 mod) kaldı.
    - K4, K5 (`50ed9f7`): istemci başlatılamazsa sıradakiler gönderilmez, söylenir; yıkıcı `_process`'in sinyallerini koparır.
      Eski kodda `aClientThatCannotStartLeavesNothingWaiting` (bekleyen `mode ext1` İniş'le gitti) kaldı;
      `destroyedWhileTheClientRunsAndOneWaits` normal derlemede çöktü, AddressSanitizer'la heap-use-after-free
      (`px4_command.cpp:97`).
    - Yeni kod: derleme uyarısız, ctest **70/70** (03:46), AddressSanitizer'lı `test_px4_command` 9/9 temiz; r6'nın kanıt
      programları yeni kodla: K1'de 3,1 ve 4 sn'lik kesintide liste duruyor, K4'te İniş'ten sonra yalnız `land` gitti,
      K5'te hata yok (`Deneme/arayuz_r6_duzeltme/kanit/`).
    - N5 (`11f4646`): oynatmada `sceneNow` hep kayıt; sim kipinde paneller satır olmayan anda da "kayıttan" kalır
      ("kayıtta yok"), gerçek kipte tahmine düşer, hiçbir zaman Gazebo'ya. `scenario_replay_no_row` (t = 68,3, CSV 68,0'da biter):
      eski kodda 2 denetim kaldı (sahne canlı, başlıklar "kayıttan" değil); yenide ctest **72/72** (04:02). Gerçek kipin satırsız
      anı senaryoyla sınanmadı (kural eskisiyle aynı: `timeline.ready && recordedScene.live`).
    - N6, N7 (`cd7805b`): canlı kayıp sayacı yalnız canlı değeri izler (`liveTargetVisible`; sim kipinde canlı kutu, gerçek kipte
      oynatma dışındaki zincir); bağlantı varken bayatlayan Batarya "(bağlantı yok)" demez. N7: `scenario_real_battery_stale` eski kodda
      kaldı. N6: `scenario_replay_end_loss` (gerçek kip) eski kodda da geçti (değerlendirme sırası), hata yalnız canlı sim yayını varken
      çıkıyor: r6'nın J düzeneği (sahte canlı yayın, bölüm `claude_ana`) beklenen çevrilerek koşuldu: eski kodda N6 denetimi kaldı, yenide
      bütün denetimler geçti (N5 dahil). Bütün ctest **76/76** (04:23). Kanıt `Deneme/arayuz_r6_duzeltme/kanit/n5_n6_canli_yayin_*`.
    - **Kalan (r6):** N3 (ia, ayrı dal), N7'nin eşiği (ölçülen aralık; çözücü ia bitince), N8–N10 (dk, ayrı dal).

### 06.12.2026 — Kurt kartı: ayarlar katalogdaki önekten (param_prefix)
- [x] Takip modu kartında Kurt'un ayarları katalogdaki `param_prefix`'ten kurulur, kodda AF_ sabiti yok: Px4Params öneki katalogdan alır (`show <önek>*`, yalnız önekli ve parameters.json'da olan ad gönderilir); satırlar önce kataloğun adları (sırası, Türkçe satırı), sonra PX4'te ya da derlemenin parameters.json'unda olan öbürleri adına göre Kurt'un shortDesc'iyle; katalogda olup hiçbir yerde olmayan ad işaretli ve kapalı; yalnız açılışta okunan ayar (rebootRequired) satırında ve onayda söylenir; BlockDetail'in salt okunur listesi de aynı kuralla; m12 okuyucusu param_prefix'i tanır. (kartaf, 06.12; commit'ler b9f08b7, e9abec0; senaryo 315–316, `test_px4_params` iki yeni durum; tam ctest 234/234, Vision pytest 314 geçti)

### 06.12.2026 — KARAR (Ahmet): arayüzün gerçek uçuş kipi Ortatepe'nin programına bağlanır
- Gerçek uçuşta Pi'de Ortatepe'nin `insan_tespiti`'si koşar (Hailo, kayıt, m10, AF_LOS); arayüzün gerçek uçuş tarafı onun çıktılarıyla çalışacak, Vision zinciriyle değil. Simde Vision zinciri. Şu an öncelik sim; gerçek uçuş tarafı sonra.
- [ ] Gerçek uçuş kipi: Ortatepe'nin programının çıktılarını (tespit JSONL, video, durum) okuyacak yolu onunla belirle; arayüzü ona bağla.

### 06.12.2026 — gz-transport kuyruk sınırı (hwm, ram_0612'nin kalıcı düzeltmesi)
- [x] Arayüz kendi sürecinde, ilk gz düğümünden önce `GZ_TRANSPORT_SNDHWM` ve `GZ_TRANSPORT_RCVHWM`'yi kullanıcı koymadıysa 50 yapar (başlattığı yardımcılar ondan alır); "Simi aç"ın terminali ve Gazebo penceresi bash satırının başında `GZ_TRANSPORT_SNDHWM=${GZ_TRANSPORT_SNDHWM:-50} ...` alır (`~/.bashrc`'den sonra değerlendirilir: kullanıcının değeri kalır; gnome-terminal ortamı geçirmese de geçerli). Ekrandaki "Simi aç" satırı değişmez. Neden: varsayılan 1000 ileti × 6,2 MB'lık kare; yetişemeyen tek abone belleği ~1 dk'da 13 GiB'e çıkardı (çalışma arşivi: `ram_0612`). (hwm, 06.12; ölçüm: çalışma arşivinde `hwm_0612`: arayüzün açtığı gibi açılan 11 dk'lık başsız oturumda PX4 ve gz sunucusu 50/50, bellek düz (gz sunucusu 841→842 MB), PX4'te uçuş boyunca EKF/zaman aşımı/lockstep/gz_bridge uyarısı yok, takip eski oturumla aynı; yavaş abone: bizim betik 339 MB + gz sunucusu ~980 MB (önce 5 GB + 4,8 GB), makine en çok 4,97 GiB; commit'ler 809bb4a, c21de68; tam ctest 234/234, 0 uyarı)

### 06.12.2026 — Takip modu kartı: Kurt'un öbür DURUM alanları, AF_'siz derleme (kart_af_0612 ORTA 1, KÜÇÜK 2)
- [x] Köprünün `output.auto_follow.other`'ı (Kurt'un `auto_follow_status`'unda olup köprünün adımlarına koymadığı alanlar) kartın DURUM bölümünde "Kurt'un öbür alanları" başlığı altında `ad = değer` satırları olarak, adına göre, canlı görünür; boşken (ya da köprü yokken) hiç görünmez. Kodda alan adı yok: Kurt'un eklediği her alan kendiliğinden gelir (AF_ parametrelerinin `param_prefix` ilkesi gibi). Köprü bu alanların birimini vermez: satırda birim yok (köprüye dokunulmaz).
- [x] Derlemenin `parameters.json`'u okunur ama içinde Kurt'un öneki (AF_) hiç yoksa kart "parameters.json yok" demez; "Bu PX4 derlemesinde Kurt'un modunun parametresi yok" der (Kurt'un modülü olmadan derlenmiş); altında "Hepsi varsayılan değerinde" de yazmaz.
  (durum_diger, 06.12; commit'ler 00a1cd1, f325f0a; senaryo 330–331, `test_px4_bridge::kurtsOtherFields`, `test_px4_params::buildWithoutThePrefix`; eski kodda senaryolar 10 ve 2 denetimde kaldı; tam ctest 236/236, uyarı 0; Vision pytest 319 geçti, 1 atlandı; rapor çalışma arşivi: `durum_diger_0612`)

### 07.12.2026 — Sayılar kartında QGC'nin değer çubuğu (Ahmet'in isteği, telemetri_0712)
- [x] Sayılar kartına QGC'nin değer çubuğundaki 8 değer (Yer hızı, Kalkışa göre yükseklik, Eve uzaklık, Pitch,
  Tırmanma hızı, Uçuş süresi, Uçuş mesafesi, Roll): PX4'ün MAVLink mesajlarından QGC v5.1.4'ün hesabıyla (VFR_HUD;
  ALTITUDE yoksa GLOBAL_POSITION_INT; ATTITUDE_QUATERNION yoksa ATTITUDE; HOME_POSITION'a büyük daire uzaklığı;
  arm–disarm arası süre ve 2 m eşikli yol), her birinin alt satırında kaynağı ve QGC'deki adı; veri yoksa "—" ve
  nedeni, oynatmada "kayıtta yok". Düzenle'de "QGC değerleri (PX4)" başlığı ve "QGC'deki 8 değeri ekle" düğmesi;
  4'ten çok göstergede kart genişliğine göre 4 sütuna kadar, küçük pencerede kaydırma. Testler: test_mavlink qgc*
  (beklenen sayılar QGC'nin kendi Qt'siyle), senaryo 360–362; ctest 239/239, uyarı 0. (00ec7b2, 37d582c)
- [x] Yapay ufuk (Ahmet 07.12 21:30: pusula gerekmez; Mission Planner'daki gibi çizgilerde derece; gereksiz bir değer yerine
  sonraki noktaya uzaklık; batarya bir yerde): Sayılar kartında QGC'nin yapay ufku (QGC'nin renkleri + Mission Planner'ın
  sayıları: iki uçta dereceli pitch merdiveni, 0–60 roll ölçeği; dikdörtgen, 2 sütun × 3 satır), Batarya (BATTERY_STATUS,
  renk PX4'ün charge_state'i; simde PX4'ün benzetimi, %50'nin altına inmez), Sonraki noktaya uzaklık (yalnız listede: PX4
  v1.17 NAV_CONTROLLER_OUTPUT'u çok rotorda yollamıyor, "—", nedeni ve kaynak satırı; bu yüzden düğmede Uçuş mesafesi
  kaldı); "QGC'deki değerleri ekle" 10 öğe; alt satırda QGC'nin kısa adları (GroundSpd, Alt …) ve çizilmiş kronometre.
  CPU (60 sn, 10 Hz): eski %5,5, yeni ufuk görünürken %5,4. (ufk, 07.12; commit'ler 751281c, 5d38863, dfeb623, a6dd54b,
  7bede77, 346ec5d; test_mavlink 3 durum, senaryo 360–362, 370–372; tam ctest 242/242, uyarı 0; rapor
  çalışma arşivi: `ufuk_0712`)

### 06.12.2026 — Kayıtlar listesinde insanın hızı (kayit_ayar_0612)
- [x] Kayıtlar listesine "İnsan hızı" sütunu (Süre'den sonra): ozet'in rota için söylediği (`ozet.json` → `rota.insan_hizi.etiket`), özet yoksa kartın bütün kayıt için söylediği (`sim.insan_hizi.secim`); hızı rota sırasında değişen deneme "değişti" (uyarı rengi, ipucunda ayrıntı); bu özellikten önceki bitmiş kart "rotadaki gibi" (eklenti başka hız bilmiyordu), sürmekte olan ya da okunamayan "—". Yalnız bu sütun eklenir, listenin geri kalanı aynı (v2 görünüşü).
- Bitti (07.12, kayit_ayar_0612; commit'ler 1ed3205 önce testler, 8ce96f5 uygulama): "İnsan hızı" sütunu 96 px. Dar pencerede önce not sütunu daralır (en az 160), sonra "Yön kaynağı · model" (en az 180); 1370×724'te satır kaydırmasız sığar. ctest 236/236, 0 uyarı. Sim koşusunun gerçek kayıtlarında hız denemesi "değişti" (ipucunda adımlar), öbürleri "rotadaki gibi". Rapor çalışma arşivi: `kayit_ayar_0612`.

### 06.12.2026 — Simin açılışı ekip için sağlam (sim_acilis)
- [x] **PX4 derlendikten sonra kur.sh:** "Simi aç" simi açmadan önce m06'nın kurulum denetimine bakar (`kur.sh --denetle --json`; yalnız PX4 derlemesi, PX4'e bağlananlar, Gazebo eklentileri). kur.sh'ın düzelteceği bir eksik varsa kur.sh'ı kendisi çalıştırır; Olaylar'da ve Simi aç penceresinde "PX4 yeniden derlenmiş: kur.sh çalıştırılıyor…" (eksik derleme klasöründeyse) ya da "Sim kurulumu eksik: …", sonra sonucu. kur.sh başarısızsa son satırlarını gösterir, simi açmaz. PX4 hiç derlenmemişse simi açmaz, ne yapılacağını söyler. İşaret zaman damgası değil denetimin kendisi: bağın gerçekten olup olmadığına bakar (git pull'la gelen yeni dünya, silinip yeniden kurulan derleme klasörü de yakalanır). **Bitti 07.12 (sac):** `SimLaunch` + `SetupNeed` (sim_launch.h). Düzeltilecek eksik: px4/baglar/eklentiler'deki HATA (kendi "ne yapılmalı"sı kur.sh/sim_kur demiyorsa değil) ya da iki uyarı (make hedefi yok, eklenti kaynaktan eski); ATLANDI uyarısı değil. kur.sh'ın çıktısı `gunluk/kur_<tarih>.log`; bittikten sonra denetim bir kez daha (hâlâ eksikse sarı satır, sim yine açılır). Bütün eksikler derleme klasöründeyse "PX4 yeniden derlenmiş", değilse "Sim kurulumu eksik". Denetim okunamazsa sim yine açılır (sarı satır). Testler: test_sim_launch, senaryo 350, 351; davranış denetimi gerçek kur.sh ile (Follow/…/sim_acilis_0612).
- [x] **Hemen kapanan sim terminali:** terminalin içindeki komut `script` ile çalışır (PX4 yine terminal görür); çıktısı `~/auto_follow_kayitlar/arayuz/gunluk/`'e, çıkış kodu ayrı dosyaya yazılır. Komut PX4 hiç görünmeden biterse Olaylar'da ve Simi aç penceresinde (yeniden açılır) neden görünür: kaç sn sonra, çıkış kodu, günlüğün son satırları. **Bitti 07.12 (sac):** `bash -i -c '<kuyruklar> script -qefc <satır> <günlük>; echo $? > <.cikis>'`; dosyalar `gunluk/sim_terminal_<tarih>.log` ve `.cikis`. PX4 görünmeden ya da görüldükten sonraki 20 sn içinde hatayla biterse "açılamadı" (süreç bulucu saniyede bir bakar): Olaylar'da kırmızı satır, Simi aç denenen seçimlerle yeniden açılır (süre, 0,1 sn altı "hemen"; çıkış kodu; son 6 satır; "Unknown model"de "Simi aç'a yeniden basın"). PX4 çalıştıktan sonra kapanırsa yalnız bilgi satırı. Testler: test_sim_launch, senaryo 352.
- [x] **Kutuların yedek kare boyu:** kamera canlı değilken `frameW/frameH` sabit 2304×1296 değil: son canlı karenin boyu, yoksa arayüzün açtığı simin kamerası, yoksa simin varsayılanı (`SimOpen::DEFAULT_CAMERA`, 1920×1080). **Bitti 07.12 (sac):** son canlı kare, yoksa arayüzün açtığı simin kamerası (yalnız simde), yoksa `simControl.defaultCamera`; arayüz yeni sim açınca önceki kare boyunu unutur. Senaryo 353.
- [x] **Yardım ve README:** simin komutunda `KAMERA_BOYUTU=2304x1296` satırı; Simi aç'ın kur.sh'ı kendisi çalıştırdığı ve hemen kapanan simin nedenini gösterdiği. **Bitti 07.12 (sac):** Yardım'da "Simi aç" bölümü, `KAMERA_BOYUTU=2304x1296 make px4_sitl …` ve `bash tez/sim/kur.sh` satırları; README'de Simi aç'ın denetimi, hemen kapanan terminal, üç sorun giderme satırı.

### 08–12.12.2026 — Sim yardımcıları arayüz kapalıyken de durur (yardimci_dur_0812)
- [x] **Sim kapandı, arayüz kapandı, yardımcılar kaldı (yardimci_0712 → yardimci_dur_0812, ORTA):** arayüz başlattığı üç yardımcıya SIM_PX4_GIDINCE_DUR=10 verir (Launcher'ın yeni environment'ı, yalnız o programa; SELF_STOP_MS = 2 × OWN_WAIT_MS). Arayüz sim'den önce ya da 5 sn içinde kapansa da yardımcılar PX4 gittikten 10–11 sn sonra kendileri durur. Arayüz açıkken önce onun Ctrl+C'si gelir. Seçenek değil değişken: eski Autopilot'un betiği değişkeni yok sayar, bilmediği seçenekte ise açılmazdı. Önce test (9ea1813), sonra kod (4177f62). Öneri 1 (onClosing'de bekleyen kapanış) gerekmedi. Gerçek simde arayüzle uçtan uca denendi (12.12, `yardimci_dur_0812/gercek_sim`): arayüz kapanıp sonra sim kapanınca yardımcılar 10–12 sn'de kendileri durdu.

### 12–13.12.2026 — Blokların girdisi ve çıktısı (giris → giris2 canlı sim)
- [x] Blok girdisi/çıktısı, şema: `katalog.py` (`from`, `carrier`, `hz`, `rule`, `fields`, `live`/`no_live`, `empty`) ve `bicim_denetle`; 6 kart (giris, 12.12)
- [x] Zincirin durumu: `hedef_secici.box`, `bozucu` girdi/çıktı yönü, `gonderici.data`; 8 KB testi geçiyor
- [x] `test_zincir_blok_bicimi.py` (önce test: 08ec452)
- [x] Arayüz `BlockIo` ve `test_block_io`
- [x] Kartta GİRDİ / ÇIKTI, "Biçimi göster"; zincir oklarında lamba ve ipucu; `scenario_block_io`
- [x] Ölçüm: öncesi/sonrası kare süresi ve CPU (rapor)
- [x] Canlı simle deneme (giris2, 13.12): gerçek PX4 + başsız Gazebo + zincir + arayüz. 13 kart, 7 ok; gölge ve etkin kip; zincir ve köprü durdurma; oynatma. Ekran görüntüleri çalışma arşivi: `blok_io_1212`.
- [x] Duran zincirin kartları "mesaj gelmiyor" der: 1,5 sn sonra, `VisionStatusSource::LIVE_MS` ile (önce test bcf911e, düzeltme 0e9d1bc).
- [x] Kartın kısa satırında "evet / hayır" birimi değerden sonra tekrarlanmaz (5fe5877).
- [ ] (KÜÇÜK) Zincir durunca ok 5'in metni "AF_LOS 30/sn" kalıyor (`Pipeline::arrows`: `active`, `flowing`a bakmıyor).
- [ ] (KÜÇÜK) "mesaj gelmiyor: ... (UDP 5610)": `sourceTextOf` portu sabit yazıyor.
- [ ] (KÜÇÜK) İpucunda "ölçülen" yuvanın mesaj hızı: Takip modu girdisinde 50/sn (Kurt'un durumu), Konum kaynağı girdisinde 4/sn.
- [ ] Canlı simde Ahmet'in denemesi ("Kendin dene").


### 13.12.2026 — Arm durumu göstergesi ve canlı 3B yönelim
- [x] **Arm durumu göstergesi:** üst şeritte, bağlantı lambasının sağında; iki kipte ve her görünümde (yapay ufuk kartı kapalıyken de). Mission Planner'ın görünüşü: DISARMED kırmızı (#ff0000), koyu kenarlı (#262728); ARMED arm edildikten sonra 8 sn büyük (26 px), sonra normal (18 px). PX4 bilinmiyorsa gri "—", nedeni ipucunda (HEARTBEAT hiç gelmedi / 3 sn'dir yok / aynı numarayla iki PX4). Önce testler 45f08f3 (eski kodda 16 + 2 denetim düşer), uygulama 77d55fb. Canlı simde disarm → arm → uçuş → iniş → disarm doğrulandı.
- [x] **Canlı 3B yönelim ("Yönelim (3B)"):** Sayılar kartında ayrı gösterge (2×3, Düzenle'den açılır; 2B yapay ufuk değişmedi). AttitudeView3D: yazılımla çizilen X500 V2 (ön kollar kırmızı, Pixhawk oku, kamera, GPS direği, kızaklar). Kovalayan kamera 30° sol-arka, 25° yukarıda; yaw'ı dönen pusula halkası gösterir. PX4'ün ATTITUDE'u her gelişte iletilir (5 Hz özeti beklemez), görünüm yalnız yeni yönelimde çizilir; ölçülen sıklık alt satırda (simde 50/sn). Veri yoksa gri "—", PX4 susarsa gri son değer. Önce testler 9df747a, uygulama 6d231a7, ruff 8e58bf4. Kasmama: 33 ms'yi aşan kare yok, 16 ms'yi aşan kare tabanla aynı düzeyde; 3B açıkken tek çekirdeğin ~%7'si kadar ek yük.
- [ ] Ahmet'in canlı simde denemesi ("Kendin dene").


### 13.12.2026 — Yapay ufuk ve 3B yönelim her açılışta açık
- [x] Önce testler: spec'teki 1–4. ölçütler (eski kodda düşmeli). `numbers_start_1/2/3` ve `numbers_start_old` (önceki sürümün düzen dosyasıyla). Eski kodda 9 + 6 + 6 denetim düştü (74ae69c).
- [x] Uygulama; tam ctest 263/263, derleme uyarısı 0, ruff temiz (5745488). `load()` eksik olanı ilk okumada en üste ekler ve kaydeder. Varsayılan seçim yapay ufuk, 3B ve dört sayı. Güncellenen eski testler ve gerekçeleri spec'te.
- [x] Kare süresi ölçümü (ölçüt 5): offscreen, taban c3ac495 ile 2 + 2 koşu. Sürekli çizimde 16 ve 33 ms'yi aşan kare yok. ATTITUDE 50/sn gelirken tek çekirdeğin ~%7–9'u kadar ek yük var. Yalnız değişince çizimde 50 kare/sn çiziliyor; 8 ms'den geç adım 29–52 (taban 9), en geç adım ikisinde de 10–12 ms.
- [ ] Ahmet'in denemesi ("Kendin dene").

### 14.12.2026 — Blok kartlarının küçük düzeltmeleri
- [x] Önce testler (eski kodda düşmeli): ok 5 zincir durunca; kartta port; ipucunda ucun hızı; duraklayan simde iki kart (d177f25)
- [x] Ok 5 duran zincirde hız yazmıyor: "AF_LOS: durdu" / "AF_LOS: bilgi yok" (ee8430f)
- [x] Port gerçekte dinlenen port (f9d77c8)
- [x] İpucunda her ucun kendi hızı: Takip modu girdisi los_seq'ten; Konum kaynağı ve Dron girdisi "ölçülen —" (5cd7d3f)
- [x] Duraklayan simde "durdu · son değerler" (484ae64'ten, bugünkü koda uyarlanarak; parametre satırı dahil) (9d913e6)
- [x] Bağımsız inceleme (14.12): ENGEL yok, 1 ORTA, 4 KÜÇÜK
- [x] İnceleme testleri önce (b64b310): duraklayan simde ok 5, başlık, K2, K3; losRate kenarları (bugünkü kodda da geçiyor: koruma testi)
- [x] O1: ok 5 göndericinin yuva hızını okur; duraklayan simde "AF_LOS: gitmiyor" (1436ca7)
- [x] "GİRDİ → ÇIKTI" başlığı: "(canlı)" / "(durdu · son değerler)" / "(mesaj gelmiyor)" (561e3d3)
- [x] K2: köprü hız bildirmiyorsa nedeni (6362869); K3: yol C'de parametre satırı (8f135d0); K4: yorumlar (d1e45df)
- [x] Tam ctest 269/269 (17:05), derleme uyarısı 0; Python değişmedi
- [x] Duraklayan simde Vision kartları: kare hızı bildirilmiş ama null ise lamba "yok", başlık "(kare gelmiyor · son değerler)", değerler durur (önce test f6fa2c3, düzeltme bf3ffe8)
- [ ] (m24) Gerçek uçuşta "AF_LOS: durdu" yerine "AF_LOS: bilgi yok" (zincir Pi'de)
- [ ] Canlı simde deneme (Gazebo pause, zinciri durdurma, ayrı port, gerçek los_seq)
- [ ] Ahmet'in denemesi ("Kendin dene")

### 14.12.2026 — Kamera paneli ve başlık düzeltmeleri
- [x] Önce testler (eski kodda düşmeli) (1d9d803): `app_name_once` 1, `camera_shown_rate` 7, `camera_box_edges` 1, `camera_box_edges_ab` 1 denetim düştü.
- [x] Ad bir kez (89958b0): üst şeritten kaldırıldı, pencere başlığı kaldı (QGC gibi). `status_popup_hover`'ın dışarı tıklaması şeridin boş kenarına.
- [x] Başlıkta gösterilen karenin hızı (0b1f2b1): `shownRate`, `shownSlow` (0,8 / 0,9), "30 FPS geliyor · N FPS gösteriliyor (zincirin hızı)". Birim: `test_view`, `test_gz_topics`.
- [x] Kesilen kenar açık (a45fa35): `boxOnPicture` + `BoxEdges`, mor kutu çizgiyle. Aday `21d336d` zincirin kırpılmış kutularında çalışmadığı için kenar kararı kutunun kendi sayılarından. `boxes_replay` uyarlandı.
- [x] Tam ctest 267/267, derleme uyarısı 0. Kare süresi (offscreen, taban 0e43dc0, 2 + 2): sürekli çizimde 16 ms'yi aşan kare yok, kare işi %99 ~1 ms, kötüleşme yok.
- [x] İnceleme sonrası (3 KÜÇÜK):
  - Önce testler (7a34636).
  - K2 (9850794): mor kutu duran kutu için yeniden boyanmıyor. Ground truth açık, insan duruyor: değişince çizimde 52 → 7 kare/sn, CPU %26 → %12.
  - K1 (240d50f): başlıkta neden zincirin paket hızına göre: "(zincirin hızı)" ya da "(arayüz yetişemiyor)".
  - K3: gösterilen hızın uçtan uca testi (`test_gz_topics`).
  - Tam ctest 268/268, uyarı 0.
- [ ] Ahmet'in denemesi ("Kendin dene"): canlı simde coco_onnx ile başlık; kenara çıkan insanın kutusu.

### 15.12.2026 — Uyarlanan kodun kaynak notları
- [x] `mavlink_decoder.cpp`: iki fonksiyonun üstünde kaynak, sürüm, lisans, değişiklik (a762319)
- [x] Arayüz README'si: "Üçüncü taraf kod ve modeller" (a762319)
- [x] Tam ctest 295/295, derleme uyarısı 0 (15.12)
- [ ] (Ekip) Vision'a LICENSE dosyası: repo sorumlusunun kararı

### 15.12.2026 — Süreç izleme, oynatma ve zincir dayanıklılığı
- [x] Süreç bulucu: yalnız python/bash'in çalıştırdığı sim betiği sayılır
- [x] Zincir açılamazsa nedeni ve günlüğü Olaylar'da; açılırken ikinci başlatma reddedilir
- [x] Oynatmada hiçbir kart, kutu ve ok canlı simin değerini göstermez
- [x] Kayıt yazılamayınca zincir ve AF_LOS sürer, bir kez söylenir, durumda kayıt yok
- [x] Sim açılırken ▶ kapalı ve nedenini söyler; açılış düşerse ya da pencere kapanırsa geri gelir, arkada derleme kalmaz
- [x] Zincirin geç cevabı işlenir; blok / model / geri al 45 sn beklenir (vision_ayar da)
- [x] İkinci arayüz "zaten açık" der, birincinin verisi kesilmez
- [x] "Simi aç" metni, Türkçe yerelde ctest, README (libqt5svg5, ekransız test), "Sim yardımcıları (n)"
- [x] Küçükler: geç algılama cevabı, FARKLI kamera, donan kare, deneme adı, UTF-8 preset, pitch ±90°, "PX4 geldi", eksik eklenti, yarım kayıt, kısa suskunluk
- [ ] Küçük bakım: `derle.sh` menü kaydında yol tırnaksız; 20'den çok kutuda `secilen` sırası; `terminalArguments`'ın iki parametreli hâli
- [x] Bağımsız inceleme (20.12): 1 ENGEL, 2 ORTA, 6 KÜÇÜK; yeni kodda ctest 303/306 (chain_controls ve kurt_ayar_yaz yükten, tek başına 3/3 geçer; test_records 2/2 düşer, eski kodda geçer). Python'da 10 yeni test eski kodda düşer, yenide 39/39. Düzeltmeler:
  - [x] E1: ▶ kilidi terminal istemcisini kabuk sanmıyor: isShellOf program adına (bash/sh/dash) bakıyor, "--" içeren argv'yi dışlıyor (e119697, 0e8c8fe). Birim testi + scenario_sim_open_terminal_client (kısa ömürlü istemcili sahte terminal). Gerçek pty deneyi: eski kodda derleme istemci kapanınca 0,4 sn'de öldü, yenide pencere kapanana dek sürdü.
  - [x] O1: Launcher aynı saniyedeki ikinci işe "_2" ekli ayrı günlük açıyor (63eac3d, a78a5d7); test_records 5/5.
  - [x] O2: blok/şablon cevabı yalnız kendi isteğinin kartına yazılıyor (istek numarası; 45 sn'den geç gelen cevap Olaylar'a düşüyor) (d456c07, 96b32fd); scenario_chain_late_answer_other_file.
  - [x] K1: özet yoksa sim_kayit'in nedeni yazılıyor (özet yazılamadı / kayıt başlamadan durduruldu) (27998b0, eaf49f0).
  - [x] K2: H.264 çözücüsü yoksa "avdec_h264" ve "sudo apt install gstreamer1.0-libav" yazılıyor (57ed631, 3aad7fc); scenario_replay_missing_decoder.
  - [x] K4: zincirin sonu yalnız açılış hatası ya da çöküş (Python izi) varsa hata; çalışırken yazılan HATA satırı sayılmıyor, uzun günlüğün başı da okunuyor (d9e6789, 0f0ed5d).
  - [x] K5: aClosedWindowLeavesNothingBehind ve aClosingOneIsWaitedFor koşul bekliyor, karşı taraf gelmezse söylüyor (04acc0d).
  - [x] ruff: arayuz/tests/ikinci_acilis.py temiz (5964f07); Vision kökünde ruff check ve format --check temiz.
  - Sınama (21.12): ctest 309/309, uyarı 0; pytest 490 geçti 2 atlandı; eski kodda (142680e) chain_late_answer, second_opening, replay_missing_plugin, replay_no_live, replay_short_silence, chain_record_stops, chain_start_fails doğru nedenle düştü.
  - Rapor: Follow `3_m06_Simulasyon/Deneme/2026-12-20-surec-duzeltmeleri/rapor.md`
  - Bilinen sınır (düzeltilmedi): derleme 15 dakikadan uzun sürerse ya da arayüz derleme sürerken kapatılıp açılırsa ▶ yeniden açılır (K3); zincir 45 sn beklerken yeniden başlarsa "sınanıyor…" yazısı uzun kalır, yanlış blok gösterilmez (K6).
  - İnceleme raporu: Follow `3_m06_Simulasyon/Deneme/2026-12-20-surec-ve-oynatma-incelemesi/rapor.md`
- [x] Düzeltmelerin kısa bağımsız incelemesi (21.12): birleştirilebilir; ENGEL 0, ORTA 0, KÜÇÜK 4 (2 olası); ctest 309/309, ruff temiz. Rapor: Follow `3_m06_Simulasyon/Deneme/2026-12-21-surec-duzeltmeleri-incelemesi/rapor.md`
  - Kalan küçük: K1 yarım (gerçek `ozet.py` hatası "HATA:" satırı ya da Python izi olarak yazıldığı için "özet yazılamadı" dalına girilmiyor; eski davranış sürüyor). K4 "Durdurmak için Ctrl+C." metnine bağlı: Vision adlandırma görev 1'de önce bu metni zincirin koduyla karşılaştıran test yazılır.

### 20.12.2026 — Blok girdi/çıktısı: verinin adı ve taşıyıcısı
- [x] 1 Test: Python'da 8 yeni test (`tests/test_zincir_blok_bicimi.py`): her uçta `signal` / `link`; okun iki ucunda aynı ad; AF_LOS adı, DEBUG_FLOAT_ARRAY, MAVLink 2, UDP 14540 göndericinin koduyla ve sim profiliyle; TELEM2 / UART pi profiliyle; kamera topic'i profildeki `goruntu_konusu` ile; `signal` en çok 40 karakter. Eski kartlarda 8'i düşer (`cf02e3b`). C++: `test_block_io` 2 yeni test (`379072a`, `58d6a58`).
- [x] 2 Vision'ın 6 kartı: `signal`, `link`, `link_real` (Kamera girdisi: CSI, libcamera; PX4'e gönder çıktısı: MAVLink 2, TELEM2 (UART), m04'te kesinleşecek). Kamera kartının topic'i düzeldi (`/camera` değil, `…/camera_link/sensor/imager/image`). Kod kanıtı: rapor `2026-12-20-girdi-cikti-verisi/rapor.md` (`c6fd5aa`, `1eb2989`, `5ed1f7b`).
- [x] 3 Kart: kapalı uçta önce verinin adı (kalın) · taşıyıcı · hız, sağda lamba; altında canlı değer ve "biçim uygun". "Kimden / Kime" çipleri yalnız "Biçimi göster"de (tıklayınca o kart açılır). Açıkken "Simde / Gerçek uçuşta" satırı (`link_real` varsa). Ok ipucu aynı etiket (gerçek uçuş ortamında `link_real`); konum hattının oku da (Konum kaynağı kartı ad yazınca). Adı olmayan eski kart eskisi gibi (`31f5fd0`). Ayrıca düzeldi: "Biçimi göster" kapanınca uç kutusu boş kalıyordu (Qt 5 Loader'ı eski yüksekliğini bırakmıyor; kapalıyken gizli).
- [x] 4 Önce/sonra resimleri: 13 kart × kapalı / açık × 1920×1080 / 1380×724 ve ok ipucu (`resimler/yan_yana_*`); taşma yok. ctest 305/306 (bilinen `test_records`), pytest 498 geçti, `src` / `tests` ruff temiz, uyarı 0.
- [x] 5 Autopilot'un 7 kartı `signal` / `link` yazıyor (Autopilot `ozellik/m06-girdi-cikti-verisi`: `89c6f957a6`, `fd6c978b91`; pytest 872 + bilinen 1); etiketler PX4 ve sim koduyla karşılaştırıldı.
- [x] 6 Kartın sade hâli (21.12): açılınca yalnız açıklama, tek satırlık girdi / çıktı, seçenekler, ayarlar, durum, metrikler; geri kalanı "Ayrıntılar ▸" (Takip modu'nun adımları, grafiği ve sayaçları; Dron'un canlı sayıları; Yeni blok ve Karşılaştır boştayken). Uyarılar kapalıyken de görünür. En dar pencerede kesik yazı yok (`block_plain_narrow`). ctest 307/308 (bilinen `test_records`), pytest 498 (`2aea84b`, `7ed998e`; resimler `2026-12-20-girdi-cikti-verisi/resimler/sade/`).
- [x] Ahmet'e önce/sonra resmi (21.12): sade kart kabul; "parametreler kalsın" (ayar satırları değişmez).
- [x] Bağımsız inceleme (21.12): ENGEL 0, ORTA 5, KÜÇÜK 8. Birleşmiş dalda ctest 311/311, pytest 498. Rapor: Follow `3_m06_Simulasyon/Deneme/2026-12-21-girdi-cikti-incelemesi/rapor.md`
- [x] 7 İnceleme düzeltmeleri (22.12; önce düşen testle: `fac490f`, `f037bea`; düzeltme `2028c9f`, `37d456a`):
  - [x] "Kendi .py dosyam · tak ▸" satırı tıklanınca Ayrıntılar'ı açar ve Yeni blok kutusuna kayar (O1)
  - [x] Girdi etiketi, biçimi ve lambası çalışan seçeneğe göre: ground truth kutusu ve yönü, Follow Target, video ve kayıttan oynatma (O2). Ok kendi verisini yazar, altına çalışan seçeneğin aldığını ekler (gerekçe spec'te)
  - [x] Takip modu AF_LOS'u reddederken kapalı kartta tek kırmızı satır, nedeniyle; son retten 2 sn sonra gider (O3)
  - [x] `scenario_pipeline`: önizlemeden önce durum mesajı yeniden yollanır (O5)
  - [x] Yan bulgu: en dar pencerede Follow Target'ın "PX4 parametreleri" başlığı kesiliyordu, satıra bölünüyor
  - Testler: `test_block_io` (2 yeni), `test_px4_bridge`, `scenario_block_closed_card` (eski kodda 22 denetim düşer), `test_zincir_blok_bicimi.py` (9 yeni durum)
  - Ertelendi (22.12 kapsam kararı; Follow `Bekleyen_Isler.md` bölüm E): kapalı kartın uyarılarını koruyan senaryo (O4) ve bütün küçükler (K1–K8). Yeni inceleme turu yok.
- [ ] "Kendin dene" (Ahmet)

### 25.12.2026 — Yapay ufuk ve Yönelim (3B) küçüldü
İstek: iki gösterge çok büyük, 3B'nin kenarlarında boşluk var. Neden: ikisi de iki sütun genişliğindeydi; üst üste durup kartın 618 pikselinin 582'sini kaplıyorlardı, 3B çizimi 497 px genişliğindeki yerde 210 px'ti.
- [x] İkisi de bir sütun: yan yana, aynı boyda (551 px'lik kartta 521×288 yerine 258×288); 3B çizimi genişliğin en az %80'i. Bir sütunun 209 px'ten dar olduğu yerde eskisi gibi iki sütun (yoksa ufkun sayıları üst üste biniyor).
- [x] 3B'nin açı yazısı dar yerde iki satır (Heading altta).
- [x] Terminaldeki `NumbersPanel.qml … Binding loop detected for property "width"` uyarısı: ızgaranın genişliği kaydırma çubuğuna, o da ızgaranın ölçülen yüksekliğine bağlıydı; yükseklik artık satır sayısından hesaplanıyor.
- Testler: `scenario_attitude_3d` (yan yana, boşluksuz), `scenario_yapay_ufuk` (yeni boy), `scenario_reopen_2` (döngü uyarısı); ctest 313/313, derleme uyarısı 0.

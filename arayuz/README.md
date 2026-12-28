# Auto-Follow arayüzü

Simi ve ileride gerçek uçuşu tek pencereden izleyen program (yol haritası m20). Qt 5 ve C++ ile yazıldı.
Tasarımı: `agent-os/specs/2026-11-27-m20-genel-arayuz/spec.md`.

## Kurulum (Ubuntu 24.04)

Klasörler herkeste aynıdır: `~/Desktop/Projects/Auto-Follow/Autopilot` ve `~/Desktop/Projects/Auto-Follow/Vision`.
Komutları tek tek çalıştır; biri hata verirse sonrakine geçme.

### 1. Sim (Autopilot)

Autopilot'un `TEZ_README.md` dosyasındaki kurulumu yapın. Arayüzün paketlerini oradaki
`Tools/setup/ubuntu.sh` kurar; **ayrıca yalnız `libqt5svg5` gerekir** (`tez/env/VERSIONS.md`, "Geliştirme araçları"). O olmadan
arayüz yine çalışır ama sol çubuğun ikonları boş kalır.

| Ne için | Paket | Nereden gelir |
|---|---|---|
| Derleme | `cmake`, `ninja-build`, `g++`, `pkg-config` | `ubuntu.sh` |
| Pencere (Qt 5.15) | `qtbase5-dev`, `qtdeclarative5-dev`, `qtquickcontrols2-5-dev`, `qml-module-qtquick*` | `gz-harmonic` ile (zorunlu bağımlılık) |
| Simin kamerası ve konumları | `libgz-transport13-dev`, `libgz-msgs10-dev` | `gz-harmonic` ile (zorunlu bağımlılık) |
| İkonlar (SVG) | `libqt5svg5` | elle: `sudo apt install libqt5svg5` |
| Video | `libgstreamer1.0-dev`, `libgstreamer-plugins-base1.0-dev`, `gstreamer1.0-plugins-base`, `-good`, `-bad`, `gstreamer1.0-libav` | `ubuntu.sh` (`libgstreamer1.0-dev` bağımlılıkla) |

### 2. Vision'ın Python ortamı

Arayüz görüntü zincirini `vision_zinciri` komutuyla başlatır. Bu komutu aşağıdaki **son satır** kurar.

```bash
cd ~/Desktop/Projects/Auto-Follow/Vision
```
```bash
python3 -m venv --system-site-packages .venv
```
```bash
.venv/bin/pip install -r requirements/laptop.txt
```
```bash
.venv/bin/pip install -e . --no-deps
```

`.venv` daha önce kurulduysa ikinci komutu atla. **Yeni bir dala geçtikten sonra son iki komutu yeniden çalıştır.**

Komutun kurulduğunu görmek için:

```bash
.venv/bin/vision_zinciri --help
```

### 3. Arayüzü derlemek

```bash
arayuz/derle.sh
```

Betik programı derler, `auto-follow-arayuz` kısa komutunu kurar ve uygulama menüsüne "Auto-Follow"u ekler. `git pull`'dan ya da dal
değiştirdikten sonra yeniden çalıştır. Sonunda "PATH'te değil" notu çıkarsa oturumu kapatıp aç.

### 4. QGroundControl'de bir kez yapılacak ayar

Arayüz uçuş modunu, motorların durumunu ve Battery değerini QGroundControl'den alır. QGroundControl 5.1.4'te **Application Settings →
Telemetry → MAVLink Forwarding** bölümünde yönlendirmeyi aç, adrese `localhost:14445` yaz. Bu yol tek yönlüdür: arayüz buradan
drona bir şey gönderemez.

## Açmak

```bash
auto-follow-arayuz
```

ya da uygulama menüsünden "Auto-Follow".

Yazılar küçük ya da büyük gelirse: Kurulum → Ayarlar → **Arayüz ölçeği** (%80–200, QGC'deki UI Scaling gibi; yazı, düğme ve
paneller birlikte büyür). Uygula arayüzü kapatıp yeniden açar; sim, zincir ve kayıt sürer. Seçilen yüzde
ekrana sığmıyorsa arayüz sığan en büyüğüyle açılır (Ayarlar satırı söyler; seçim durur). İki ekranda küçük
ekrana sığan ölçek kullanılır: pencere öbür ekrana da taşınabilir. Bir kez denemek için:
`auto-follow-arayuz --olcek 125` (kaydedilmez).

**Kurulum denetimi**'nin üstünde iki reponun dalı, commit'i ve `tez-*` etiketi yazar. İkisi farklı etiketteyse uyarır: bir deneme için iki
repo aynı etikete alınır.

**Simi aç** simi açmadan önce kurulumu denetler (Kurulum denetimi'nin PX4, bağlar ve eklentiler kısmı; hiçbir şey
değiştirmez). PX4 yeniden derlenmişse (`make px4_sitl`) ya da `git pull`'la yeni bir dünya, model ya da eklenti geldiyse
`kur.sh`'ı arayüz kendisi çalıştırır, sonra simi açar. Olaylar'da ve Simi aç penceresinde "PX4 yeniden derlenmiş (…): kur.sh
çalıştırılıyor…", sonra "kur.sh bitti" görünür. kur.sh başarısız olursa sim açılmaz: pencere son satırlarını gösterir (tamamı
`~/auto-follow-kayitlar/arayuz/gunluk/kur_<tarih>.log`). PX4 hiç derlenmemişse sim açılmaz: önce Autopilot klasöründe
`make px4_sitl` çalıştır.

"PX4 SITL" terminali PX4 açılmadan (ya da açılır açılmaz) kapanırsa Simi aç penceresi denenen seçimlerle yeniden açılır ve
nedenini yazar: kaç saniye sonra kapandığı, çıkış kodu ve terminalin son satırları (Olaylar'da da). Terminalin tamamı
`~/auto-follow-kayitlar/arayuz/gunluk/sim_terminal_<tarih>.log` dosyasındadır. Komut terminalde `script` ile çalışır; pxh> ve
Ctrl+C eskisi gibidir.

Simde "Simi aç" sim yardımcılarını da başlatır: `sim_px4_kopru` (Takip modu ve Dron kartları, Mod ▾'da Follow Target),
`sim_kutu_paylas` (Ground truth) ve `sim_konum_paylas` (Konum kaynağı). Ayrı terminal açmak gerekmez. Zaten çalışan ikinci kez
başlatılmaz. Her birini kendi kartındaki Başlat / Durdur düğmesiyle başlatıp durdurabilirsin. Arayüzün açtığı (ya da arayüzden
"Simi kapat" ile kapatılan) sim kapanınca üçü de Ctrl+C ile durur; terminalden açılmış olanlar da (özel seçenekle açtıysan
sonraki simde yeniden kendin aç). Terminalden açılıp terminalden kapatılan simde durmazlar. Günlükleri
`~/auto-follow-kayitlar/arayuz/gunluk/` klasöründedir. `sim_yon_paylas` kendiliğinden başlamaz.

Konum kaynağı kartında **Konum hatası** seçilir: **Gerçekçi (~3 m)** `sim_konum_paylas --seed 1` ile başlatır (telefon GPS'i gibi
hata; betik her başladığında aynı hata dizisi), **Hatasız** `sim_konum_paylas --hata 0` ile. Seçim değişince çalışan betik Ctrl+C ile durur
ve yeni ayarla yeniden başlar (Follow Target sürerken önce onay sorar). Betik çalışırken düğmeler betiğin yayınladığı ayarı gösterir;
betik ayarını henüz yayınlamadıysa "bekleniyor", hiç yayınlamıyorsa "bilinmiyor" yazar. Çalışmıyorsa seçim görünür. Seçim kaydedilmez: arayüz her açılışta Gerçekçi ile
başlar.

Kayıt penceresindeki **Amaç** satırı isteğe bağlıdır; doluysa `sim_kayit <ad> --amac="<metin>"` olur ve Kayıtlar'da denemenin
adının üstüne gelince görünür. Kayıtlar'da seçili denemede `af_log_analiz.txt` varsa (sim_ozet yazar) **Takip analizini aç**
düğmesi görünür. Analiz başarısız olduysa dosya olsa da düğme gizlenir.

## Rota, kamera ve oynatma

- **Rota sekmesi:** listede depodaki rotalar, kendi rotaların (`~/auto-follow-rotalar/`, "kendi" diye yazar) ve **Kalıp…** vardır.
  Kalıp…'ta bir şekil (kare, daire, sekiz, zikzak gibi 16 kalıp) ve boyutu seçilir; `sim_kalip` onu
  `~/auto-follow-rotalar/kalip_<ad>_<boyut>.txt` olarak yazar, sonrası öbür rotalar gibidir. Bölüm kutusuna tıklamak rotayı o bölümün
  başından, altındaki çubuğa tıklamak ya da çubuğu sürükleyip bırakmak o noktadan başlatır (`sim_rota <rota> <bölüm> <yüzde>`).
  Kalan süre panelin üst satırında yazar. Bölümün içinden başlatma ve kalan süre bu sürümün eklentisini ister: çubuk basılmıyorsa
  Autopilot'ta `tez/sim/kur.sh` çalıştırıp simi yeniden aç.
- **Üstten görünüm** insanın yürüyeceği yolun kalan kısmını çizer; rota bitince çizgi silinir.
- **Klavye** panelinde yürüme ve koşu hızı − ve + ile değişir (yürüme 0,3–2 m/s, koşu 2,5–6 m/s).
- **Kumanda** paneli (☰ Paneller → Kumanda stickleri; yalnız simde) QGC'nin sanal kumandası gibidir: solda throttle ve yaw, sağda pitch ve
  roll. "Stickler kapalı"ya basıp aç, fareyle sürükle; bırakınca ortaya döner. PX4 bunu gerçek kumanda sayar: Hold, Mission ya da
  AUTO FOLLOW sürerken stick ani oynarsa Position'a geçer ("Pilot took over using sticks"), yavaş oynarsa mod değişmez. Moda dönmek için
  onu üst çubuktan yeniden seç. Uçuşta stickleri ya da arayüzü kapatırsan PX4 kumanda koptu sayar: 5 sn Hold, sonra Return.
  QGC'nin sanal kumandası aynı anda açık olmasın: PX4 önce geleni dinler.
- **Kareyi kaydet** (kamera panelinin üstünde) o anki kareyi çizimsiz, tam boyutta PNG olarak
  `~/auto-follow-kayitlar/kareler/` klasörüne yazar. Kayıttan oynatırken videonun küçültülmüş karesi kaydedilir.
- **Vision zinciri kartlarında** Gecikme, Her N kare ve Görünen eşiği kaydırıcıyla, zincir çalışırken değişir. Zincir değeri
  almazsa nedeni kaydırıcının altında yazar ve eski değer kalır.
- **Kaydı başka preset'le oynatmak:** Kayıtlar'da "Kayıttan oynat…"ın yanındaki **▾**, kaydı seçtiğin preset'le açar (uçuştaki
  modelin dosyası sende yoksa da işe yarar). Oynatma sürerken Bloklar'daki **Preset ▾** aynı kaydı seçtiğin preset'le, aynı kareden
  yeniden açar; canlı zincire dönmek için önce **Oynatmayı bitir**. Terminalde: `vision_zinciri <deneme klasörü> --taban <preset>`.
- **GPS ve Takip durumu** Değerler'de **✎ Düzenle** listesinden eklenir. GPS uydu sayısını, konum türünü ve HDOP'u gösterir; 6'dan az
  uydu ya da HDOP 2,5'ten büyükse turuncu, 3D konum yoksa kırmızıdır (PX4'ün kendi sınırları). Gerçek uçuşta Durum'da da GPS satırı
  vardır. Takip durumu simde ve kayıtta takip modunun kendi durumunu yazar (PASİF, TAKİP, KAYIP_BEKLE, HOLD isteği); gerçek uçuşta
  yalnız açık ya da kapalı, çünkü PX4 iç durumu MAVLink ile yollamıyor.
- **Kayıttan oynatırken** Değerler'deki Ground Speed, Altitude, Pitch, Battery, GPS gibi değerler denemenin `px4.ulg` dosyasından okunur ve
  "kayıttan" diye yazar. Denemede `px4.ulg` yoksa ya da o anda kayıtta boşluk varsa "—" ve nedeni görünür.

## Kapatmak

Yalnız simde (gerçek uçuşta kapatma eskisi gibidir: hiçbir şey durmaz, soru da sorulmaz):

- **Durum → Sim → Simi kapat**: onay penceresi neyin duracağını sayar. Sırayla durur: kayıt (`sim_kayit` özetini yazana dek
  beklenir), simden beslenen Vision zinciri, PX4 (Ctrl+C), PX4 kapanınca Gazebo (5 sn sonra) ve sim yardımcıları. Her adım
  pencerede ve Olaylar'da görünür. Kayıttan oynatılan zincir durmaz (sime gerek duymaz); ikisi birden çalışıyorsa yalnız
  simden beslenen durur.
- **Arayüzü kapatmak** (pencerenin ×'i ya da yalnız simde Ctrl+Q): arkada bir şey çalışıyorsa "Arkada çalışanlar" sorulur:
  **Hepsini durdur ve kapat** (Enter; yukarıdaki sırayla durdurur, hepsi durunca arayüz kapanır), **Açık bırak ve kapat**
  (eskisi gibi: hiçbiri durmaz), **Vazgeç** (Esc). Hiçbir şey çalışmıyorsa sormadan kapanır. QGC'ye ve terminalden açılmış
  yön göndericisine (`sim_yon_paylas`) dokunulmaz; Kayıtlar'dan başlatılmış `sim_ozet` ve `sim_karsilastir` listede görünür ama durdurulmaz (kendileri biter).
- **Terminal**: arayüzü açtığın terminal kapanırsa ya da orada Ctrl+C'ye basarsan (SIGHUP, SIGINT; `kill` ile SIGTERM)
  arayüz sormadan hepsini aynı sırayla durdurup kapanır. Yarım saniyeden sonra gelen ikinci bir Ctrl+C beklemeden çıkarır (o an
  duranlar yarım kalabilir); terminal kapanırken gelen ikinci SIGHUP sayılmaz.
- Ctrl+C ile süresinde durmayan programa SIGTERM gider (zincir 5 sn, PX4 10 sn, yardımcılar 5 sn; Gazebo PX4'ten 5 sn sonra
  Ctrl+C, 5 sn sonra SIGTERM). Yine durmayan pencerede "durmadı" diye kalır. Kayda hiç SIGTERM gitmez: 120 sn'de bitmezse
  (özetini yazıyor olabilir) dokunulmadan sıradakilere geçilir.
- **Açılışta**: PX4 çalışmıyor ama önceki oturumdan kalan kayıt, zincir ya da sim yardımcısı çalışıyorsa Olaylar'a turuncu bir
  satır düşer ve bir kez sorulur: **Durdur** ya da **Bırak**. Soru açıkken PX4 gelirse (sim terminalden açıldıysa) soru
  kendiliğinden kapanır, hiçbir şey durmaz. Arayüz ölçeği için yeniden açılışta sorulmaz (aynı oturum sürüyor).

Arayüz çökerse (ya da `kill -9`) hiçbir şey durmaz; sonraki açılışta yukarıdaki soru gelir. Arayüzün başlattığı sim yardımcıları
bu durumda da (ya da **Açık bırak ve kapat**tan sonra) PX4'leri kapandıktan 10 sn sonra kendileri durur.

## Modeller

`ground_truth` ile başlayan preset'ler model dosyası istemez. Öbür preset'ler modelleri `~/auto-follow-modeller/` klasöründe arar. Model
dosyaları repoya konmaz (kural 9).

## Testler

```bash
ctest --test-dir arayuz/build
```

Testler ekrana pencere açmaz ama çizim için açık bir masaüstü oturumu ister. Ekransız bir makinede (SSH) `Failed to create OpenGL
context` yazıp düşerler: arayüzün hatası değildir, testleri masaüstündeki bir terminalde çalıştır.

Testler örnek kamera videosunu (`kamera.mkv`) ve telemetri kayıtlarını (`.tlog`) her koşuda `arayuz/build/tests/samples_made/` içinde
üretir; bunlar repoya konmaz (kural 9). Bunun için `ffmpeg` (Autopilot `tez/env/VERSIONS.md`, "Geliştirme araçları") ve `python3`
ile pymavlink 2.4.50 (Autopilot kurulumundaki `tez/env/requirements-lock.txt` adımı) gerekir; ikisi de kurulumda var.

## Sorun giderme

| Belirti | Çözüm |
|---|---|
| `derle.sh`: `Could not find a package configuration file provided by "Qt5"` ya da `"gz-transport13"` | Autopilot'ta `Tools/setup/ubuntu.sh` çalışmamış ya da yarım kalmış: 1. adım |
| `derle.sh`: `gstreamer-1.0`, `gstreamer-app-1.0` ya da `gstreamer-video-1.0` bulunamadı | Aynı: 1. adım |
| Arayüzde "Zincir başlatılamadı" | `vision_zinciri` kurulmamış: 2. adımın son iki komutu. Vision başka bir klasördeyse: Kurulum → Ayarlar |
| Durum'da "PX4 bilgisi yok" | QGroundControl açık mı ve 4. adımdaki ayar yapıldı mı, bak |
| Durum'da "Sim kapalı" | Simi aç: Autopilot klasöründe `make px4_sitl gz_x500_kamera_35_duz_alan` (kamera 2304×1296 için önüne `KAMERA_BOYUTU=2304x1296`, insan boyu için `INSAN_BOYU=1.85`) |
| Olaylar'da "Sim açılamadı: terminaldeki komut … bitti" | Nedeni Simi aç penceresinde: terminalin son satırları. "Unknown model" ise PX4 o açılışta yeniden derlenmiştir: Simi aç'a yeniden bas (arayüz önce kur.sh'ı çalıştırır) |
| Olaylar'da "kur.sh başarısız" | Son satırları Simi aç penceresinde, tamamı `gunluk/kur_<tarih>.log`'da. Autopilot klasöründe `bash tez/sim/kur.sh` ile kendin çalıştırıp çıktısına bak |
| Olaylar'da "sim_px4_kopru başlatılamadı: komut bulunamadı" (ya da `sim_kutu_paylas`, `sim_konum_paylas`, `sim_kayit`, `sim_ozet`, `sim_karsilastir`) | Autopilot klasöründe bir kez `tez/sim/kur.sh` çalıştır. Arayüz bu komutları PATH'te, yoksa `~/.local/bin`'de arar |
| `auto-follow-arayuz: command not found` | Oturumu kapatıp aç ya da `~/.local/bin/auto-follow-arayuz` yaz |

## Üçüncü taraf kod ve modeller

| Ne | Nerede | Kaynak | Lisans |
|---|---|---|---|
| Açıyı −180…180° arasına sarma (`limitAngleToPMPIf`) | `src/mavlink_decoder.cpp` | [QGroundControl](https://github.com/mavlink/qgroundcontrol) v5.1.4, `src/Utilities/Math/QGCMath.cc`; uyarlandı | [Apache-2.0](https://www.apache.org/licenses/LICENSE-2.0) (QGC, Apache-2.0 ya da GPL-3.0 ile dağıtılır) |
| Quaternion'dan roll, pitch, yaw (`quaternionToEuler`) | `src/mavlink_decoder.cpp` | [MAVLink](https://github.com/mavlink/mavlink) C kütüphanesi, `mavlink_conversions.h`; uyarlandı | MIT (üretilen MAVLink kodu) |
| Simdeki insan modeli | Autopilot `tez/sim/models/insan/` | Gazebo Fuel ["actor"](https://app.gazebosim.org/Mingfei/fuel/models/actor), sürüm 1, yazar Mingfei; animasyonları uyarlandı (ayrıntı o klasörün `KAYNAK.md`'sinde) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |

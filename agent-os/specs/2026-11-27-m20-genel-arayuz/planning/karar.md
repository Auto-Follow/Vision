# Genel arayüz: kapsam, yer ve yığın kararı (s2, 27.11.2026)

Bu belge, tasarım belgesindeki yapım sırasının 5. adımının ("Arayüz") hangi yol haritası maddesine bağlanacağını,
kodun nereye gireceğini ve hangi teknolojiyle yazılacağını kararlaştırır. Taslaktır: hiçbir repoya yazılmadı.
Hüseyin H5'i ("arayüz nerede: Vision m20 mi, Autopilot m06 mı?") cevaplayınca ana oturum spec klasörünü ilgili
reponun `agent-os/specs/` altına taşır (§3'teki tabloya göre).

Dayanaklar: `agent-os/product/` (mission, roadmap m06/m17/m20/m24, tech-stack §7 "Karar bekliyor"), çatı `CLAUDE.md`
(kural 4, 7, 9, 10, 11), çalışma arşivi: `devir.md` bölüm 000 (Hüseyin'in 23.11 istekleri), tasarım belgesi
çalışma arşivi: `m06_Bloklar_ve_Arayuz_Tasarimi.pdf` (Bölüm 1–3, 7–11, H1–H16), `Bloklar_Arastirmasi/kararlar.md` (K1, K5–K7),
`a4_arayuz/rapor.md`, `u1_arayuz_iskelet/rapor.md` (+ `ekran/`, `src/`, `qml/`), asıl daldaki
`agent-os/specs/2026-11-16-m06-sim-v2/panel.md` (v10), komşu taslaklar (`Deneme/vision_zinciri_spec/`,
`Deneme/kayit/spec_md_notu.md`, `Deneme/insan_boyu/rapor.md`, kt'nin `sim_kutu_paylas`'su).

## 1. Karar (kısa)

| Konu | Karar |
|---|---|
| Yol haritası maddesi | **Tek spec, m20.** Klasör `2026-11-27-m20-genel-arayuz`, dal `ozellik/m20-genel-arayuz`, PR `[M20] Genel arayüz (sim ve gerçek uçuş)`, commit öneki klasör adı. |
| m24 | **Ayrı ve sonra.** m24 bir donanım ve yöntem kararıdır (görüntü aktarımı, "Karar bekliyor"); doğrulaması bench ve uçuş ister. Arayüzdeki payı yalnız görüntü kaynağının ve durum adresinin ayarıdır; m20 bu ayarları kurar ve gerçek kipi kayıttan oynatılan veriyle sınar. |
| m06 ile sınır | m06 simin **üreticileridir** (insan eklentisi, rotalar, konular, `sim_*` komutları, `INSAN_BOYU`, `sim_kutu_paylas`). Arayüz onları okur ve çağırır, yeniden yazmaz. `panel.md` (m06'nın v10 sim paneli) yerini bu spec'e bırakır. |
| Yer (H5) | Önerimiz **Vision, `arayuz/` klasörü** (Python paketinin `src/`'si değil). Autopilot cevabında değişenler §3'te. |
| Yığın | **Qt Quick 5.15.13, C++ + QML** (kurulu, yeni paket yok); u1 prototipinin ölçümüne dayanır (§4). |
| Prototip | u1'in C++ sınıfları ve QML'i taşınır; kod içi adlar İngilizceye çevrilir, eksikleri tamamlanır (§5). |
| Simde mod düğmesi | Kalkış, İniş, AUTO FOLLOW, Hold `px4-commander` ile (pxh> denkliği); Follow Target arayüzün simdeki kendi MAVLink bağlantısından (`.post` kancası, m06'ya Ö4); o yokken "QGC'den seçin" (§5a). |
| İş | 8 görev grubu, ~8,5 iş günü (§9). Asıl dala yalnız tasarım onayından ve H5'ten sonra (K9). |

## 2. Kapsam: hangi yol haritası maddesi

| Madde | Yol haritası metni (kısa) | Bu işle ilişkisi |
|---|---|---|
| **m20** (S, Vision) | "Telemetri QGC'de, kamera görüntüsü ve takip bilgisi (algılama kutusu, hedef vektörü, durum) yer istasyonu bilgisayarında izlenir. Doğrulama: uçtan uca SITL senaryosu sırasında canlı gözlenir." | **Bu spec.** Genel arayüzün kendisi. |
| m24 (M, Vision) | "Görüntü aktarımı için donanım ve yöntem seçilir; bench ve uçuşta izlenir; gecikme ve kopma ölçülür." | Sonra, ayrı spec. Arayüzde yalnız kaynak ayarı ("Varsayımlar"). |
| m06 (M, Çatı spec / Autopilot) | Sim kamera ve hareketli insan hedefi | Üretici taraf. Arayüzün ihtiyacı olan iki küçük ek m06'ya öneri (Ö3 / A2 rota kataloğu, Ö4 / A4 sim bağlantısı). |
| m17 (M) | Test ve ölçüm altyapısı | `sim_kayit`, `ozet`, `karsilastir` (k2'nin taslağı m06 dalında). Arayüz yalnız başlatır ve sonucu açar. |
| m08 / m11 / m12 (Vision) | Algılama, seçim, gönderme (s1'in taslakları) | Arayüz zincirle yalnız UDP 5610 (durum) ve 5611 (ayar) üzerinden konuşur. |
| m18 | Uçtan uca SITL | m20'nin doğrulaması onun senaryosunda gözlenir; m18 bitmeden yerel deneme dalıyla (H20). |

Değerlendirilen seçenekler:

| Seçenek | Artı | Eksi | Sonuç |
|---|---|---|---|
| **A. Tek spec, m20** | Kural 11'e birebir; Hüseyin'in "genel arayüz"ü tek uygulama, tek numara; görev grupları zaten küçük commit'ler | m20'nin "(simülasyon)" başlığını ve "S" eforunu aşıyor (H20) | **alındı** |
| B. m20 + m24 tek spec | Gerçek kip baştan tam | m24 donanım kararı bekliyor; doğrulaması uçuş ister; m20'yi aylarca açık tutar | alınmadı |
| C. m20'yi iki spec'e bölmek (iskelet / Bloklar) | Daha küçük PR | İkisi aynı numara: kural 11 tek numarada tek dal ister; Bloklar iskeletsiz denenemez | alınmadı |
| D. Sim panelleri m06'da (`panel.md`), genel kısım m20'de | `panel.md` korunur | İki uygulama ya da iki repoda tek uygulamanın parçaları; Hüseyin "tek, genel arayüz" dedi | alınmadı |

**m06 ile sınır (ayrıntı):**

| Ne | Kimin | Arayüz ne yapar |
|---|---|---|
| İnsan eklentisi, rotalar, `cmd_yon`, `/model/insan/bolum`, `/model/insan/boy` | m06 | okur, komut gönderir (rota başlat, klavye) |
| `sim_yon_paylas`, `sim_konum_paylas`, `sim_kutu_paylas`, `sim_rota`, `sim_dur` | m06 | adıyla başlatır / durdurur (süreç yuvaları) |
| `sim_kayit`, `ozet`, `karsilastir` | m06 dalında (k2), yol haritasında m17 | adıyla başlatır, çıktısını açar |
| `INSAN_BOYU` | m06 (b1) | simi açarken komutun önüne koyar |
| Rota kataloğunun duyurulması (yeni) | m06'ya öneri Ö3 | okur |
| Arayüzün simdeki MAVLink bağlantısı (`22001_gz_x500_kamera_35.post`, yeni) | m06'ya öneri Ö4 | yalnız Follow Target komutu gönderir (§5a) |
| Kalıplar, hız çarpanı, rotanın yalnız seçili bölümünü yürütmek (`panel.md`) | m06 (yok) | m20'de yok; eklentide yapılınca panele eklenir |
| `panel.md` (v10 tasarımı) | m06 → **m20'ye geçer** | Ana oturum taşırken `panel.md`'nin başına "yerini m20 spec'i aldı" notu |

## 3. Yer: H5'in iki cevabı

Önerimiz **Vision m20**. Gerekçe: (1) yol haritası m20 ve m24'ü Vision'a koyuyor; (2) gerçek uçuşta yer
bilgisayarında PX4 kaynak ağacı (alt modülleriyle birkaç GB) olmadan çalışmalı; (3) arayüzün en çok konuştuğu taraf
Vision zinciri (durum 5610, ayar 5611, tarifler `config/tarifler/`); (4) m24'ün Pi tarafı da Vision'da.
Bedeli: Python reposuna C++ girer (ayrı CI işi gerekir, H18); Pi'ye klonlanan Vision'da kullanılmayan ~0,3 MB kod durur
(Pi'de derlenmez, çalışmaz).

| Ne | H5 = **Vision m20** (öneri) | H5 = Autopilot m06 |
|---|---|---|
| Spec klasörü | `Vision/agent-os/specs/2026-11-27-m20-genel-arayuz/` | `Autopilot/agent-os/specs/2026-11-27-m06-genel-arayuz/` (numara m06 olur; klasör, dal, commit öneki yeniden adlanır) |
| Dal / PR | `ozellik/m20-genel-arayuz`, `[M20] …` | `ozellik/m06-genel-arayuz`, `[M06] …` (ya da `ozellik/m06-sim-v2`'nin içinde yeni adımlar) |
| Kod klasörü | `Vision/arayuz/` (CMake projesi; `src/vision/` Python paketine karışmaz) | `Autopilot/tez/arayuz/` (`tez/` kilit listesinde serbest) |
| Derleme | `arayuz/derle.sh` → `arayuz/build/af_arayuz` | `tez/sim/kur.sh` derler (eklenti gibi) |
| Kısa komut | `derle.sh` `~/.local/bin/af_arayuz` bağını kurar | `kur.sh` bağı kurar (öbür `sim_*` komutları gibi) |
| CI | Vision'a yeni iş `arayuz` (Ubuntu 24.04, apt Qt/GStreamer; gz paketleri H18) | Autopilot'a yeni iş; `derleme-sitl` işine eklenirse PX4 CI'sı uzar |
| Vision komutları (`vision_zinciri`, `vision_ayar`) | aynı repo: `<Vision kökü>/.venv/bin/` | Ayarlardaki Vision klasörü (kullanıcı seçer; `../` yok) |
| Autopilot komutları (`sim_*`, `ozet`, `karsilastir`) | adıyla, `PATH`'ten (`kur.sh`'ın `~/.local/bin` bağları) | aynı repo |
| Simi açmak (`make px4_sitl …`) | Ayarlardaki Autopilot klasörü (varsayılan `~/Desktop/Projects/Auto-Follow/Autopilot`; worktree seçilebilir) | aynı |
| `px4-commander` | Çalışan PX4'ün kendi klasöründen (`/proc/<pid>/exe` yanı) | aynı |
| Rota kataloğu | Simin duyurduğu konu (Ö3); yoksa ayarlardaki Autopilot klasörünün `rotalar/` dosyaları | Repodaki `rotalar/` dosyaları (ama worktree'de açılan sim için yine konu daha doğru) |
| Sürümler (kural 4) | Autopilot'ta yalnız `VERSIONS.md`'yi değiştiren ayrı PR (`ozellik/m20-genel-arayuz`), Vision PR'ına bağlı | Aynı PR'ın içinde |
| Kural 7 | `arayuz/` Autopilot'a dosya yoluyla başvurmaz; yalnız süreç adı, kullanıcının seçtiği klasör ve mesaj | `tez/arayuz/` Vision'a dosya yoluyla başvurmaz; aynı ilke |
| Gerçek uçuş bilgisayarında gereken | Vision klonu + derleme | Autopilot klonu (alt modüllerle) + derleme |

Her iki cevapta değişmeyen: spec'in içeriği, görev grupları, ölçütler, Varsayımlar. Taşınırken yalnız yollar, numara ve
komut adları değişir (bu belge ve `tasks.md`'nin "Genel Bakış"ı).

## 4. Yığın: Qt Quick 5.15.13 (C++ + QML) ve alternatifleri

**Ölçüm dayanağı (u1, 24.11, gerçek sim + PX4, kamera akarken):** pencere iş parçacığının en kötü gecikmesi
9,8–13,0 ms (ölçüt < 20 ms; kenar sürüklenirken dahil); kare işi %99'da 3,6–7,3 ms, en kötü 11,2 ms; kamera karesi
ekrana ortanca ~10 ms; 16,7 ms'yi aşan kare aralığı ~5 700 karede 7, 33 ms'yi aşan yok. Sim hızı (iç içe A/B, makine
boşken): arayüzsüz 1,000, arayüz gz-transport'la 1,000 / 0,999, H.264 ile 0,999 / 0,999; makine yüklüyken
(yük ortalaması ~6,5) gz yolunda 0,910. Gazebo'nun işlemcisi kimse dinlemezken %340, arayüz kamerayı alırken %394.
Daha önce (22.11) aynı ekranda Qt Quick 144 yenileme/sn ve en çok 11 ms, Tkinter 54/sn ve sürüklerken 86 ms.

| Seçenek | Artı | Eksi | Sonuç |
|---|---|---|---|
| **A. Qt Quick 5.15.13, C++ + QML (apt)** | Kurulu, yeni paket yok; `VERSIONS.md`'de satırı var; ölçüldü (yukarıda); QGC ve Gazebo'nun arayüzü de Qt Quick; çalışan iskelet var (4 763 satır); ekran dışı (`offscreen`) sınanabiliyor | C++ yazmak gerekir; Qt 5.15'in üretici desteği bitti (Ubuntu 24.04 paketleri bakımda; tarih doğrulanmadı) | **alındı** |
| B. PySide6 6.12 + QML (pip) | Python: ekibin dili | 84 MB yeni paket, `VERSIONS.md`/requirements; Python GIL'i kare çözerken pencereyi kasabilir; ölçülmedi; iskelet yeniden yazılır | alınmadı |
| C. PyQt5 5.15.10 (apt) + QML | Python, apt | ~19 MB yeni paket; aynı GIL riski; GPL | alınmadı |
| D. PyQt6 (pip) | Python, Qt 6 | Yeni paket, GPL, aynı GIL riski | alınmadı |
| E. Qt 6 (C++, apt 6.4.2) | Daha yeni Qt | Kurulu değil; yeni paket takımı; kazancı bu iş için yok; QML büyük ölçüde taşınabilir: ileride geçiş yolu açık | alınmadı |
| F. Qt Widgets + QDockWidget (C++) | Hazır yuva, sürükle-sekmele, `saveState` | Görünüş QGC'den uzak; `panel.md`'nin davranışı yok; çizim ve video katmanları zahmetli | alınmadı |
| G. GTK 4 (PyGObject ya da gtkmm) | Ubuntu'nun yerli görünüşü ve dosya penceresi kendiliğinden | gtkmm geliştirme paketleri kurulu değil; Python yolunda GIL; panel yuvası hazır değil; denenmedi | alınmadı |
| H. Dear ImGui (C++ ya da imgui-bundle) | Çok hızlı, yuvalama var | Yeni paket; görünüş Ubuntu'ya ve QGC'ye uzak; yerli dosya penceresi yok; "herkese uygun" sade görünüş zor | alınmadı |
| I. Kivy, Flet, Dear PyGui, Toga | Python | Yeni paketler, ölçülmedi, yerli dosya penceresi ve yuvalama zayıf | alınmadı |
| J. QGC eklentisi / QGC'nin özel derlemesi | Tek pencere | QGC'yi Qt 6.8 ile kaynaktan derlemek, sabit AppImage v5.1.4'ü bırakmak; çok ağır | alınmadı |
| K. Gazebo GUI eklentisi (gz-gui 8) | Sahneye erişim | Gerçek uçuşta Gazebo yok: genel arayüz olamaz; Ahmet "Gazebo penceresi ayrı kalsın" dedi | alınmadı |
| L. Tarayıcı sayfası / Electron | Kolay çizim | Ahmet istemiyor (yerel pencere; bellek "arayüz kasmamalı"); Electron da tarayıcıdır + node paketleri | alınmadı |
| M. Tkinter | Kurulu | Ölçüldü: 54 yenileme/sn, sürüklerken 86 ms (`panel.md`) | alınmadı |
| N. rqt / ROS 2 | Hazır araçlar | ROS 2 kullanılmıyor (taslak karar) | alınmadı |
| O. PlotJuggler, Foxglove, Rerun | Hazır görüntüleyiciler | Yalnız gösterir; blok, model, sim denetimi yok; Foxglove kapalı kaynak (a3) | alınmadı (PlotJuggler karşılaştırmada kullanılır) |

Yığının parçaları (hepsi kurulu): Qt Quick + Quick Controls 2 + QtDBus (masaüstü portalının dosya penceresi) + QtNetwork
(UDP) + QtTest (sınamalar); gz-transport13 / gz-msgs10 (sim kaynakları); GStreamer 1.24.2 (H.264 görüntü yolu); CMake +
Ninja. Python paketi yok.

## 5. u1 prototipinden ne alınır, ne değişir

| u1'de | Ne olur |
|---|---|
| C++: `KameraKaynagi` (gz abone, ayrı işçi, yarım boy, yalnız en yeni kare; H.264 seçeneği), `KameraOgesi`, `SimDurumu` (stats, ▶ ❚❚ ▸\|), `SahneKaynagi` (konumlar, bölüm), `MavlinkKaynagi` (elle çözücü, CRC, v1/v2, imzalı), `DurumKaynagi` (5610), `Px4Komutu`, `PortalDosyaSecici`, `ModelDenetci`, `Duzen`, `TarifYazici`, `Olcum`, `Surucu` (senaryo) | **Taşınır**, kod içi adlar İngilizceye çevrilir (Ahmet'in genel kuralı ve `tez/sim` geleneği: adlar İngilizce, ekrandaki yazı Türkçe). Mantık korunur. |
| QML: 20 dosya (üst şerit, Durum lambası, kenar çubuğu, Paneller menüsü, panel çerçevesi, kamera, Sayılar, Üstten, alt yuva, Bloklar, Rota) | Taşınır; görünüş aynı kalır (v11a + v11b'nin zincir + ayarlar ikilisi, v2 renkleri). |
| Senaryo sürücüsü, ekran dışı çalıştırma, sahte kamera / MAVLink / Vision vericileri, ölçüm betikleri (`olc.sh`, `sim_olc_ab2.sh`, `gz_islemci.sh`) | Sınama ve ölçüm altyapısı olur (ctest + `arayuz/olcum/`). |
| Uçuş modu adı sabit (`11 = AUTO FOLLOW`) | `AVAILABLE_MODES`'tan okunur (PX4 v1.17'de akış var: `src/modules/mavlink/streams/AVAILABLE_MODES.hpp`). |
| "Uygula" yalnız Olaylar'a yazıyor | Ayar kanalına (5611) istek gönderir; zinciri `vision_zinciri <tarif>` ile başlatır. |
| Rota dosyalarını Autopilot yolundan okuyor | Simin duyurduğu katalog (Ö3); yoksa ayarlardaki Autopilot klasörü. |
| "Kadrajda mı" (kalça noktası kaba) | "Görünen kısım": `sim_kutu_paylas`'nun karedeki gerçek payı (`/model/insan/kutu`). |
| `ModelDenetci` (uzantı + ilk baytlar) | **Ön denetim** olarak kalır (anında kırmızı); son söz zincirin cevabıdır (m08'in 6 adımlı denetimi). |
| `px4-commander` yolu verilen klasörden | Çalışan PX4'ün kendi klasöründen bulunur (worktree'de açılan simde de doğru). |
| Kalkış/İniş var, mod düğmesi yok | Mod düğmesi eklenir (yalnız sim): AUTO FOLLOW = `commander mode ext1`, Hold = `commander mode auto:loiter`, Follow Target = arayüzün simdeki kendi MAVLink bağlantısından `DO_SET_MODE 1 4 8` (§5a). |
| Yok | Simi açma/kapama, yetim Gazebo koruması, Kayıtlar paneli, Klavye paneli, Sayılar'ın "Düzenle"si, süreç yuvaları (yön/konum kaynağı), gölge ↔ etkin, gerçek kipte görüntü ve durum adresi ayarı, 1366 × 768 düzeni, tuş → hareket ölçümü. |
| Alınmayan | Scratchpad'teki derleme yolları; Türkçe kod içi adlar; QML'deki "binding loop" uyarısı (düzeltilir). |

## 5a. Simde mod düğmesi: Follow Target nasıl seçilir

Hüseyin "her şeyi arayüzden" dedi; K6 simde panelde mod düğmesi öngörüyor. Gerçek uçuşta mod düğmesi yok (H6), bu
bölüm yalnız sim kipini ilgilendirir. Üç mod gerekiyor: AUTO FOLLOW (Kurt), Follow Target (PX4), Hold.

**Kaynaktan bulunanlar** (PX4 v1.17.0, bu repoda okundu; sim açılmadı):
1. `commander mode` yalnız şunları tanır: `manual, altctl, posctl, position:slow, altitude_cruise, auto:mission,
   auto:loiter, auto:rtl, acro, offboard, stabilized, auto:takeoff, auto:land, auto:precland, ext1`
   (`src/modules/commander/Commander.cpp:370-419`, kullanım satırı `:3053`). **AUTO FOLLOW** Kurt'un modülünün ilk dış
   modu olarak kaydoluyor (açılışta "mode 'AUTO FOLLOW' registered: nav_state 23"; 23 = `EXTERNAL1`) → `commander mode
   ext1` onu seçer. **Hold** = `auto:loiter`. **Follow Target** listede yok; PX4 onu yalnız MAVLink komutuyla alır:
   `MAV_CMD_DO_SET_MODE` (ana mod 4 = AUTO, alt mod 8 = FOLLOW_TARGET; `Commander.cpp:855-856`). Kılavuzdaki MAVProxy
   satırı (`long DO_SET_MODE 1 4 8`) ve k2'nin `Deneme/kayit/betikler/pilot.py`'si (satır 12 bağlantı, 16 mod
   tablosu `"ft": (4, 8)`, 29 `command_long_send`) bunu yapıyor.
2. **PX4'ün UDP bağlantısı karşı adresi bir kez bağlar.** Açılışta karşı adres `127.0.0.1:<-o portu>`
   (`mavlink_main.cpp:1005-1010`); ilk paket gelince, karşı adres henüz "başlatılmamış"sa ve 127.0.0.1 ise, **o paketin
   gönderildiği adres ve port** karşı adres olur ve bir daha değişmez (`mavlink_receiver.cpp:3203-3216`: blok yalnız
   `!get_client_source_initialized()` iken çalışır). Sonra başka bir porttan gelen paketler yine işlenir
   (`:3224`), ama PX4'ün bütün yanıtları ve akışları ilk gönderene gider.
3. PX4 bir bağlantıyı **yer istasyonu** olarak, o bağlantıdan gelen `HEARTBEAT`'in türü `MAV_TYPE_GCS` ise sayar
   (`mavlink_receiver.cpp:2154-2164`, `:2923`); commander veri bağı kaybını bu kalp atışından izler
   (`Commander.cpp:2780-2792`, `:2848-2849`, `COM_DL_LOSS_T`).
4. SITL'in MAVLink bağlantıları `px4-rc.mavlink`'te: yer istasyonu (yerel 18570, karşı 14550 = QGC), onboard
   (yerel 14580, karşı 14540 = `sim_yon_paylas` / Vision zinciri / Kurt'un göndericisi), yük (14280 → 14030 = `sim_konum_paylas`),
   gimbal (13030 → 13280). Kanal sınırı 6 (`mavlink_bridge_header.h:58-62`): 4 dolu, 2 boş.
5. Airframe'in kendi kancası: rcS, `px4-rc.mavlink`'ten **sonra** `<airframe dosyası>.post` varsa onu çalıştırır
   (`init.d-posix/rcS:363`); noktalı dosyaları airframe saymaz (`:218-227`). PX4'ün kendi ağacında 4 `.post` var
   (hepsi gazebo-classic). `kur.sh` `tez/sim/airframes/*`'ın hepsini bağladığı için `.post` da bağlanır.

**Seçenekler:**

| # | Yol | Artı | Eksi / risk | Sonuç |
|---|---|---|---|---|
| a | **Arayüze simde ayrı bir MAVLink bağlantısı**: `tez/sim/airframes/22001_gz_x500_kamera_35.post` (yeni, kilitli değil; m06) içinde bir `mavlink start -x -u <yerel> -r 10000 -m minimal -o <karşı>`; arayüz `<karşı>` portuna bağlanır (`udpin` gibi, sabit port), Follow Target için `DO_SET_MODE 1 4 8` gönderir, `COMMAND_ACK`'i okur | Port kimseyle paylaşılmaz: 2. maddedeki bağlanma yalnız arayüze olur, `sim_yon_paylas`, zincir ve QGC etkilenmez; PX4'ün standart kancası; kilitli dosya yok; komutun kabul/ret cevabı ekranda ("PX4 reddetti: …") | m06'ya bir dosya (A4); arayüze ~60 satır C++ (COMMAND_LONG kodlama; çözücü u1'de var) + test; bir MAVLink kanalı daha (6'nın 5'i); CMake'in `*_gz_*` deseni (`gz_bridge/CMakeLists.txt:41,99`) `.post`'tan da `make` hedefi üretir (`gz_x500_kamera_35.post_…`; zararsız ama listede görünür; denenmedi); simde denenmedi (4. görev grubunda denenir) | **alındı** (öneri) |
| b | Var olan onboard portu: arayüz PX4'ün 14580'ine gönderir | Yeni dosya yok | **Kaynakla doğrulanan risk (madde 2):** arayüz `sim_yon_paylas` / zincirden önce bir paket gönderirse PX4'ün karşı adresi arayüze bağlanır ve PX4 sim yeniden açılana kadar 14540'a hiç göndermez: zincirin "PX4'ün kalp atışını 5 sn bekle" adımı (m12 G7) düşer, etkin kipe geçilemez; `udpin` ile bağlanan yeni bir `sim_yon_paylas` hedef adresini öğrenemez. Sonra gönderirse komut işlenir ama `COMMAND_ACK` zincire gider, arayüze değil. Sonuç sıraya bağlı: kırılgan | alınmadı |
| c | Yalnız QGC: Follow Target QGC'nin mod listesinden | Sıfır yeni parça; simde QGC zaten açık (kalkış için şart) | "Her şey arayüzden" isteği bir modda karşılanmaz; kullanıcı AUTO FOLLOW'u arayüzden, Follow Target'ı QGC'den seçer (tutarsız) | (a) gelene kadar **yedek**: düğme "QGC'den seçin" der |
| d | Yer istasyonu portu 18570 (QGC'nin bağlantısı) | Yeni dosya yok | (b)'nin aynı riski daha kötüsü: arayüz QGC'den önce gönderirse PX4 QGC'ye hiç telemetri göndermez | alınmadı |
| e | Yük portu 14280 (`sim_konum_paylas`) ya da gimbal portu 13030 | Yeni dosya yok | (b)'nin aynı bağlanma riski (`sim_konum_paylas` hedefini öğrenemez → Follow Target'ın konumu kesilir); bağlantının anlamı da yanlış | alınmadı |
| f | Bütün modları (AUTO FOLLOW, Hold) ve kalkış/inişi de (a)'nın bağlantısından MAVLink ile | Tek yol, hepsinde kabul/ret cevabı | K6'nın "pxh>'te `commander takeoff` ile aynı" denkliği kaybolur; (a) yokken hiçbiri çalışmaz | alınmadı: commander'ın yapabildiği commander'la |

**Karar (öneri; A4 Ahmet'in onayına bağlı):** Kalkış, İniş, AUTO FOLLOW (`ext1`) ve Hold (`auto:loiter`) PX4'ün
`px4-commander`'ıyla (pxh> denkliği korunur, port gerekmez); Follow Target (a)'nın bağlantısıyla. (a)'nın dosyası
yokken (port cevap vermiyor) Follow Target satırı "QGC'den seçin" der (c). Bağlantının kuralları:

- Arayüz bu bağlantıdan **kalp atışı göndermez** (madde 3): göndersaydı PX4 onu yer istasyonu sayar, arayüz kapanınca
  (QGC de kapalıysa) veri bağı kaybı failsafe'i çalışırdı; "arayüz çökerse iş sürer" kuralı bozulurdu. Ayrıca QGC'siz
  arm etmenin kapısı açılırdı (bugün PX4 QGC'siz arm etmiyor; kalkış için QGC şartı aynen kalır).
- Arayüz sabit portta dinler (yeniden açılınca aynı adres: madde 2'deki bağlanma hep arayüzün kendisine olur).
- Kaynak sistem/bileşen numarası QGC'ninkinden (255/190) ve zincirinkinden (1/191) farklı (öneri 254/190).
- PX4 durumu yine QGC'nin yönlendirmesinden okunur (H17): bu bağlantı yalnız Follow Target komutu ve cevabı içindir;
  gerçek uçuşta yoktur.
- Port numaraları öneri (m06 belirler): yerel `14620 + örnek`, karşı `14630 + örnek` (SITL'in kullandığı 13030,
  13280, 14030, 14280, 14540–14589, 14550, 18570+ ile ve QGC'nin 14445'iyle çakışmaz).

## 6. Komşu taslaklarla sözleşme ve onlara öneriler

Arayüzün komşularla bütün bağı (ayrıntısı spec'in "Varsayımlar"ında):

| Komşu | Arayüzün kullandığı | Kaynak |
|---|---|---|
| m12 (s1) | Durum JSON UDP 5610 (alanlar: `surum, t_kare, kare_no, profil, tarif, kip, bloklar, kutular, secilen, yon, hedef_var, karar, seq, yas_ms, sureler, sayaclar, ayarlar, px4, kamera, hata, son_olay`); ayar kanalı UDP 5611 (`durum`, `ayar`, `kip`, `blok`; cevap `{tamam, mesaj, ayarlar}`); `vision_zinciri <tarif>` (`--etkin`, `--profil`, `--kayit`) | m12 spec G1, G8 |
| m08 (s1) | Ayar kanalında `model` ve `ayar guven`; profil uzantı kuralları (`sim`: `.onnx` `.pt`; `pi`: `.onnx`; `.hef` henüz yok) | m08 spec G4–G6 |
| m11 (s1) | Yalnız tarifteki `hedef_secici` alanı; tıklayarak hedef seçme m20'nin bu sürümünde yok | m11 spec "Out of Scope" |
| k2 (kayıt) | `sim_kayit [ad]` (Ctrl+C = SIGINT ile durur, kendisi `ozet` çalıştırır), `ozet [deneme]`, `karsilastir [d1] [d2]`; klasör `~/auto_follow_kayitlar/denemeler/<tarih>_<saat>_<ad>/`, kayıt sürerken `denemeler/aktif` bağı; karşılaştırma çıktısı `~/auto_follow_kayitlar/karsilastirmalar/<ad1>__<ad2>/` (`rapor.html/.pdf`, `yan_yana.mp4`, `plotjuggler_karsilastir.xml`) | `kayit/spec_md_notu.md`; `deney/m06-kayit` (`485d4f23f5`) |
| b1 (insan boyu) | `INSAN_BOYU=<m>` (1,50–2,00, nokta ya da virgül); boy `/model/insan/boy` (`gz.msgs.Double`, saniyede bir) | `insan_boyu/rapor.md`; `deney/m06-insan-boyu` |
| kt (`sim_kutu_paylas`) | `/model/insan/kutu` (`gz.msgs.Float_V`: `[u_min, v_min, u_max, v_max, gorunen]`, başlık damgası = karenin sim saati; boşsa kutu yok) | `deney/m06-sim-kutu` (`a2c5a481f9`) |
| m06 (asıl dal) | `/model/insan/rota`, `/model/insan/bolum`, `/model/insan/cmd_yon`, `/world/duz_alan/{control,stats,clock,pose/info}`, kamera konusu; `kur.sh`'ın `~/.local/bin` bağları | asıl dal `ee12a312f3` |

**Komşu taslaklara öneriler** (karar ana oturumun; arayüz bunlar olmadan da çalışır, olmayınca ne olacağı yazılı):

| # | Kime | Öneri | Neden | Yoksa arayüz |
|---|---|---|---|---|
| Ö1 | m12 | Ayar kanalına `{"komut": "kayit", "klasor": "<yol>" \| null}`: zincir CSV'lerini kapatıp yeni klasörde açar | Kayıt başlarken çalışan zincir yeniden başlamadan aynı deneme klasörüne yazsın (etkin kipte yeniden başlamak takibi keser) | "Zincirin kaydı bu denemeye girmez; girmesi için zinciri yeniden başlat" uyarısı |
| Ö2 | m12 | Sim profilinde, `sim_kutu_paylas` konusu varken durumda `golge_fark_deg`: zincirin bu karedeki yönü ile m10'un gerçek kutu ortasından bulduğu yön arasındaki açı [°] | K1'in kuralı ("gölgede yön farkı ortancası 1°'yi aşarsa uyar") zincirin kendi işi olsun: terminalden çalışan da görür; arayüz yalnız gösterir | Gölge uyarısı gösterilmez; "gölge karşılaştırması yok" yazar |
| Ö3 | m06 (eklenti) | Rota kataloğu konusu: eklenti açılışta `rotalar/*.txt`'nin adlarını ve bölümlerini okur, saniyede bir duyurur (öneri `/model/insan/rotalar`, `gz.msgs.StringMsg_V`, satır: `<rota> <bölüm1> <bölüm2> …`) | Arayüz Autopilot dosyalarını yoldan okumasın (kural 7) ve worktree'de açılan simin rotalarını göstersin | Ayarlardaki Autopilot klasörünün `tez/sim/models/insan/rotalar/` dosyaları (u1'in yolu) |
| Ö4 | m06 (airframe) | `tez/sim/airframes/22001_gz_x500_kamera_35.post`: tek satır `mavlink start -x -u $((14620+px4_instance)) -r 10000 -m minimal -o $((14630+px4_instance))` (portlar öneri) | Follow Target'ı arayüzden seçmenin tek güvenli yolu (§5a: öbür portlarda PX4'ün karşı adresi bağlanıyor) | Follow Target satırı "QGC'den seçin" der |
| Ö5 | m08 | `model` isteğine isteğe bağlı `sinif` alanı; "sınıf belirsiz" retinde cevaba `siniflar` (adlar ya da sayı) | m08 çok sınıflı ve "person"suz modelde sınıfı tarifte zorunlu tutuyor ve "listeden seçtirme"yi m20'ye bırakıyor (m08 spec satır 38–39, 126); arayüzün seçtirdiği sınıfı zincire iletecek alan yok | Ret nedeni gösterilir; sınıf tarifte elle yazılmalı |

## 7. Sürüm sabitliği (kural 4)

Arayüz yeni pip paketi getirmez. Kullandığı sistem paketlerinin hepsi kurulu; `VERSIONS.md`'de olmayanlar eklenir
(sürümler bu makinede `dpkg-query` ile okundu, 27.11):

| Paket | Sürüm | `VERSIONS.md`'de | Yapılacak |
|---|---|---|---|
| Qt 5.15.13 (`qtbase5-dev`, `qtdeclarative5-dev`, `qtquickcontrols2-5-dev`, `qml-module-qtquick*`) | 5.15.13 | var ("simin paneli") | satırın adı "genel arayüz" olur |
| `libqt5dbus5t64`, `libqt5network5t64`, `libqt5test5t64` | 5.15.13+dfsg-1ubuntu1 | yok (qtbase'in parçası) | aynı satıra eklenir |
| `libgz-transport13-dev`, `libgz-msgs10-dev` | 13.6.0, 10.4.0 | var | — |
| `libgstreamer1.0-dev` | 1.24.2-1ubuntu0.2 | yok | GStreamer satırına |
| `libgstreamer-plugins-base1.0-dev` | 1.24.2-1ubuntu0.7 | yok | GStreamer satırına |
| `gstreamer1.0-plugins-bad` (`vah264dec`), `gstreamer1.0-libav` (`avdec_h264`) | 1.24.2-1ubuntu4, 1.24.1-1build1 | var | — |
| `xdg-desktop-portal`, `xdg-desktop-portal-gnome` (dosya penceresi) | 1.18.4-1ubuntu2.24.04.3, 46.2-0ubuntu1 | yok | §2'ye (Ubuntu'nun kendi masaüstü parçası) |
| `gnome-terminal` (Simi aç penceresi) | 3.52.0-1ubuntu2 | yok | §2'ye (Ubuntu varsayılanı) |
| CMake, Ninja, GCC | 3.28.3, 1.11.1, 13.3.0 | var | — |

Aynı değişiklik çatıdaki `docs/02-ortak-yazilim-surumleri.md`'ye (PR) ve `tech-stack.md` §7'deki "Görüntü ve takip
bilgisinin yer istasyonunda gösterimi: Karar bekliyor" satırına (repo sorumlusu, merge'den sonra) yansır. `Vision/
requirements/` değişmez. Sürümler kullanılmadan önce yazılır: spec'in 1. görev grubu.

## 8. Açık sorular

Tasarım belgesindeki H1–H16 aynen geçerli. Bu spec'i doğrudan etkileyenler: **H5** (yer; §3), **H6** (gerçek uçuşta
uçuş komutu: varsayım "yok"), **H13** (gerçek uçuşta görüntü ve algılama sonucunun yere gelişi, modelin Pi'ye aktarımı:
m24/m05; varsayım), **H15** (5610/5611 sözleşmesi: m12'de başlar, **bu spec'te kesinleşir** önerisi).

Yeni sorular:

| # | Kime | Soru | Önerimiz |
|---|---|---|---|
| **H17** | Hüseyin | Arayüz PX4 bilgisini (bağlantı, mod, motorlar, yükseklik, batarya, telsiz, uyarılar) QGC'nin "MAVLink yönlendirmesi"nden (`localhost:14445`, tek yönlü) alsın mı? QGC'de bir kez açılacak bir ayardır, kılavuza adım olarak girer. QGC kapalıyken arayüz PX4'ü görmez (Durum söyler). | Evet: simde ve gerçekte tek yol, port çakışması yok, arayüz drona yapı gereği yazamaz (a4 §2.1). |
| **H18** | Hüseyin | Vision'a arayüzün derlenip ekran dışı sınandığı yeni bir CI işi (`arayuz`) eklensin ve zorunlu kontrollere girsin mi? gz geliştirme paketleri CI'da OSRF deposundan sabit sürümle mi kurulsun, yoksa CI'da sim kaynakları derlemeden çıkarılıp sahteleriyle mi sınansın? | Evet, zorunlu; gz paketleri sabit sürümle (yoksa sahte kaynakla, ikinci seçenek). |
| **H19** | Hüseyin | Gerçek uçuşta, motorlar dururken arayüzden Pi'deki zincire ayar göndermek (güven eşiği, gölge/etkin, blok) istenir mi? Ağ yolu m24'te seçilir. | Evet, yalnız disarm'lıyken; kilit iki taraflı (arayüz de zincir de reddeder, m12 `takas_kilidi: arm`). Model yükleme H13'e kadar yok. |
| **H20** | Hüseyin | m20 "(simülasyon)" ve "S" diye yazılı; bu spec genel arayüzün gerçek kipini de kuruyor (kayıttan oynatılan veriyle sınanır; bench ve uçuş doğrulaması m24/m25'te) ve ~8 iş günü. Doğrulama m18'in resmi senaryosu yazılmadan, Kurt'un modunun yerel deneme dalındaki uçtan uca koşuyla yapılabilir mi? | Evet; m20 `[x]` için m18 beklenmez, sonuç belgesine hangi dal ve commit'lerle yapıldığı yazılır. |
| **A2** | Ahmet (m06) | Eklenti rota kataloğunu bir konuda duyursun mu (Ö3)? m06'da küçük bir adım (kt ya da b1'in dalına eklenebilir). | Evet. |
| **A3** | Ahmet | Arayüzün kurulumu (`derle.sh`) Ubuntu'nun uygulama menüsüne "Auto-Follow" simgesi eklesin mi (`~/.local/share/applications/`)? Komut `af_arayuz` her durumda var. | Evet ("herkese uygun": simgeye tıklayarak açılır); ama kullanıcının sistemine yazdığı için Ahmet'in kararı. |
|  | | **Cevap (Ahmet, 27.11): EVET**, simge eklensin. | |
| **A4** | Ahmet (m06) | Simin airframe'ine `.post` kancasıyla arayüz için ayrı bir MAVLink bağlantısı eklensin mi (Ö4, §5a)? Yalnız Follow Target'ı arayüzden seçmek için; ekip simi açan herkeste bir MAVLink kanalı daha açılır (6'nın 5'i). | Evet; denemesi 4. görev grubunda (ilk koşuda `mavlink status` ile kanal ve port, sonra Follow Target'a geçiş ve `COMMAND_ACK`). |

Ö1, Ö2 (m12'ye) ve Ö5 (m08'e) ana oturumun kararıdır; s1'in taslağına eklenmesi önerilir. Ö3 ve Ö4 m06'nındır (A2,
A4).

## 9. Süre

| Görev grubu | İş | Tahmin |
|---|---|---|
| 1 | Taşıma, iskelet, paneller ve düzen, sürümler (`VERSIONS.md`), CI | 1 gün |
| 2 | Veri kaynakları, süreç bulucu, Durum lamba grubu | 1 gün |
| 3 | Kamera, Sayılar, Üstten görünüm | 1 gün |
| 4 | Sim denetimi: simi aç/kapat, yetim Gazebo, ▶ ❚❚ ▸\|, Kalkış/İniş/Mod, Rota, Klavye | 1,5 gün |
| 5 | Bloklar paneli: yuvalar, zincir, ayar kanalı, Model yükle, güven, gölge ↔ etkin | 1,5 gün |
| 6 | Kayıt ve Kayıtlar | 0,75 gün |
| 7 | Gerçek uçuş kipi | 0,75 gün |
| 8 | Kasmama ölçümü, sağlamlık, uçtan uca doğrulama | 1 gün |
| | **Toplam** | **~8,5 iş günü** |

Tasarım belgesi 6–8 gün diyor. Fark: süreç yuvaları ve gölge ↔ etkin (belgede "arayüz yalnız komutu gönderir" diye
kısa geçiyordu), yetim Gazebo koruması, Klavye ve Kayıtlar panellerinin içi, gerçek kipin oynatmalı sınaması. Onay ve
inceleme beklemeleri dahil değil.

## 10. Tasarım belgesi ve kararlar.md ile farklar

1. **Kalkış / İniş / Mod sim kipinde üst şeritte** (u1 gibi). 8.2 şeritte yalnız beş öğe sayıyordu, 8.6 bu düğmeleri
   "simde arayüzde" diyordu ama yerini söylemiyordu. Her denemede kullanıldıkları için şeritte; gerçek kipte gizli.
   8.6 "hepsi `px4-commander` ile, port gerekmez" diyordu: PX4 v1.17'nin commander'ı Follow Target'ı seçemediği için
   o tek mod ayrı bir sim bağlantısından gider (§5a, Ö4, A4).
2. **"Simi aç" = ▶** (sim kapalıyken). Standart `make px4_sitl gz_x500_kamera_35_duz_alan` bir terminal penceresinde
   açılır: pxh> satırı her zamanki gibi orada durur (Hüseyin `commander takeoff`'u seviyor), Ctrl+C her zamanki gibi
   kapatır. Arayüz terminalin değil PX4 ve Gazebo süreçlerinin durumunu izler. 8.7 yalnız "arayüze taşınır" diyordu.
3. **Yetim Gazebo koruması** ayrıntılandı: arayüzün açtığı simde PX4 kapanınca o simin Gazebo'su 5 sn içinde kapatılır;
   başka yerden açılmış simde yalnız uyarı ve "Kapat" düğmesi (arayüz açmadığını kendiliğinden kapatmaz).
4. **Gölge uyarısı (K1) zincirin hesabıyla** (Ö2), arayüz göstermekle yetinir.
5. **"Görünen kısım" `sim_kutu_paylas`'dan** (u1'in "Kadrajda mı"sı yerine; tasarım 8.3'teki göstergenin kendisi).
6. **Gerçek kipte Kayıt düğmesi gizli**: yer istasyonu kaydı m24/m26 ile tanımlanır; Kayıtlar paneli iki kipte de var.
7. **Gerçek kipte "Model yükle" yok** (H13'e kadar); güven ve kip istekleri H19'a bağlı.
8. **Tıklayarak hedef seçme bu spec'te yok** (tasarım 5.2 "ileride", m11 kapsam dışında "m20" diyor): zincirde dış seçim
   isteği gerekiyor ve simde tek insan var; sonraki sürüme.
9. **Sade / Tam anahtarı alınmadı** (a4 "şart değil"): varsayılan kapalı paneller aynı sadeliği veriyor.
10. **`panel.md`'den gelmeyenler:** serbest kenar yerleşimi ve "Yerleşim" kipi (yerine u1'in bölücüler + alt yuva
    sekmeleri), Kalıplar ve hız çarpanı (eklentide yok, m06), işaret bırakma (B, L) ve deneme özeti paneli (özet artık
    k2'nin `ozet`'i; Kayıtlar'dan açılır). Klavye kuralları (`panel.md` "Klavyeyle yönetme") aynen alınır.
11. **K6 "arayüz uzun komut göstermez"** aynen; Yardım'da yalnız kısa terminal eşdeğerleri (`panel.md` "Panel çökerse
    iş sürer", madde 2).

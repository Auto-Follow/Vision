# Specification: m20 — Genel arayüz (simde ve gerçek uçuşta)

Yol haritası maddesi: **m20**. Dal `ozellik/m20-genel-arayuz`, PR `[M20] Genel arayüz (sim ve gerçek uçuş)`.
Kaynaklar: `planning/requirements.md` (bu spec onunla çelişirse o geçerlidir), `planning/karar.md` (kapsam, yer H5, yığın,
Follow Target yolu §5a, komşu taslaklara öneriler Ö1–Ö5). Dosya, sınıf, komut ve port adları **öneridir**; işi yapan
değiştirirse `tasks.md`'ye yazar. Yollar H5'in önerilen cevabına göredir (Vision `arayuz/`); öbür cevapta değişenler
`planning/karar.md` §3'te.

## Goal

Simde ve gerçek uçuşta aynı, sade, yerel bir yer istasyonu penceresi kurmak: dronun kamerası, takip bilgisi ve PX4'ün
durumu tek ekranda; paneller açılıp kapanır; bloklar, model ve güven eşiği arayüzden değişir; simde sim, insan, uçuş
komutları ve kayıt da arayüzden yönetilir. Arayüz yalnız önyüzdür: kasmaz, çökerse hiçbir iş durmaz.

## User Stories

- Hüseyin olarak, simi ve gerçek uçuşu aynı arayüzden izlemek, gereksiz panelleri kapatıp her şeyi (blok, model, güven
  eşiği, kalkış, kayıt) birkaç tıkla yapmak istiyorum; böylece terminal ve uzun komut gerekmesin.
- Yusuf Ortatepe olarak, kendi modelimi Ubuntu'nun dosya penceresinden seçip güven eşiğini kaydırarak önce gölge kipinde,
  dronu etkilemeden denemek istiyorum; böylece modelimin gördüğünü ve yön farkını hemen göreyim.
- Ahmet olarak, insanın boyunu seçip simi açmak, AUTO FOLLOW ile Follow Target'ı arayüzden seçmek, denemeyi kaydedip
  iki denemeyi yan yana karşılaştırmak istiyorum; böylece sonuçları videoyla ve sayılarla değerlendireyim.

## Specific Requirements

**1. Tek uygulama, iki kip, yalnız önyüz**
- Komut `af_arayuz` (yerel pencere; tarayıcı değil). Üst şeritte **Simülasyon | Gerçek uçuş**; kip hatırlanır. Gerçek
  kipte sime özgü her şey **gizlenir** (soluklaşmaz).
- Arayüz hiçbir sürecin sahibi değildir: başlattığı her programı yeni oturumda (`setsid`) başlatır, çıktısını
  `~/auto_follow_kayitlar/arayuz/gunluk/<ad>_<tarih>.log`'a yazar; arayüz kapanınca ya da çökünce hiçbiri durmaz.
- Yeniden açılınca durumu kendi belleğinden değil, simin konularından, UDP yayınlarından ve `/proc`'tan bulur: çalışan
  PX4 (örnek numarası, klasörü), Gazebo sunucusu, `sim_yon_paylas`, `sim_konum_paylas`, `sim_kutu_paylas`, `sim_kayit`, `vision_zinciri`,
  Kurt'un göndericisi, QGC. Yalnız arayüzün kendi `GZ_PARTITION`'ındaki süreçler sayılır.
- Uzun komut hiçbir yerde görünmez. Yardım (F1): lambaların anlamı, kısayollar ve her işin kısa terminal eşdeğeri
  (`make px4_sitl gz_x500_kamera_35_duz_alan`, pxh>'te `commander takeoff`, `vision_zinciri <tarif>`, `vision_ayar …`,
  `sim_rota <ad>`, `sim_kayit`, `ozet`, `karsilastir`).
- Ayarlar (Paneller menüsünün altında): Autopilot klasörü, QGC ve PlotJuggler dosyaları (önce `~/Applications`,
  `~/Desktop`'ta aranır, yoksa dosya penceresiyle bir kez seçilir), portlar ve adresler, gerçek kipin görüntü kaynağı;
  `~/.config/Auto-Follow/arayuz.ini`.
- Ekrandaki her yazı Türkçe (ondalık virgül, birimli); kod içi adlar İngilizce.

**2. Üst şerit ve Durum lamba grubu**
- Soldan: ad · kip · **Durum** · (sim) ▶ ❚❚ ▸\| · Kalkış · İniş · Mod ▾ · … · (sim) Kayıt · ☰ Paneller · Yardım.
- Durum kalemleri: Sim (çalışıyor / duraklatıldı / hız, son 10 sn ortalaması 0,95'in altında sarı / görünmüyor), PX4
  (son 3 sn kalp atışı; yoksa "QGC kapalı ya da yönlendirme kapalı"), Uçuş modu (ad `AVAILABLE_MODES`'tan), Hedef bilgisi
  (yön kaynağı; zincirse kip, kare/sn, yaş), Motorlar (çalışıyor + yükseklik), Kamera (kare/sn), Kayıt, Disk (20 GB);
  gerçekte ek olarak Batarya ve Telsiz.
- Hepsi iyiyse tek yeşil "Durum"; değilse en kötü kalemin adı ve "+n". Üstüne gelince ayrıntı; ayrıntıdaki satırlarda
  ilgili tek düğme (Simi aç / Simi kapat, QGC'yi aç, Gazebo'yu kapat).
- Renkler v2'den (QGC koyu teması: zemin #222 / #282828 / #333, vurgu #3A9BDC, iyi #00e04b, uyarı #de8500, kötü
  #f32836), yazı tipi Ubuntu.

**3. Paneller, düzen ve Olaylar**
- Varsayılan **açık**: Dronun kamerası, Sayılar, Üstten görünüm, Rota (yalnız sim). Varsayılan **kapalı**: Bloklar,
  Kayıtlar, Olaylar, İnsanı klavyeyle yönet (yalnız sim). Hız ölçümü bir panel değil, kameranın üstünde bir katmandır
  (Ctrl+D), kapalı başlar.
- Açıp kapamak: kenar çubuğu (tek tık), Paneller menüsü (onay kutuları, "yalnız sim" etiketi), panel başlığında ×.
  Kapalı panelin adı çubukta ve menüde her zaman görünür.
- Yerleşim: solda kenar çubuğu; Bloklar onun yanında açılır, kamerayı daraltır; ortada kamera, altında sekmeli alt yuva
  (Rota, Kayıtlar, Olaylar, Klavye); sağda Üstten görünüm + Sayılar; bölücüler sürüklenir.
- Düzen (açık paneller, bölücüler, seçili sekme) **her kip için ayrı** kendiliğinden hatırlanır; Paneller menüsünde
  "Varsayılan düzene dön" tek tıkla o kipin varsayılanına döner.
- 1366 × 768'de hiçbir panel taşmaz, yatay kaydırma çubuğu çıkmaz.
- Olaylar: arayüzün gördüğü olaylar (süreç başladı / durdu / düştü, istek ve cevap, mod değişimi, PX4'ün `STATUSTEXT`'i,
  kayıt), simde sim saatiyle, gerçekte duvar saatiyle; son 500 satır.

**4. Kamera, Sayılar, Üstten görünüm**
- Sim: kamera konusu gz-transport'tan; geri çağırma yalnız baytları kopyalar, ayrı işçi en yeni kareyi yarıya küçültür
  (eskiler atılır, sayılır), doku çizim iş parçacığında yüklenir; panel kapalıyken abonelik bırakılır. Seçenek: H.264 UDP
  (GStreamer; 5600'ü QGC tuttuğu için yalnız QGC'siz ya da iki alıcılı düzende).
- Gerçek: görüntü kaynağı ayarı (Varsayımlar: m24); kaynak yokken karanlık alan ve "Görüntü gelmiyor: <kaynak>"; örnek
  kare yalnız ekran dışı sınamada ve "ÖRNEK KARE · canlı değil" etiketiyle.
- Katmanlar (düğmeleri kapalı başlar): "Modelin gördüğü" (durum JSON'unun kutuları; seçilen yeşil, ötekiler sarı +
  güven), "Yardımcı çizgiler" (uzaklık yayları, orta işareti). Rozet: simde `sim_kutu_paylas`'nun görünen payıyla KADRAJDA
  (≥ 0,99) / KISMEN (≥ 0,5, `sim_yon_paylas`'un "hedef var" kuralı) / KAYIP (çıktığı kenarda ok); gerçekte ALGILANDI ·
  %güven / YOK.
- Sağ altta gecikme (simde kare damgası ile sim saati farkı) ve arayüzün kare/sn'si.
- Sayılar: 4 gösterge (yerdeki uzaklık, sağ-sol açısı, görünen kısım — gerçekte algılama güveni —, son kayıp); "✎ Düzenle"
  ile `panel.md`'deki 12 göstergeden seçilir, sıralanır; seçim düzenle birlikte hatırlanır.
- Simde sayılar ve Üstten görünüm gerçek konumlardan (`/world/<dünya>/pose/info`); gerçekte "(tahmin)": zincirin yönü +
  PX4'ün tutumu ve yüksekliği, düz zemin (Varsayımlar).
- Üstten görünüm: dron, insan, kameranın yerde gördüğü alan, istenen uzaklık yayı; insan görüş dışındaysa kenarda işaret.

**5. Sim denetimi (yalnız Simülasyon kipi)**
- ▶ sim kapalıyken "Simi aç" penceresi: İnsanın boyu (1,50–2,00 m, adım 0,01, varsayılan 1,72), Autopilot klasörü
  (varsayılan `~/Desktop/Projects/Auto-Follow/Autopilot`, worktree seçilebilir). "Aç": Ubuntu'nun terminalinde "PX4 SITL"
  başlıklı pencere, içinde standart komut (`make px4_sitl gz_x500_kamera_35_duz_alan`; boy 1,72 değilse önünde
  `INSAN_BOYU=<m>`, nokta ile). pxh> o pencerede durur. Sim açıkken ▶ / ❚❚ / ▸\| Gazebo'nun dünya denetimi.
- "Simi kapat" (Durum ayrıntısı): PX4'e SIGINT (pxh>'te Ctrl+C ile aynı); 10 sn'de kapanmazsa bildirir.
- **Yetim Gazebo koruması:** arayüzün açtığı simde PX4 çıkınca o simin Gazebo süreçleri 5 sn sonra hâlâ varsa kapatılır
  (SIGINT, 5 sn sonra SIGTERM) ve Olaylar'a yazılır; başka yerden açılmış simde PX4 yokken Gazebo 10 sn sürerse yalnız
  uyarı + onaylı "Gazebo'yu kapat".
- Kalkış / İniş (onaylı): çalışan PX4'ün klasöründeki `px4-commander --instance <n> takeoff | land`; onay "pxh> satırında
  `commander takeoff` yazmakla aynıdır" der. QGC kapalıyken: "PX4 yer istasyonu olmadan kalkmaz: QGC'yi aç".
- Mod ▾ (onaylı; etkin mod işaretli): AUTO FOLLOW = `px4-commander … mode ext1` (yalnız PX4'ün mod listesinde varsa),
  Hold = `mode auto:loiter`, Follow Target = arayüzün sim bağlantısından `MAV_CMD_DO_SET_MODE` (1, 4, 8) ve
  `COMMAND_ACK`'in sonucu (onay "QGC'nin mod listesinden Follow Target seçmekle aynıdır" der); bağlantı yoksa "QGC'den
  seçin" (`planning/karar.md` §5a). Bu bağlantıdan kalp atışı gönderilmez.
- Gazebo penceresini aç (Paneller menüsü): aynı partition'da `gz sim -g`; kapatmak simi durdurmaz.
- Rota: katalog simin konusundan (Ö3; yoksa Autopilot klasöründeki `rotalar/`), rota seçimi, bölüme tıkla
  (`/model/insan/rota` ← "<rota> <bölüm>"), Baştan başlat, Durdur, ilerleme (`/model/insan/bolum`); insanın boyu bilgi
  olarak ("değiştirmek: simi yeniden aç").
- Klavye (`panel.md` "Klavyeyle yönetme" aynen): W A S D fiziksel tuş yeri, Shift koşu, tuş basılıyken `cmd_yon` ≥ 10 Hz,
  bırakınca hız 0, pencere odağı gidince hepsi bırakılmış sayılır, tuş rotayı keser, "Rotaya dön"; yürüme 1,6 / koşu
  3,0 m/s.

**6. Bloklar paneli: süreç yuvaları ve zincir**
- Üstte süreç yuvaları: **Yön kaynağı** (Kusursuz `sim_yon_paylas` | Vision zinciri | Kurt'un test göndericisi | yok),
  **Konum kaynağı** (`sim_konum_paylas` | yok), **Kusursuz kutu** (`sim_kutu_paylas`); her birinde durum (çalışıyor / yok / düştü) ve
  Başlat / Durdur. 14540'a aynı anda tek gönderici: arayüz ikincisini başlatmaz.
- Zincir: numaralı bloklar (kare kaynağı, algılayıcı, hedef seçici, pikselden yön, bozucu, gönderici) ve PX4'teki
  takipçi; her blokta `ad@sha12` ve canlı durum (durum JSON'undan süre, kare/sn, hata). Bloğa tıkla → sağda ayarları;
  her ayarın yanında takas türü: canlı / blok yeniden başlar (~1–2 sn) / PX4 yeniden derlenir.
- İstekler ayar kanalından (UDP 5611): `ayar` (gecikme, her N, görünen eşiği, güven), `kip`, `blok` (`.py` ya da
  yerleşik), `model`. Cevap gelene dek alan "deneniyor…"; ret → kırmızı Türkçe neden, eski blok/değer sürer; 15 sn
  cevapsız → "zincir cevap vermiyor".
- **Gölge → etkin**: PX4 AUTO FOLLOW'daysa onay ("takas takibi ~1,5 sn keser, Hold'a geçer"); yön yuvasındaki öbür
  göndericiyi durdur; 14540 boşalınca `kip etkin`; sonuç ve süre Olaylar'a. "Gölgeye al" tersi. Gölgede durumdaki
  `golge_fark_deg`'in (Ö2) son 10 sn ortancası 1°'yi aşarsa sarı uyarı (K1); alan yoksa "gölge karşılaştırması yok".
- Zinciri başlat / durdur: hazır zincirler (Vision `config/tarifler/` + `~/auto_follow_kayitlar/tarifler/`; simde
  önerilen ilk seçim `coco_onnx`, K2);
  `vision_zinciri <tarif>` (git'teki tarifler gölgede başlar; kayıt sürüyorsa `--kayit` ile aktif deneme klasörü);
  durdurmak SIGINT. Yeniden başlatma isteyen değişiklik (kare kaynağı, profil) onaylı "Yeniden başlat".
- "Tarifi kaydet": tasarım 3.2'nin deneme tarifi (yön kaynağı, gölge kipi, zincir bölümü, rota, insan boyu, takip modu
  notu) + model sha256 → `~/auto_follow_kayitlar/tarifler/tarif_<tarih>.yaml`; "kayıtlı / kaydedildikten sonra değişti".
- Gerçek kipte Bloklar durumu gösterir; PX4 arm'lıyken ya da arm durumu bilinmezken **kilitli** (turuncu kenar,
  "Motorlar çalışıyor: değişiklik yapılmaz"); kilit yokken istekler yalnız H19 kabul edilirse açılır.

**7. Model yükle ve güven eşiği**
- "Model yükle…": masaüstü portalının `OpenFile`'ı (QtDBus), üst pencere kimliğiyle (Wayland'de arayüzün önünde açılır);
  süzgeç simde `*.onnx *.pt`; `.py` bloklar için ayrı "Dosya seç…" (`*.py`). Alana sürükle-bırak; "Son kullanılanlar"
  (en çok 8).
- Ön denetim (anında, istek gitmeden): uzantı ve ilk baytlar (`.pt` zip imzası, `.onnx` protobuf başı); geçmezse alan
  kırmızı ve neden yazılı, eski model sürer.
- Geçerse `model` isteği: son söz zincirin denetimidir (m08'in 6 adımı); cevapta ad, sha12, sınıf, ilk tahmin süresi ya
  da ret nedeni. Arayüz modeli kendisi açmaz ve çalıştırmaz.
- Zincir "sınıf belirsiz" diye reddederse (çok sınıflı, "person" yok) cevaptaki sınıf listesi ya da sayısı gösterilir,
  seçilen sınıfla istek yinelenir (Ö5).
- Güven kaydırıcısı 0,05–0,95, adım 0,05, varsayılan 0,25, "canlı: hemen uygulanır"; sürüklerken en çok 5 istek/sn,
  bırakınca son değer kesin gönderilir; görünen değer zincirin cevabındaki `ayarlar.guven`'dir.

**8. Kayıt ve Kayıtlar**
- Kayıt (sim): ad penceresi (varsayılan tarifin adı) → `sim_kayit <ad>` ayrı oturumda; şeritte süre (sim saatiyle);
  ikinci basış SIGINT (Ctrl+C ile aynı; özeti `sim_kayit` yazar). Zincir çalışıyorsa `kayit` isteği (Ö1); yoksa "zincirin
  kaydı bu denemeye girmez: zinciri yeniden başlat" uyarısı.
- Kayıtlar paneli (iki kipte): `~/auto_follow_kayitlar/denemeler/` (yeni üstte): ad, tarih, süre, yön kaynağı ve model
  (`deneme.yaml`), üç ölçüt (`ozet.json`: insanın en az yarısı görüntüde %, ortanca uzaklık, takipten düşüş); olmayan
  alan "—".
- Düğmeler: Özeti aç (`ozet.txt`; yoksa önce `ozet <deneme>`), Klasörü aç, Karşılaştır (2–3 seçiliyken; `karsilastir
  <d1> <d2> [<d3>]`, ilerleme), bitince Raporu aç (`rapor.pdf`, yoksa `rapor.html`), Yan yana videoyu aç, PlotJuggler'da
  aç (`-n -l plotjuggler_karsilastir.xml`).
- Disk: `denemeler/` + `~/.gz/sim/log` 20 GB'ı geçince Durum sarı ve Olaylar'a not; arayüz hiçbir şey silmez.
- Gerçek kipte Kayıt düğmesi gizli (yer istasyonu kaydı m24/m26).

**9. Gerçek uçuş kipi**
- Gizlenenler: Rota, Klavye, ▶ ❚❚ ▸\|, sim hızı, Simi aç/kapat, Gazebo penceresi, Kalkış / İniş / Mod, Kayıt.
- Eklenenler: Durum'da Batarya (kalan % ve PX4'ün uyarı düzeyi) ve Telsiz (`RADIO_STATUS`: sinyal, kayıp paket);
  uzaklık, açı ve Üstten görünüm "(tahmin)" etiketli.
- Kaynaklar: PX4 bilgisi QGC yönlendirmesinden (simdekiyle aynı); görüntü ve Vision durumu ayarlardaki kaynaktan
  (Varsayımlar: m24, m05).
- Arayüz drona hiçbir şey göndermez: uçuş komutu yok (H6), sim bağlantısı yok, MAVLink yolu tek yönlü.
- Sınama kayıttan oynatmayla: sahte MAVLink (arm, mod, batarya, telsiz), sahte durum JSON'u, kayıtlı `kamera.mkv`'yi
  H.264/RTP yayınlayan GStreamer boru hattı. Bench ve uçuş doğrulaması m24 / m25'in işidir.

**10. Kasmama, sağlamlık, sürümler ve sınama**
- Hiçbir dış veri pencere iş parçacığında beklenmez: kamera ayrı işçide, MAVLink kendi iş parçacığında (pencereye 5/sn
  özet), konumlar 10/sn, durum JSON'u yalnız en yeni paket, Üstten görünüm en çok 30/sn çizer.
- Ölçütler ("Ölçütler" tablosu) ekran dışı ölçümle ve ekranda Hız ölçümü katmanıyla (Ctrl+D) gösterilir.
- Kabul denemesi: arayüz `kill -9` ile öldürülür; sim, dron, zincir ve kayıt sürer; yeniden açılınca aynı durum görünür.
- Sürümler (`planning/karar.md` §7) `VERSIONS.md`'ye kullanılmadan önce yazılır; yeni pip paketi yok.
- Sınamalar: C++ birimleri QtTest ile, davranış ekran dışı senaryolarla (u1'in sürücüsü), ikisi `ctest`'te; donanımsız,
  simsiz, ağ yalnız `127.0.0.1`. Sim gereken denemeler yalıtılmış deneme simiyle (kendi `GZ_PARTITION`'ı, `GZ_IP=127.0.0.1`,
  kendi PX4 örneği, pencere yok).

## Visual Design

**`planning/visuals/01-sim-varsayilan.jpg`**
- Varsayılan açılış: dört panel açık, kenar çubuğunda kapalı panellerin adları soluk ama görünür.
- Üst şeritte kip, Durum, ▶ ❚❚ ▸\|, Kalkış, İniş, Kayıt, Paneller, Yardım; Mod ▾ henüz çizilmedi (eklenecek).
- Rozet ve Sayılar'daki "Kadrajda mı" yerine "Görünen kısım" gelecek (`sim_kutu_paylas`).

**`planning/visuals/02-durum-ayrinti.jpg`**
- Durum ayrıntısı: kalem adı, renkli nokta, değer; altta "PX4 bilgisi QGC'nin MAVLink yönlendirmesinden okunur" notu.
- Eklenecek: satır düğmeleri (Simi aç/kapat, QGC'yi aç), Kayıt ve Disk kalemleri.

**`planning/visuals/03-bloklar-algilayici.jpg`**
- Solda numaralı zincir (her blokta durum noktası ve kısa durum), sağda Algılayıcı'nın ayarları; takas türü etiketleri
  ("blok yeniden başlar", "canlı: hemen uygulanır").
- Eklenecek: zincirin üstünde süreç yuvaları bölümü; Gölge/Etkin düğmesi; "Uygula" yerine Başlat / Durdur.

**`planning/visuals/04-bloklar-yanlis-dosya.jpg`**
- Yanlış dosyada alan kırmızı, neden Türkçe, "önceki model çalışmayı sürdürüyor".

**`planning/visuals/05-gercek-ucus.jpg`**
- Gerçek kip: sime özgü her şey gizli; "Modelin gördüğü" kutuları ve güven; "(tahmin)" etiketleri; Batarya ve Telsiz.
- Değişecek: kaynak yokken örnek kare yerine "Görüntü gelmiyor" yazısı.

**`planning/visuals/06-gercek-bloklar-kilitli.jpg`**
- Motorlar çalışırken Bloklar kilitli: turuncu kenar ve şerit, ayarlar kapalı.

**`planning/visuals/07-butun-paneller-acik.jpg`**
- Alt yuvada sekmeler (Rota, Olaylar), Hız ölçümü katmanı, yardımcı çizgiler; bütün paneller açıkken yerleşim.

**`planning/visuals/08-paneller-menusu.jpg`**
- Onay kutuları, "yalnız sim" etiketleri, Ctrl+D, Gazebo penceresini aç, Varsayılan düzene dön; eklenecek: Ayarlar….

**`planning/visuals/09-kalkis-onayi.jpg`**
- Onay penceresi komutun pxh> karşılığını söyler; Mod onayları da aynı biçimde.

## Existing Code to Leverage

**u1 arayüz iskeleti (`Follow/3_m06_Simulasyon/Bloklar_Arastirmasi/u1_arayuz_iskelet/`)**
- 13 C++ sınıfı (kamera, sim durumu, sahne, MAVLink çözücü, durum JSON'u, `px4-commander`, portal, model ön denetimi,
  düzen, tarif, ölçüm, senaryo sürücüsü) ve 20 QML dosyası taşınır; kod içi adlar İngilizceye çevrilir, mantık korunur.
- `betikler/` (ekran dışı senaryo, `olc.sh`, `sim_olc_ab2.sh`, `gz_islemci.sh`, `sim_hizi.py`), `araclar/sahte_kamera.cpp`,
  sahte MAVLink/Vision vericileri sınama ve ölçüm altyapısı olur.

**Vision zincirinin durum ve ayar yüzü (m12, m08 taslakları; p1 `zincir.py`)**
- Durum JSON alanları ve ayar kanalı istekleri bu spec'in sözleşmesidir; u1 p1'in gerçek paketlerini okudu.

**Kayıt komutları (Autopilot `deney/m06-kayit`: `kayit.py`, `ozet.py`, `karsilastir.py`, kısa komutları)**
- Arayüz yalnız başlatır, durdurur (SIGINT), klasörleri listeler ve çıktıları açar; hesap yapmaz.

**Sim üreticileri (`tez/sim/`: `InsanHareket` eklentisi, `kutu_paylas.py`, `INSAN_BOYU`, `kur.sh`; k2'nin `pilot.py`'si)**
- Konular: `/model/insan/rota`, `bolum`, `cmd_yon`, `boy`, `kutu`; `pilot.py` `DO_SET_MODE`'un nasıl gönderildiğini
  gösterir (Follow Target).

**`panel.md` (v10) ve a4'ün v11a/v11b taslakları**
- Klavye kuralları, "Panel çökerse iş sürer" ilkesi, renkler; görünüş v11a + v11b'nin zincir + ayarlar ikilisi.

## Out of Scope

- Görüntü aktarımının donanımı ve yöntemi, Pi'deki görüntü göndericisi, gerçek kipin bench ve uçuş doğrulaması (m24, m25).
- Algılama, hedef seçimi, pikselden yön ve gönderme mantığı (m08, m11, m12); arayüz yalnız istek gönderir.
- Deneme klasörü, özet ve karşılaştırma hesapları (m17, k2'nin komutları).
- Sim üreticilerinin kendisi: eklenti, rotalar, kalıplar, hız çarpanı, rotanın tek bölümü, `sim_kutu_paylas`, boy (m06).
- PX4 kodu ve parametreleri, Kurt'un modu (m15, m16).
- Gerçek uçuşta uçuş komutu (H6), yer istasyonu kaydı (m24, m26), modelin Pi'ye aktarımı (H13).
- Tıklayarak hedef seçme ve kilidi elle bırakma (m11'de dış seçim isteği gerekir; sonraki sürüm).
- Yüzen pencereler, adlı düzenler, Sade/Tam anahtarı, serbest kenar yerleşimi ("Yerleşim" kipi), işaret bırakma.
- Kaydı simsiz oynatma, ULog görüntüleme (PlotJuggler ve Flight Review var).
- Tarayıcı sayfası, Gazebo GUI eklentisi, QGC eklentisi (`planning/karar.md` §4).

## Varsayımlar

Ortak spec'ler (m03 mimari ve eksenler, m04 haberleşme, m05 ICD) ve m24 yazılmadı. Aşağıdakiler bu spec'in
varsayımlarıdır, kesinleşmiş değildir; ilgili spec yazılınca bu spec ve kod ona göre güncellenir. Kodda ve
yorumlarda "varsayım (m05/m24 yazılınca güncellenecek)" diye işaretlenir.

- **PX4 bilgisi (H17).** QGC'nin MAVLink yönlendirmesi `localhost:14445` (QGC v5.1.4 ayarı `forwardMavlink`,
  `forwardMavlinkHostName`; denenmedi). Okunan mesajlar: `HEARTBEAT` (bağlantı, armed, `custom_mode`), `AVAILABLE_MODES`
  (mod adları; PX4 v1.17'de akış var), `GLOBAL_POSITION_INT` (yükseklik), `ATTITUDE`, `SYS_STATUS` / `BATTERY_STATUS`,
  `RADIO_STATUS`, `STATUSTEXT`. MAVLink v1 ve v2, imzalı çerçeveler okunur, CRC denetlenir.
- **Modlar.** AUTO FOLLOW, Kurt'un modülünün ilk dış modu (nav_state 23 = `EXTERNAL1`, `commander mode ext1`); adı
  `AVAILABLE_MODES`'tan, numarası koda gömülmez. Follow Target: `DO_SET_MODE` ana 4, alt 8. Hold: `auto:loiter`.
- **Arayüzün sim bağlantısı (Ö4, A4).** `22001_gz_x500_kamera_35.post`'taki `mavlink start -x -u 14620+n -r 10000 -m
  minimal -o 14630+n`; arayüz `14630+n`'e bağlanır, yalnız `COMMAND_LONG` gönderir, kalp atışı göndermez; kaynak sistem /
  bileşen 254 / 190. PX4 UDP karşı adresini ilk gönderene bağladığı için (`mavlink_receiver.cpp:3203-3216`) bu port
  başka hiçbir programla paylaşılmaz.
- **Zincirin durumu ve ayar kanalı (H15).** m12 spec G8'deki alanlar ve istekler, UDP 5610 ve 5611, `127.0.0.1`;
  önerilen ekler: `kayit` isteği (Ö1), `golge_fark_deg` alanı (Ö2), `model` isteğinde `sinif` ve retta `siniflar` (Ö5).
  Bu spec, H15'in önerisiyle sözleşmenin kesinleştiği yerdir; m05 yazılınca ona taşınır.
- **Sim konuları** (sim profilinde değer; dünya `duz_alan`, model `x500_kamera_35_0`): kamera
  `/world/duz_alan/model/x500_kamera_35_0/link/camera_link/sensor/imager/image`, `/world/duz_alan/{clock,stats,control,
  pose/info}`, `/model/insan/{rota,bolum,cmd_yon,boy,kutu}`, rota kataloğu `/model/insan/rotalar` (Ö3).
- **Simin H.264 yayını.** PX4'ün `GstCameraSystem`'i görüntüyü High 4:4:4 ile kodluyor; ekran kartı çözemediği için
  arayüz yazılımla çözer (~1 çekirdek, u1 5.3b) ve 5600'ü QGC tuttuğu için ikisi birlikte alamaz. I420 kodlama ve iki
  porta yayın önerisi kilitli PX4 dosyası ister (Hüseyin'e not, K6); bu spec'te yok, simde varsayılan yol gz.
- **Gerçek uçuş (H13, m24, m05).** Görüntü Pi'den H.264/RTP UDP ile gelir (port ayarlanır; QGC ile birlikte almak için iki
  port ya da çoklu yayın m24'ün işi); Vision durum JSON'u Pi'den yer bilgisayarının adresine UDP ile, simdeki biçimde
  gelir; zaman duvar saati, Pi ile Pixhawk kayıtlarını AF_LOS sıra numarası bağlar (tasarım 7.2).
- **Eksen ve birim.** Yön gövde FRD birim vektörü (kameranın eğimi içinde, dronun tutumu değil); ekranda açı [°],
  uzaklık [m], süre [ms]. "Tahmin" geometrisi: zincirin yönü PX4'ün tutumuyla dünyaya çevrilir, düz zemin, hedef
  noktasının yerden yüksekliği 0,86 m (`AF_TGT_HGT` gibi).
- **Kayıt klasörü** (k2): `~/auto_follow_kayitlar/denemeler/<YYYY-MM-DD>_<HH-MM-SS>_<ad>/`, kayıt sürerken
  `denemeler/aktif`; dosya adları ve `ozet.json` alanları k2'nin taslağındaki gibi; m17 kesinleştirir.
- **14540'ta tek gönderici.** Kurt'un modu sıra numarasının geri gitmesini reddeder ve eski sırayı 0,5 sn sessizlikten
  sonra unutur (m12 Varsayımlar); takas 1,5 sn'yi aşarsa mod Hold'a geçer.

## Bağımlılıklar

| Ne | Nerede | Durum |
|---|---|---|
| Yerin kararı | Hüseyin, H5 | bekliyor; spec iki cevaba hazır (`planning/karar.md` §3) |
| Vision zinciri (`vision_zinciri`, `vision_ayar`, 5610/5611) | Vision m12 → m08 → m11 (s1'in taslakları) | taslak; Bloklar paneli (5. görev grubu) zincirsiz sahte sunucuyla yazılır, zincirle denenir |
| `sim_kayit`, `ozet`, `karsilastir` | Autopilot `deney/m06-kayit` (k2) | yerel dal; 6. görev grubunun denemesi için asıl dala alınmış olmalı |
| `sim_kutu_paylas`, `INSAN_BOYU`, `/model/insan/boy` | Autopilot `deney/m06-sim-kutu`, `deney/m06-insan-boyu` | yerel dallar; 3. ve 4. görev gruplarının denemesi için |
| Rota kataloğu (Ö3), sim bağlantısı (Ö4) | m06, A2 ve A4 | önerildi; yokken yedek yollar (5. gereksinim) |
| Kurt'un AUTO FOLLOW'u | yerel `deney/m06-m15-birlesik` | var; uçtan uca doğrulamada |
| QGC yönlendirmesi | QGC ayarı, H17 | bir kez açılır (kılavuz) |

## Ölçütler

Eşikler `panel.md`'nin ve K6'nın kabul ölçütleridir (arayüzün kendi işi); takibin başarı eşikleri m01'indir.

| Ölçüt | Sınır | Nasıl | Dayanak |
|---|---|---|---|
| Pencere iş parçacığının gecikmesi (5 ms'lik zamanlayıcının gecikmesi), en kötü | < 20 ms (bölücü sürüklenirken de) | ekran dışı ölçüm + ekranda Ctrl+D | u1: 9,8–13,0 ms |
| Kare işi | %99'da < 16,7 ms | ekran dışı | u1: 3,6–7,3 ms |
| Tuşa basıştan insanın harekete başlamasına | < 100 ms | tuş anı → `cmd_yon` → konumdaki ilk değişim (sim saati) | `panel.md`; ölçülmedi |
| Sim hızı | arayüzlü / arayüzsüz farkı, iç içe A/B (aynı oturum, `uptime` kayda); makine boşken ≥ 0,99 | Gazebo'nun kendi istatistiği | u1: 1,000 / 0,999; yüklü makinede 0,910 |
| Gazebo'nun işlemci zamanı | arayüzün eklediği tek-çekirdek payı raporlanır | `gz_islemci.sh` | u1: %340 → %394 |
| Çökme | `kill -9` sonrası sim, dron, zincir, kayıt sürer; yeniden açılınca aynı durum | sim denemesi | `panel.md` 23.11 |
| Uçtan uca (m20'nin yol haritası doğrulaması) | zincir etkin, AUTO FOLLOW uçarken görüntü, kutular, yön ve durum canlı | `takip_testi`, yalıtılmış sim | roadmap m20; H20 |

## Açık kararlar

Ayrıntı ve öneriler `planning/karar.md` §8'de: H5 (yer), H6 (gerçek uçuşta uçuş komutu), H13 (gerçek uçuşta görüntü ve
model aktarımı), H15 (5610/5611 sözleşmesinin yeri), H17 (QGC yönlendirmesi), H18 (CI işi), H19 (gerçek uçuşta zincire
ayar), H20 (m20'nin kapsamı ve doğrulaması), A2 (rota kataloğu), A3 (uygulama menüsü simgesi), A4 (sim bağlantısı).

## Kendin dene kuralları

`tasks.md`'deki her "Kendin dene" Ahmet'in kendisinin uygulayacağı adımlardır (uygulayıcı ajanlar da uyar):
- Her satır tek iş yapar; `&&`, `;`, `|` ve uzun bayrak dizileri yok; `/home/ahmet` yerine `~`; kabuk değişkeni yok;
  satır ~80 karakteri geçmez.
- Klasör gerekiyorsa ayrı satırda `cd ~/...` ya da "dosya gezgininde klasöre git, boş yere sağ tıkla, Terminalde Aç".
- Standart kısa komut varsa o kullanılır (`make px4_sitl gz_x500_kamera_35_duz_alan`, pxh>'te `commander takeoff`);
  kısayol icat edilmez. Uzun iş Ahmet'e verilmez: uygulayıcı çalıştırıp sonucu gösterir.
- Kalkışla biten adımlarda "QGC'yi ana oturum (Claude) açar" yazar; derleme, `kur.sh` gibi hazırlıkları uygulayıcı önceden
  yapar.
- Her adımın yanında ne görüleceği yazar; uygulayıcı grubun sonunda bir de görsel çıktı verir (ekran görüntüsü ya da
  ölçüm grafiği).

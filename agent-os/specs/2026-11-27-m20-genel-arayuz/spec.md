# Specification: m20 — Genel arayüz (simde ve gerçek uçuşta)

Yol haritası maddesi: **m20**. Dal `ozellik/m20-genel-arayuz`, PR `[M20] Genel arayüz (sim ve gerçek uçuş)`.
Kaynaklar: `planning/requirements.md` (bu spec onunla çelişirse o geçerlidir), `planning/karar.md` (kapsam, yer H5, yığın,
Follow Target yolu §5a, komşu taslaklara öneriler Ö1–Ö5). **28.11 (kararlar K12, K13):** Ahmet "açık bloklar" tasarımını
onayladı (tasarım belgesi "m06 Açık Bloklar", depo dışında, §4–5, §7): gereksinim 6 ve 7 (eski "Bloklar paneli", "Model
yükle ve güven eşiği") bu tasarıma göre yeniden yazıldı; bu konuda requirements.md'nin eski metni yerine bu spec geçerlidir.
Terimler K13'teki gibi: pipeline, slot, preset, confidence, shadow / active mode, ground truth, metrikler, RTF, FPS. Dosya, sınıf, komut ve port adları **öneridir**; işi yapan
değiştirirse `tasks.md`'ye yazar. Yollar H5'in önerilen cevabına göredir (Vision `arayuz/`); öbür cevapta değişenler
`planning/karar.md` §3'te.

> Kayıt, rota ve blok klasörlerinin, preset'lerin ve `govde_dogrultusu` seçeneğinin adları 23.12.2026'da değişti; bu
> belgede yeni adlar yazılıdır. Eski adlar okunmaya devam eder: `2026-12-15-m20-adlandirma-duzeni`.

## Goal

Simde ve gerçek uçuşta aynı, sade, yerel bir yer istasyonu penceresi kurmak: dronun kamerası, takip bilgisi ve PX4'ün
durumu tek ekranda; bütün süreç bir pipeline'da görünür, her bloğun içi açılır, model ve confidence eşiği arayüzden değişir; simde sim, insan, uçuş
komutları ve kayıt da arayüzden yönetilir. Arayüz yalnız önyüzdür: kasmaz, çökerse hiçbir iş durmaz.

## User Stories

- Hüseyin olarak, simi ve gerçek uçuşu aynı arayüzden izlemek, gereksiz panelleri kapatıp her şeyi (blok, model, confidence
  eşiği, kalkış, kayıt) birkaç tıkla yapmak istiyorum; böylece terminal ve uzun komut gerekmesin.
- Yusuf Ortatepe olarak, kendi modelimi Ubuntu'nun dosya penceresinden seçip confidence eşiğini kaydırarak önce shadow mode'da,
  dronu etkilemeden denemek istiyorum; böylece modelimin gördüğünü ve yön farkını hemen göreyim.
- Ahmet olarak, insanın boyunu seçip simi açmak, AUTO FOLLOW ile Follow Target'ı arayüzden seçmek, denemeyi kaydedip
  iki denemeyi yan yana karşılaştırmak istiyorum; böylece sonuçları videoyla ve sayılarla değerlendireyim.
- Ahmet olarak, takibin her aşamasını (kamera, insanı bulma, seçme, yön, gönderme, Kurt'un modu, dron) ayrı bir kutu
  olarak görmek, kutunun içini açıp ne yaptığını, kodunun nerede olduğunu ve ground truth'a göre ne kadar iyi olduğunu
  görmek, tek bir kutuyu değiştirip farkı karşılaştırmak istiyorum; böylece hiçbir parça kapalı kutu kalmasın (K12).

## Specific Requirements

**1. Tek uygulama, iki kip, yalnız önyüz**
- Komut `auto-follow-arayuz` (yerel pencere; tarayıcı değil). Üst şeritte **Simülasyon | Gerçek uçuş**; kip hatırlanır. Gerçek
  kipte sime özgü her şey **gizlenir** (soluklaşmaz).
- Arayüz hiçbir sürecin sahibi değildir: başlattığı her programı yeni oturumda (`setsid`) başlatır, çıktısını
  `~/auto-follow-kayitlar/arayuz/gunluk/<ad>_<tarih>.log`'a yazar; arayüz çökünce hiçbiri durmaz.
  **05.12 (kolay kapatma; gereksinim: tek adımda kapatmak, arkada çalışan program bırakmamak):**
  sahiplik kuralı yalnız çökmede geçerlidir; olağan kapatmada arayüz arkada bir şey bırakmaz. Yalnız sim kipinde (gerçek kip eskisi gibi):
  - **Simi kapat**, onay penceresinde ne durdurulacağını listeler (kayıt, zincir, sim yardımcıları, PX4 ve Gazebo) ve sırayla durdurur:
    kayıt (sim_kayit özetini yazana dek beklenir) → simden beslenen zincir (Kayıttan oynat'taki zincir durmaz) → PX4 → Gazebo
    ve üç yardımcı (eskisi gibi). İniş gerekmez.
  - Arayüzün açtığı sim kendiliğinden kapanınca (PX4 penceresi X, `pxh> shutdown`) yardımcılarla birlikte simden beslenen zincir de
    Ctrl+C alır (simsiz zincir boşa çalışır; sim yeniden açılınca eski zincir yön gönderemez, 12.50 ORTA).
  - **Arayüzü kapatmak** (pencerenin X'i, Ctrl+Q): bir şey çalışıyorsa pencere kapanmaz, sorar: "Arkada çalışanlar" listesi;
    **Hepsini durdur ve kapat** (varsayılan, Enter), **Açık bırak ve kapat**, **Vazgeç** (Esc). Hepsini durdur, Simi kapat'ın sırasını
    izler, her adımı pencerede gösterir; süre sınırında durmayana SIGTERM gider; hepsi durunca arayüz kapanır. QGC'ye dokunulmaz.
    Hiçbir şey çalışmıyorsa sormadan kapanır.
  - **Terminal kapanınca ya da terminalde Ctrl+C** (SIGHUP, SIGINT, SIGTERM): sormadan Hepsini durdur ve kapat.
  - **Açılışta** PX4 çalışmıyor ama zincir, sim yardımcıları ya da kayıt çalışıyorsa (önceki oturumdan kalmış): Olaylar'a turuncu satır
    ve bir kez sorar: **Durdur** / **Bırak**. PX4 çalışıyorsa bugünkü gibi hepsi kullanılır, sorulmaz.
  Süreler: zincir 5 sn, PX4 10 sn, yardımcılar 5 sn; süresinde durmayana SIGTERM, 5 sn sonra "durmadı" denip sıradakine
  geçilir; Gazebo OrphanWatch'ın kuralıyla. Kayda hiç SIGTERM gitmez (bitirirken yok sayar, öldürülürse özet yarım kalır):
  120 sn'de bitmezse dokunulmadan sıradakilere geçilir. Durdurma sürerken yardımcılara yalnız durdurma sinyal gönderir
  (HelperWatch beklemede). Kayıtlar'dan başlatılmış ozet / karsilastir listede görünür, durdurulmaz. İkinci sinyal
  (SIGHUP değil, ilkinden en az 0,5 sn sonra) beklemeden çıkarır, çıkış kodu 128+sinyal; terminal kapanınca gelen iki
  SIGHUP tek sayılır. Açılış sorusu yalnız gerçek /proc'ta, ilk taramadan ve tanıtım turundan sonra; soru açıkken PX4
  gelirse kendiliğinden kapanır, Durdur PX4 varken hiçbir şey durdurmaz. Ctrl+Q yalnız simde. Arayüz ölçeği değişince
  yeniden açılış sormaz. Arayüz çökerse ya da "Açık bırak ve kapat" denirse, arayüzün başlattığı yardımcılar PX4
  kapandıktan 10 sn sonra kendileri durur (12.12).
  **01.12:** klasörsüz yazılan komut önce çalışma klasörünün kendi Python ortamında (`.venv/bin`; Vision'ın kurulumu `vision_zinciri`'yi oraya koyar, `PATH`'e
  değil), sonra `PATH`'te aranır: arayüz, preset'lerini ve kartlarını gösterdiği Vision klasörünün zincirini başlatır. Komut yoksa ya da çalıştırılamıyorsa
  `setsid` başlatılmaz (kendisi hep başladığı için numarası "başladı" demek değildir) ve Olaylar "başlatılamadı" der; zincirde nereye bakıldığı da yazar.
- Yeniden açılınca durumu kendi belleğinden değil, simin konularından, UDP yayınlarından ve `/proc`'tan bulur: çalışan
  PX4 (örnek numarası, klasörü), Gazebo sunucusu, `sim_yon_paylas`, `sim_konum_paylas`, `sim_kutu_paylas`, `sim_kayit`, `vision_zinciri`,
  Kurt'un göndericisi, QGC. Yalnız arayüzün kendi `GZ_PARTITION`'ındaki süreçler sayılır.
- Uzun komut hiçbir yerde görünmez. Yardım (F1): lambaların anlamı, kısayollar ve her işin kısa terminal eşdeğeri
  (`make px4_sitl gz_x500_kamera_35_duz_alan`, pxh>'te `commander takeoff`, `vision_zinciri <tarif>`, `vision_ayar …`,
  `sim_rota <ad>`, `sim_kayit`, `sim_ozet`, `sim_karsilastir`).
- Ayarlar (Paneller menüsünün altında): Autopilot klasörü, QGC ve PlotJuggler dosyaları (önce `~/Applications`,
  `~/Desktop`'ta aranır, yoksa dosya penceresiyle bir kez seçilir), portlar ve adresler, gerçek kipin görüntü kaynağı;
  `~/.config/Auto-Follow/arayuz.ini`.
  **Arayüz ölçeği (02.12, ol; Ahmet; QGC'deki UI Scaling gibi):** %80, 90, 100, 110, 125, 150, 175, 200 (varsayılan 100;
  `arayuz.ini` `settings/uiScale`). Bütün arayüz (yazı, denetim, panel, resim) Qt'nin `QT_SCALE_FACTOR`'ıyla birlikte ölçeklenir.
  Yalnız açılışta uygulanabildiği için **Uygula** kaydeder ve arayüzü aynı komut satırıyla yeniden açar (sim, zincir, kayıt sürer).
  `--olcek` ve kullanıcının `QT_SCALE_FACTOR`'ı ayarı ezer (satır kapalı); arayüzün koyduğu değişken açtığı programlara geçmez.
  **03.12 (olc; gereksinim: pencere ekrana kendiliğinden sığar, QGC'deki gibi):** seçilen yüzde ekrana sığmıyorsa açılışta sığan en
  büyük yüzde (5'in katı, en az %50) uygulanır; seçim kayıtlı kalır, Ayarlar satırı iki yüzdeyi de söyler. En küçük yerleşim 1380×724;
  hesap başlık çubuğunu ve 4 piksel payı sayar. 1920×1080'de en büyük %135 (dock görünürken %130), 1366×768'de %90–95. Ortam
  değişkeninden (`QT_SCALE_FACTOR`) gelen ölçek sınırlanmaz.
  **04.12 (kon) birden çok ekran:** ölçek, bağlı ekranlardan en az yer kalanına sığacak kadar seçilir (Ayarlar satırı bunu söyler); bu
  yüzden büyük ekranda da küçülür (1920×1080'in yanında 1366×768 varsa en çok %90). Qt iki ekranda dock'u ve üst çubuğu bildirmediği için her
  ekranda 72 ve 32 piksel ayrılır. En küçük pencere her ekranda aynıdır; kaplı olmayan pencere küçük ekrana taşınınca 300 ms sonra ona
  sığacak kadar küçülür. Ölçek yalnız açılışta seçilir: sonradan takılan ekran için arayüz kapatılıp açılır. Tek ekranda hesap eskisiyle
  aynıdır. Sınırlar (r13): çıkarılan ekrandan sonra büyük pencere kendiliğinden küçülmez; ekran takılıp çıkarılınca Ayarlar'daki
  yüzde açılıştakini göstermeye devam eder.
  **Yazılar (03.12, olc; gereksinim: yazılar %100 ölçekte kolay okunur):** %100'de hiçbir yazı 13 pikselden küçük değil, gövde 14.
  Soluk gri yazı `#a6a6a6` (kartta fark 6,1; eskisi 4,4); kapalı düğme ve listeler eski grisinde (`textDisabled`).
- Ekrandaki her yazı Türkçe (ondalık virgül, birimli); kod içi adlar İngilizce.

**2. Üst şerit ve Durum lamba grubu**
- Soldan: ad · kip · **Durum** · (sim) ▶ ❚❚ ▸\| · Kalkış · İniş · Mod ▾ · … · (sim) Kayıt · ☰ Paneller · Yardım.
  `Mod ▾` ve `Preset ▾` düğmelerinin ipucu, kendi menüleri açıkken çıkmaz (04.12, kuc2).
- Durum kalemleri: Sim (çalışıyor / duraklatıldı / hız, son 10 sn ortalaması 0,95'in altında sarı / görünmüyor), PX4
  (son 3 sn kalp atışı; yoksa "QGC kapalı ya da yönlendirme kapalı"), Uçuş modu (ad `AVAILABLE_MODES`'tan), Hedef bilgisi
  (yön kaynağı; zincirse kip, kare/sn, yaş), Motorlar (çalışıyor + yükseklik), Kamera (kare/sn), Kayıt, Disk (20 GB);
  gerçekte ek olarak Batarya ve Telsiz.
  **01.12 (hk; Ahmet'in denemesi):** simde Hedef bilgisi iki kaynağı sayar: yön (zincir, `sim_yon_paylas`, Kurt'un göndericisi) ve
  konum (`sim_konum_paylas`, Follow Target için; süreç bulucunun listesinden). Biri varsa yeşil; ileti ikisini de söyler. Takipteyken
  etkin moda göre: AUTO FOLLOW'da yön yoksa turuncu "Yön gönderen yok", Follow Target'ta konum yoksa turuncu "Konum gönderen yok".
  "İki yön gönderici" ve "Vision hatası" önce gelir; ikisi de yokken ve takipte değilken gri. Gerçek uçuş kipi değişmez.
  **01.12 (r4 D3'ün kalanı, ya):** simde süreç bulucunun bulduğu PX4'ün sistem numarası kesin biliniyorsa (çalışma klasöründeki
  `parameters.bson`'da `MAV_SYS_ID` = örnek + 1; örnek 0'da alan yazılmaz, 1) ve QGC'nin ilettiği araç 5 sn boyunca başka bir sistemse
  PX4 kalemi sarı "Başka araç"; iki araç iletilirken "İki araç" metnine eklenir. Dosya yok, yarım ya da başka bir numara diyorsa (elle
  değişmiş) hiçbir şey söylenmez; gerçek uçuş kipi değişmez. Kaynak (PX4 v1.17.0): `ROMFS/px4fmu_common/init.d-posix/rcS:129-140`,
  `platforms/posix/src/px4/common/main.cpp:233-235, 551`, `px4-alias.sh_in:19-20`, `src/modules/mavlink/mavlink_main.cpp:106-113`.
  **01.12 (r6 K2, K3; r9 B1, B3, B7):** PX4 kaleminin sırası: port açılamadı (kırmızı) → "Aynı numarada iki araç" (kırmızı: değerler ikisinden
  karışık) → "İki araç" (sarı) → "Başka araç" (sarı) → bağlı → "Sistem N sessiz" (sarı: bilgi geliyor ama gösterilen araçtan değil) → "QGC kapalı" →
  "PX4 bilgisi yok". "İki araç" hangisinin gösterildiğini söyler (ilk duyulan) ve QGC'de de onun seçili olup olmadığına baktırır: arayüz QGC'de
  hangisinin seçili olduğunu bilmez. "Sistem N sessiz" arayüzü yeniden açmayı yalnız dron öbür numaradaysa önerir; değilse öbürü açık kalan bir sim
  olabilir (yeniden açılan arayüz yoksa gerçek dron yerine simi gösterir, dron dönünce de onda kalır). Metinde sabit süre yoktur. "Aynı numarada iki
  araç" uçuşta da güvenli olanı söyler: açık kalan sim kapatılır; sim yoksa `MAV_SYS_ID` yalnız yerde, motorlar dururken değiştirilir. Gerçek
  uçuşta süreç bulucunun bulduğu SITL'in instance'ı ve klasörü gerçek dronunmuş gibi yazılmaz. Olaylar'a birer satır yazılır: gösterilen araç
  değişince ve aynı numarada iki PX4 başlayınca (kırmızı); iki PX4 karışıkken uçuş modu ve motor satırı yazılmaz.
- Hepsi iyiyse tek yeşil "Durum"; değilse en kötü kalemin adı ve "+n". Üstüne gelince ayrıntı; ayrıntıdaki satırlarda
  ilgili tek düğme (Simi aç / Simi kapat, QGC'yi aç, Gazebo'yu kapat).
  **Durum penceresi menü gibi (01.12, dp; ua O1, O2):** fare lambada ya da pencerede olduğu sürece açık; ikisinden de çıkınca
  0,4 sn sonra kapanır (aradaki boşluk kapatmaz). Tıklama sabitler; Esc, dışarı tıklama ve lambaya ikinci tıklama kapatır.
  Eylem düğmeleri işini yapınca pencereyi kapatır; bilgi satırına tıklamak kapatmaz.
- Renkler v2'den (QGC koyu teması: zemin #222 / #282828 / #333, vurgu #3A9BDC, iyi #00e04b, uyarı #de8500, kötü
  #f32836), yazı tipi Ubuntu.

**3. Paneller, düzen ve Olaylar**
- Varsayılan **açık**: Pipeline (K12 A1; kapatılabilir), Dronun kamerası, Sayılar, Üstten görünüm, Rota (yalnız sim).
  Varsayılan **kapalı**: Kayıtlar, Olaylar, İnsanı klavyeyle yönet (yalnız sim). Blok ayrıntısı bir kutuya tıklayınca açılır. Hız ölçümü bir panel değil, kameranın üstünde bir katmandır
  (Ctrl+D), kapalı başlar.
- Açıp kapamak: kenar çubuğu (tek tık), Paneller menüsü (onay kutuları, "yalnız sim" etiketi), panel başlığında ×.
  Kapalı panelin adı çubukta ve menüde her zaman görünür.
- Yerleşim: solda kenar çubuğu; üstte, şeridin altında pipeline (tam genişlik); blok ayrıntısı kenar çubuğunun yanında
  açılır, kamerayı daraltır; ortada kamera, altında sekmeli alt yuva (Rota, Kayıtlar, Olaylar, Klavye); sağda Üstten
  görünüm + Sayılar; bölücüler sürüklenir.
- Düzen (açık paneller, bölücüler, seçili sekme) **her kip için ayrı** kendiliğinden hatırlanır; Paneller menüsünde
  "Varsayılan düzene dön" tek tıkla o kipin varsayılanına döner.
- 1366 × 768'de hiçbir panel taşmaz, yatay kaydırma çubuğu çıkmaz.
- Olaylar: arayüzün gördüğü olaylar (süreç başladı / durdu / düştü, istek ve cevap, mod değişimi, PX4'ün `STATUSTEXT`'i,
  kayıt), simde sim saatiyle, gerçekte duvar saatiyle; son 500 satır.

**3b. Görünümler: sekme düzeni A, QGC gibi (29.11, ar3; kararlar K14; Ahmet'in "fazla karmaşık" isteği; tasarım
`Deneme/arayuz_kod/sekme_tasarimi.md`)**
- Sol kenar çubuğu yerinde ve aynı görünüşte kalır; işi panel açıp kapamak değil, **görünüm seçmek**: **Uçuş · Bloklar ·
  Kayıtlar · Kurulum** (QGC'nin Fly / Plan / Analyze Tools / Vehicle Setup + uygulama ayarları). Ctrl+1…4 görünüme gider,
  Ctrl+Tab / Ctrl+Shift+Tab sıradaki / önceki; Ctrl+, Kurulum.
- **Uçuş**: Dronun kamerası, Üstten görünüm, Sayılar, alt yuvada Rota / Olaylar / Klavye (Rota ve Klavye yalnız simde);
  Sağlık (gereksinim 11) alt yuvada bir sekme olur. **Bloklar**: Pipeline (8 kutu + SİM satırı + Preset), Blok
  ayrıntısı, Dronun kamerası (seçili bloğun çıktısı). **Kayıtlar**: Kayıtlar paneli tam boy. **Kurulum**: Ayarlar
  (eskiden ayrı pencere; artık bu sayfada) + Kurulum denetimi (gereksinim 13). Hız ölçümü katmanı (Ctrl+D) görünümden
  bağımsızdır.
- Üst şerit (Durum, bağlantı kalitesi, sim düğmeleri, Kalkış / İniş / Mod, Kayıt, ☰ Paneller, Yardım) **her görünümde**.
- **Açılışta hep Uçuş** (görünüm hatırlanmaz). Kip değişince görünüm kalır.
- Panel aç/kapa yalnız **☰ Paneller** menüsünden (o görünümün panelleri) ve panel başlığındaki **×** ile. Bir panel başka
  görünümdeyse onu açan iş o görünüme geçer (ör. bir SİM çipine tıklamak, "Kayıttan oynat" bitince Uçuş, Ayarlar…
  Kurulum'a). Kayıttan oynatma başlayınca Uçuş'a geçilir (kamera ve zaman çizgisi orada).
- Düzen (açık paneller, bölücüler, alt yuvanın önündeki sekme) **kip × görünüm** için ayrı hatırlanır; "Varsayılan
  düzene dön" yalnız o kipin o görünümünü döndürür. Eski (görünümsüz) düzen anahtarları okunmaz: ilk açılışta varsayılan.
- Görünümde olmayan panel çizilmez; kamera topic'i yalnız kameranın göründüğü görünümde dinlenir (Kayıtlar ve Kurulum'da
  dinlenmez). Görünüm değiştirmek kasmaz: pencere gecikmesi < 20 ms (ölçülür).
- 1366 × 768'de her görünüm taşmasız.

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
  **04.12 (ust):** alan yazısı ("kameranın yerde gördüğü alan") hep sol alt köşededir. İnsan, tahmin, paylaşılan konum ve hız isteği yazıları,
  yerleri doluysa en yakın boş satıra kayar (en çok 100 piksel; bulunamazsa yerinde kalır) ve dronun çizimine binmez. Sabit
  yazılar (10 / 20 / 30 m, dronun yüksekliği) yer değiştirmez. Kural yalnız yazı–yazı ve yazı–dron içindir: insan noktası
  ya da çarpı bir yazının üstüne gelebilir.

**5. Sim denetimi (yalnız Simülasyon kipi)**
- ▶ sim kapalıyken "Simi aç" penceresi: İnsanın boyu (1,50–2,00 m, adım 0,01, varsayılan 1,72), Autopilot klasörü
  (varsayılan `~/Desktop/Projects/Auto-Follow/Autopilot`, worktree seçilebilir). "Aç": Ubuntu'nun terminalinde "PX4 SITL"
  başlıklı pencere, içinde standart komut (`make px4_sitl gz_x500_kamera_35_duz_alan`; boy 1,72 değilse önünde
  `INSAN_BOYU=<m>`, nokta ile). pxh> o pencerede durur. Sim açıkken ▶ / ❚❚ / ▸\| Gazebo'nun dünya denetimi.
  **02.12 (gp):** "Gazebo penceresi" kutusu (her açılışta boş, hatırlanmaz): boşken komutun önünde PX4'ün `HEADLESS=1`'i olur,
  Gazebo'nun kendi penceresi açılmaz (sonradan Paneller → "Gazebo penceresini aç"). Terminal komutu etkileşimli bash'te çalıştırır
  (`bash -i -c`): `~/.bashrc` okunur, NVIDIA PRIME satırları sime geçer. "Gazebo penceresini aç" da
  `setsid bash -i -c 'exec gz sim -g'` ile açar.
  **07.12 (sim_acilis):** "Aç" önce `kur.sh --denetle --json`'a bakar (px4, baglar, eklentiler); kur.sh'ın düzelttiği eksik
  varsa kur.sh'ı arayüz çalıştırır (pencere açık kalır, aşamayı ve kur.sh'ın son satırını gösterir), başarısızsa ya da PX4
  derlenmemişse sim açılmaz ve nedeni pencerede. Terminaldeki komut `script -qefc` ile çalışır (pxh> ve Ctrl+C aynı); çıktısı
  `gunluk/sim_terminal_<tarih>.log`, çıkış kodu `.exit`. Komut PX4 görünmeden (ya da görüldükten sonraki 20 sn içinde hatayla)
  biterse Simi aç yeniden açılır: kaç sn sonra, çıkış kodu, son satırlar.
- "Simi kapat" (Durum ayrıntısı): PX4'e SIGINT (pxh>'te Ctrl+C ile aynı); 10 sn'de kapanmazsa bildirir.
- **Yetim Gazebo koruması:** arayüzün açtığı simde PX4 çıkınca o simin Gazebo süreçleri 5 sn sonra hâlâ varsa kapatılır
  (SIGINT, 5 sn sonra SIGTERM) ve Olaylar'a yazılır; başka yerden açılmış simde PX4 yokken Gazebo 10 sn sürerse yalnız
  uyarı + onaylı "Gazebo'yu kapat".
- Kalkış / İniş (onaylı): çalışan PX4'ün klasöründeki `px4-commander --instance <n> takeoff | land`; onay "pxh> satırında
  `commander takeoff` yazmakla aynıdır" der. QGC kapalıyken: "PX4 yer istasyonu olmadan kalkmaz: QGC'yi aç".
  **30.11 (r4 O1, O2):** hiçbir istek sessizce atılmaz. İstemci çalışırken gelen istek sıraya girer ve önceki bitince
  gider (pxh>'te olduğu gibi; en çok 4, dolunca Olaylar'da söylenir). Olaylar'a her istek ("İstek: commander land"),
  sıraya girişi ve istemcinin sonucu ("px4-commander bitti: Tamam", "… Hata (255): PX4 server not running" sarı) yazılır.
  İstemcinin "Tamam"ı PX4'ün kabulü değildir (`commander` reddedilen komutta da 0 döner): kabul ya da red mod /
  motorlardan ve PX4'ün `STATUSTEXT`'inden ("PX4: …") görülür. Sim duraklatılmışken PX4'ün saati durur ve
  `commander takeoff` sim sürene dek bitmez: onay penceresi "Sim duraklatılmış: komut sim sürünce işlenir", bir komut
  beklerken "önceki komut bitmedi: bu komut sıraya girer" der. **01.12 (r6 K4, K5):** istemci hiç başlatılamazsa (PX4
  yeniden derlenirken klasörü yok) sıradakiler gönderilmez, her biri Olaylar'da "Gönderilmedi: …" (kırmızı) olur; hiçbiri
  sonraki bir basışla birlikte gitmez. Arayüz kapanırken çalışan istemci sonlanır, sıradakiler gönderilmez.
  **01.12 (r6 N8, nd):** Kalkış'tan sonraki 5 sn'lik "motorlar çalışmadı; PX4 reddetmiş olabilir" denetimi yalnız Kalkış'tan sonra başka istek
  gitmezse kurulur (sırada istek varken kurulmaz, sonraki istek başlayınca durur) ve yalnız motorlar hiç çalışırken görülmediyse uyarır.
- Mod ▾ (onaylı; etkin mod işaretli): AUTO FOLLOW = `px4-commander … mode ext1` (yalnız PX4'ün mod listesinde varsa),
  Hold = `mode auto:loiter`, Follow Target = **PX4 köprüsü** üstünden `MAV_CMD_DO_SET_MODE` (1, 4, 8) (K12: arayüz
  MAVLink açmaz; köprü, airframe'in `.post`'undaki tek ek MAVLink bağlantısının sahibidir; **H27**). İstek köprünün istek
  kanalına gider (UDP `127.0.0.1:5612`, `{"request": "mode", "mode": "follow_target"}`; m06 gereksinim 14); cevap
  (`accepted` | `rejected` | `no_answer` | `no_link` | `unsupported` + Türkçe neden) Olaylar'a ve onay penceresine yazılır,
  5 sn cevapsız → "köprü cevap vermiyor". Köprüden 1 sn'dir mesaj yokken Follow Target seçilemez: "PX4 köprüsü çalışmıyor
  (`sim_px4_kopru`); QGC'nin mod listesinden seçilebilir".
- **Mod listesinin iki kaynağı (01.12, mk; m06 Adım 62):** simde PX4'ün mod listesi QGC'nin yönlendirmesinden (QGC'nin isteğine
  PX4'ün cevabı) ve PX4 köprüsünün Dron mesajındaki `output.available_modes`'tan gelebilir. Köprünün listesi yalnız sim kipinde,
  gösterilen PX4'ün sistem numarasıyla aynıysa, o PX4 için QGC'nin listesi gelmemişse ve iki PX4 aynı numarayla görünmüyorsa
  kullanılır; ikisi de varsa QGC'ninki. Köprü 1 sn susarsa listesi bırakılır. `mavlink.modesSource` hangisi olduğunu söyler;
  AUTO FOLLOW'un notu listenin köprüden geldiğini yazar. Gerçek uçuşta yalnız QGC'nin listesi (yoksa not çareyi söyler).
- Gazebo penceresini aç (Paneller menüsü): aynı partition'da `gz sim -g`; kapatmak simi durdurmaz.
- Rota: katalog simin konusundan (Ö3; yoksa Autopilot klasöründeki `rotalar/`), rota seçimi, bölüme tıkla
  (`/model/insan/rota` ← "<rota> <bölüm>"), Baştan başlat, Durdur, ilerleme (`/model/insan/bolum`); insanın boyu bilgi
  olarak ("değiştirmek: simi yeniden aç"). İnsanın boyu sığmazsa ipucunda tam okunur (04.12, kuc2).
- Klavye (`panel.md` "Klavyeyle yönetme" aynen): W A S D fiziksel tuş yeri, Shift koşu, tuş basılıyken `cmd_yon` ≥ 10 Hz,
  bırakınca hız 0, pencere odağı gidince hepsi bırakılmış sayılır, tuş rotayı keser, "Rotaya dön"; yürüme 1,6 / koşu
  3,0 m/s.

**6. Pipeline (ana görünüm; K12, tasarım §4.1–4.2, §4.10–4.11)**
- Sabit sıralı **8 kutu**, soldan sağa: Kamera → İnsanı bul → Hedefi seç → Pikselden yön → Gecikme / gürültü → PX4'e
  gönder → Takip modu → Dron. Serbest düğüm editörü yok: kutuların yeri ve sırası sabit, her **slot**'ta yalnız seçenek
  değişir. İlk altı kutu Vision zincirinin slotlarıdır (m12 gereksinim 11: `kare_kaynagi`, `algilayici`, `hedef_secici`,
  `pikselden_yon`, `bozucu`, `gonderici`); son ikisi PX4 tarafıdır (Kurt'un modu, PX4'ün uçuş denetimi).
- Pencerenin üstünde varsayılan açık panel; kapatılabilir, kapalıyken adı kenar çubuğunda (A1). Eski "Bloklar" panelinin ve
  süreç yuvalarının yerine geçer (`sim_yon_paylas` ayrı kutu değildir: onun beş işi beş kutudur, kendisi ground truth
  preset'i "ground_truth"dur; kısa komutu kıyas aracı olarak kalır, A2).
- Her kutuda aynı satırlar (tasarım §2): sıra · Türkçe ad (+ kod adı, ilk geçişte); seçili seçenek (preset'ten
  değişmişse sarı); canlı özet (ör. "1 kutu · 55 ms · 17,8 FPS"); durum noktası (yeşil `running`, sarı `warning`,
  kırmızı `stopped`, gri `off` / `no_data` / bilgi yok); sahip rengi (mavi biz, sarı Ortatepe, turuncu Kurt, gri PX4);
  metrikler satırı (◆ = ground truth'a göre, son 30 sn; gerçek uçuşta "ground truth yok").
- Kutular arasındaki okun üstünde ne aktığı (kare 30 FPS, 1 kutu, AF_LOS 30/sn, hız isteği); hız isteğinin sayısı okun altında, kesilmeden
  (04.12, ust); akmıyorsa kesik ve gri;
  üstüne gelince son değer (ör. "yön 0,5° sol, 33,0° aşağı").
- Altında **SİM satırı** (yalnız sim): Dünya ve insan (boy), Rota (rota ve bölüm), Ground truth (`sim_kutu_paylas`), Kayıt;
  **konum hattı**: Konum kaynağı → Follow Target (Takip modu Follow Target değilse soluk); Dron'dan Kamera'ya ince **döngü
  çizgisi** ("dron dönünce görüntü de döner").
- Canlı değerler: altı Vision kutusu zincirin **durum mesajı sürüm 2**'sinden (`slots`, `ground_truth`; m12 gereksinim
  12, şema m12 "Varsayımlar"; sürüm 1 paketinde `slots` yoksa kutular yalnız genel alanlarla, "zincir slot bildirmiyor");
  Takip modu ve Dron simde **PX4 köprüsü**nün JSON'undan (öneri UDP 5613, m06), köprü yokken ve gerçek uçuşta QGC
  yönlendirmesinin standart mesajlarından (uçuş modu, eğim, hız isteği, STATUSTEXT). Kartların sabit metinleri **blok
  kataloğundan** (Vision `config/bloklar/<slot>.yaml`, m12 gereksinim 13; PX4 ve SİM blokları Autopilot `tez/sim/bloklar/`,
  m06, öneri): arayüz iki klasörü kendisi okur; Vision klasörü ayarlarda (yeni ayar).
- **SİM satırı ve konum hattı canlı** (28.11; m06 gereksinim 13, Adım 51; şema "Varsayımlar"da). Her kutu bir **çip**:
  durum noktası + ad + canlı özet; tıklanınca kendi kartı (katalog `tez/sim/bloklar/<slot>.yaml` + canlı değerler). Çipler
  durum gösterir; yardımcıyı başlatmak ve durdurmak kartın DURUM bölümünden yapılır (01.12).
  - Ground truth, Kayıt, Konum kaynağı: gz konusu `/auto_follow/sim_durum`'dan (her betik kendi slotunu saniyede 2 kez
    yollar). Arayüz bir kez abone olur, her slotun son mesajını ve geliş anını tutar. Nokta Vision'ınkiyle aynı kural
    (`running` yeşil, `warning` sarı, `stopped` kırmızı, `no_data` gri, `off` gri "kapalı"); bir slottan **2 sn** mesaj
    gelmezse gri "bilgi yok: `<betik>` çalışmıyor". Bozuk mesaj (JSON değil, `slot`'suz, 8 KB üstü) atılır ve sayılır.
  - Dünya ve insan: dünyanın adı + insanın boyu (`/model/insan/boy`); konumlar gelmiyorsa gri "sim kapalı". Rota:
    `/model/insan/bolum` (rota, bölüm, yüzde); yoksa gri "rota yok". Bu ikisinin ayrı durum mesajı yok (m06 kararı).
  - Canlı özetler: Ground truth "görünen %100 · 12,8 m · hedef var"; Kayıt "02:41 · 13,6 MB" (uyarı varsa ilki, sarı);
    Konum kaynağı "konum hatası ~2,7 m" (◆, son 30 sn ortanca) → "Follow Target · kullanılıyor / kullanılmıyor".
  - Kartta (blok ayrıntısı): giren → çıkan (mesajın `input` / `output`'u okunur cümleyle), **ayarlar** (mesajın
    `ayarlar`'ı, adı ve sınırları kartın `ayarlar`'ından), **metrikler** (mesajın `metrikler`'i, adı, birimi ve "nasıl
    hesaplandı ▸" kartın `metrikler`'inden; birimi `pay` olan 0–1 sayılar % olarak), durum ve `reason`. **Kayıt**
    kartında ayrıca dosya listesi (✓ ad · MB, yoksa —), süre (sim ve duvar saatiyle), RTF, klasör ve uyarılar (sarı,
    her biri bir satır). Ground truth kartı açıkken kamerada ground truth kutusu (mor kesik).
  - **Sim yardımcıları arayüzden başlar** (01.12, onaylandı: hem Simi aç hem karttaki düğme; yalnız sim ortamında).
    - "Simi aç" `sim_px4_kopru`, `sim_kutu_paylas` ve `sim_konum_paylas`'ı da başlatır. Üçü de sim ve PX4 gelene kadar
      kendisi bekler.
    - Arayüzün her programı gibi kendi oturumunda (setsid) başlarlar. Günlük:
      `~/auto-follow-kayitlar/arayuz/gunluk/<ad>_<tarih>.log`.
    - Çalışan ikinci kez başlatılmaz. "Çalışan": süreç bulucu onu görüyor ya da arayüzün başlattığı hâlâ yaşıyor.
      Sim kapanır kapanmaz yeniden "Simi aç"ta (28.12): kapanan simin yardımcıları durdurulur, durunca yenileri başlar.
    - `sim_yon_paylas` hiçbir zaman kendiliğinden başlamaz (14540'ta Vision zinciriyle çakışır).
    - Ground truth, Konum kaynağı, Takip modu ve Dron kartlarının DURUM bölümünde yardımcının durumu gösterilir: yeşil ya da
      gri nokta, "<komut> çalışıyor / çalışmıyor". Yanında Başlat / Durdur düğmesi vardır (Durdur = Ctrl+C, SIGINT).
    - **Konum hatası (03.12, ar1; Ahmet):** Konum kaynağı kartının DURUM bölümünde "Gerçekçi (~3 m)" (`sim_konum_paylas --seed 1`)
      ve "Hatasız" (`--hata 0`).
      **04.12 (kon):** betik çalışırken düğmeler onun yayınladığı ayarı (`ayarlar.hata`, `tohum`) gösterir: 0 m Hatasız, 3 m Gerçekçi
      (tohum 1 değilse altında yazar), başka değerde iki düğme de seçili değil ("~10 m" yazar). Arayüzün başlatmadığı betik görüldükten
      sonraki 5 sn mesajsızsa "bekleniyor", sonra "bilinmiyor"; 2 sn'den eski mesaj sayılmaz. Arayüzün başlattığı betikte ilk 2 sn
      ve mesaj gelmedikçe verilen ayar görünür. Betik çalışmıyorsa seçim görünür. Çalışan betikle uyuşmayan düğme betiği yeniden başlatır;
      uçuş modu Follow Target ise önce onay sorulur (o modun izlediği konum budur; AUTO FOLLOW'da sorulmaz).
      "bekleniyor" ya da "bilinmiyor" iken basmak da yeniden başlatır.
      Uyuşmayan düğmeye basınca çalışan betik Ctrl+C ile durur, durunca yeni ayarla başlar; 5 sn'de durmazsa
      ikincisi açılmaz ve nedeni Olaylar'a yazılır. Çalışmıyorsa yalnız sonraki başlatma ("Simi aç" dahil) değişir. Seçim
      kaydedilmez: her açılış Gerçekçi. Yalnız sim kipinde. Aynı tohum aynı hata dizisini verir, ama dizi rotayla değil betikle
      başlar: rota daha geç başlarsa aynı hata rotanın daha erken bir yerine denk gelir.
    - Arayüzün açtığı ya da arayüzden kapatılan simin PX4'ü kaybolunca üçüne Ctrl+C gider. Arayüz kapanınca ya da
      çökünce arayüz onlara bir şey göndermez; ama her birini `AUTO_FOLLOW_PX4_YOKSA_DUR=10` ortam değişkeniyle başlatır
      (Autopilot'un `--px4-gidince-dur` seçeneği): yardımcı kendi `GZ_PARTITION`'ındaki PX4'ü bir kez gördükten sonra o
      PX4 10 sn çalışmazsa Ctrl+C almış gibi kendisi durur (arayüz açıksa onun 5 sn'deki Ctrl+C'si önce gelir). Seçenek
      değil değişken: eski bir Autopilot'un betiği bilmediği değişkeni yok sayar, bilmediği seçenekte ise hiç açılmazdı.
      Arayüzün olağan kapatılışı: 1'in 05.12 maddesi (kolay kapatma).
    - Olaylar iletileri:
      - "<komut> başlatılıyor (günlük …)";
      - "<komut> başladı / durdu" (süreç bulucu);
      - "<komut> zaten çalışıyor: ikincisi başlatılmadı";
      - "<komut> başlatılamadı: komut bulunamadı … tez/sim/kur.sh";
      - "<komut> başlatılamadı: <günlüğün son satırı>" (5 sn içinde kapanırsa);
      - "Sim kapandı: sim yardımcılarına Ctrl+C …".
    - Gerçek uçuşta hiçbiri başlatılmaz, düğmeler görünmez.
    - Komutlar ayar dosyasında `bridgeCommand`, `truthCommand`, `positionCommand` adıyla durur (Ayarlar penceresinde yok).
      Sınamada `--kopru-komutu`, `--kutu-komutu`, `--konum-komutu` kullanılır. Bir komutun adı PATH'te yoksa
      `~/.local/bin`'e bakılır.
    - Süreç bulucu köprüyü de tanır (`px4_kopru.py`, `sim_px4_kopru`).
    - Süreç bulucu (01.12, dp; ua O3): aynı türden bulunmuş bir sürecin çocuğu ayrı süreç değildir (`kayit.py`'nin
      `gercek_degerler.py`'si); bir kaydın durması bilgi, uyarı değil (sonucu "sim_kayit bitti (…)").
    - Kısa komutların bulunması (01.12, sr): arayüzün başlattığı m06 kısa komutları (`sim_px4_kopru`, `sim_kutu_paylas`,
      `sim_konum_paylas`, `sim_kayit`, `sim_ozet`, `sim_karsilastir`) PATH'te, yoksa `~/.local/bin`'de aranır; hiçbirinde yoksa Olaylar
      kur.sh'ı söyler. `vision_zinciri`: `<Vision>/.venv/bin`, sonra PATH.
    - Köprü süreci çalışıyor ama mesaj gelmemişse Takip modu / Dron kartları, 7. kutu ve Mod ▾ "PX4 köprüsünden mesaj yok
      (köprü çalışıyor, PX4'ü bekliyor olabilir)" der; "PX4 köprüsü çalışmıyor" yalnız süreç yokken (sr).
    - Yardımcıların durması (sr, r10 D4): arayüzün açtığı ya da arayüzden kapatılan simin PX4'ü 5 sn (OrphanWatch'ın
      beklemesi) görünmezse üç yardımcıya Ctrl+C gider; terminalden açılmış olanlara da. Tek bir taramada PX4'ün görünmemesi
      hiçbirini durdurmaz.
  - **Konum kaynağı Üstten görünümde:** mesaj gelirken paylaşılan konum (turuncu, `output.position`) ve ground truth
    konumu (`input.position`; ikisi Gazebo dünyasında x doğu, y kuzey [m]) dronun eksenine çevrilip çizilir, aralarında
    kesik çizgi ve "paylaşılan ↔ ground truth: 2,3 m".
  - Gerçek uçuşta SİM satırı gizli; konu hiç gelmez.
- Zincir çalışmıyorsa altı kutu gri "zincir çalışmıyor" ve başlıkta "Preset seç → Başlat".
- 1366 × 768: kutular daralır, canlı satır kısalır; yine sığmazsa iki sıra (4 + 4). Yatay kaydırma çubuğu çıkmaz.
- Gerçek uçuş kipinde (tasarım §4.11): aynı 8 kutu; SİM satırı ve Gecikme / gürültü gizli; metrikler "ground truth yok",
  yalnız ölçüler (süre, confidence, FPS); Takip modu kutusunda canlı olanlar uçuş modu, hız isteği, eğim, PX4'ün yazıları;
  iç durum "uçuştan sonra ULog'dan". PX4 arm'lıyken, arm durumu bilinmezken ya da aynı numarada iki PX4 varken (**01.12, r9 B2:** arm
  durumu ikisinden karışık; açık kalan bir simin "disarmed"ı kilidi uçuşta açmasın) hiçbir kutu değişmez (turuncu kenar,
  "Motorlar çalışıyor: değişiklik yapılmaz"); kilit yokken istekler yalnız H19 kabul edilirse açılır.

**7. Blok ayrıntısı ve değiştirme (tasarım §2, §4.3–4.9, §5.2)**
- **Blok ayrıntısı:** kutuya tek tık; kenar çubuğunun yanında kart açılır: ne yapar (iki cümle), giren ve çıkan (tür +
  canlı örnek), seçenekler (çalışan işaretli; seçeneğin yanında takas türü: canlı · yeniden başlar ~1–2 sn · derleme · sim
  yeniden açılır), ayarlar (değer, en az–en çok, birim, takas türü), durum ve ölçüler (süre, FPS, son hata), kodun yeri ve
  sahibi (depo, dosya, işlev, kim, yol haritası maddesi), metrikler (tek başına ve takım içinde yan yana, her sayıda
  "nasıl hesaplandı ▸"). Çift tık, sağ tık yok.
- **Kamera panelinde yalnız o bloğun çıktısı** (tasarım §4.3 tablosu; Blender'ın düğüm önizlemesi gibi): İnsanı bul →
  bütün kutular + confidence, ground truth kutusu mor kesik; Hedefi seç → seçilen yeşil, eşiği geçen öbürleri sarı;
  Pikselden yön → ortada artı, ground truth yönünün düştüğü nokta mor; Gecikme / gürültü → son 2 sn'nin zaman çizgisi
  (girdi, çıktı); PX4'e gönder → son AF_LOS'un 6 alanı; Takip modu → iç görünüm (aşağıda); Dron → istenen ↔ ölçülen hız,
  eğim.
- **Kare eşleme (tasarım §5.2):** zincir resim yollamaz; arayüz kendi aldığı kamera karesine çizer. Son ~1 sn'nin kareleri
  canlı görüntüyle aynı boyda (yarım boy, 1152 × 648) tutulur; saklanan kare canlı karenin kendisidir, kopyalanmaz (02.12, nk;
  gereksinim: canlı görüntü kadar net; bedeli ~+65 MB bellek, ölçüldü); kutular `t_kare` / `kare_no` ile eşleşen kareye çizilir (görüntü ~60 ms geride: panelde yazılı;
  "En yeni kare" düğmesi gecikmesiz kareyi kutusuz gösterir). "Modelin gördüğü kare": model kartının ölçek ve kenar
  boşluğuyla (`model.scale`, `model.offset`).
- **Bir bloğu değiştirmek (§4.4):** kartta seçenek seç ya da "Model yükle…" / "Kendi .py dosyam…": masaüstü portalının
  `OpenFile`'ı (QtDBus, üst pencere kimliğiyle; süzgeç `*.onnx *.pt` / `*.py`), sürükle-bırak, Son kullanılanlar (8).
  Ön denetim anında (uzantı, ilk baytlar); son söz zincirin ayrı süreçteki sınamasıdır: geçmezse kutu kırmızı, Türkçe
  neden, eski blok sürer, dron etkilenmez. İstekler ayar kanalından (UDP 5611: `ayar`, `blok`, `model`, `kip`; m12
  gereksinim 8 ve 14); cevap gelene dek "deneniyor…", 15 sn cevapsız → "zincir cevap vermiyor". Dron AUTO FOLLOW'dayken
  yeniden başlatan değişiklik onay ister ve "önce Hold, sonra uygula" seçeneği verir.
- **Confidence eşiği:** kaydırıcı 0,05–0,95, adım 0,05, varsayılan 0,25, canlı; sürüklerken en çok 5 istek/sn, bırakınca
  son değer kesin gider; görünen değer zincirin cevabındaki ayardır. Dosya bloklarının `AYARLAR`'ı da kaydırıcı olur.
  **30.11 (r5 G):** "zincirin cevabı" durum paketinin `ayarlar`'ıdır (her pakette taze: zincir değişince de doğru); ayar
  kanalının son cevabı yalnız "deneniyor…" ve ret yazısı için kullanılır, zincir durunca ya da yeniden başlayınca
  silinir. Preset rozeti ve Kaydet / Farklı kaydet / Geri al da yalnız durum paketinden (zincir yokken görünmez).
- **Kare eşlemede ground truth (30.11, r5 B4, B5):** eşleme açıkken mor ground truth kutusu da gösterilen karenin
  damgasına en yakın kutudur (sahne kaynağı kutuları damgasıyla son ~1 sn tutar), en yeni kutu değil; Pikselden yön
  kartında da kare eşleme açıktır (artı ve yön noktaları zincirin karesine).
- **Shadow / active mode** (PX4'e gönder kartında): active'e geçiş onaylı (AUTO FOLLOW'dayken "takas takibi ~1,5 sn
  keser, Hold'a geçebilir"); 14540'a aynı anda tek gönderici: arayüz ikincisini başlatmaz (`sim_yon_paylas` çalışıyorsa
  önce onu durdurmayı önerir). Shadow'da `golge_fark_deg`'in son 10 sn ortancası 1°'yi aşarsa sarı uyarı (K1).
- **Preset'ler (§4.7):** pipeline başlığında liste (Vision `config/tarifler/` + `~/auto-follow-kayitlar/tarifler/`).
  Seçilince önce neyin değişeceği: kutu, şimdi, sonra, takas türü. Başlat / Durdur = `vision_zinciri <preset>` (`setsid`,
  günlük; kayıt sürüyorsa `--kayit`), durdurmak SIGINT. Değişen preset "değişti": Kaydet / Farklı kaydet / Geri al
  (dosyalar ve sha256 ile). Git'tekiler (öneri, m12): `ground_truth` (ground truth preset'i), `ground_truth_gecikmeli`,
  `coco_m10`, `ortatepe_v01_m10`, `ortatepe_v02_m10`, `follow_target`.
- **Karşılaştır (§4.5, A3):** varsayılan kayıttan, açık döngü: aynı kareler, iki seçenek, metrikler, bölüm bölüm oranlar
  ve zaman çizgisi (B'nin kaçırıp A'nın bulduğu kareler; tıklayınca o kare). Canlı karşılaştırma yalnız ucuz kutularda
  (Hedefi seç, Pikselden yön, Gecikme / gürültü). Uçuş karşılaştırması (kapalı döngü) Kayıtlar'dan (gereksinim 8).
- **Kayıttan oynat (§4.6):** Kayıtlar'dan bir deneme → Kamera kutusu "kayıttan", öbürleri o denemenin preset'iyle; ▶ ❚❚,
  gerçek zaman hızında ya da kare kare; zaman çizgisi (bölümler, kayıp anları, mod değişimleri; tıklayınca o kare).
  PX4'e gönder, Takip modu ve Dron yeniden çalışmaz: o uçuşun kaydını gri gösterir.
  Kayıttan oynat ve preset onaylarında "Kurt'un modu Hold ister" yalnız AUTO FOLLOW'da yazar; Follow Target'ta preset onayı "Follow Target bu yönü
  kullanmaz" der. Soru iki modda da sorulur (04.12, kuc2).
- **Yeni blok (§4.8):** şablondan (`~/auto-follow-bloklar/`, repo dışı, A4) ya da dosya seç → dosyanın kartı (`YAZAN`,
  `NE_YAPAR`, `AYARLAR` çalıştırılmadan okunur, m12 gereksinim 14) → ayrı süreçte sınama → shadow mode'da deneme.
- **Takip modu kartı (§4.9):** mod seçimi (AUTO FOLLOW, Hold: `px4-commander`; Follow Target: PX4 köprüsü), Kurt'un modunun
  dört adımı (denetle, geometri, süzgeç, yönlendirme; `auto_follow_status`'un alanları olduğu gibi), durum makinesi, son
  10 sn'nin hız isteği ve eğim grafiği, ayarlar (derlemenin `parameters.json`'undan: açıklama, birim, sınırlar). Kurt'un
  koduna dokunulmaz. Simde canlı değerler PX4 köprüsünden; köprü yokken "PX4 köprüsü gelince (H24, H27)".
  **28.11 (köprünün şeması m06 gereksinim 14, Adım 52a):** canlı kısım köprünün `takip_modu` mesajından (UDP 5613,
  saniyede 10; "Varsayımlar"):
  - Dört adım kutusu köprünün eşlemesiyle (`output.auto_follow.check | geometry | filter | guidance`; adlar Kurt'un
    mesajındaki gibi): 1 · denetle "yön geçerli mi?" (son örnek KABUL / RET ve nedeni `check_name`'den, gecikme, kabul /
    ret / "hedef yok" sayaçları), 2 · geometri (aşağı bakış açısı [°], yükseklik farkı, ölçülen yer uzaklığı), 3 · süzgeç
    (tahmini uzaklık, yer ve hız; yanında ground truth uzaklığı ve insanın hızı, sim), 4 · yönlendirme (tahmini ↔ istenen uzaklık,
    sınır öncesi ve sonrası hız isteği, burun yönü donmuş mu). Kurt'un açıları radyandır, ekranda dereceye çevrilir.
  - Durum makinesi: PASİF → TAKİP → KAYIP_BEKLE → HOLD isteği (Kurt'un adları); şimdiki durum yeşil kenarlı; her geçişin
    bu açılışta kaç kez olduğu `output.series.state`'ten sayılır (saniyede 50 örnek: 0,06 sn'lik fren de sayılır).
  - Son 10 sn grafiği: `output.series`'in (t, `speed_cmd`, `tilt_deg`, `state`) her örneği biriktirilir; hız isteği
    (turuncu) ve eğim (beyaz) ayrı eksenlerle, KAYIP_BEKLE aralıkları turuncu bant; sim saati geri giderse (PX4 yeniden
    açıldı) dizi sıfırlanır. En çok saniyede 10 kez çizilir.
  - Ayarlar: o anki modun PX4 parametreleri kataloğun satırlarıyla, değerleri mesajın `ayarlar`'ından (ULog'un
    parametreleri; `parameters.json`'un sınırları sonra).
  - Metrikler mesajın `metrikler`'inden, kartın adlarıyla; kartta birimi `%` olan değer zaten yüzdedir (`in_view_share`
    96,4), `-` / `pay` olan 0–1 paydır.
  - Dron kartı (`dron` mesajı): istenen ↔ ölçülen yatay hız ve farkı, eğim, açısal hız, aynı 10 sn grafiği; metrikler
    hız farkı (ortanca), en büyük eğim.
  - Pipeline'ın 7. ve 8. kutusu köprü varken onun mesajından ("TAKİP · 11,8 m · hız isteği 1,4 m/sn"; "◆ yarısı
    görüntüde %96,4 · kayıp 2"), 7 → 8 okunda hız isteği (aşağıda). **Köprüden 1 sn mesaj yoksa** kutular QGC yönlendirmesinin
    standart mesajlarıyla (bugünkü gibi) ve kartta "canlı akış yok: PX4 köprüsü çalışmıyor (`sim_px4_kopru`)"; köprü
    yol C'deyse (`output.source` `px4_listener`) sarı ve "canlı akış yok: px4-listener, saniyede ~5"; gerçek uçuşta
    "iç durum: uçuştan sonra ULog'dan".
  - **7 → 8 okundaki "hız isteği" (04.12, hiz):** uçan modun isteğidir: AUTO FOLLOW'da Kurt'un `guidance.vel_cmd`'sinin yatay boyu, Follow
    Target ve Hold'da Dron kutusundaki "istenen" (`speed_sp`). Kalkışta, inişte, öbür modlarda, gerçek uçuşta, köprü yokken ya da değer
    boşken yalnız "hız isteği" yazar. Gerçek 0,0 yazılır. Takip modu mesajı `stopped` ise (sim duraklatıldı, PX4 kapandı) ok kesik,
    gri ve sayısızdır. Köprü kapanırken son sayı en çok 1 sn kalabilir. Üstten görünümdeki turuncu ok yalnız AUTO FOLLOW'dadır (aşağıda).
    Follow Target'taki sayı modun isteğidir, PX4'ün son isteği (`vehicle_local_position_setpoint`) değil.
  - Üstten görünümde modun tahmini (`target_est_ned`) turuncu çarpı, ground truth insanın yanında; aralarındaki fark
    yazılır; modun hız isteği (`guidance.vel_cmd`) dronun önünden 2 sn'lik uçuş uzunluğunda turuncu ok (tasarım r6).
    Takip modu mesajı `stopped` ise bu ok ve sayısı çizilmez; tahminin çarpısı kalır (04.12, tst). Takip modu ve Dron kutuları son
    sayıyı yazmayı sürdürür, yalnız rengi "durdu" olur.
  - **Uçan moda göre (29.11):** dört adım AUTO FOLLOW uçarken (ya da takip modu yokken); Follow Target uçarken PX4'ün
    kendi konuları (`output.follow_target`: tahmincinin geçerliliği, insanın tahmini yeri ve hızı, takip ve yörünge
    açısı) ve üstten görünümde tahmincinin `pos_est`'i; Hold'da tek satır. Durum makinesi hep görünür (Kurt'un bekleyişi).
  - **Boş değer 0 değildir (04.12, bos):** PX4 köprüsünün ve zincirin boş (`null`) yolladığı değer 0 diye gösterilmez: "—" yazılır ya da
    o parça yazılmaz; vektörde yalnız boş eleman "—" olur. Gerçek 0, 0 yazılır. Kapsam: Takip modu ve Dron kartları, dört adım,
    Follow Target satırları, pipeline'ın 2. ve 6. kutusu, 1 → 2 → 3 ve 6 → 7 okları, zincir kartlarının Giren / Çıkan satırları.
    Modun tahmini boşsa üstten görünümde çarpı da hız oku da çizilmez. Adım 3 tahmin boşken, adım 4 hız isteği boşken gridir
    (KAYIP_BEKLE'de istek gerçekten 0'dır, adım 4 yeşil kalır). Ayrı: Hedef seç'te boş "hedef yok" demektir; `hz` boşken
    "0 FPS" doğrudur ("son 2 sn'de kare yok"). Sağlık'ın titreşimleri, SİM kutularının konumu ve köprüsüz Dron kutusu kapsamda değil.
- Yapım sırası (A5): önce canlı pipeline + İnsanı bul kartı + preset'ler; sonra öbür kartlar; köprü gelince Takip modu
  kartı; sonra kayıttan oynat + karşılaştır; sonra yeni blok (tasarım §7.2).

**8. Kayıt ve Kayıtlar**
- **Amaç (03.12, ar1):** kayıt penceresinde isteğe bağlı satır; doluysa `sim_kayit <ad> --amac="<metin>"`, boşsa seçenek verilmez.
  Her açılışta boş. Kayıtlar'da denemenin adının üstüne gelince görünür.
  Gösterilen terminal satırında, metinde `"`, `$`, ters tırnak, `\` ya da `!` varsa amaç tek tırnaklıdır; bash'e verilince yazılan
  metnin aynısı çıkar. Satır düz metindir (`<b>` olduğu gibi görünür). Arayüzün kendi çalıştırması değişmedi (04.12, kuc).
- Kayıt (sim): ad penceresi (varsayılan tarifin adı) → `sim_kayit <ad>` ayrı oturumda; şeritte süre (sim saatiyle);
  ikinci basış SIGINT (Ctrl+C ile aynı; özeti `sim_kayit` yazar). Zincir çalışıyorsa `kayit` isteği (Ö1); yoksa "zincirin
  kaydı bu denemeye girmez: zinciri yeniden başlat" uyarısı.
- Kayıtlar paneli (iki kipte): `~/auto-follow-kayitlar/denemeler/` (yeni üstte): ad, tarih, süre, yön kaynağı ve model
  (`deneme.yaml`), üç ölçüt (`ozet.json`: insanın en az yarısı görüntüde %, ortanca uzaklık, takipten düşüş); olmayan
  alan "—".
- Düğmeler: Özeti aç (`ozet.txt`; yoksa önce `ozet <deneme>`), Klasörü aç, Karşılaştır (2–3 seçiliyken; `karsilastir
  <d1> <d2> [<d3>]`, ilerleme), bitince Raporu aç (`rapor.pdf`, yoksa `rapor.html`), Yan yana videoyu aç, PlotJuggler'da
  aç (`-n -l plotjuggler_karsilastir.xml`).
- Disk: `denemeler/` + `~/.gz/sim/log` 20 GB'ı geçince Durum sarı ve Olaylar'a not; arayüz hiçbir şey silmez.
- Gerçek kipte Kayıt düğmesi gizli (yer istasyonu kaydı m24/m26).
- **29.11 (ar3; k2'nin komutları asıl Autopilot dalında, m06 Adım 45 + 53):** okuma ve istekler:
  - **Kayıt düğmesi:** basınca ad penceresi (varsayılan: zincir çalışıyorsa preset'in adı, değilse `deneme`; yalnız harf,
    rakam, `_`, `-`); "Kaydet" → `sim_kayit <ad>` (`setsid`, günlük `gunluk/sim_kayit_<tarih>.log`). Kaydın sürdüğü
    `denemeler/aktif` bağından ve süreç bulucunun `sim_kayit`'inden okunur (arayüz kapanıp açılınca da); şeritte süre
    SİM satırının Kayıt mesajının `duration_s`'inden (sim saati), mesaj yoksa arayüzün gördüğü ilk sim anından. İkinci
    basış `sim_kayit`'e SIGINT (Ctrl+C ile aynı; özeti `sim_kayit` yazar); 20 sn'de bitmezse Olaylar'a uyarı. Zincir
    çalışıyorsa `aktif` bağı görününce bir kez `{"komut": "kayit", "klasor": "<deneme klasörü>"}` (Ö1); çalışmıyorsa
    Olaylar'a "zincirin kaydı bu denemeye girmez" (klasörden sonra gelen zincire de sorulur: madde 10, 01.12). Sim kapalıyken düğme soluk ("önce simi aç").
  - **Kayıtlar paneli:** liste ayrı iş parçacığında okunur (pencere iş parçacığı hiç dosya okumaz): her alt klasör bir
    deneme (`aktif` bağı ayrı satır değil, o satır "kayıt sürüyor"); `deneme.yaml` sistemin `python3` + PyYAML'ıyla (ayrı
    süreç, kataloğun yöntemi), `ozet.json` Qt'nin JSON'uyla. Sütunlar: ad, tarih ve saat (`deneme.tarih`,
    `baslangic_yerel`), süre (`saat.kayit_sonu_sim_s − kayit_basi_sim_s`, yoksa `ozet.genel.sure_s`), yön kaynağı
    (`bloklar.yon_kaynagi.ad`; zincirse preset `bloklar.vision_zinciri.tarif` ve modelin dosya adı), takipçi
    (`bloklar.takipci.ad`; sığmayan ad ipucunda tam okunur: 04.12, kuc2), üç ölçüt (`ozet.genel.en_az_yarisi_goruntude_yuzde` %,
    `ozet.genel.uzaklik_ortanca_m`,
    `ozet.modlar.takipten_dusus`), video var mı. Olmayan ya da bozuk alan "—", satır yine görünür; okunamayan
    `deneme.yaml` satırın sonunda Türkçe neden. Yeni üstte (klasör adının tarih-saati). Klasör değişince
    (QFileSystemWatcher) ve kayıt sürerken 5 sn'de bir yenilenir.
  - **Düğmeler** (seçime göre etkin): Özeti aç (`ozet.txt`; yoksa önce `ozet <klasör>`, bitince açılır), Kurt'un analizini aç (03.12, ar1: `af_log_analiz.txt`;
    yalnız tek deneme seçiliyken ve dosya varken görünür; sistemin programıyla açılır; `ozet.json`'da `kurt_analizi` `null` ise düğme
    görünmez (analiz başarısız), alan yoksa ya da `ozet.json` okunamıyorsa yalnız
    dosyanın varlığına bakılır (04.12, kuc)), Klasörü aç,
    Kayıttan oynat… (bir seçili ve videolu; gereksinim 8b), Karşılaştır (2–3 seçili; `karsilastir <klasör1> <klasör2>
    [<klasör3>]`, tam yollarla; sürerken geçen süre ve "rapor yazılıyor…", bitince günlükteki `Yazıldı: <klasör>/`
    satırından çıktı klasörü), Raporu aç (`rapor.pdf`, yoksa `rapor.html`), Yan yana videoyu aç (`yan_yana.mp4`),
    PlotJuggler'da aç (ayarlardaki AppImage, çalışma klasörü karşılaştırmanın klasörü, `-n -l
    plotjuggler_karsilastir.xml`). Seçili iki-üç denemenin daha önceki karşılaştırması varsa (m06 53g: klasör adları
    `<klasör1>__<klasör2>`, uzun adda m06'nın kısaltması `<her klasörün ilk 19 harfi __ ile>_<sha1'in ilk 10'u>`) son üç
    düğme hemen etkin; düğme yalnız dosyası (`rapor.pdf` / `rapor.html`, `yan_yana.mp4`,
    `plotjuggler_karsilastir.xml`) varken etkin. **30.11 (r5 C1, C2):** eski ad `<ad1>__<ad2>` ARANMAZ: deneme adları
    benzersiz değil (sim_kayit'in varsayılanı "deneme"), başka iki denemenin raporunu açtırırdı. Dosyalar ve klasörler masaüstünün
    varsayılan programıyla (`xdg-open`, `setsid`); ekran dışı çalıştırmada hiçbir program açılmaz, yalnız komut Olaylar'a
    yazılır (sınama komutun doğruluğunu bundan okur).
  - **Disk:** 5 dk'da bir ve liste yenilenince ayrı iş parçacığında `denemeler/` + `~/.gz/sim/log` (sabit bağlar bir kez
    sayılır, m06'nın `storage_warning`'i gibi); panelin altında "kayıtlar 3,4 GB · Gazebo kayıtları 0,1 GB / 20 GB";
    20 GB'ı geçince Durum'da "Disk" kalemi sarı ve Olaylar'a bir not. Arayüz hiçbir dosyayı silmez, taşımaz, yazmaz
    (deneme klasörleri yalnız okunur).

**8b. Kayıttan oynat ve Karşılaştır ekranı (29.11, ar3; tasarım §4.5, §4.6, §5.4, §5.5; Vision m12 §20–§26, ko)**
- **Başlatmak:** Kayıtlar'da bir deneme → "Kayıttan oynat…" (pipeline başlığında da). Çalışan zincir varsa önce
  durdurulsun mu diye sorulur (onaylı SIGINT). Zincir `vision_zinciri <deneme klasörü> --duraklat --oynatma kare`
  (`setsid`, günlük) ile açılır: denemenin preset'iyle, ilk karede duraklatılmış; PX4'e hiçbir şey gitmez (zincir kipi hep
  shadow, PX4'e gönder `off`). Arayüz bu sırada "oynatma kipi"ndedir: oynatmayı durumdaki `oynatma` alanından tanır
  (kendi belleğinden değil; arayüz yeniden açılınca da oynatma görünür).
- **Durum mesajının `oynatma` alanı** (ko): `deneme`, `klasor`, `durum` (`oynuyor` | `duraklatildi` | `bitti`), `hiz`
  (`gercek` | `kare`), `kare_no` (0'dan, `kamera_kareler.csv`'nin sırası), `toplam`, `t`, `t_bas`, `t_son` (sim saati),
  `yayin_gecikmesi_ms`, `gecikme_kaynagi`, `px4` (`kayittan`), `px4_kaydi` (ULog adları), `atlanan`, `not`, `preset`,
  `preset_kaynagi`, `degisen`. Sürüm 1'in `kare_no`'su zincirin sayacıdır, kullanılmaz.
- **İstekler** (ayar kanalı, UDP 5611): ▶ `{"komut": "play"}`, ⏸ `{"komut": "pause"}`, hız `{"komut": "speed", "hiz":
  "gercek" | "kare"}`, zaman çizgisinde tıklama / sürükleme bırakılınca `{"komut": "seek", "t": <sim s>}`, işarete
  tıklama `{"komut": "seek", "kare_no": n}`, ▸| kare `seek kare_no + 1`. Cevap "deneniyor…" → zincirin Türkçe cevabı
  Olaylar'a.
- **Kamera kutusu "kayıttan":** arayüz `kamera.mkv`'yi kendisi çözer (GStreamer, ayrı iş parçacığı: `filesrc ! matroskademux
  ! h264parse ! decodebin`, yarım boy) ve durumdaki `oynatma.kare_no` karesini gösterir; zincirin kutuları o karenindir
  (kare eşleme oynatmada kapalı). Kamera panelinin başlığında "kayıttan · <deneme> · kare 1 234 / 3 662 · sim 107,5 sn",
  rozetler denemenin `gercek_degerler.csv`'sinden (görünen pay, o karenin zamanına en yakın satır). Pipeline'da Kamera
  kutusu "kayıttan: kamera.mkv · kare n / toplam", İnsanı bul … Gecikme / gürültü yeniden çalışan (mavi kenar), PX4'e
  gönder gri "gönderilmez (kayıttan oynatma)", Takip modu ve Dron gri "o uçuşun kaydı".
- **Takip modu ve Dron "o uçuşun kaydı":** denemenin dosyalarından, `oynatma.t`'ye göre: uçuş modu `olaylar.txt`'nin
  `mod:` satırlarından; dronun hızı, eğimi (yatış ve yunuslamadan), insana uzaklığı ve görünen payı `gercek_degerler.csv`'den
  (o anın satırı). Kurt'un iç durumu (`auto_follow_status`) ULog'dadır: kartta "iç durum: px4.ulg'de → PlotJuggler'da
  aç" (arayüz ULog çözmez; varsayım: ilk sürüm). **30.11 (r5 E):** sim_kayit takip sırasında PX4'ün kaydedicisini
  yeniden başlatabilir (`px4_kaydi` birden çok ULog); açılan ULog oynatmanın anını içeren: `olaylar.txt`'nin kaydedici
  satırlarının ("PX4 kaydedicisi yeniden başlatıldı") zamanları sırayla `px4_kaydi`'nin ikinci, üçüncü… dosyasının
  başıdır; kartta hangi dosya olduğu yazar.
- **Oynatmada ground truth kutusu (30.11, r5 B1):** kamera panelindeki mor kesik kutu oynatmada kaydın o anının kutusu
  (`gercek_degerler.csv`, `sceneNow`), canlı simin değil; kutu çizilmiyorsa "mor kesik: ground truth" yazısı da yok.
  **04.12 (mor):** karenin kayıttaki zamanı kaydediciye vardığı andır; görüntü ondan eskidir. Kutu, o zamandan durumun
  `oynatma.yayin_gecikmesi_ms` değeri düşülerek seçilir (yayın videosunda 60; 720p, 1080p ve tam boyda 0). Değer yoksa ya da 0 ise
  karenin kendi zamanı kullanılır. Koda sabit sayı yazılmadı. Gecikme kareden kareye oynar: hızlı anda birkaç piksel kayma kalabilir.
- **Zaman çizgisi** (kameranın altında, oynatma kipinde): uzunluk `t_bas … t_son`, imleç `oynatma.t` (beyaz); rotanın
  bölümleri (`olaylar.txt`'nin "rota: <rota>, bölüm <ad>" satırları; yoksa `gercek_degerler.csv`'nin `section`'ı), o
  uçuştaki kayıp anları (turuncu: görünen pay 0,5'in altına indiği aralıklar), mod değişimleri (mavi), karşılaştırma
  bittiyse "B'nin kaçırıp A'nın bulduğu kareler" (kırmızı, `b_kacirdi_a_buldu.csv`). Tıklama / sürükleme o ana gider;
  kırmızı işarete tıklama o kareye; "◀ önceki farklı kare / sonraki ▶". ▶ ❚❚ ▸| kare, hız (gerçek zaman · kare kare),
  "Oynatmayı bitir" (zincire SIGINT). Durum `bitti`yse ▶ baştan oynatır (`seek kare_no 0` + `play`).
- **Karşılaştır** (blok kartında, İnsanı bul … Gecikme / gürültü): "A: şimdiki seçenek" ↔ "B: ▾" (kataloğun öbür
  seçenekleri, git'teki preset adları, Model yükle'nin dosyası); kayıttan (oynatma sürerken; değilse Kayıtlar'dan
  seçili deneme: `"deneme": "<klasör>"`) `{"komut": "compare", "yuva": <slot>, "a": .., "b": .., ["taban": <preset>]}`;
  canlı (yalnız Hedefi seç, Pikselden yön, Gecikme / gürültü) `{"komut": "compare", "tur": "canli", "yuva": .., "b": ..}`;
  durdur `{"komut": "compare", "dur": true}`. İlerleme durumdaki `karsilastirma`'dan (`evre` a / b / metrikler, `yuzde`,
  `kalan_s`, `kare` / `toplam`): çubuk + "%42 · kalan ~3 dk 10 sn · B koşuyor". Bitince (`durum` `bitti`) sonuç tablosu:
  bulma oranı (recall), yanlış alarm, IoU ortancası, yön hatası ortancası (`null` → "uygulanmaz" ve `yon_neden`, 0
  gösterilmez), görünen kare; A, B, fark (B − A); altında bölüm bölüm bulma oranı (`<klasor>/metrikler.json`'un
  `kirilim.bolum`'u, rota kapsamı) çubuklarla; "B'nin kaçırıp A'nın bulduğu kare: 125" → zaman çizgisinde kırmızı.
  Kamera panelinde "A | B" düğmesi: aynı kare iki seçeneğin kutularıyla yan yana (`kareler.csv`'den). Canlı
  karşılaştırmada kartta son karenin iki çıktısı ve `fark_deg`, son 30 sn'nin metrikleri. Aynı anda tek karşılaştırma
  (zincir ikincisini reddeder; arayüz düğmeyi soluk yapar). **30.11 (r5 A, rg):** kayıttan karşılaştırmanın sonucu bir
  denemenindir (`metrikler.json`'un `deneme`'si): sonuç tablosu ve kırmızı işaretler yalnız o deneme oynarken ya da
  Kayıtlar'da seçiliyken görünür; başka deneme oynarken işaret çizilmez, kartta "bu sonuç <deneme>'nin" yazar.
  Durdurulan karşılaştırmanın durumu zincirde `durduruldu`. Tabloda zincirin yeni satırları da: "Gönderilen karar"
  (`gonderilen_karar`, kare) ve "Karar yaşı (ortanca)" (`karar_yasi_ms.ortanca`, ms); canlı karşılaştırmanın
  `b_skipped`'i "B'nin atladığı kare".
- Kasmama: oynatma ve karşılaştırma sürerken pencere gecikmesi < 20 ms (çözme ve dosya okuma ayrı iş parçacığında).

**9. Gerçek uçuş kipi**
- Gizlenenler: Rota, Klavye, ▶ ❚❚ ▸\|, sim hızı, Simi aç/kapat, Gazebo penceresi, Kalkış / İniş / Mod, Kayıt.
- Eklenenler: Durum'da Batarya (kalan % ve PX4'ün uyarı düzeyi) ve Telsiz (`RADIO_STATUS`: sinyal, kayıp paket);
  uzaklık, açı ve Üstten görünüm "(tahmin)" etiketli. **30.11 (r4 O3):** PX4'ün uyarı düzeyi `BATTERY_STATUS`'un
  `charge_state`'i (düşük sarı; kritik, acil, arızalı, sağlıksız kırmızı); gelmezse arayüzün eşikleri (%20 kırmızı,
  %35 sarı). MAVLink bağlantısı yokken (kalp atışı 3 sn yok) Batarya ve Telsiz gri ve "son değer %64 · n sn önce": son
  değer iyi görünmez.
  **01.12 (r4 O3'ün kalanı):** Telsiz, Sağlık panelinin hesapladığı paydan (fade margin) renklenir, iki yönün
  **kötüsünden** ("yerde": yer telsizinin duyduğu; "dronda": drondaki telsizin duyduğu). < 5 dB sarı: Mission Planner kalan
  menzili küçük paydan 5 dB ayırarak hesaplıyor (`CurrentState.cs`, `DistRSSIRemain`). ≤ 0 dB kırmızı: sinyal gürültüye
  inince bağlantı kopar (ArduPilot, SiK Radio Advanced Configuration). Yalnız bir yön biliniyorsa o yön kullanılır ve
  öbürüne "bilinmiyor" yazılır; bilinen tek yön iyiyse renk gri kalır (bilinmeyen yön kötü olabilir), kötüyse uyarı
  verilir. İki yön de bilinmiyorsa gri. Yüzde (`rssi · 100 / 254`) birimi olmadığı için artık gösterilmez.
  **01.12 (r6 N7, bb):** Batarya'nın "bilgi eski" eşiği `max(5 sn, 3 × ölçülen geliş aralığı)` (Sağlık'ın `isStale` düzeni); yavaş telsizde
  (SYS_STATUS 3,5 sn'de bir) gri ↔ yeşil titremez. Kalp atışı varken metin "(bağlantı var; batarya bilgisi x sn'de bir geliyordu)", yoksa "(bağlantı yok)".
- Kaynaklar: PX4 bilgisi QGC yönlendirmesinden (simdekiyle aynı); görüntü ve Vision durumu ayarlardaki kaynaktan
  (Varsayımlar: m24, m05).
- Arayüz drona hiçbir şey göndermez: uçuş komutu yok (H6), sim bağlantısı yok, MAVLink yolu tek yönlü.
- Sınama kayıttan oynatmayla: sahte MAVLink (arm, mod, batarya, telsiz), sahte durum JSON'u, kayıtlı `kamera.mkv`'yi
  H.264/RTP yayınlayan GStreamer boru hattı. Bench ve uçuş doğrulaması m24 / m25'in işidir.

**10. Kasmama, sağlamlık, sürümler ve sınama**
- Hiçbir dış veri pencere iş parçacığında beklenmez: kamera ayrı işçide, MAVLink kendi iş parçacığında (pencereye 5/sn
  özet), konumlar 10/sn, durum JSON'u yalnız en yeni paket, Üstten görünüm en çok 30/sn çizer.
  **01.12 (se'nin H1'i, zb):** süreç bulucunun sonucu QML'de izlenen bir özellikten okunur (`ProcessFinder.kinds`): terminalden
  başlatılan zincir ve `sim_kayit` de görünür (Durdur, `runningPreset`, Durum'un Kayıt kalemi), bitince söner. Zincirden kaydını deneme
  klasörüne yazması kaydı kim başlatmış olursa olsun istenir (`chainRecordFolder`).
  **01.12 (r8 C3, zk):** bu istek aynı zincir süreci ve aynı klasör için bir kez gider; yeni bir zincir sürecine aynı klasör yeniden sorulur
  (klasörde ilk zincirin dosyaları varsa zincir reddeder: Olaylar'da sarı). Klasörden sonra gelen zincire ilk durum paketinden sonra ve yalnız
  `sim_kayit` çalışırken sorulur (çökmüş bir kayıttan kalan `aktif` bağı eski denemeye yazdırmasın). Kaydını zaten o klasöre yazan zincire ve
  oynatma zincirine (paketin kendi "oynatma" alanı) sorulmaz. Preset'in adı (`runningPreset`) yeni zincirin ilk paketine dek komutun
  argümanından okunur (yol verilmişse yalnız adı). Süreç numarası değişince ilk 300 ms'de okunan paketler eski zincirin sayılır. **Sınırı:**
  pencere tam o arada bir kez daha 300 ms'den uzun takılırsa eski paket yine sayılabilir (üretilmedi).
  **04.12 (zkl):** kayıt bitince zincir denemeden çıkar. `denemeler/aktif` yok olduktan 1,5 sn sonra, çalışan zincir durum paketinin
  `kayit` alanında hâlâ o denemenin klasörünü söylüyorsa arayüz bir kez `{"komut": "kayit", "klasor": null}` yollar (m12 gereksinim 8;
  zincir yeni, tarih adlı bir klasörde sürer). İstek gitmez: zincirin kaydı başka klasördeyse (kullanıcı değiştirdiyse), zincir
  çalışmıyorsa, bağ 1,5 sn içinde geri geldiyse ya da yeni bir kayıt başladıysa, arayüz o kaydı hiç görmediyse. Cevap gelmezse Olaylar'a sarı
  satır yazılır, yeniden sorulmaz; zincir eski klasörde kalır. Zincir kayıttan sonra yaklaşık 2 sn daha eski klasöre yazar
  (ölçülen son satır: sim saatiyle +1,6–1,9 sn); o satırları `sim_ozet` saymaz (m06 Adım 61a). Sim kapanınca zincir açık kalır: istek o zaman da gider
  ve zincir boş bir klasör açar (zgd K1).
  **01.12 (r5 V, kz):** kayıttan oynatmanın videosu ve denemenin dosyaları kapatılırken ya da yenisi açılırken pencere işçiyi
  beklemez; eski işçi kesilir, sonuçları kuşak numarasıyla atılır; işçi nesneden uzun yaşayabilir ama kesildikten sonra nesneye ve
  kameraya ulaşmaz. Program kapanırken işçiler en çok 2 sn beklenir; dosyası hâlâ cevap vermeyen işçi Türkçe uyarıyla sürecin sonuna
  bırakılır. Ölçülen: kapatma çağrısı en kötü 0,02 ms (eskisi sıradan kayıtta 119–129 ms, geç cevap veren dosyada 1,4 sn).
  **01.12 (yk):** arayüz kapanırken süren bir okuma (blok kataloğu, preset'ler, Kurulum denetimi, rota denetimi) sonlandırılır; sonucu yok edilen
  nesneye ulaşmaz. Kamera öğelerini yalnız pencere iş parçacığı çağırır: kareyi yayınlayan iş parçacığı "yeniden çiz" isteği bırakır; bekleyen
  istek varsa yenisi eklenmez ve her zaman en yeni kare çizilir. (Bu değişikliğin pencere gecikmesi henüz ölçülmedi.)
  **01.12 (yk'nin kalanı, kd):** pencerenin kapanışı Kayıtlar'ın okumasını da beklemez: okuma kesilir, süren `python3` öldürülür
  (beklemesi 50 ms'lik dilimlerle), işçi yalnız kendi okumasını tutar ve kesildikten sonra nesneye ulaşmaz. İşçi en çok 2 sn
  beklenir; dosyası hâlâ cevap vermeyen işçi Türkçe uyarıyla sürecin sonuna bırakılır ve orada uygulamanın statik nesnelerini
  kullanmaz. Yarım kalan okuma kayıt klasörlerine yazmaz. Ölçülen: takılan `python3`'te 11–23 ms (eskisi 30 sn), cevap vermeyen
  dosyada 2,0 sn (eskisi dosya cevap verene kadar).
- Ölçütler ("Ölçütler" tablosu) ekran dışı ölçümle ve ekranda Hız ölçümü katmanıyla (Ctrl+D) gösterilir.
- Kabul denemesi: arayüz `kill -9` ile öldürülür; sim, dron, zincir ve kayıt sürer; yeniden açılınca aynı durum görünür.
- Sürümler (`planning/karar.md` §7) `VERSIONS.md`'ye kullanılmadan önce yazılır; yeni pip paketi yok.
- Sınamalar: C++ birimleri QtTest ile, davranış ekran dışı senaryolarla (u1'in sürücüsü), ikisi `ctest`'te; donanımsız,
  simsiz, ağ yalnız `127.0.0.1`. Testlerin örnek videosu ve telemetri kayıtları repoda durmaz (kural 9; 02.12, k9): ctest onları her
  koşuda derleme klasöründe aynı baytlarla üretir (ffmpeg 6.1.1, pymavlink 2.4.50). Sim gereken denemeler yalıtılmış deneme simiyle (kendi `GZ_PARTITION`'ı, `GZ_IP=127.0.0.1`,
  kendi PX4 örneği, pencere yok).

**11. Sağlık göstergeleri (29.11, ar3; Ahmet: Mission Planner'ın Vibration, EKF Status ve HUD'daki bağlantı kalitesinin
projeye uygun karşılığı, "kesinlikle düzgün çalışması gerek"; sa'nın araştırması `Deneme/saglik_gostergeleri/rapor.md`,
`spec_ek.md`, başvuru uygulaması `kod/saglik_ref.py`; ana oturumun kararları 29.11 20:15)**
- **Bağlantı kalitesi (üst şerit, iki kipte, Durum'un hemen sağında):** Mission Planner'ın HUD'undaki gösterge: 3 yeşil
  çubuk (kalite > 20, > 50, > 80) + tam sayı yüzde (`%94`); 10 sn hiç paket gelmezse `%0` ve üstünde kırmızı çarpı;
  QGC'den hiç MAVLink gelmediyse gri boş çubuklar ve `—`. Üstüne gelince ayrıntı (azalan sayaçlarla kayıp / gelen,
  bağlantı açıldığından beri kayıp yüzdesi (QGC yöntemi), son paket kaç sn önce, boşluk ve geç paket sayısı, gerçekte
  telsiz satırları); tıklayınca Uçuş'un alt yuvasında Sağlık sekmesi açılır. Durum'da **Bağlantı** kalemi: 3 çubuk
  yeşil, 2 çubuk sarı, ≤ 1 çubuk ya da çarpı kırmızı, veri yok gri. **01.12 (r9 B4):** güvenilmeyen kalite renk vermez; Durum'un kalemi, üst
  şeridin çubukları ve Sağlık birlikte gri olur: kalp atışı 3 sn'dir yokken (Mission Planner'ın 10 sn'deki %0'ına dek, `linkOld`) ve aynı
  numarada iki PX4 varken ("yüzde anlamsız", `linkUnsure`). 10 sn hiç paket gelmeyince çıkan %0 kırmızıdır.
- **Algoritma: Mission Planner master** (kararlı 1.3.83 değil; master gerçek orana ≤ 0,5 puan, 1.3.83 kayıpta düşük
  gösteriyor). Gönderen (sysid, compid) başına: son sıra, 64 bitlik "alındı" maskesi, `lost`, `not_lost` (float), unutma
  zamanı, son paket zamanı; ilk paket kayıp saymaz. Her **tam çerçevede** (v1 ya da v2; kimliği çözücünün tablosundaysa
  CRC tutmalı, değilse de sayılır: QGC onu CRC'den geçirip iletti), alındığı monoton zamanla: önceki unutmadan bu yana
  > 5 sn ise ikisi × 0,8. `delta = (seq − son) & 0xFF`; 0: tekrar; `256 − delta ≤ 64`, o numara maskede yok ve önceki
  paketten < 1 sn: geç paket (`lost −= 1`, maskeye işle); değilse `lost += delta − 1`, maske `delta` kaydırılır
  (≥ 64: sıfır), `delta ≤ 64` ise bit işlenir. Her çerçevede `not_lost += 1`. Yüzde otopilotun (HEARTBEAT'i
  `MAV_AUTOPILOT_PX4`, compid 1): son paketten > 10 sn ise 0; değilse `(int)(not_lost / (not_lost + lost) · 100)`, en çok
  100; paket yoksa "veri yok". **Sayaç çözücünün kimlik süzgecinden ÖNCE çalışır** (tanınmayan kimlikler kayıp sayılmaz).
  8 bitlik sıra yüzünden 256'dan uzun kesinti 256'ya bölümünden kalan kadar sayılır ("nasıl hesaplandı"da yazar).
- **Sağlık paneli** (Uçuş görünümünün alt yuvasında "Sağlık" sekmesi; başta kapalı; ☰ Paneller'de ve bağlantı
  göstergesinden açılır): üç kutu yan yana:
  - *Titreşim (PX4'ün ölçüleri):* **Coning** [rad²] (`vibration_x`, bilimsel gösterim), **Gyro titreşimi** [rad/s]
    (`vibration_y`), **İvmeölçer titreşimi** [m/s²] (`vibration_z`). Renk ve çizgi yalnız ivmede: < 4,905 yeşil,
    4,905–9,81 turuncu, ≥ 9,81 kırmızı (PX4 Flight Review); coning ve gyroda resmi sınır yok: renksiz, ölçek son 2 dk'nın
    en büyüğü. Clipping: IMU 0/1/2'nin birikimli sayısı ve son VIBRATION'dan beri artışı (sayı küçülürse PX4 yeniden
    açılmıştır: artış = yeni değer); artış varsa sarı, PX4'ün `Accel N clipping, not safe to fly!` STATUSTEXT'i ya da
    ESTIMATOR_STATUS'ta `accel_error` bayrağı varsa kırmızı. X/Y/Z adları ve Mission Planner'ın 30/60 çizgileri yok.
  - *EKF durumu:* Hız (`vel_ratio`), Yatay konum, Yükseklik, Pusula, Yerden yükseklik; ölçek 0–2, çizgiler 0,5 ve 1,0;
    < 0,5 yeşil, 0,5–1,0 sarı, > 1,0 kırmızı (ölçüm reddedilir); NaN "kullanılmıyor" (0 gösterilmez); hava hızı gizli.
    Bayraklar (Mission Planner'ın adları, On/Off): havadayken attitude, velocity_horiz, velocity_vert, pos_horiz_rel,
    pos_horiz_abs, pos_vert_abs Off ise ya da const_pos_mode On ise kırmızı; gps_glitch ve accel_error On ise her zaman
    kırmızı; bayrak yoksa "EKF çalışmıyor". Havada mı: `EXTENDED_SYS_STATE.landed_state` (yoksa HEARTBEAT'in armed biti).
    Konum belirsizliği ±m.
  - *Telemetri bağlantısı:* göstergenin büyüğü + ayrıntı; gerçekte `RADIO_STATUS` (SiK, 51/68, v1): sinyal yerel/uzak
    [dBm] = ham / 1,9 − 127, [−120, 0]; pay [dB] = (rssi − noise) / 2; 255 = bilinmiyor; tampon %, hata, düzeltilen.
    Simde "telsiz yok (sim)".
  - **01.12 (ia'nın bulgusu, bb) Bağlantı iki bağlantıda:** aynı PX4 USB ve telsizden birlikte bağlıyken QGC ikisinin akışını da iletir; arayüz, QGC gibi
    (`MAVLinkProtocol.cc` kanal başına sayar), bir göndericinin karelerini sıra numarası dizilerine ayırır ve her diziyi ayrı sayar; 10 sn'de 6 dönüş "iki
    bağlantı" demektir, iyisi gösterilir (her birinin kalitesi ayrıca). Tek bağlantıda yanlış alarm yok (kötü telsiz, duraklatılan sim, sa'nın 12 vakası).
- **Her değerin yaşı:** kutunun altında "MESAJ · n sn önce · bu bağlantıda m sn'de bir gelir" (m = son 9 gelişin
  ortancası); yaş > max(3 · m, 3 sn) ise gri ve soluk, renk vermez; hiç gelmediyse "veri yok" ve neden.
- **"nasıl hesaplandı ▸"** her kutuda (hangi mesajın hangi alanı, PX4'te nasıl hesaplandığı, eşiğin kaynağı).
- **Durum'da Sağlık kalemi:** Titreşim (ivme, clipping) ve EKF'in en kötüsü ("EKF: pusula 0,71"); bayat ya da veri
  yoksa gri.
- **Veri yolu:** QGC'nin MAVLink yönlendirmesi (H17), simde de gerçekte de (PX4 köprüsü değil). Okuma ayrı iş
  parçacığında (soket alım tamponu ≥ 1 MB), pencereye 5/sn özet. Hızı arayüz değiştirmez (VIBRATION ~10 sn, ESTIMATOR_STATUS
  ~2 sn; yaş gösterilir).
- **Sınama:** sa'nın başvuru uygulamasıyla aynı girdi → aynı sonuç (Python'un ürettiği örnek dizileri C++ testi okur),
  `test_saglik_ref.py`'nin durumları C++'ta; tanınmayan kimlikli çerçeveler araya girince yüzde değişmez; yalıtılmış simde
  sa'nın kayıplı aracıyla bilinen kayıpta uçtan uca; kasmama.

**12. Yeni blok ve preset'i kaydetmek (29.11, ar3; tasarım §4.4, §4.7, §4.8; Vision m12, y7)**
- **01.12 (se'nin N2'si, zb):** okunan blok dosyası izlenir; editörde kaydedilince kartı kendiliğinden yeniden okunur (Tak beklenmez,
  ~250 ms sonra; yerinde yazma da, editörün yeni dosyayı eskisinin üstüne taşıması da), okunurken eski kart görünür kalır.
- Kartta "Şablondan başla…" (şablon `~/auto-follow-bloklar/`'a kopyalanır; kartta kopyanın yolu ve "Klasörü aç") ve
  "Kendi .py dosyam…" (Ubuntu'nun dosya penceresi + sürükle-bırak; dosyanın kartı `YAZAN` / `NE_YAPAR` / `AYARLAR`
  çalıştırılmadan okunur, `AYARLAR`'ın her sayısı kaydırıcı; zincirin sınaması geçmezse kutu kırmızı + Türkçe neden,
  eski blok sürer). Pipeline başlığında preset "değişti" rozeti + Kaydet / Farklı kaydet / Geri al; preset listesinde
  "herkeste aynı" (git) / "senin" (`~/auto-follow-kayitlar/tarifler/`) ayrımı; seçmeden önce "ne değişecek" (§4.7).
  Model yükle'de sürükle-bırak ve Son kullanılanlar (5). İsteklerin biçimi y7'nin raporundan
  (`Deneme/yeni_blok/rapor.md`; Vision m12 §27–32, `deney/m12-yeni-blok` be3f09b):
  - istekler (ayar kanalı): `template` {yuva} → {yol, kart}; `blok` {blok, yol | "yerlesik"} (cevap sınama bitince,
    0,1–10 sn); `ayar` {yuva, ad, deger}; `save` {ustune_yaz} → {yol, sha256} ya da "değişiklik yok"; dosya zincir
    açtıktan sonra elle değiştiyse ret `degismis: true`, `zaman` → arayüz "dosya sen açtıktan sonra elle değişmiş
    (<zaman>): üstüne yazılsın mı?" sorar, evet `{komut: save, ustune_yaz: true}` (30.11, rg); `save_as` {ad, ustune_yaz,
    aciklama} → retlerde `oneri`, dosya varsa `var: true`, `zaman` (arayüz "Üstüne yazılsın mı?" sorar); `revert` →
    {geri_alinan: [{slot, tur}]}; preset listesini arayüz dosyalardan okur (git'teki klasör + kendi klasörü).
  - durum ve her cevap: `ayarlar.preset` {ad, kaynak git | kendi | dosya | deneme, etiket, yol, degisti, degisen (en çok
    4: slot, ad, once, simdi, tur canli | yeniden_baslar), kaydet, kaydet_neden}; slotun `file` {path, author, what,
    sha256} ve `ayarlar`.
  - dosyanın kartı zincirin okuyucusuyla çalıştırılmadan: `vision.zincir.blok_dosyasi.baslik_oku` (Vision'ın `.venv`'i,
    ayrı süreç).

**13. Kurulum denetimi ve Rota (29.11, ar3; tasarım §6; m06 gereksinim 15, Adım 54, k6)**
- **Kurulum görünümünde "Kurulum denetimi"** (3b; eskiden Yardım altında düşünülmüştü): görünüm ilk açılınca bir kez
  ve "Yeniden denetle" ile `bash <Autopilot>/tez/sim/kur.sh --denetle --json` ayrı süreçte (çıkış 1 = HATA bulundu,
  normal): `repo {path, branch, commit, worktree, main}` (worktree ise turuncu), `checks[] {group, name, status ok |
  warning | error, text, fix, details}` grup başlıklarıyla, `counts`; `fix`'in ilk satırı açıklama, gerisi komutlar
  (seçilebilir + "Kopyala"). Kurulum denetimi sayfası hiçbir şeyi düzeltmez (Simi aç 07.12'den beri gerekince kur.sh'ı
  çalıştırır: spec 5).
- **Rota:** "Kendi rota dosyam…" (Uçuş'un Rota sekmesi; Ubuntu'nun dosya penceresi): önce `sim_rota --denetle <tam yol>
  --json`; HATA varsa gönderilmez, hatalar satır numarasıyla (Rota sekmesinde kırmızı + Olaylar); yoksa tam yol
  `/model/insan/rota`'ya. Bloklar'da Rota kartı: rotanın satırları (`jobs {line, text, section}`), insanın yürüdüğü satır
  (SİM satırının `rota` mesajı: `output.line`) vurgulu, hatalar / uyarılar satır numarasıyla, iş / bölüm / uzunluk /
  süre; son isteği reddedilmişse (`status: warning`) nedeni.
- Kamera kartında "yayın" satırı (GstCameraSystem: ~60 ms geç sim zamanı, yazılımla çözülen 4:4:4): rd'nin Adım 53'ü
  gelince (bekliyor; 14c'de yapıldı).

**14. ar3'ün bekleyenleri (29.11 gece, ar4; görev `Bloklar_Arastirmasi/ar4_gorev.md`)**
- **14a. Kasmama düzeltmesi (öncelikli).** ar3'ün iki ölçümü sınırı aştı: Sağlık sekmesi açıkken gerçek SITL'de 82 508
  ölçümde bir kez 20,2 ms; derlemeden sonraki ilk koşuda görünüm değişiminde bir kez 47 ms. Neden tahminle değil
  ölçümle bulunur:
  - Ölçüm, pencere iş parçacığında geciken her 5 ms'lik ölçüm adımı için o arada çalışan işleri adıyla yazar (en uzun
    olay: alıcının sınıfı ve adı, olayın türü; olayların toplamı; sayısı). Böylece bir sıçramanın bir işten mi, çok
    sayıda küçük işten mi, yoksa iş parçacığının hiç çalışmamasından mı (işletim sistemi) geldiği görülür. Ölçüm
    katmanının kendisi olay başına iki saat okumasıdır; ölçülmeyen koşuda da aynı.
  - **Ölçüm ölçüleni bozmaz:** senaryonun her saniye değer yazdırması QML ifadesi derleyip çalıştırmaz (eski `qml`
    adımı her seferinde yeni bir `QQmlExpression` derliyordu); yeni `sample` adımı değerleri C++'ta özelliklerden okur.
  - Bulunan nedene göre düzeltme (uygulama notunda sayılarıyla). Önceden düşünülenler: Sağlık özetini ayrı bir
    `healthChanged` sinyaline ayırmak (5/sn'lik özet bütün `mavlink` bağlarını yeniden değerlendirmesin), QML'i
    derleme sırasında önceden derlemek (Qt Quick Compiler: `qtquick_compiler_add_resources`, Qt 5.15.13'ün
    `qtdeclarative5-dev` paketinde; yeni paket değil) ya da ilk görünümleri açılışta arka planda ısıtmak.
  - Kanıt: aynı uzun koşular (Sağlık açık, gerçek SITL, ≥ 80 000 ölçüm; görünüm değişimi derlemeden hemen sonra), eski
    ve yeni sürüm iç içe A/B, ikisinde de aynı (bozmayan) ölçüm; en kötü < 20 ms.
- **14a'. Program başlatırken pencere donmaz (30.11, ar4; 29.11'de bir `test_records` koşusu 21 dk takıldı).** Qt
  5.15'in `QProcess::startDetached`'ı yalın bir program adını (`setsid`, `gz`) çatallandıktan (fork) SONRA çocukta
  PATH'te arar (`QStandardPaths::findExecutable` → `qgetenv`'in kilidi). O anda başka bir iş parçacığı bu kilidi
  tutuyorsa (Kayıtlar'ın okuyucusu `python3`'ü başlatırken aynı aramayı yapar) çocuk sonsuza dek bekler; çağıran da
  çocuğun "başladım" borusunu beklediği için pencere iş parçacığı DONAR (kasma değil, donma). Düzeltme: program adı
  çatallamadan önce, çağıranın iş parçacığında tam yola çevrilir (`Launcher`'ın `setsid`'i, Gazebo penceresinin `gz`'si);
  bulunamazsa başlatılmaz. Kanıt: başka bir iş parçacığı `qgetenv` döngüsündeyken çok sayıda başlatma takılmadan biter.
- **14a''. Görünüm değişimi pencereyi bekletmez (30.11, ar4).** Ölçüm: görünüm değişiminin 20–38 ms'si düzen
  dosyasının yazılmasıydı (`saveLayout` üç kez, her biri bütün ini dosyasının `sync`'i, pencere iş parçacığında); QML
  derlemesi değil (boş QML önbelleğiyle Qt Quick Compiler'lı ve derleyicisiz derleme aynı: 21–24 ms). Düzen dosyası
  ayrı bir iş parçacığında yazılır (bellekte hemen, dosyaya 100 ms sonra tek yazma, kapanışta da); Qt Quick Compiler
  eklenmez (ölçülen etkisi yok).
- **14a'''. Bloklar'ın ilk gösteriminde yeni shader hazırlanmaz (30.11, rh; Görev Grubu 11).** Qt bir yazının
  shader'ını o tür yazı ilk çizildiğinde derler. Kameranın üstündeki çerçeveli etiketler (`Text.Outline`; iki shader:
  çerçeve ve içindeki yazı) ilk kez Bloklar'da çizildiğinden, shader önbelleği boşken (ilk kurulum, çekirdek ya da ekran
  kartı sürücüsü güncellemesinden sonraki ilk açılış) bunların derlenmesi ilk gösterime denk gelip pencereyi bekletiyordu.
  Pencerenin ilk karesinde, üst şeridin altında, sayfa renginde tek bir çerçeveli nokta çizilir: shader'lar açılışta
  hazır olur. Hiçbir görünümün ilk gösteriminde yeni shader hazırlanmaz (`scenario_first_show`). Kapsam yalnız **ilk**
  gösterim: ar4'ün bir koşuda **ikinci** gösterimde ölçtüğü 26,3 ms'yi açıklamaz (orada shader hazırlanmıyor).
- **14a''''. Pikselden yön'ün artısı ve A | B her durum paketiyle, ait olduğu karede (01.12, ya; r5 B5'in kalanı).** Artı ve A | B'nin
  iki yönü blok kartının 5/sn'lik yenilemesinden (`blockInfo`) değil, her durum paketinden çizilir; kartın yazıları 5/sn kalır. Canlıda
  kare eşleme açıktır: Pikselden yön kartı açıkken ("En yeni kare" bu kartta da seçilebilir; seçilince artı çizilmez) ve A | B açıkken
  her zaman. Kayıttan oynatmada arayüz son 90 sonucu kare numarasıyla (`oynatma.kare_no`) tutar ve ekrandaki karenin sonucunu çizer
  (sonucu olmayan karede hiçbir şey); oynatmada kamera, kare eşlemenin tuttuğu canlı kareleri hiç göstermez. r5 B4'ün mor kutusu için
  QML paketin `t_kare`'sini (`vision.frameTime`) okur (önceden okuyamıyordu; gerçek simle görülmedi).
  **01.12 (r7 B1, rb):** oynatmada kamera kutusunun bütün çizimleri ekrandaki karenindir: İnsanı bul / Hedefi seç kartının ve "Modelin
  gördüğü"nün kutuları zincirin o kare için gönderdiği sonuçtan (sonucu olmayan karede kutu yok), mor ground truth kutusu kaydın o karenin
  görüntü anındaki satırından (`kamera_kareler.csv`'nin zamanı eksi yayın gecikmesi →
  `gercek_degerler.csv`; 04.12, mor). **(r7 B2):** "Başka araç" için PX4 parametre dosyası yerinde yazılırken
  (`O_TRUNC`) okunan boş ya da yarım dosya "bilinmiyor" sayılır, aynı PX4 süreci son kesin numarasını korur.
- **14a'''''. Sınama (01.12, se):** kayıttan oynatmada mor ground truth kutusu, test sırasında üretilen 2304 × 1296 videoda pencere
  resminin pikselleriyle denetlenir (video repoya girmez); zincirle konuşan senaryolar sahte zincirle (gerçek UDP) koşar.
- **14b. Oynatmada Üstten görünüm ve Sayılar kayıttan.** Bir deneme oynarken iki panel canlı Gazebo'yu değil kaydın o
  anını çizer: `gercek_degerler.csv`'nin oynatmanın `t`'sine en yakın satırı (dronun ve insanın yeri, dronun yönü,
  yüksekliği, eğimi, hızları, insanın hızı, yerdeki uzaklık, ground truth kutusu ve görünen pay, rota ve bölüm).
  Sahne kaynağının aynı adlı özellikleriyle (ikinci bir sahne nesnesi, Gazebo'yu dinlemez), canlıdaki gibi saniyede
  10 kez; panellerin alt başlığı "kayıttan · o uçuşun kaydı". Canlı kaynaklara bağlı parçalar (paylaşılan konum, modun
  tahmini, hız isteği, RTF) oynatmada çizilmez ya da "kayıttan oynatmada yok" der. Oynatma bitince canlıya döner.
- **14c. Kamera kartında "yayın" satırı** (tasarım §6; m06 Adım 53q, rd): QGC'ye giden ve kayda giren GstCameraSystem
  yayınının (UDP 5600, H.264) bilgisi, yalnız bilgi:
  - kayıt sürerken Kayıt kutusunun durum mesajından (`output.stream`: `delay_ms`, `frames`, `gazebo_frames`, `copies`;
    `metrikler.missing_frames`; `output.video`) ve denemenin kayıt başında yazılan kartından (gecikmenin kaynağı);
  - kayıttan oynatmada denemenin kartından (`saat.yayin_gecikmesi_ms` / `_kaynagi`, `kayitlar.video.kodlama`,
    `kare`, `kopya_kare`, `kopya_notu`, `gazebo_karesi`, `eksik_kare`);
  - ölçülmeyen şey "ölçülmüyor" diye yazılır, sayı uydurulmaz: yayında gecikme sabit 60 ms (k2'nin 27.11 ölçümü,
    her denemede ölçülmez), kopya kare `null` → "kopya kare yok (ölçülmez)", asla "%0" ya da "0"; kayıt ve oynatma
    yoksa "kayıt sürerken ölçülür".
- **14d. Kamera panelinde "A | B".** Canlı karşılaştırma (ko'nun shadow biçimi: durumun `karsilastirma.son`'u) sürerken
  kamera aynı kareyi iki kez yan yana gösterir: solda A'nın, sağda B'nin çıktısı (Hedefi seç: seçtiği kutu,
  `a_kutu` / `b_kutu`; Pikselden yön: aynı kutunun ortasından iki yönün resimde gösterdiği nokta), üstte seçeneklerin
  adı ve son karenin farkı (`fark_deg`, `iou`). Doku bir kez yüklenir, iki kez çizilir. Panelin başlığında "A | B"
  düğmesi (karşılaştırma başlayınca açık; kapatılınca tek kare). Kasmama ölçülür.
- **14e. Blok dosyalarının okuyucusu dosya başına.** "Kendi .py dosyam…" ile bir dosya okunurken çalışan dosya bloğunun
  kaydırıcıları kartta kalır: okuyucu her dosyanın kartını kendi yolunda tutar (okunuyor / kart / hata), bir dosyanın
  okunması öbürünün kartını silmez.

## Visual Design

**`planning/visuals/01-sim-varsayilan.jpg`**
- Varsayılan açılış: dört panel açık, kenar çubuğunda kapalı panellerin adları soluk ama görünür.
- Üst şeritte kip, Durum, ▶ ❚❚ ▸\|, Kalkış, İniş, Kayıt, Paneller, Yardım; Mod ▾ henüz çizilmedi (eklenecek).
- Rozet ve Sayılar'daki "Kadrajda mı" yerine "Görünen kısım" gelecek (`sim_kutu_paylas`).

**`planning/visuals/02-durum-ayrinti.jpg`**
- Durum ayrıntısı: kalem adı, renkli nokta, değer; altta "PX4 bilgisi QGC'nin MAVLink yönlendirmesinden okunur" notu.
- Eklenecek: satır düğmeleri (Simi aç/kapat, QGC'yi aç), Kayıt ve Disk kalemleri.

**`planning/visuals/10-pipeline.jpg` … `16-yeni-blok.jpg` (açık bloklar tasarımının taslakları, K12; Ahmet "olduğu gibi",
A6)**
- 10: ana görünüm, üstte 8 kutulu pipeline, SİM satırı, konum hattı, döngü çizgisi. 11: İnsanı bul'un blok ayrıntısı
  (solda kart, sağda kamerada yalnız o bloğun çıktısı, ground truth kutusu mor kesik). 12: Karşılaştır (iki algılayıcı,
  aynı kareler, metrikler, zaman çizgisi). 13: Kayıttan oynat. 14: preset seçimi ("ne değişir"). 15: Takip modu kartı (Kurt'un
  modunun dört adımı, durum makinesi, son 10 sn). 16: Yeni blok (şablon, kart, sınama, shadow mode).
- Aşağıdaki 03, 04 ve 06 eski "Bloklar paneli"nin resimleridir: yerlerini 10–16 aldı; renkler ve kilit kenarı geçerli.

**`planning/visuals/03-bloklar-algilayici.jpg`**
- Solda numaralı zincir (her blokta durum noktası ve kısa durum), sağda Algılayıcı'nın ayarları; takas türü etiketleri
  ("blok yeniden başlar", "canlı: hemen uygulanır").
- (Eski taslak; yerini 11 aldı.)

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

**u1 arayüz iskeleti (çalışma arşivi: `u1_arayuz_iskelet`)**
- 13 C++ sınıfı (kamera, sim durumu, sahne, MAVLink çözücü, durum JSON'u, `px4-commander`, portal, model ön denetimi,
  düzen, tarif, ölçüm, senaryo sürücüsü) ve 20 QML dosyası taşınır; kod içi adlar İngilizceye çevrilir, mantık korunur.
- `betikler/` (ekran dışı senaryo, `olc.sh`, `sim_olc_ab2.sh`, `gz_islemci.sh`, `sim_hizi.py`), `araclar/sahte_kamera.cpp`,
  sahte MAVLink/Vision vericileri sınama ve ölçüm altyapısı olur.

**Vision zincirinin durum ve ayar yüzü (m12, m08 taslakları; p1 `zincir.py`)**
- Durum JSON alanları ve ayar kanalı istekleri bu spec'in sözleşmesidir; u1 p1'in gerçek paketlerini okudu.
- Açık bloklar (28.11): durum sürüm 2'nin (`slots`, `ground_truth`) ve blok kataloğunun şeması m12 spec'inde (Vision
  kopyası, dal `deney/m12-acik-bloklar`, commit `e1dc8a6`, gereksinim 11–16 ve "Varsayımlar"); arayüz bu şemayı okur.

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
- Serbest kablolamalı düğüm editörü (K12, tasarım §4.1); bloğun kendi resmini yollaması (§5.2, ilk sürümde yok); PX4
  köprüsünün kendisi (m06) ve Vision'daki durum sürüm 2 / katalog / metrikler (m12).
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
- Telsizin 5 dB ve 0 dB sınırları **varsayım**: SiK için resmi bir "iyi bağlantı" sınırı bulunamadı, gerçek telsizle
  ölçülmedi. m24 / m25'te gerçek telsizle ölçülüp gerekirse değiştirilir.
- **Modlar.** AUTO FOLLOW, Kurt'un modülünün ilk dış modu (nav_state 23 = `EXTERNAL1`, `commander mode ext1`); adı
  `AVAILABLE_MODES`'tan, numarası koda gömülmez. Follow Target: `DO_SET_MODE` ana 4, alt 8. Hold: `auto:loiter`.
  **01.12 (r6 K1):** mod listesi aynı PX4'ün kalp atışı kesilince **silinmez** (duraklatılmış sim, menzil dışı telsiz):
  PX4 `AVAILABLE_MODES`'u yalnız istek gelince yollar, QGC 5.1.4 de onu yalnız ilk bağlantıda ve
  `AVAILABLE_MODES_MONITOR`'un `seq`'i değişince ister (r6'nın kaynak okuması); silinen liste bir daha gelmezdi. Başka bir
  sistem numarası, farklı uzunlukta ya da 1. modundan başlayan yeni bir liste eskisinin yerine geçer. **Sınırı (QGC'de
  de aynı):** PX4 başka bir derlemeyle yeniden açılır ve yeni liste gelmezse eski adlar görünür.
  **01.12 (r6 N3, ia; r8 C1 ve saat şüphesi, ak) İki PX4 (QGC hepsini iletir):** QGC 5.1.4 gibi ilk duyulan gösterilir, susunca da gösterilmeye
  devam eder (QGC "Communication lost" der, etkin aracı değiştirmez). Yalnız **sim kipinde**, gösterilen 3 sn'dir susmuşken ilk kez duyulan bir PX4
  onun yerine geçer (simde PX4 kapatılıp başka örnekle açıldı); yerine geçilen PX4 konuşunca yeniden o gösterilir. Kip pencereden gelir (`--kip`,
  hatırlanan kip, üst şerit); söylenmezse gerçek uçuş sayılır. Başka PX4 gösterilince eskisinin hiçbir değeri kalmaz; mod listesi her sistemin
  kendisinindir. Aynı sistem numarasıyla iki PX4 (`duplicateSysId`; seq ayıramaz: tek PX4 USB + telsizle iki dizi yollar): `ATTITUDE` ya da
  `GLOBAL_POSITION_INT`'in `time_boot_ms`'i, daha önce bırakılmış bir saate 20 sn'den fazla geri döner; aralarında en az 1 sn olan dört geri dönüş
  10 sn içinde görülürse uyarı çıkar. Kendi saatinin en yenisinden yeni olmayan kare sayılmaz. **Sınırları:** önce bağlanan araç kapatılınca arayüz
  susan araçta kalır (araç seçici yok); açılışları 20 sn'den yakın iki PX4 ayırt edilmez; ilk uyarı ~3,8 sn'de çıkar (yavaş telsizde daha geç);
  20 sn'den uzun birikmiş telsiz verisi yanlış uyarı verebilir; iki mesaj da hiç gelmezse iki PX4 bulunamaz (r9). QGC ve gerçek telsizle denenmedi.
- **PX4 köprüsü (K12, H24, H27; m06'nın işi).** Arayüz MAVLink açmaz. Airframe'in `.post`'undaki tek ek MAVLink
  bağlantısının sahibi küçük bir köprü programıdır: ULog'un MAVLink akışını ister ve çözer, `auto_follow_status`'u (ve
  gerekince tutum, hız isteği, Follow Target'ın konularını) saniyede 10 JSON olarak arayüze yollar (öneri UDP 5613),
  arayüzün Follow Target isteğini `DO_SET_MODE` (1, 4, 8) olarak PX4'e iletir. PX4 UDP karşı adresini ilk gönderene
  bağladığı için (`mavlink_receiver.cpp:3203-3216`) bu bağlantıyı yalnız köprü kullanır (K11'deki "arayüze ayrı bağlantı"nın
  yerine). **Şema (m06 gereksinim 14, Adım 52a, Autopilot `deney/m06-px4-kopru` `19ad462fe4`; H23 ile aynı yere
  taşınır):** UDP `127.0.0.1:5613`, bir datagram bir slot (`takip_modu`, `dron`), her biri saniyede 10, tek satır JSON
  (≤ 8 KB, m06 Adım 52f; arayüz 8 KB üstünü atar), SİM kutularının mesajıyla aynı zarf ve anahtarlar (`program` `sim_px4_kopru`,
  `t_sim` PX4'ün saati, `option` kataloğun seçeneği `auto_follow` | `follow_target` | `hold` | `yok`). `takip_modu`:
  `input {los_seq, los_age, los_target}`, `output {source (ulog_akisi | px4_listener), mode, nav_state, armed,
  auto_follow {state_name, check_name, check, geometry, filter, guidance, state_machine, other} | null, follow_target,
  series {t, speed_cmd, tilt_deg, state}, last_request}`, `ayarlar` (PX4 parametreleri), `metrikler` (`in_view_share`
  %, `lost_count`, `lost_max_s`, `range_err_m`, `tilt_max_deg`, `rate_max_dps`, `hold_count`). `dron`: `input {vel_sp}`,
  `output {source, mode, nav_state, armed, vel, speed_sp, speed, tilt_deg, rate_dps}`, metrikler `vel_err_median`,
  `tilt_max_deg`. Okuyan her slotun son mesajını tutar; 1 sn mesajsız slot "köprü çalışmıyor". İstek kanalı UDP
  `127.0.0.1:5612` (yukarıda, gereksinim 5).
- **PX4'ün yerel ekseni ile Gazebo'nun dünyası** (Üstten görünümde modun tahmini için). Kurt'un `target_est_ned`'i PX4'ün
  yerel NED ekseninde (x kuzey, y doğu), başı dronun açıldığı yer; Gazebo'nun dünyası ENU (x doğu, y kuzey). Airframe
  dronun yerini vermiyor (`PX4_GZ_MODEL_POSE` yok): dron modelin kendi yerinde, (0, 0)'da doğar. Varsayım: yerel eksenin
  başı Gazebo'nun (0, 0)'ı; tahmin `x = doğu`, `y = kuzey` olarak dünyaya, oradan dronun eksenine çevrilir. Köprünün Dron
  mesajı dronun yerel konumunu da taşırsa (`output.pos`) aradaki kayma ondan hesaplanır.
- **Zincirin durumu ve ayar kanalı (H15).** m12 spec G8'deki alanlar ve istekler, UDP 5610 ve 5611, `127.0.0.1`;
  önerilen ekler: `kayit` isteği (Ö1), `golge_fark_deg` alanı (Ö2), `model` isteğinde `sinif` ve retta `siniflar` (Ö5).
  Bu spec, H15'in önerisiyle sözleşmenin kesinleştiği yerdir; m05 yazılınca ona taşınır. **Sürüm 2** (K12): `slots` (6
  slot: `slot`, `option`, `name`, `status`, `reason`, `hz`, `ms`, `input`, `output`, `settings`, `metrics`,
  `ground_truth`; ekler `model`, `file`, `mode`) ve `ground_truth` (`box`, `direction`); sürüm 1'in alanları aynen. Blok
  kataloğu `config/bloklar/<slot>.yaml` (anahtarlar İngilizce, metinler Türkçe). Şema m12 spec'inde (`e1dc8a6`); yeri H23.
- **SİM kutularının durum mesajı** (m06 gereksinim 13, Adım 51, Autopilot `deney/m06-sim-kutulari` `f01675b9cd`;
  H23 ile aynı yere taşınır). Konu `/auto_follow/sim_durum`, `gz.msgs.StringMsg`, `data` tek satır JSON (≤ 2 KB), bir
  mesaj bir slot. Zarf `surum` (1), `program` (`sim_konum_paylas` | `sim_kutu_paylas` | `sim_kayit`), `t_sim` [s] ya da
  `null`; gövde Vision sürüm 2'deki bir `yuvalar` öğesinin anahtarları (`slot`, `option`, `name`, `status`, `reason`,
  `hz`, `ms`, `input`, `output`, `ayarlar`, `metrikler`, `gercek`); `kayit`'ta ek `warnings` (Türkçe liste). Slotlar:
  `ground_truth` (`output {t, box [u_min, v_min, u_max, v_max] | null, visible, direction, right_deg, down_deg, range_m,
  target}`), `kayit` (`output {recording, folder, video, duration_s, wall_s, files {ad: MB | null}, rtf}`),
  `konum_kaynagi` (`input {t, position [x, y]}`, `output {position, speed, model_error_m}`; metrikler
  `pos_err_median_m`, `pos_err_p95_m`). 2 sn mesaj yoksa betik çalışmıyor sayılır. Kod "assumption (m06 requirement 13;
  moves with H23)" diye işaretlenir.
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
- **Kayıt klasörü** (k2): `~/auto-follow-kayitlar/denemeler/<YYYY-MM-DD>_<HH-MM-SS>_<ad>/`, kayıt sürerken
  `denemeler/aktif`; dosya adları ve `ozet.json` alanları k2'nin taslağındaki gibi; m17 kesinleştirir.
- **Deneme klasörü ve karşılaştırma (29.11, m06 Adım 45 + 53; asıl Autopilot dalında).** Deneme kartı `deneme.yaml`
  (`deneme {ad, tarih, baslangic_yerel, bitis_yerel, amac, durum}`, `bloklar {yon_kaynagi.ad, vision_zinciri {tarif,
  model.dosya}, takipci.ad}`, `saat {kayit_basi_sim_s, kayit_sonu_sim_s}`, `kayitlar.video.dosya`), özet `ozet.json`
  (`genel {sure_s, en_az_yarisi_goruntude_yuzde, uzaklik_ortanca_m}`, `modlar.takipten_dusus`), `olaylar.txt` (sekmeyle
  ayrılmış `t_sim kaynak olay not`; `mod: <ad>`, `rota: <rota>, bölüm <ad>`), `gercek_degerler.csv` (`t`, `visible`,
  `section`, `drone_speed`, `drone_roll`, `drone_pitch`, `range`), `kamera_kareler.csv` (`kare_no`, `t_sim`).
  `sim_karsilastir`'ın çıktısı `~/auto-follow-kayitlar/karsilastirmalar/<klasör1>__<klasör2>/` (53g; eskisi `<ad1>__<ad2>`):
  `rapor.pdf` / `rapor.html`, `yan_yana.mp4`, `plotjuggler_karsilastir.xml`; günlüğün `Yazıldı: <klasör>/` satırı.
- **Kayıttan oynatma ve Karşılaştır (Vision m12 §20–§26, ko; Vision `deney/m12-kayittan` `285c3bb`; H23 ile aynı yere
  taşınır).** Zincir bir deneme klasörüyle açılır (`vision_zinciri <klasör> --duraklat --oynatma kare [--taban <preset>]
  [--slot <slot>=<seçenek>]`); istekler `play`, `pause`, `seek {kare_no | t}`, `speed {hiz}`, `compare {yuva, a, b,
  taban, deneme, tur, dur}`; durumda `oynatma` ve `karsilastirma` (gereksinim 8b). Karşılaştırmanın klasörü
  `~/auto-follow-kayitlar/karsilastirmalar/<tarih>_<saat>_<slot>_<a>_<b>/`: `metrikler.json` (`a`, `b` → `rota`, `hepsi`;
  `kirilim.bolum`), `kareler.csv`, `b_kacirdi_a_buldu.csv` (`kare_no, t, section, a_iou, b_iou`), `ozet.txt`.
- **14540'ta tek gönderici.** Kurt'un modu sıra numarasının geri gitmesini reddeder ve eski sırayı 0,5 sn sessizlikten
  sonra unutur (m12 Varsayımlar); takas 1,5 sn'yi aşarsa mod Hold'a geçer.

## Bağımlılıklar

| Ne | Nerede | Durum |
|---|---|---|
| Yerin kararı | Hüseyin, H5 | bekliyor; spec iki cevaba hazır (`planning/karar.md` §3) |
| Vision zinciri (`vision_zinciri`, `vision_ayar`, 5610/5611) | Vision m12 → m08 → m11 (s1'in taslakları) | taslak; pipeline (5. görev grubu) zincirsiz sahte durum paketleriyle yazılır, zincirle denenir |
| `sim_kayit`, `sim_ozet`, `sim_karsilastir` | Autopilot `deney/m06-kayit` (k2) → asıl dal `ozellik/m06-sim-v2` | 29.11: asıl dalda (`842159e805`), kısa komutlar kurulu; rd'nin 53g'si (çıktı klasörü) yolda |
| Kayıttan oynatma, Karşılaştır (Vision zinciri) | Vision `deney/m12-kayittan` (ko, `285c3bb`) | yerel dal; arayüz istekleri ve durum alanlarını okur (gereksinim 8b) |
| `sim_kutu_paylas`, `INSAN_BOYU`, `/model/insan/boy` | Autopilot `deney/m06-sim-kutu`, `deney/m06-insan-boyu` | yerel dallar; 3. ve 4. görev gruplarının denemesi için |
| Rota kataloğu (Ö3) | m06, A2 | önerildi; yokken Autopilot klasöründeki `rotalar/` |
| Durum sürüm 2, blok kataloğu, canlı metrikler, "simin gerçek yönü" | Vision m12 (`deney/m12-acik-bloklar`) | şema yazıldı (`e1dc8a6`); kod sürüyor; yokken sahte durum paketleriyle |
| PX4 köprüsü (Takip modu kartı, Follow Target isteği), SİM ve PX4 bloklarının kataloğu | m06 (Autopilot) | katalog yazıldı (sy, `tez/sim/bloklar/`); deneme kapısı geçti (kp: "B, dört koşulla"); şema yazıldı (kb, 52a `19ad462fe4`); köprü yazıldı ve yalıtılmış simde denendi (52b–52i, `deney/m06-px4-kopru`, yerel dal); arayüzün kartları 5B'de |
| SİM kutularının durum mesajı (`/auto_follow/sim_durum`) | m06 Adım 51 (sk, `deney/m06-sim-kutulari` `f01675b9cd`) | yazıldı, yalıtılmış simde denendi; yerel dal |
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
| Pipeline + blok ayrıntısı açık, kamera akarken pencere gecikmesi | < 20 ms | ekran dışı ölçüm (tasarım §5.7) | — |
| Durum paketi (6 slot + 20 kutu) | ≤ 8 KB | m12'nin testi; arayüz büyüğünü atar ve sayar | m12 gereksinim 12 |
| Uçtan uca (m20'nin yol haritası doğrulaması) | zincir etkin, AUTO FOLLOW uçarken görüntü, kutular, yön ve durum canlı | `takip_testi`, yalıtılmış sim | roadmap m20; H20 |

## Açık kararlar

Ayrıntı ve öneriler `planning/karar.md` §8'de: H5 (yer), H6 (gerçek uçuşta uçuş komutu), H13 (gerçek uçuşta görüntü ve
model aktarımı), H15 (5610/5611 sözleşmesinin yeri), H17 (QGC yönlendirmesi), H18 (CI işi), H19 (gerçek uçuşta zincire
ayar), H20 (m20'nin kapsamı ve doğrulaması), A2 (rota kataloğu), A3 (uygulama menüsü simgesi; K11'de kabul).
Açık bloklar (K12, 28.11): Ahmet A1–A6'yı önerildiği gibi onayladı (pipeline varsayılan açık; `sim_yon_paylas` kıyas aracı
olarak kalır; Karşılaştır'ın varsayılanı kayıttan; kendi blok dosyaları `~/auto-follow-bloklar/`; yapım sırası önce 1–3;
resimler olduğu gibi). Hüseyin'e: H22 (sabit sıralı pipeline), H23 (durum sürüm 2 ve kataloğun şeması nerede), H24 (simde
ULog'un MAVLink akışı), H25 (Kurt'a gerçek uçuş için hata ayıklama mesajları sorusu), H26 (Ortatepe ve Kurt'un kart
metinleri), H27 (`.post`'ta tek ek bağlantı, sahibi PX4 köprüsü; eski A4'ün yerine), H28 (kayıttan oynatmada ±10 ms).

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

## Blokların girdisi ve çıktısı (giris, 12–13.12)

1. **Kartta GİRDİ ve ÇIKTI.** Her blok kartı en üstte GİRDİ ve ÇIKTI'yı gösterir. Her uçta şunlar var:
   - tazelik lambası: geliyor / gecikiyor / yok,
   - "nereden:" ya da "nereye:" çipleri; çipe tıklayınca o bloğun kartı açılır,
   - tek satır canlı değer, birimleriyle,
   - biçime uygunluk: "✓ biçim uygun", ya da kırmızıyla neyin uymadığı.

   "Biçimi göster ▾" şunları açar: taşıyan, alan tablosu (alan, birim, son değer, anlamı), beklenen ve ölçülen sıklık ve yaş, zincirin değeri yolda nasıl değiştirdiği, kodun denetimi ve "Bu bloğun kodu değişse de girdisi ve çıktısı bu biçimde kaldıkça zincir bozulmaz" cümlesi. Seçim pencere açık kaldıkça bütün kartlarda geçerlidir. Bütün yazılar en az 13 px. Kartın öbür denetimleri yerinde kalır.
2. **Biçimin tek kaynağı blok kartıdır.** Vision'da `config/bloklar/<slot>.yaml`, Autopilot'ta `tez/sim/bloklar/<slot>.yaml`. `input` ve `output`'un isteğe bağlı anahtarları:
   - `from` (yalnız girdi): slot ya da `{slot, when, via}`,
   - `carrier`, `hz`, `rule`,
   - `fields`: `{name, unit, what, key, len, norm, min, max}`,
   - `live` (sonda `.*` = kayıt listesi) ya da `no_live`,
   - `empty`.

   Biçim, değeri üreten bloğun çıktısında yazılır. "Nereye" yazılmaz, girdilerin `from`'undan çıkarılır. Tür (`kind`) uyuşmuyorsa `via` yazılı olmalıdır; değilse kartta kırmızı not çıkar. Yeni anahtarı olmayan eski kart, eski "Giren / Çıkan" satırıyla gösterilir.
3. **Canlı değerler yalnız arayüzün zaten aldığı mesajlardan gelir:** Vision durumu (UDP 5610), `/auto_follow/sim_durum`, PX4 köprüsü (UDP 5613). Yeni abonelik yok. Yalnız açık kartın uçları hesaplanır, saniyede en çok 5 kez. Canlı alınamayan değer için kart nedenini yazar (`no_live`); mesaj gelmiyorsa "mesaj gelmiyor: <hangi mesaj>" der. Değer hiçbir zaman 0 diye gösterilmez.
4. **Lamba kuralları:**
   - **yok:** değer yok, 2 sn'den eski ya da ölçülen sıklık 0.
   - **gecikiyor:** değer şunların en büyüğünden eski: 3 beklenen periyot, 1,5 mesaj aralığı, 300 ms. Ya da ölçülen sıklık beklenenin yarısından az. PX4 köprüsünde sıklık karşılaştırılmaz, çünkü köprünün ölçtüğü ULog akışının örneklemesidir.
   - **geliyor:** öbür durumlar.
5. **Zincir panelinde lamba.** Her okun altında aynı lamba var. Ok, sonraki bloğa varanı gösterir: sonraki bloğun girdisinin kendi canlı değeri varsa onu, yoksa önceki bloğun çıktısını. Üstüne gelince ipucu beklenen ve ölçülen sıklığı ve yaşı söyler. Kayıttan oynatmada 5. ve 6. ok lambasızdır (`replayArrows` o iki oku yeniden yazar).
6. **Zincirin durum mesajı (m12 sürüm 2, "Varsayımlar"):** Oklarda akan değer de taşınır:
   - `hedef_secici.output.box`,
   - `bozucu.input.{dir, target}`,
   - `bozucu.output.{dir, target, t}`,
   - `gonderici.output.data`: AF_LOS'un ilk 6 sayısı; shadow mode'da gönderilmeyeninki.

   8 KB sınırı korunur.
7. **Testler:**
   - `tests/test_zincir_blok_bicimi.py`: gerçek zincirin durumunda her canlı yol ve alan bulunur ve biçime uyar. AF_LOS `data` alanı `af_los_verisi` ile aynı. Kutunun alanları `Kutu` ile aynı sırada.
   - `arayuz/tests/test_block_io.cpp` ve `scenario_block_io`.
8. **Bedel:** Vision mesajı datagram başına en çok bir kez sözlüğe çevrilir. Biçim bölümü yalnız açıkken kurulur. Ölçüm: kare atlaması yok, CPU farkı gürültü içinde.
9. **Duran zincir (13.12, canlı simde bulundu):** zincirin durumu 1,5 sn'dir gelmiyorsa (`VisionStatusSource::LIVE_MS`, vision.live ile aynı eşik) Vision kaynak sayılmaz; Vision bloklarının kartları eski değer göstermeden "mesaj gelmiyor" der.
10. **Değer kümesi olan birim** (ör. "evet / hayır") kartın kısa satırında değerden sonra tekrarlanmaz; alan tablosunda durur.

## Arm durumu göstergesi ve canlı 3B yönelim (13.12)

İki ayrı iş; ayrı testler, ayrı commit'ler. Birbirine ve 2B yapay ufka bağlı değiller.

### Arm durumu göstergesi
- **Amaç:** dronun arm edilip edilmediği her an, her görünümde görünsün (Mission Planner'daki büyük kırmızı DISARMED gibi).
- **Yer:** üst şerit, bağlantı lambasının sağı (`ArmStatusIndicator.qml`); Simülasyon ve Gerçek uçuş kiplerinde aynı.
- **Görünüş:** DISARMED kırmızı (#ff0000), koyu kenarlı (#262728). ARMED arm'dan sonra 8 sn büyük (26 px), sonra normal (18 px). PX4 bilinmiyorsa gri "—"; nedeni ipucunda (HEARTBEAT hiç gelmedi / 3 sn'dir yok / aynı numarayla iki PX4).
- **Mission Planner'dan bilerek sapma:** MP'de ARMED 8 sn sonra kaybolur; burada normal boyda kalır, çünkü gösterge hep görünmeli.
- **Kaynak:** PX4'ün HEARTBEAT'i (`base_mode` arm biti).

### Canlı 3B yönelim ("Yönelim (3B)")
- **Amaç:** dronun o anki yönelimi canlı, üç boyutlu görünsün. 2B yapay ufkun yerine değil, yanında.
- **Yer:** Sayılar kartında ayrı gösterge (2×3). Varsayılan kapalı; Düzenle'den açılır.
- **Çizim:** `AttitudeView3D`, yazılımla çizilen X500 V2 (ön kollar kırmızı, Pixhawk oku, kamera, GPS direği, kızaklar). Yeni paket yok (QtQuick3D/Qt3D kurulu değil). Kamera 30° sol-arka, 25° yukarıda; yaw'ı dönen pusula halkası gösterir.
- **Veri:** PX4'ün ATTITUDE'u her gelişte iletilir (5 Hz özeti beklemez); görünüm yalnız yeni yönelimde çizilir. Ölçülen sıklık alt satırda. Veri yoksa gri "—", PX4 susarsa gri son değer ve "PX4 sustu".
- **Varsayım (denenmedi):** gerçek telsizde PX4'ün ATTITUDE varsayılanı 15/sn (kod okunarak). Simde ölçülen 50/sn.

### Ölçüm ve testler
- Kasmama (dron dönerken, taban ve yeni, 2 koşu): 33 ms'yi aşan kare yok; 16 ms'yi aşan kare tabanla aynı düzeyde (2'ye 2). 3B açıkken tek çekirdeğin ~%7'si kadar ek yük; kapalıyken fark yok.
- Testler önce yazıldı, eski kodda düştü, yenide geçti. Canlı simde disarm → arm → uçuş → iniş → disarm 4/4.
- Kararsız test (bu işle ilgisiz): `scenario_cross_single`, `ctest -j4` yükünde bir kez düştü; tek başına 3/3 geçti.
- Denenmeyenler: gerçek Pixhawk ve telsiz; gerçek uçuş kipi yalnız senaryo testiyle (`arm_state_real.json`, `attitude_3d_real.json`).
- Ayrıntı, resimler ve video: çalışma arşivinde `arm_3b_1312` (repoda değil).
- Birleştirmeden sonra (`deney/ekip-denemesi`, 9c8d787): derleme uyarısı 0, ctest 259/259, Vision pytest 457 geçti 2 atlandı, ruff temiz, ev klasörü değişmedi.

### Yapay ufuk ve 3B yönelim her açılışta açık (13.12)
- **Amaç (Ahmet, 13.12):** arayüz her açıldığında Sayılar kartında 2B yapay ufuk ("Yapay ufuk") ve "Yönelim (3B)" açık gelsin; Düzenle'den açmak gerekmesin.
- **Kabul ölçütleri:**
  1. Kayıtlı düzen yokken de, eski bir düzen (ikisi de yok) kayıtlıyken de açılışta ikisi görünür; eksik olan kartın en üstüne eklenir (önce yapay ufuk, sonra 3B).
  2. Kayıtlı düzende zaten varsa yerleri değişmez, iki kez eklenmez.
  3. Simülasyon ve Gerçek uçuş kiplerinde aynı.
  4. Oturum içinde Düzenle'den kapatılabilir; sonraki açılışta yine gelir.
  5. Kasmama: 3B artık hep açık olduğundan ek yük (13.12 ölçümü: tek çekirdeğin ~%7'si) her açılışta var; kare süreleri yine ölçülür.
- **Nasıl yapılacağı** uygulayana bırakıldı; mevcut testlerdeki "4 gösterge" gibi beklentiler gerekirse bu ölçütlere göre güncellenir, gerekçesiyle.
- **Uygulama (13.12, `NumbersPanel.load()`):**
  - Bir kipin kayıtlı seçimi bu açılışta ilk kez okunurken, seçimde olmayan yapay ufuk ve 3B en üste eklenir (önce yapay ufuk). Bu liste kaydedilir.
  - Kaydetmenin nedeni: `load()` her görünüm ve kip değişiminde yeniden çalışır. Kaydedilmezse ikisi ilk görünüm değişiminde kendiliğinden kaybolurdu (test bunu yakalıyor).
  - Seçimde zaten olanın yeri değişmez. Düzenle'den kapatılan, o açılışta kapalı kalır (görünüm ve kip değişse de). Sonraki açılışta yine gelir.
  - Varsayılan seçim artık yapay ufuk, 3B ve dört sayı. "Varsayılan düzene dön" bunu getirir. Böylece kayıtlı düzeni olmayan bir açılış ile varsayılana dönüş aynı kartı gösterir.
- **Testler:** `numbers_start_1/2/3` (kayıtlı düzen yok → ikisi kapatıldı → yeri değiştirildi; sim ve gerçek uçuş) ve `numbers_start_old`. Sonuncusu önceki bir sürümün düzeniyle açılır (`tests/samples/duzen/onceki_surum.ini`): gerçek uçuşta yapay ufuk ortada, simde ikisi de yok. Eski kodda 9 + 6 + 6 denetim düştü. `numbers_start_3`, 2'ye bağlı olduğu için eski kodda koşmadı. Son hâlde tam ctest 263/263, derleme uyarısı 0, ruff temiz.
- **Güncellenen eski testler:**
  - `numbers_1/2` yeni varsayılanı bekliyor.
  - `yapay_ufuk`, `qgc_degerleri` ve bunların `_yok` senaryoları bilerek dört sayıyla başlıyor (QGC değerlerini sınıyorlar, varsayılanı değil).
  - `arm_state` önce yapay ufku kapatıyor (arm göstergesinin ona bağlı olmadığını sınıyor).
  - `attitude_3d` ve `attitude_3d_real` 3B'yi açılışta açık görüyor, sonra Düzenle'den kapatıp yeniden seçiyor. `attitude_3d` yapay ufku da kapatıyor: boy denetimleri ve resimleri dört sayı ile 3B'nin olduğu kart için.
- **Kare süreleri (ölçüt 5):** Arayüz offscreen, 1920 × 1080, kayıtlı düzen yok. Taban c3ac495 ile yeni sürüm karşılaştırıldı, sıra taban1 → yeni1 → taban2 → yeni2.
  - Açılışın ilk 10 sn'si ve ATTITUDE 50/sn gelirken sürekli çizim: 16 ms'yi ve 33 ms'yi aşan kare dört koşunun hiçbirinde yok.
  - ATTITUDE 50/sn gelirken yeni sürümde kare işinin %99'u 2,1 ms (taban 0,4–0,6 ms). İşlemci yükü tek çekirdeğin ~%7–9'u kadar fazla.
  - Yalnız değişince çizimde (kullanımdaki gibi) yeni sürüm 50 kare/sn çiziyor, taban ~1 kare/sn. Pencere iş parçacığının 8 ms'den geç kaldığı adım 15 sn'de 29–52 (taban 9). En geç adım ikisinde de 10–12 ms.
  - Açılışta, ATTITUDE yokken fark yok.
  - Ayrıntı: çalışma arşivinde `yonelim_acilista_acik` (repoda değil).
- **Bilinen sınırlar:**
  - Varsayılan kart boyunda (1920 × 1080'de 250 px, 1366 × 768'de 240 px) yapay ufkun yalnız üst kısmı görünür. 3B'yi görmek için kaydırmak gerekir. Kart yaklaşık 620 px uzun olunca ikisi tam görünür.
  - Kart boyu bu işte değiştirilmedi: büyütülseydi Üstten görünüş küçülürdü, bu da istenmemişti.
  - Kayıtlı düzende yapay ufuk sonlardaysa (ölçüt 2 gereği) orada kalır. Üste almak için Düzenle'de ▲ kullanılır; bundan sonra orada kalır.

### Blok kartlarının küçük düzeltmeleri (14.12)
- **Amaç:** dört küçük kusur. İlk üçü 13.12'deki canlı sim denemesinde bulundu, dördüncüsü r20'de (04.12).
  1. Zincir durunca ok 5'in metni "AF_LOS 30/sn" kalıyor: `Pipeline::arrows` yalnız `active`'e bakıyor, `flowing`'e bakmıyor.
  2. "mesaj gelmiyor: ... (UDP 5610)": `sourceTextOf` portu sabit yazıyor.
  3. İpucunda "ölçülen" hız başka bir yuvanın hızı: Takip modu girdisinde 50/sn (Kurt'un durum mesajı), Konum kaynağı girdisinde 4/sn.
  4. Sim duraklayınca Takip modu ve Dron kartları üst satırda yeşil "canlı" diyor. Oysa gösterdikleri donmuş andır. Aday düzeltme `484ae64` (arşiv dalı `arsiv/m20-iki-kutu`; testsiz, simde denenmedi): turuncu "durdu · son değerler".
- **Kabul ölçütleri:**
  1. Zincir durunca ok 5 hız yazmaz, durduğunu söyler. Zincir yeniden akınca ölçülen hız geri gelir.
  2. Kartta yazan port gerçekte dinlenen porttur.
  3. Her yuvanın ipucu kendi ölçülen hızını yazar.
  4. Sim duraklayınca iki kart "durdu · son değerler" der (turuncu). Sayılar silinmez. Sim yeniden koşunca "canlı" geri gelir.
  5. Önce eski kodda düşen test, sonra düzeltme. Tam ctest geçer, derleme uyarısı 0, ruff temiz.
- Kurt'un kodu (`src/modules/auto_follow`, `AF_*` mesajları) değişmez. Yalnız arayüzün okuma ve gösterme biçimi değişir.
- **Nasıl yapılacağı** uygulayana bırakıldı. Daha iyi bir yol bulunursa o uygulanır, gerekçesi buraya yazılır.
- **Nasıl yapıldı (14.12, incelemeden sonra):**
  1. Ok 5 (`Pipeline::arrows`): hız göndericinin kendi yuva hızından (`gonderici.hz`: son 2 sn, gerçek zaman; gönderim
     yoksa null) okunur, zincirin 30 sn'lik msg_hz'sinden değil. Duraklayan simde zincir durumunu saniyede bir
     göndermeyi sürdürür, ama msg_hz'nin penceresi son karede donar; bu yüzden ok 5 "AF_LOS 30/sn" diyordu. Şimdi 2 sn
     içinde "AF_LOS: gitmiyor" der ve akmaz. Zincir durursa: süreç yoksa "AF_LOS: durdu", süreç var ama durum yoksa
     "AF_LOS: bilgi yok". Gölge kip ve zincirsiz durum değişmedi. Söylenen 0: "AF_LOS 0/sn".
  2. Port: zincir canlı değilken `BlockIo::liveSources` altı Vision yuvasına mesajsız bir kaynak verir; kaynak
     dinlenen portu taşır. `sourceTextOf` port yazmaz.
  3. Ölçülen hız: `IoSource.endRates`, mesajın hızından farklı hızda gelen bir ucun kendi hızıdır.
     - Takip modu girdisi: `Px4Bridge::losRate`, PX4'e varan son AF_LOS'un sıra no'sunun artış hızı (reddedilen ve
       yolda kaybolan dahil; son 2 sn, varış zamanı; en az 0,5 sn; sıra geri giderse baştan; girdi null ya da 1 sn
       mesaj yoksa "—").
     - Konum kaynağı girdisi ve Dron girdisi: "ölçülen —" ve nedeni.
     - Köprü hız bildirmezse: "ölçülen — (köprü hız bildirmiyor: konusu PX4'ün ULog akışında yok)".
     - Lamba bilerek mesajın hızına bakar.
     - Karesiz zincir (duraklayan sim): zincir kare hızını bildiriyor (`kare_kaynagi` yuvasında "hz" var) ama null
       gönderiyorsa son 2 sn'de kare yok. Altı Vision yuvasının hızı 0 sayılır, lamba "yok" der. İpucu "kare gelmiyor
       (son 2 sn): sim duraklamış ya da kamera durmuş; değerler son karenin" der. Değerler silinmez.
       `IoSource.stalled` ve uçların `stalled` alanı bunu taşır.
       Hız hiç bildirilmiyorsa, kayıttan oynatma duraklatılmışsa ve kareler gelirken tek bir yuvanın hızı null ise
       (hedefsiz Pikselden yön) eski davranış sürer.
  4. Duraklayan sim: köprü "stopped" derken Takip modu ve Dron kartlarının üst satırı turuncu "durdu · son değerler",
     "GİRDİ → ÇIKTI" başlığı "(durdu · son değerler)", parametre satırı "(durdu: son değerler)". Yol C'de
     (px4-listener) parametre satırı kendi kaynağını söyler. Sayılar kalır.
  5. "GİRDİ → ÇIKTI" başlığı: "(canlı)" yalnız bir ucun mesajı gelirken; karesiz zincirde "(kare gelmiyor · son
     değerler)"; mesaj yoksa "(mesaj gelmiyor)"; canlı yeri
     olmayan kartta ve kayıttan oynatmada ek yok.
- **Testler:** test_pipeline::arrowFiveOfAStoppedChain, arrowFiveOfAPausedSim; test_block_io::
  theCardWritesThePortItListensOn, eachEndTellsItsOwnMeasuredRate, aRateTheBridgeDoesNotTellSaysWhy;
  aChainThatGetsNoFrameIsNotShownLive; test_px4_bridge::losRateEdgeCases; senaryolar scenario_block_card_fixes
  (ofset 415), scenario_block_card_review (416), scenario_block_card_no_frame (417).
- **Bilinen sınırlar:** gerçek uçuşta "AF_LOS: durdu" (m24, zincir Pi'de); canlı simde denenmedi.
- **Bağımsız inceleme (14.12):** ENGEL 0, ORTA 1, KÜÇÜK 4; hepsi düzeltildi (m24'e ait K1 dışında). Rapor çalışma arşivi: `2026-12-14-kucuk-duzeltmeler-incelemesi` (repoda değil).

### Kamera paneli ve başlık düzeltmeleri (14.12)
- **Amaç:** Ahmet'in daha önce söylediği üç küçük kusur.
  1. "Auto-Follow" adı iki kez yazıyor: pencere başlığında (`main.qml`) ve hemen altındaki üst şeritte (`TopBar.qml`) (Ahmet, 21.11). QGC'nin üst çubuğunda uygulamanın adı yazmaz.
  2. Zincir yavaşken (ör. CPU'da COCO modeli, 5–9 kare/sn) kamera paneli eşleme kipinde zincirin işlediği kareyi gösterir. Ama başlıktaki kare hızı Gazebo'dan gelen karenin hızıdır (30). Görüntü kasar, başlık bunu açıklamaz. Ahmet'in 05.12 kararı: başlık gösterilen karenin hızını da yazsın.
  3. Görüntünün kenarının kestiği kutu kapalı çiziliyor: dördüncü kenarı görüntünün kenarında, sanki insan orada bitiyor (r19, 04.12). Kesilen kenarlar açık kalsın. Aday düzeltme `21d336d` (arşiv dalı `arsiv/m20-pr2-kucuk`; testsiz, simde denenmedi).
- **Kabul ölçütleri:**
  1. Ad ekranda bir kez görünür. Üst şeridin geri kalanı (v2 görünüşü) değişmez.
  2. Eşleme kipinde gösterilen kare kaynaktan belirgin yavaşken başlık iki hızı ayırt edilebilir biçimde yazar. Zincir yetişirken başlık bugünkü gibi kalır. Yavaşlık gizlenmez.
  3. Kenarı kesilen kutuda yalnız kesilen kenar açıktır. Tamamı görüntüde olan kutu bugünkü gibidir. Mor kutu, zincirin kutuları ve A | B kutuları için geçerlidir.
  4. Önce eski kodda düşen test, sonra düzeltme. Tam ctest geçer, derleme uyarısı 0.
  5. Kamera paneli değiştiği için kare süresi önce ve sonra ölçülür (offscreen). Kötüleşme olmaz.
- **Nasıl yapılacağı** (metin, yer, eşik) uygulayana bırakıldı. Daha iyi bir yol bulunursa o uygulanır, gerekçesi buraya yazılır.
- **Nasıl yapıldı:**
  - **Ad:** Üst şeritteki "Auto-Follow" yazısı kaldırıldı, pencere başlığı kaldı (QGC'de de böyle: başlıkta "QGroundControl", üst çubukta ad yok). Şeridin geri kalanı aynı; sol sıra mod düğmesiyle başlıyor.
  - **Gösterilen kare hızı:**
    - `CameraSource` eşleme kipinde ekrana verilen farklı kareleri, gelen karelerle aynı yarım saniyede sayıyor (`shownRate`).
    - `shownSlow`: gösterilen, gelenin 0,8'inin altına düşünce yavaş; 0,9'da geri döner. Yarım saniyede 15 kare gelir ve yetişen zincir bir iki kare oynar; başlık gidip gelmesin diye iki eşik var.
    - Yavaşken başlık: "30 FPS geliyor · 8 FPS gösteriliyor (zincirin hızı) · kutularla aynı an (… ms fark)". Gösterilen hız dar panelde de görünsün diye "kutularla aynı an"dan önce.
    - Yetişirken ve "En yeni kare"de başlık değişmedi.
    - Görüntü üstü not eklenmedi; "En yeni kare" düğmesinin ipucu duruyor.
  - **Kesilen kenar:**
    - `ViewGeometry::boxOnPicture` kutunun görüntüdeki parçasını ve hangi kenarlarının kendisinin olduğunu verir. Görüntünün kenarında ya da dışında kalan kenar (yarım piksel payla) kesiktir, çizilmez.
    - Karar kutunun kendi sayılarından verilir. Zincir kutularını görüntüye kırpıyor (0 / genişlik / yükseklik); aday `21d336d` panel dikdörtgenlerini karşılaştırdığı için bu kutularda kenarı kapalı bırakırdı.
    - Zincirin kutuları ve A | B kutuları dört kenar parçasıyla (`BoxEdges`, 2 px içte, köşede üst üste binmeden), mor kutu çizgilerle çizilir.
    - **Görünür davranış değişikliği:** mor kutunun görüntünün dışındaki parçası artık çizilmez. Önceden siyah şeridin ve oynatma çubuğunun üstüne taşıyordu. Tamamı görüntünün dışında kalan kutu hiç çizilmez. Kişinin hangi kenardan çıktığını rozet (KISMEN / KAYIP ve kenar) söyler.
    - Mor kutu yalnız yeri ya da kesik kenarları değişince yeniden boyanır (`rect` ve `string` özellikleri). Kutu her mesajla aynı değerde yeniden hesaplanır; `var` her hesapta sinyal verdiği için ona bağlanmaz.
  - **Gösterilen hızın nedeni:** başlık nedeni yalnız bildiği kadar yazar.
    - Zincir işlediği her kare için bir durum paketi gönderir. Paketler de yavaş geliyorsa (`vision.frameRate`, gelen karelerin 0,8'inden az: `camera.slowBelow`) "(zincirin hızı)" yazar.
    - Paketler kamera hızında geliyor ama daha az kare gösteriliyorsa "(arayüz yetişemiyor)" yazar. Bu, paketlerin toplu okunması ya da geç çizilen kare demek.
- **Güncellenen eski testler:**
  - `status_popup_hover`: dışarı tıklama artık adın yerine şeridin boş sol kenarına.
  - `boxes_replay`: kutuyu ekrandaki yerinden değil delegenin tuttuğu kutudan okur. 64 × 36 videoda kutular görüntünün dışında, artık çizilmiyorlar. Beklentiler aynı.
- **Bilinen sınırlar:**
  - Eşleme pencerenin ortasında açılırsa ilk yarım saniyede başlık bir kez "yavaş" diyebilir, sonra döner. Bu zararsız.
  - Kesik kutunun etiketleri ("seçilen · %NN", "◆ ground truth") görüntünün kenarından taşabilir. Bu iş değiştirmedi.
  - Canlı simde başlık henüz görülmedi.
- **Bağımsız inceleme (14.12):** ENGEL 0, ORTA 0, KÜÇÜK 3; üçü de düzeltildi (K2: duran mor kutu artık yeniden boyanmıyor; ground truth açık, insan duruyor: değişince çizimde 52 → 7 kare/sn, CPU %26 → %12). Rapor çalışma arşivi: `2026-12-14-kucuk-duzeltmeler-incelemesi` (repoda değil).

### Uyarlanan kodun kaynak notları (15.12)
- **Amaç:** Arayüzde başka projelerden uyarlanan iki fonksiyon var; kaynakları yazıyor ama lisansları yazmıyor: QGroundControl'ün açı sarması (`limitAngleToPMPIf`) ve MAVLink C kütüphanesinin quaternion → roll/pitch/yaw dönüşümü (ikisi de `mavlink_decoder.cpp`).
- **Kabul ölçütleri:**
  1. Her iki fonksiyonun üstünde kaynak, sürüm, lisans ve "ne değişti" yazar.
  2. Arayüz README'sinde "Üçüncü taraf kod ve modeller" bölümü vardır; insan modelinin atfı da (CC BY 4.0) oradadır.
  3. Yalnız yorum ve belge değişir; davranış aynıdır (tam ctest geçer).
- **Kapsam dışı:** Vision'ın kendi LICENSE dosyası (ekip kararı; repo sorumlusuna sorulacak).

### Süreç izleme, oynatma ve zincir dayanıklılığı (15.12)
Arayüzün ve zincirin bütün olarak incelenmesinde ve temiz klon denemesinde (15.12) bulunan kusurlar. Ortak neden: parçalar tek tek doğru, birlikteyken yanlış bilgi veriyor ya da susuyor.

- **Amaç ve kabul ölçütleri:**
  1. **Yalnız gerçekten çalışan sim betikleri süreç sayılır.** Betiğin dosyasını bir düzenleyicide açan programa sinyal gitmez, "kalanlar" sorusu çıkmaz.
  2. **Zincir açılamazsa nedeni Olaylar'da yazar** (günlükteki hata satırı ve günlüğün yeri); oynatmada da. Zincir açılırken ikinci başlatma reddedilir.
  3. **Oynatmada hiçbir kart o an açık simin değerini göstermez.**
  4. **Kayıt yazılamayınca** (disk dolu, klasör silindi) zincir sürer, AF_LOS kesilmez, bir kez açıkça söylenir; durumda kayıt yok görünür.
  5. **Sim açılırken ▶ kapalıdır** ve nedenini söyler; ikinci terminal açılmaz. Açılış düşerse ▶ geri gelir.
  6. Zincirin geç gelen cevabı da işlenir; yavaş model takılınca arayüz yanlış blok göstermez.
  7. Arayüz ikinci kez açılınca birincinin verisi kesilmez; kullanıcıya "zaten açık" denir.
  8. Küçükler: geç algılama cevabı başka kareye sayılmaz; kamera FARKLI çıkınca active mode bırakılır; duran simde son kare canlı gibi kalmaz; Türkçe deneme adı terminaldekiyle aynı kurala uyar; UTF-8 olmayan preset listeyi düşürmez; pitch ±90°'de ufuk boşalmaz; eksik GStreamer eklentisi adıyla söylenir; yarıda kesilen kayda "özeti yazdı" denmez; oynatma kısa suskunlukta kapanmaz.
  9. "Simi aç" penceresi, arayüz kapanınca ne olacağını doğru söyler. Türkçe yerelde ctest geçer. README, ikonlar için gereken `libqt5svg5` paketini söyler.
- **Kısıtlar:** Her madde önce eski kodda düşen testle. Arayüz modeli olduğundan iyi göstermez. Kayıt biçimi ve durum mesajı sözleşmesi değişmez (yalnız ekleme).
- **Bilinen sınır:** Yavaş bilgisayarda (sim hızı 0,5'in altında) heartbeat süreleri yanlış "bağlı değil" verebilir; ölçülmedi.

## Blok girdi/çıktısı: verinin adı ve taşıyıcısı (20.12)

Gereksinim (Ahmet, 20.12): girdi ve çıktıda komşu bloğun adı değil, verinin adı ve taşıyıcısı yazar (kutuya giren MAVLink
mesajı, kutudan çıkan PWM gibi). Örnek: PX4'ün mimari şeması (`docs/assets/diagrams/PX4_Architecture.svg`):
oklar verinin adıyla ve taşıyıcısıyla etiketli ("Setpoints", "IMU data", "PWM / UART / CAN", "via UART / UDP").
12.12'deki kart (blok_io) kapalıyken yalnız "nereden: PX4'e gönder" çiplerini gösteriyordu; verinin adı "Biçimi göster"in
altındaydı.

### Kararlar

1. Kapalı kartta her uç tek satırla başlar: **verinin adı** · taşıyıcısı · hızı. Örnek: Takip modu girdisi
   `AF_LOS · MAVLink DEBUG_FLOAT_ARRAY, UDP 14540 · 30 Hz`, çıktısı `trajectory_setpoint · uORB · 50 Hz`. Altında bugünkü
   canlı değer satırı ve "biçim uygun" işareti kalır.
2. Kart dosyasında her uca iki kısa alan: `signal` (verinin adı: MAVLink mesajı, uORB ya da gz topic'i, değerin adı;
   en çok 40 karakter) ve `link` (taşıyıcı: "MAVLink 2, UDP 14540", "uORB", "gz topic /camera", "aynı programda Python
   değeri"). Gerçek uçuşta farklıysa `link_real` (Pi → Pixhawk "MAVLink 2, TELEM2 (UART)", kamera "CSI, libcamera",
   motorlar "PWM / DShot → ESC"). Girdi de kendi `signal` / `link`'ini yazar; okun iki ucu aynı veriyse üreticininkiyle
   aynıdır, zincir değeri yolda değiştiriyorsa (via) farklı olabilir.
3. "nereden / nereye" çipleri kapalı karttan kalkar; "Biçimi göster"in içinde "Kimden" / "Kime" satırı olarak kalır
   (tıklanınca o kart açılır).
4. Pipeline ve SİM satırındaki okların ipucu aynı `signal · link` etiketini gösterir. Panelin görünümü değişmez.
5. Her etiket kodda doğrulanır: port, MAVLink mesaj adı, uORB topic'i, gz topic'i kodda nerede geçiyorsa rapora yazılır.
   Bilinmeyen tahminle doldurulmaz: "—" ve nedeni.
6. Metinler adlandırma kararlarına uyar (topic, uçuş terimleri QGC'deki İngilizce adıyla, "sen").

### Kabul ölçütleri

1. 13 kartın (Vision 6, Autopilot 7) her ucunda `signal` ve `link` var; kapalı kartın ilk satırı onları gösterir; komşu
   blok adları yalnız "Biçimi göster" açıkken görünür.
2. Test: her uçta `signal` ve `link` dolu; aynı verinin iki ucunda etiketler eşit; MAVLink mesaj adları ve portlar
   göndericinin, konum göndericinin ve köprünün koduyla, uORB topic'leri PX4'ün `msg/` klasörüyle, gz topic adları
   sim kodunun yayınladığı adlarla eşleşir.
3. Ok ipucu aynı etiketi gösterir.
4. Önce/sonra resimleri: her kart kapalı ve açık, en dar pencere genişliğinde de; taşma ve kesilme yok.
5. ctest, pytest, ruff temiz; derleme uyarısı 0.

### Kapsam dışı

- Panelde okların üstüne yazı, yeni blok, yeni canlı mesaj (kart yalnız bugün okunan mesajlardan okur).
- Kurt'un ve Ortatepe'nin kodu; PX4'ün dosyaları.

### Varsayımlar

- Pi ↔ Pixhawk bağlantısı TELEM2 (UART): ekip kararı 08.12, ortak arayüz belgesi (m04) henüz yazılmadı; kartta
  "gerçek uçuşta" diye yazılır, kesinleşmiş gibi sunulmaz.

### Uygulama notları (21.12)

- Etiket hesabı arayüzde: `BlockIo::labelOf` (`signal · link[ · hz Hz]`, gerçek uçuşta `link_real`). Kendi biçimi olmayan girdi, biçimini aldığı çıktının adını alır; hız uçun biçiminin hızıdır.
- Ok etiketi: sonraki bloğun girdisinin adı; yoksa önceki bloğun çıktısının adı.
- Okun iki ucu aynı veriyse ad aynı; girdi taşıyıcıyı yalnız açabilir (`aynı programda (modelde: paylaşılan bellek)`: model seçenekleri kareyi ayrı süreçte, paylaşılan bellekle alır).
- Hız "Hz" ile yazılır (spec örneği); canlı ipucunun eski "/sn" yazısı değişmedi.

### Kartın sade hâli (21.12)

Gereksinim (Ahmet, 21.12): blok görünümü sade olur; ayrıntı istenince açılır.

- Kart açılınca görünen: başlık ve açıklama; GİRDİ / ÇIKTI her uçta tek satır (lamba, verinin adı, taşıyıcı; hız, ham değerler ve "✓ biçim uygun" yok; biçim uymuyorsa tek kırmızı satır); Seçenekler; Ayarlar; Durum; Metrikler (ad ve değer; "nasıl hesaplandı" açıklaması adın ipucunda).
- "Ayrıntılar ▸" (kapalı başlar, pencere açıkken açık kalır): canlı değerler ve biçim, hız, Kimden / Kime, Simde / Gerçek uçuşta, takas türü, kodun yeri ve sahibi.
- Hiçbir bilgi silinmez, yalnız yer değiştirir; testler bilgiyi yeni yerinde bulur. Uyarılar (biçim uymuyor, veri gelmiyor, durdu) kapalı hâlde de görünür.

### İnceleme sonrası kurallar (21.12)

- **Etiket çalışan seçeneğe göre.** Seçenek kendi girdisini yazabilir: `options[].input: {signal, link, link_real, link_replay, text, from}` (`signal` ve `link` zorunlu, `signal` ≤ 40 karakter). `from` yazarsa biçim, canlı değer, hız ve lamba da o bloğun çıktısınınkidir. Seçenek yazmıyorsa ya da mesaj seçeneği söylemiyorsa kartın kendi girdisi kalır. Yazanlar: İnsanı bul ve Pikselden yön (Simin gerçek kutusu / yönü: gz topic /model/insan/kutu; kayıttan oynatmada `link_replay`: denemenin gercek_degerler.csv'si), Kamera (video dosyası; kayıttan: kamera.mkv, kamera_kareler.csv), Takip modu (Follow Target: FOLLOW_TARGET, UDP 14030). `from` satırında `when` olan her kaynağın seçeneği kendi girdisini yazar.
  - **Ok kendi verisini yazmaya devam eder**, altına "kullanılmıyor: <blok> şu an bunu alıyor: <veri>" eklenir. Gerekçe: Follow Target uçarken de PX4'e gönder'in oku AF_LOS taşır; FOLLOW_TARGET konum hattından gelir. Oka öbür verinin adını yazmak yanlış olurdu (inceleme "kart ve ok aynı" demişti).
- **"Kendi .py dosyam" kapalı kartta da yol gösterir:** satıra tıklanınca "Ayrıntılar" açılır ve kart Yeni blok kutusuna kayar.
- **Takip modu AF_LOS'u reddederken** kapalı kartta tek kırmızı satır, nedeniyle. "Hedef yok" uyarı değildir, yazılmaz. Satır son retten 2 sn sonra gider: arada bir reddedilen örnek kartı zıplatmaz.
- *(ertelendi 22.12)* Metriklerin açıklaması ipucunda: varlığını yalnız başlık bir kez söyler (satır başına işaret yok).
- *(ertelendi 22.12)* Follow Target uçarken Kurt'un durum makinesi "Ayrıntılar"dadır (o sırada çalışan mod o değil).
- Ayarlar (parametreler) olduğu gibi kalır (Ahmet, 21.12).

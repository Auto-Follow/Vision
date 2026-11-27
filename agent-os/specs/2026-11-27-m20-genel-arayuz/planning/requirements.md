# Spec Requirements: m20 — Genel arayüz (simde ve gerçek uçuşta)

## Initial Description

`planning/initialization.md`'deki fikir: yer bilgisayarında çalışan tek bir yerel pencere uygulaması; simde ve gerçek
uçuşta aynı arayüz (üst şeritte Simülasyon | Gerçek uçuş). Dronun kamerası, takip bilgisi (kutular, seçilen hedef,
yön, durum) ve PX4'ün durumu tek ekranda; paneller açılıp kapanır, gereksizler başta kapalı, düzen hatırlanır; Bloklar
panelinden blok ve model değiştirilir (Ubuntu'nun dosya penceresi), güven eşiği canlı değişir; simde simi açar ve
kapatır, kalkış / iniş / mod, rota ve klavye, kayıt ve karşılaştırma. Arayüz yalnız önyüzdür.

Hüseyin'in 23.11 isteği (aynen, Ahmet'in aktarımı): "Simülasyon arayüzündeki bazı panelleri istersem kapatıp
açabiliyor olmak istiyorum. [...] Arayüzde model yükle diye bir seçeneğine bastığımda istediğim bir modeli seçip içine
yükleyip kullanabilmem iyi olur. Modeldeki confidence yüzdesi değerini değiştirebilmek iyi olabilir. [...] arayüz
üzerinden tıklayıp ubuntudaki dosya gezgini üzerinden bir dosyaya tıklayıp seçmek gibi. Bu arada yapacağımız arayüz
genel arayüz olacak, istersem gerçek uçuşta istersem simülasyon için kullanabilmeliyim. Arayüz şu an biraz karmaşık
görünüyor, gerekli olmayan bazı paneller başta default olarak kapalı gelip sonra istersem açabildiğim bir yapı olabilir.
Bir de v4 gibi biraz daha basit görünümlü olması iyi olur. Şöyle düşün her şeyi arayüz üzerinden yapabileceğim ve
arayüzün kullanımı çok basit olmalı, herkese uygun olmalı."

## Requirements Discussion

Bu taslakta Ahmet'le ayrı bir soru-cevap turu yapılmadı. Sorular tasarım sürecinde zaten sorulmuş ve cevaplanmış
olanlardır; her cevabın kaynağı yanında yazılı. Cevabı olmayanlar "Karar bekliyor" ile işaretli ve Claude'un önerisi
yanında (Ahmet'in 24.11 kuralı: "en iyisine kendin karar ver; kararımın gerçekten gerektiği yerde sor").

### First Round Questions

**Q1:** Simde ve gerçek uçuşta iki ayrı arayüz mü, tek arayüz mü?
**Answer:** Tek uygulama, üst şeritte **Simülasyon | Gerçek uçuş**; gerçek kipte sime özgü paneller ve düğmeler
**gizlenir** (soluklaşmaz). (Kaynak: Hüseyin "genel arayüz olacak"; tasarım 8.1; `kararlar.md` K6.)

**Q2:** Hangi paneller başta açık, hangileri kapalı?
**Answer:** Açık: Dronun kamerası, Sayılar (4 gösterge), Üstten görünüm, Rota (yalnız sim). Kapalı: Bloklar, Kayıtlar,
Olaylar, İnsanı klavyeyle yönet (yalnız sim), Hız ölçümü (Ctrl+D; panel değil, kameranın üstünde katman). Açıp kapamak:
kenar çubuğu (tek tık), Paneller menüsü (onay kutuları), başlıkta ×. Düzen kendiliğinden hatırlanır; "Varsayılan düzene
dön" tek tık. Kapalı panelin adı çubukta ve menüde her zaman görünür. (Kaynak: tasarım 8.3; K6; u1 rapor §6 madde 4–6.)

**Q3:** Üst şeritte ne olsun ("karmaşık görünüyor")?
**Answer:** Yalnız: kip, Durum lamba grubu, ▶ ❚❚ ▸|, (simde) Kalkış · İniş · Mod, Kayıt, Paneller, Yardım. Sim, PX4,
uçuş modu, hedef bilgisi, motorlar, kamera tek "Durum" lambasında: hepsi iyiyse tek yeşil, biri bozuksa o öne çıkar;
ayrıntı üstüne gelince. (Kaynak: tasarım 8.2; K6; u1 `02-durum-ayrinti`. Kalkış/İniş/Mod'un şeritte olması Claude'un
kararı: `karar.md` §10 madde 1.)

**Q4:** Görünüş hangi taslağa dayansın?
**Answer:** v11a (sade, kenar çubuklu); Bloklar açılınca v11b'nin "zincir + seçili bloğun ayarları" ikilisi; renkler v2
(QGC koyu teması, Ubuntu yazı tipi). u1 iskeleti bunu çiziyor. (Kaynak: tasarım 8.1; K6; Ahmet "v2'yi temel al", bellek.)

**Q5:** "Model yükle" ve dosya seçimi nasıl olsun?
**Answer:** "Model yükle…" Ubuntu'nun kendi dosya penceresini açar (masaüstü portalı, QtDBus; kurulum gerekmez); süzgeç
kipe göre (simde `.onnx`, `.pt`; gerçekte H13'e kadar yok). Dosya alana sürüklenip de bırakılabilir; "Son
kullanılanlar". Yanlış dosyada alan kırmızı, neden Türkçe yazılı, **eski model sürer**. (Kaynak: Hüseyin; tasarım 3.1,
4.3, 8.7; K2; a4 §3.2; u1 `04-bloklar-yanlis-dosya`.)

**Q6:** Güven eşiği (confidence) nasıl değişsin?
**Answer:** Kaydırıcı 0,05–0,95, adım 0,05, varsayılan 0,25; canlı (model yeniden yüklenmez); "canlı: hemen uygulanır"
etiketi. Arkada zincirin ayar kanalı (`ayar guven`, m08). (Kaynak: tasarım 4.3; K2; m08 spec G5.)

**Q7:** Bloklar nasıl takılıp çıkarılır?
**Answer:** Bloklar panelinde üç katman (K1): süreç yuvaları (yön kaynağı: sim_yon_paylas | Vision zinciri | Kurt'un test
göndericisi; konum kaynağı: sim_konum_paylas), Vision zincirinin blokları (kare kaynağı, algılayıcı, hedef seçici, pikselden
yön, bozucu, gönderici), PX4'teki takipçi (mod). Takas türü her ayarın yanında yazılı (canlı / blok yeniden başlar /
PX4 yeniden derlenir). Bloğu zincirin kendisi önce ayrı süreçte sınar; arayüz yalnız isteği gönderir. Yeni blok önce
gölge kipinde. (Kaynak: tasarım 3.1–3.5; K1; m12 spec G8–G9.)

**Q8:** Arayüz zincirle nasıl konuşur?
**Answer:** Durum: UDP 5610 JSON (zincir yayınlar, arayüz dinler). İstek: UDP 5611 JSON (`durum`, `ayar`, `kip`, `blok`,
`model`), cevap `{tamam, mesaj, ayarlar}`. Zinciri başlatmak: `vision_zinciri <tarif>`. Uzun komut gösterilmez; seçimler
"Tarifi kaydet" ile bir YAML'e yazılır. (Kaynak: m12 spec G1, G8; m08 G4–G5; K6 24.11 ~02:30. Sözleşmenin yeri:
**Karar bekliyor (H15)**; öneri: bu spec'te kesinleşir.)

**Q9:** PX4'ün durumunu arayüz nereden okur?
**Answer:** QGC'nin "MAVLink yönlendirmesi"nden (`localhost:14445`, tek yönlü); simde ve gerçekte aynı yol, port
çakışması yok, arayüz bu yoldan drona yazamaz. QGC kapalıyken Durum bunu söyler. **Karar bekliyor (H17)**; öneri bu.
(Kaynak: a4 §2.1; K6; u1 `MavlinkKaynagi`.)

**Q10:** Uçuş komutları arayüzde olsun mu?
**Answer:** Simde evet: Kalkış, İniş, Mod (AUTO FOLLOW, Follow Target, Hold), onaylı. Kalkış, İniş, AUTO FOLLOW (`mode
ext1`), Hold (`mode auto:loiter`) PX4'ün kendi `px4-commander`'ıyla (pxh>'te `commander takeoff` ile aynı; onay penceresi
bunu yazar). Follow Target'ı PX4 v1.17'nin commander'ı seçemiyor: arayüzün simdeki ayrı MAVLink bağlantısından
`DO_SET_MODE 1 4 8` (m06'ya `.post` kancası; **Karar bekliyor A4**), o yokken "QGC'den seçin". Gerçek uçuşta hiçbir
uçuş komutu yok (QGC ve RC). (Kaynak: Hüseyin "her şeyi arayüzden" + "commander takeoff varken neden sim-kalk"; tasarım
8.6; K6; `karar.md` §5a. Gerçek uçuş: **Karar bekliyor (H6)**, öneri "yok".)

**Q11:** Simi arayüzden açmak nasıl olsun ("neden sim-ac diyorum anlamadım")?
**Answer:** ▶ sim kapalıyken "Simi aç" penceresini açar (İnsanın boyu, Autopilot klasörü). Arayüz standart komutu
(`make px4_sitl gz_x500_kamera_35_duz_alan`, boy seçildiyse önünde `INSAN_BOYU=<m>`) bir terminal penceresinde çalıştırır:
pxh> orada her zamanki gibi durur, Ctrl+C her zamanki gibi kapatır. Yeni kısa komut icat edilmez. Terminal kapanınca
arkada kalan Gazebo'yu arayüz kapatır (kendi açtığı simde; ötekinde uyarır). (Kaynak: Hüseyin; 24.11 kararı "sim-ac
kalkar, standart make"; tasarım 8.7 "simi açıp kapatma ve Gazebo koruması arayüze taşınır"; Adım 40. Terminal penceresi
Claude'un kararı: `karar.md` §10 madde 2–3.)

**Q12:** İnsanın boyu arayüzden nasıl değişir?
**Answer:** "Simi aç" penceresinde 1,50–2,00 m (adım 0,01, varsayılan 1,72); arayüz komutun önüne `INSAN_BOYU=<m>`
koyar. Sim açıkken boy bilgi olarak görünür (`/model/insan/boy`); değiştirmek "simi yeniden açınca geçerli" notuyla.
(Kaynak: Hüseyin; tasarım 9.1, 9.3; K7; b1 `insan_boyu/rapor.md`.)

**Q13:** Kayıt ve karşılaştırma arayüzden nasıl yapılır?
**Answer:** Üst şeritteki Kayıt düğmesi `sim_kayit <ad>`'ı başlatır, ikinci basış Ctrl+C gibi durdurur (özeti `sim_kayit`
kendisi yazar). Kayıtlar paneli `~/auto_follow_kayitlar/denemeler/`'i listeler: Özeti aç, Klasörü aç, seçili 2 (en çok
3) denemeyi Karşılaştır (`karsilastir`), Raporu aç, Yan yana videoyu aç, PlotJuggler'da aç. Denemeler 20 GB'ı geçince
uyarı; hiçbir şey kendiliğinden silinmez. (Kaynak: Hüseyin "kolay incelenebilir, karşılaştırılabilir"; tasarım 7; K5;
k2 `spec_md_notu.md`.)

**Q14:** Arayüz kasmamalı: ölçüt ne?
**Answer:** Pencere iş parçacığının en kötü gecikmesi < 20 ms (sürüklerken de); tuşa basıştan insanın harekete
başlamasına < 100 ms; sim hızı arayüzlü/arayüzsüz iç içe A/B (aynı oturumda, `uptime` yükü kayda), Gazebo'nun işlemci
zamanıyla birlikte. (Kaynak: `panel.md` kabul ölçütleri; K6 u1 maddeleri; u1 §5; Ahmet "arayüz kasmamalı", bellek.)

**Q15:** Arayüz çökerse ne olur?
**Answer:** Hiçbir şey durmaz: sim, PX4, zincir, yön/konum kaynakları ve kayıt ayrı süreçtir (arayüz başlattıklarını da
kendinden ayırarak başlatır); yeniden açılınca durumu kendi belleğinden değil simin konularından ve süreçlerden okur;
her işin terminalde kısa bir karşılığı vardır. Kabul denemesi `kill -9`. (Kaynak: `panel.md` "Panel çökerse iş sürer",
23.11; tasarım 2.2 "arayüz yalnız önyüz".)

**Q16:** Kod nerede, hangi teknolojiyle?
**Answer:** Qt Quick 5.15.13, C++ + QML (kurulu, yeni paket yok; u1'in ölçümü). Yer **Karar bekliyor (H5)**: öneri Vision
`arayuz/`; Autopilot cevabında değişenler `karar.md` §3'te. (Kaynak: tasarım 8.7, 10.1; K6; u1; `karar.md` §4.)

### Existing Code to Reference

**Similar Features Identified:**
- Feature: u1 arayüz iskeleti - Path: `Follow/3_m06_Simulasyon/Bloklar_Arastirmasi/u1_arayuz_iskelet/` (`src/`: 13 C++
  sınıfı; `qml/`: 20 dosya; `betikler/`: derleme, ekran dışı senaryo, ölçüm; `araclar/sahte_kamera.cpp`)
- Feature: a4 taslakları - Path: `Bloklar_Arastirmasi/a4_arayuz/v11a/panel.html`, `v11b/panel.html` (görünüş)
- Feature: Vision zincirinin durum ve ayar yüzü - Path: `Deneme/vision_zinciri_spec/2026-11-24-m12-vision_zinciri/spec.md`
  G8; p1 `zincir.py` (durum JSON'unu gerçekte üreten prototip; u1 onun paketlerini okudu)
- Feature: kayıt komutları - Path: Autopilot `deney/m06-kayit` (`tez/sim/kayit.py`, `ozet.py`, `karsilastir.py`,
  `komutlar/sim_kayit`, `ozet`, `karsilastir`)
- Feature: sim üreticileri - Path: Autopilot `tez/sim/plugins/insan_hareket/` (`/model/insan/rota`, `bolum`, `cmd_yon`;
  b1'in dalında `boy`), `deney/m06-sim-kutu` (`kutu_paylas.py`, `/model/insan/kutu`)
- Components to potentially reuse: u1'in `KameraKaynagi`, `MavlinkKaynagi`, `DurumKaynagi`, `PortalDosyaSecici`, `Duzen`,
  `Olcum`, `Surucu`; QML panelleri
- Backend logic to reference: `panel.md` "Klavyeyle yönetme" (tuş kuralları), `pilot.py` (`DO_SET_MODE` gönderimi),
  `Px4Komutu` (`px4-commander`)

### Follow-up Questions

**Follow-up 1:** Arayüz rotaları ve bölümlerini nereden bilecek? u1 Autopilot'taki dosyaları okuyordu (Vision'da kural 7).
**Answer:** Claude'un önerisi: eklenti katalogu bir konuda duyursun (Ö3); yoksa ayarlardaki Autopilot klasöründen.
**Karar bekliyor (A2, Ahmet).**

**Follow-up 2:** Gölge kipinde "yön farkı ortancası 1°'yi aşarsa uyar" (K1) kimin hesabı?
**Answer:** Claude'un önerisi: zincirin (durumda `golge_fark_deg`, m12'ye Ö2); arayüz yalnız gösterir. Yoksa uyarı
gösterilmez, "gölge karşılaştırması yok" yazar.

**Follow-up 3:** Kayıt başlarken zincir zaten çalışıyorsa zincirin kayıtları denemeye nasıl girer?
**Answer:** Claude'un önerisi: zincirin ayar kanalına `kayit` isteği (m12'ye Ö1). Yoksa arayüz "zinciri yeniden başlat"
uyarısı verir.

**Follow-up 4:** Gerçek kipte arayüz Pi'deki zincire ayar gönderebilsin mi?
**Answer:** **Karar bekliyor (H19).** Öneri: yalnız disarm'lıyken; kilit iki taraflı. Model aktarımı H13'e kadar yok.

## Visual Assets

### Files Provided:
- `01-sim-varsayilan.jpg`: simde varsayılan açılış (u1, gerçek sim): canlı kamera, Sayılar, Üstten görünüm, Rota
  şeridi; kenar çubuğunda kapalı panellerin adları; üst şerit kip + Durum + ▶ ❚❚ ▸| + Kalkış + İniş + Kayıt + Paneller
  + Yardım.
- `02-durum-ayrinti.jpg`: Durum'un üstüne gelince açılan ayrıntı (Sim hız 0,92 turuncu, PX4, uçuş modu, hedef bilgisi,
  motorlar, kamera).
- `03-bloklar-algilayici.jpg`: Bloklar açık: solda numaralı zincir ve her bloğun canlı durumu, sağda Algılayıcı'nın
  ayarları (tür, model dosyası, Model yükle…, Son kullanılanlar, sürükle-bırak alanı, güven eşiği %25, sınıf, Tarifi
  kaydet, Uygula).
- `04-bloklar-yanlis-dosya.jpg`: yanlış dosya: alan kırmızı, neden yazılı, "önceki model çalışmayı sürdürüyor".
- `05-gercek-ucus.jpg`: gerçek uçuş kipi: sime özgü her şey gizli, "Modelin gördüğü" kutuları, sayılar "tahmin",
  Durum'da batarya ve telsiz, örnek kare etiketi.
- `06-gercek-bloklar-kilitli.jpg`: gerçek uçuşta motorlar çalışırken Bloklar kilitli (turuncu kenar).
- `07-butun-paneller-acik.jpg`: simde Bloklar, Olaylar (alt yuvada sekme), Hız ölçümü katmanı, yardımcı çizgiler açık.
- `08-paneller-menusu.jpg`: Paneller menüsü: onay kutuları, "yalnız sim" etiketleri, Ctrl+D, Gazebo penceresini aç,
  Varsayılan düzene dön.
- `09-kalkis-onayi.jpg`: Kalkış onayı: "pxh> satırında commander takeoff yazmakla aynıdır".

### Visual Insights:
- Yerleşim: solda kenar çubuğu, ortada kamera ve altında sekmeli alt yuva (Rota, Kayıtlar, Olaylar, Klavye), sağda
  Üstten görünüm + Sayılar; Bloklar kenar çubuğunun yanında açılır ve kamerayı daraltır.
- Kullanıcı akışı: Bloklar → bloğa tıkla → sağda ayarlar → Model yükle / kaydırıcı → durum aynı panelde canlı.
- Bileşenler: panel çerçevesi (başlık + ×), lamba, kaydırıcı, seçim kutusu, sürükle-bırak alanı, onay penceresi.
- Eksik (çizilmemiş): Mod düğmesi, Simi aç penceresi, Kayıtlar panelinin içi, Klavye paneli, süreç yuvaları bölümü,
  Ayarlar penceresi; 1366 × 768 düzeni.
- Fidelity level: high-fidelity (çalışan prototipten ekran dışı çekim); görünüş ve davranış bağlayıcı, metinler ve
  örnek sayılar değil (ör. "Kadrajda mı" yerine "Görünen kısım" gelecek).

## Requirements Summary

### Functional Requirements
- Tek uygulama, iki kip; gerçek kipte sime özgü her şey gizli; arayüz yalnız önyüz (süreçlerin sahibi değil, uzun komut
  göstermez, çökünce iş sürer, terminal eşdeğerleri Yardım'da).
- Sade üst şerit ve Durum lamba grubu.
- Paneller: varsayılan açık/kapalı tablosu, kenar çubuğu + menü + ×, düzen hatırlama (kip başına), Varsayılan düzene dön,
  alt yuva sekmeleri, Hız ölçümü katmanı, 1366 × 768.
- Kamera (sim: gz; seçenek H.264; gerçek: m24'ün kaynağı), "Modelin gördüğü" ve yardımcı çizgiler, görünürlük rozeti;
  Sayılar (4 + Düzenle ile 12); Üstten görünüm (gerçekte "tahmin").
- Sim denetimi: Simi aç (insan boyu, terminalde standart make) / kapat, yetim Gazebo koruması, ▶ ❚❚ ▸|, Gazebo
  penceresi, Kalkış / İniş / Mod, QGC'yi aç, Rota, Klavye.
- Bloklar: süreç yuvaları, zincir blokları ve durumları, ayar kanalı istekleri, Model yükle (portal, sürükle-bırak, son
  kullanılanlar), güven kaydırıcısı, `.py` blok seçimi, gölge ↔ etkin, gölge farkı uyarısı, hazır zincirler, Tarifi
  kaydet, zinciri başlat/durdur; gerçekte arm'lıyken kilit.
- Kayıt düğmesi (`sim_kayit`), Kayıtlar paneli (liste, özet, klasör, karşılaştır, rapor, yan yana video, PlotJuggler),
  20 GB uyarısı.
- Gerçek uçuş kipi: görüntü kaynağı ve durum adresi ayarı, batarya ve telsiz, tahmin etiketleri, kilit, uçuş komutu yok.
- Ölçüm: kasmama (pencere < 20 ms, tuş < 100 ms, sim hızı A/B, Gazebo işlemcisi), `kill -9` dayanıklılığı.
- Sürümler `VERSIONS.md`'de, kullanılmadan önce (kural 4).

### Reusability Opportunities
- u1 iskeletinin C++ sınıfları ve QML'i (kod içi adlar İngilizceye çevrilerek), senaryo sürücüsü, ekran dışı sınama,
  sahte kaynaklar, ölçüm betikleri.
- Zincirin durum/ayar yüzü (m12/m08): arayüz yeni mantık kurmaz, istek gönderir.
- k2'nin `sim_kayit`/`ozet`/`karsilastir`'ı, kt'nin `sim_kutu_paylas`'su, b1'in `INSAN_BOYU`'su, eklentinin konuları: arayüz
  çağırır ve okur.
- `pilot.py`'nin `DO_SET_MODE` gönderimi (Follow Target), `panel.md`'nin klavye kuralları.

### Scope Boundaries
**In Scope:**
- Yukarıdaki işlevler; birim ve ekran dışı senaryo testleri; simde uçtan uca doğrulama (m20'nin yol haritası
  doğrulaması) ve kasmama ölçümü; gerçek kipin kayıttan oynatılan veriyle sınanması.

**Out of Scope:**
- Görüntü aktarımının donanımı ve yöntemi, Pi'deki gönderici (m24); gerçek kipin bench ve uçuş doğrulaması (m24, m25).
- Algılama, seçim, yön ve gönderme mantığı (m08, m11, m12); deneme klasörü, özet ve karşılaştırma hesapları (m17/k2).
- Sim üreticileri: eklenti, rotalar, kalıplar, hız çarpanı, `sim_kutu_paylas`, boy (m06); PX4 kodu (m15, m16).
- Gerçek uçuşta uçuş komutu (H6), yer istasyonu kaydı (m24/m26), modelin Pi'ye aktarımı (H13).
- Tıklayarak hedef seçme ve kilidi elle bırakma (m11'de dış seçim isteği gerekir; sonraki sürüm).
- Yüzen pencereler, adlı düzenler, Sade/Tam anahtarı, simsiz kayıt oynatma, işaret bırakma.

### Technical Considerations
- Qt Quick 5.15.13 (C++17 + QML), QtDBus (portal), QtNetwork (UDP), QtTest; gz-transport13 / gz-msgs10; GStreamer 1.24.2;
  CMake 3.28.3 + Ninja 1.11.1, GCC 13.3.0. Yeni pip paketi yok; `VERSIONS.md`'ye eklenecek sistem paketleri
  `karar.md` §7'de.
- Kural 7: arayüz Autopilot'a (ya da Vision'a, yer Autopilot olursa) dosya yoluyla başvurmaz; yalnız süreç adı
  (`PATH`), kullanıcının seçtiği klasör ve mesaj. Kural 9: kayıt, video, model repoya girmez.
- Kod içi adlar İngilizce, ekrandaki her yazı Türkçe (Ahmet'in genel kuralı; `tez/sim` geleneği). C++ biçimi PX4'ün
  astyle kuralıyla aynı (sekme, 140 sütun).
- Sınamalar pencere açmadan (`QT_QPA_PLATFORM=offscreen`) ve donanımsız; sim gereken sınamalar yalıtılmış deneme simiyle.
- Ekip kuralları: branch → PR → CI → onay → squash; küçük ve sık commit; push yalnız Ahmet "push et" deyince.

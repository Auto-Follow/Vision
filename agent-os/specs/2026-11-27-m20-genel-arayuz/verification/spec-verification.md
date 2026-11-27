# Kendi denetimim (spec-verifier'ın gözüyle) — s2, 27.11.2026

Denetlenen: `karar.md` ve `2026-11-27-m20-genel-arayuz/` (`planning/initialization.md`, `planning/requirements.md`,
`planning/visuals/` 9 resim, `spec.md`, `tasks.md`, boş `implementation/`). Ölçüt: Autopilot'taki
`.claude/agents/agent-os/spec-verifier.md`'nin 7 denetimi (Check 1–7) + çatı `CLAUDE.md` (kural 4, 7, 9, 10, 11,
"Varsayımlar"), `agent-os/standards/`, `ortak_kurallar_2711.md`'deki komut kuralı, `s2_gorev.md`'deki dört özel denetim
(Hüseyin'in istekleri, K6, komşu taslaklar, Varsayımlar).

## Özet

- Genel durum: **Sorunlar bulundu, düzeltildi**; kalanlar bilerek bırakılan sapmalardır (aşağıda, gerekçeli).
- Hüseyin'in 22 isteğinin hepsi bir gereksinime ya da gerekçeli bir kapsam dışı maddeye bağlı (tablo 2).
- K6 ile çelişen yer yok; iki genişleme (mod düğmesinin yeri, Follow Target'ın yolu) gerekçesiyle `karar.md`'de.
- Komşu taslaklarla arayüz uyumlu; eksik üç yer öneri olarak yazıldı (Ö1, Ö2, Ö5) ve biri m11'de düzeltme ister.
- Komut kuralı: 18 "Kendin dene" satırı denetlendi, hepsi uyuyor (en uzunu 43 karakter).

## 1. Yapısal denetim (Check 1–2)

| Denetim | Sonuç |
|---|---|
| Klasör adı `YYYY-MM-DD-mNN-ad`: `2026-11-27-m20-genel-arayuz` | evet |
| `planning/initialization.md` (fikir + Hüseyin'in sözleri aynen) | var |
| `planning/requirements.md` (şablonun bütün başlıkları: Initial Description, Q&A, Existing Code, Follow-up, Visual Assets, Summary) | var |
| `planning/visuals/` | 9 JPG (u1'in ekran dışı çekimleri, 1920 × 1080, toplam 1,7 MB) |
| Görseller `requirements.md`'de dosya dosya anılıyor | evet |
| `implementation/` | var, boş |
| `spec.md`, `tasks.md` | var |
| Dal, PR, commit öneki (kural 11) | `ozellik/m20-genel-arayuz`, `[M20] …`, `2026-11-27-m20-genel-arayuz: Görev grubu N — …` |

**Requirements doğruluğu.** Bu taslakta canlı soru-cevap turu yapılmadı (görev öyle). Her "Answer" yazılı bir kaynağa
(toplantı notu, tasarım belgesi, `kararlar.md`, a4, u1, komşu taslaklar) dayanıyor ve kaynağı yanında; kaynağı
olmayanlar "Claude'un kararı" ya da "Karar bekliyor (H# / A#)" diye ayrı işaretli. Repoya taşınmadan önce Ahmet'in
özellikle şu "Claude'un kararı"na bakması gerekir: Q3 (Kalkış/İniş/Mod şeritte), Q10 (Follow Target'ın yolu), Q11
(terminal penceresi), Follow-up 1–3 (Ö3, Ö2, Ö1).

## 2. Hüseyin'in istekleri → gereksinim (s2 görevi, denetim 1)

Kaynak: `devir.md` bölüm 000, sözler aynen. "G" spec'in Specific Requirements numarası.

| # | İstek (aynen, kısaltılmış) | Nereye bağlı | Not |
|---|---|---|---|
| 1 | "Ulog, video kaydı vb. aklıma gelmeyen birçok kayıt dosyaları" | G8 Kayıt düğmesi → `sim_kayit` (k2) | Dosyaların kendisi m17/k2'nin; arayüz başlatır |
| 2 | "kolay incelenebilir ve başka kayıtlarla karşılaştırılabilir" | G8 Kayıtlar: Özet, Karşılaştır, Rapor, Yan yana video, PlotJuggler | |
| 3 | "bazı panelleri kapatıp açabilmek" | G3 | kenar çubuğu, menü, ×, hatırlama |
| 4 | "boşta olan kısımları kodla (Ortatepe: model, pikselden yön)" | kapsam dışı: m08/m11/m12 (s1) | arayüz yalnız önyüz (K1); doğru yer orası |
| 5 | "Kurt'un kontrol kodunu sim_konum_paylas yerine kullanılabilir yap" | G5 Mod (AUTO FOLLOW), G6 yön kaynağı yuvası | modun simde çalışması 2. adımda bitti |
| 6 | "her kısım bir blok … arayüzde bile bu şekilde kullanabilirsin" | G6 (üç katman: yuvalar, zincir, takipçi) | |
| 7 | "blokları alternatifleriyle değiştirebilmek" | G6, G7 | takas türü her ayarın yanında |
| 8 | "sim-yön bloğunu çıkarıp Ortatepe'nin kod dosyasını atıp simülasyonu kullanmaya devam" | G6 (yön kaynağı, `.py` blok, gölge → etkin) | |
| 9 | "sim yönü çıkartıp Yusuf'un model ve kod dosyasını atmak" | G6 + G7 | |
| 10 | "Modeli çıkartıp başka bir model dosyasını plug in" | G7 | |
| 11 | "Kurt'un takip kodunu yerleştirmek ve QGC üzerinden auto_follow'a basıp takip" | G5 (Mod ▾ AUTO FOLLOW; QGC'den de) ; "Simi aç"ta Kurt'un worktree'si seçilir | Kurt'un kodunu PX4'e derlemek arayüzün işi değil (H1, dürüst sınır tasarım 3.5) |
| 12 | "model yükle diye bir seçenek" | G7 | |
| 13 | "confidence yüzdesini değiştirebilmek" | G7 | canlı, 0,05–0,95 |
| 14 | "kolay ve basit … ubuntudaki dosya gezgini üzerinden bir dosyaya tıklayıp seçmek" | G7 (portal), G1 (uzun komut yok) | |
| 15 | "genel arayüz … gerçek uçuşta … simülasyon için" | G1, G9 | gerçek kip oynatmayla sınanır (H20) |
| 16 | "biraz karmaşık … gerekli olmayan paneller default kapalı" | G2 (sade şerit), G3 (varsayılanlar) | |
| 17 | "v4 gibi biraz daha basit görünüm" | G2, G3; görseller (v11a + v2 renkleri) | K6 |
| 18 | "her şeyi arayüz üzerinden … çok basit … herkese uygun" | G1 (Yardım, Ayarlar, Türkçe), G5–G8 | bilinçli istisnalar: gerçek uçuşta uçuş komutu (H6), PX4 kodu derlemek, modeli Pi'ye aktarmak (H13) |
| 19 | "kapsamlı düşün … alternatifiyle değiştirmek çok kolay olsun … araştırma" | `karar.md` §4 (15 seçenek), §5a (6 seçenek) | |
| 20 | "commander takeoff varken neden sim-kalk" | G5: Kalkış = `px4-commander takeoff`, onay "pxh>'te `commander takeoff` ile aynı"; pxh> terminalde durur | yeni kısa komut icat edilmez |
| 21 | "Kurt'un make komutu varken neden sim-ac" | G5: "Simi aç" standart `make px4_sitl …`'yi terminal penceresinde çalıştırır | |
| 22 | "gazebodaki insanın boyunu değiştirebilmek … insanı değiştirmek" | G5 ("Simi aç"ta boy) | başka insan modeli elendi (tasarım 9.3) |

Bağlanmamış istek yok.

## 3. İçerik denetimi (Check 3–7)

### Check 3: Görseller
- Her görsel `spec.md` "Visual Design"da ve en az bir görevin kabul kriterinde anılıyor: 01 (GG1, GG3), 02 (GG2), 03–04
  (GG5), 05–06 (GG5, GG7), 07 (GG3), 08 (GG1), 09 (GG4).
- Görsellerdeki eski öğeler (Kadrajda mı, Uygula, örnek kare gerçek kipte) spec'te "değişecek" diye yazılı.

### Check 4: Gereksinimlerin kapsanması
Requirements'ın "Functional Requirements"ındaki 10 madde spec'te G1–G10 olarak var; kapsam dışı listesi aynı.
Eklenen ama requirements'ta olmayan özellik yok. Requirements'ta olup spec'te kaybolan yok.

### Check 5: Spec
- Goal toplantı isteğine doğrudan cevap; 3 kullanıcı hikâyesi (Hüseyin, Ortatepe, Ahmet).
- Her gereksinim en çok 8 madde (G5 tam 8); en çok 10 gereksinim; Existing Code 5; Out of Scope 10.
- **Şablon sapması (bilerek):** spec-writer şablonu "başka bölüm ekleme" der; çatı `CLAUDE.md` "Varsayımlar"ı zorunlu
  kılıyor, s1 de aynısını yaptı. Eklenenler: Varsayımlar, Bağımlılıklar, Ölçütler, Açık kararlar, Kendin dene kuralları.

### Check 6: Görev listesi

**İzlenebilirlik (gereksinim ↔ görev):**

| Spec | Görevler |
|---|---|
| G1 tek uygulama, önyüz, Yardım, Ayarlar | 1.3–1.7, 2.5, 8.5 |
| G2 üst şerit, Durum | 1.5, 2.6 |
| G3 paneller, düzen, Olaylar, 1366 × 768 | 1.1, 1.5, 2.7, 8.1 |
| G4 kamera, Sayılar, Üstten | 3.2–3.6 |
| G5 sim denetimi | 4.2–4.7 |
| G6 Bloklar: yuvalar, zincir, gölge ↔ etkin | 5.2, 5.3, 5.6, 5.7 |
| G7 Model yükle, güven | 5.4, 5.5 |
| G8 Kayıt, Kayıtlar | 6.2–6.5 |
| G9 gerçek kip | 7.2–7.4 |
| G10 kasmama, sağlamlık, sürümler, sınama | 1.2, 1.7, 2.2, 8.2–8.5 |

Her görev bir gereksinime dayanıyor; gereksinimi olmayan görev yok.

- **Test sınırı:** her grubun x.1'i 2–8 test (GG1 5, GG2 5, GG3 5, GG4 5, GG5 6, GG6 4, GG7 5); GG8 en çok 10 ek. Toplam
  ~35 + 10.
- **Bilerek sapma:** şablon "grup sonunda yalnız yeni testler" der; burada önce yalnız onlar, sonra bütün takım
  koşulur, çünkü Vision'ın `CLAUDE.md`'si her commit'ten önce `pytest -q` istiyor (s1 de böyle).
- **Görev sayısı:** grup başına 5–8 (şablonun 3–10 aralığında); toplam 58.
- **Yeniden kullanım** işaretleri ("reuse: …") 20 yerde.

### Check 7: Yeniden kullanım ve aşırı mühendislik
- u1'in 13 sınıfı ve 20 QML dosyası taşınır, yeniden yazılmaz; zincirin, kaydın, simin işleri çağrılır, arayüzde
  yeniden kurulmaz (algılama, özet, karşılaştırma, boy, gerçek kutu).
- Yeni kod gerekçeli: süreç bulucu (çökme sonrası durumu bulmak), süreç yuvaları, sim bağlantısı (Follow Target), yetim
  Gazebo koruması, Kayıtlar ve Klavye panellerinin içi.
- Aşırılık adayı olarak bakıldı, tutuldu: gerçek kipin oynatmalı sınaması (gerçek kip başka türlü hiç sınanamaz);
  sınıf seçimi penceresi (m08 açıkça m20'ye bırakıyor; Ö5 gelmezse çıkarılabilir).
- Alınmayanlar (fazlalık): yüzen pencereler, adlı düzenler, Sade/Tam, serbest yerleşim kipi, işaretler.

## 4. K6 ile karşılaştırma (s2 görevi, denetim 2)

| K6 maddesi | Taslakta | Durum |
|---|---|---|
| Tek uygulama, iki kip, gerçekte gizlenir | G1, G9 | aynı |
| v11a + v11b ikilisi, v2 renkleri, ▶ ❚❚ ▸\|, "bloğu seç sağda ayarları", "Varsayılan düzene dön" | G2, G3, G6 | aynı |
| Üst şerit: kip, ▶ ❚❚ ▸\|, Kayıt, Paneller, Yardım + Durum | G2 + simde Kalkış · İniş · Mod | **genişleme**: K6'nın kendi "uçuş komutları simde panelde" maddesi yer söylemiyordu; `karar.md` §10.1 |
| Gazebo'yu aç → Paneller menüsü | G5 | aynı |
| Varsayılan açık 4 / kapalı 5 panel; Hız ölçümü katman (u1 eki) | G3 | aynı |
| Qt Quick 5.15.13, portal, GStreamer; PX4 bilgisi QGC yönlendirmesi | G1, G4, G7, Varsayımlar | aynı (H17 açık soru olarak) |
| Uçuş komutları simde `px4-commander` ile, "port gerekmez"; gerçekte yok | G5: Kalkış, İniş, AUTO FOLLOW, Hold `px4-commander`; **Follow Target ayrı sim bağlantısı** | **genişleme**: PX4 v1.17'nin commander'ı Follow Target'ı seçemiyor (`Commander.cpp:370-419`); `karar.md` §5a; K6'nın cümlesi ana oturumca güncellenmeli |
| Simi aç/kapat + Gazebo koruması arayüzde | G5 | ayrıntılandı (terminal penceresi, 5 sn kuralı) |
| Uzun komut yok; tarif; `vision_zinciri <tarif>` | G1, G6 | aynı |
| u1 ekleri: video gz varsayılan, H.264 seçenek; Bloklar kenar çubuğu yanında; alt yuva sekme; kalkış onayı pxh>; sim hızı ölçütü Gazebo işlemcisiyle; eksikler listesi | G3, G4, G5, G10, Ölçütler | hepsi var; GstCameraSystem notu Varsayımlar'da |

K1 (takas onayı, arm'lıyken takas yok, gölge > 1° uyarısı, sim hızını göstermek), K2 (uzantı kuralları, simde COCO),
K5 (20 GB uyarısı, kayıt başlarken logger yeniden başlatma `sim_kayit`'te), K7 (arayüz simi açarken `INSAN_BOYU`'yu
verir, boy bilgi olarak) da karşılandı. **Çelişki yok.**

## 5. Komşu taslaklarla arayüz uyumu (s2 görevi, denetim 3)

| Komşu | Denetlenen | Sonuç |
|---|---|---|
| m12 (s1) | Durum alanları, 5610/5611, istek adları, cevap biçimi, 15 sn "zincir yok", `--kayit`, git'teki tarifler gölgede, 14540'ta tek gönderici, etkin geçişinde 0,6 sn susma ve Hold beklentisi | uyumlu |
| m12 | Kayıt sürerken çalışan zincirin klasörü değiştirmesi | **eksik** → Ö1 (`kayit` isteği) |
| m12 | K1'in gölge > 1° uyarısını kimin hesapladığı | **eksik** → Ö2 (`golge_fark_deg`) |
| m08 (s1) | `model` isteği, güven aralığı ve varsayılanı, profil uzantı kuralları | uyumlu |
| m08 | "Sınıf listesinden seçtirme penceresi (m20)" ama istekte `sinif` alanı yok | **eksik** → Ö5 |
| m11 (s1) | Kapsam dışında "Arayüzden tıklayarak hedef seçme ve kilidi elle bırakma (m20)" | **uyumsuz beklenti**: bu spec onu sonraki sürüme bırakıyor (zincirde dış seçim isteği gerekir). m11'in satırı "m20'nin sonraki sürümü; m11'de dış seçim isteği gerekir" diye düzeltilmeli (ana oturum) |
| k2 (kayıt) | `sim_kayit [ad]` (SIGINT ile durur, özeti kendisi yazar), `ozet`, `karsilastir` (2–3 deneme), klasör ve `aktif` bağı, karşılaştırma çıktı adları, 20 GB | uyumlu (komut adları `deney/m06-kayit` dalındaki `tez/sim/komutlar/`'dan doğrulandı: `ozet` ve `karsilastir`'ın başında `sim-` yok; görev metnindeki `sim-ozet`/`sim-karsilastir` adları yanlıştı) |
| b1 (insan boyu) | `INSAN_BOYU` biçimi (nokta, 1,50–2,00), `/model/insan/boy` (`Double`, saniyede bir) | uyumlu |
| kt (`sim_kutu_paylas`) | `/model/insan/kutu` (`Float_V`, `[u_min, v_min, u_max, v_max, gorunen]`, boş = kutu yok, damga = kare) | uyumlu |
| m06 asıl dal | eklenti konuları, `/world/duz_alan/*`, kamera konusu, `kur.sh` bağları | uyumlu; rota kataloğu yok → Ö3 |

## 6. Komut kuralı (s2 görevi, denetim 4)

- `tasks.md`'deki 18 komut satırı (kod bloklarının içi) tek tek ölçüldü: hepsi tek iş, `&&` `;` `|` yok, kabuk değişkeni
  yok, `/home/ahmet` yok (`~`), en uzunu 43 karakter; klasör gerektiğinde ayrı `cd` satırı.
- Standart komutlar kullanıldı (`make px4_sitl gz_x500_kamera_35_duz_alan`, `sim_rota takip_testi`, `commander …` onay
  metinlerinde); yeni kısayol yalnız arayüzün kendisi (`af_arayuz`) ve tek bir sınama betiği (`gercek_oynat.sh`).
- Kalkışlı her "Kendin dene"nin başında "QGC'yi ana oturum açar"; derleme ve `kur.sh` Claude'un.
- `karar.md`'deki `mavlink start …` satırı Ahmet'in yazacağı bir komut değil, `.post` dosyasının içeriği.

## 7. "Varsayımlar" (s2 görevi, denetim 5)

Ortak spec'e (m03, m04, m05) ve m24'e ait her konu spec'te "Varsayımlar" başlığında, kesinleşmiş gibi değil: PX4 bilgisinin
yolu ve mesajları, mod numaraları, sim bağlantısının portları, zincirin durum ve ayar JSON'u (H15), sim konuları, gerçek
uçuşta görüntü ve durumun yolu (H13, m24, m05), eksen ve birimler, "tahmin" geometrisi, kayıt klasörü (m17), 14540'ta tek
gönderici. `tasks.md` bunların kodda "assumption (update when m05/m24 is written)" diye işaretlenmesini istiyor.
Arayüz Pi ↔ Pixhawk arasına girmez (AF_LOS'u okumaz, göndermez); o yüzden ICD'nin mesaj alanları burada yok.

## 8. Bulunan ve düzeltilenler

| # | Bulgu | Düzeltme |
|---|---|---|
| 1 | Follow Target'ı `commander mode auto:follow_target` ile seçmek yazılmıştı; PX4 v1.17'de böyle bir argüman yok | Kaynak okundu; koordinatörün notuyla 6 seçenek tartıldı (`karar.md` §5a); karar (a) + yedek (c) |
| 2 | (b) "onboard porttan gönder" yolunun riski belirsizdi | Kaynakla doğrulandı: PX4 UDP karşı adresini ilk gönderene bir kez bağlıyor (`mavlink_receiver.cpp:3203-3216`); (b), (d), (e) alınmadı |
| 3 | `tasks.md` Genel Bakış'ta 63 alt görev yazıyordu | Sayıldı: 58 |
| 4 | Simde varsayılan modelin (K2: COCO ONNX) karşılığı yoktu | G6'ya "simde önerilen ilk seçim `coco_onnx`" |
| 5 | Follow Target onayında pxh> karşılığı yok (öbür onaylar pxh>'i anıyor) | Onay "QGC'nin mod listesinden Follow Target seçmekle aynıdır" der |
| 6 | Rozetin "tamamı" eşiği uygulanamaz (kayan nokta) | ≥ 0,99; KISMEN ≥ 0,5 `sim_yon_paylas` kuralıyla aynı |
| 7 | K6'nın GstCameraSystem (4:4:4) notu taslakta yoktu | Varsayımlar'a eklendi; bu spec'te yapılmaz |
| 8 | m08'in sınıf seçimi için istekte alan yok | Ö5 (`karar.md` §6) ve G7 |
| 9 | Gerçek kipte örnek kare (u1) yanıltıcı olabilirdi | Kaynak yokken "Görüntü gelmiyor"; örnek kare yalnız ekran dışı sınamada; 7.1'de testi var |
| 10 | Gerçek kipte arayüzün drona bir şey gönderebileceği bir kapı kalabilirdi (sim bağlantısı, ayar kanalı) | 7.1'e "gerçek kipte hiç UDP paketi gitmez" testi; sim bağlantısı yalnız sim kipinde |
| 11 | `karar.md` §1 süre (8) ile §9 (8,5) farklıydı; m06'ya önerilen eklerden biri eksik anılmıştı | İkisi de düzeltildi |
| 12 | Yazım: "Hız ölçümü bir paneldir değil" | "bir panel değil" |

## 9. Bilerek bırakılanlar (ana oturumun ya da Hüseyin'in kararı)

- **H5:** taslak Vision'a göre yazıldı; Autopilot cevabında değişenler `karar.md` §3'te tablo hâlinde.
- **m20'nin eforu ve "(simülasyon)" başlığı:** H20.
- **`.post` dosyasının `make` hedef listesine yan etkisi:** CMake deseninden çıkarıldı, denenmedi (sim açılmadı);
  GG4'te ilk koşuda bakılır.
- **QGC yönlendirmesi ve portal dosya penceresi gözle denenmedi** (pencere gerekir): GG2 ve GG5'in "Kendin dene"si.
- **QGC ayarını Ahmet'in açması:** GG2'de bir kez QGC'de tıklama adımı var. İstenirse Claude, Ahmet'in onayıyla QGC
  kapalıyken ayar dosyasına yazabilir; anahtar adları (`forwardMavlink`, `forwardMavlinkHostName`) QGC v5.1 kaynağında
  var ama dosyadaki bölüm adı denenmedi.
- **Kod içi adlar İngilizce** (u1 Türkçeydi): Ahmet'in genel kuralı ve `tez/sim` geleneği. Vision'daki m10 Türkçe ad
  kullanıyor; tutarlılık istenirse Hüseyin'e sorulabilir.

## 10. Ana oturuma notlar

1. `kararlar.md` K6'nın "uçuş komutları … `px4-commander` ile; port gerekmez" cümlesine Follow Target istisnası
   (`karar.md` §5a) eklenmeli; tasarım belgesi 8.6 da.
2. s1'in taslaklarına: Ö1, Ö2 (m12), Ö5 (m08); m11'in kapsam dışındaki "(m20)" notu "m20'nin sonraki sürümü".
3. m06'ya (Ahmet): A2 (rota kataloğu, Ö3) ve A4 (`.post` sim bağlantısı, Ö4); kt'nin ya da b1'in dalına eklenebilir.
4. Hüseyin'e yeni sorular H17–H20 (`mesaj_taslaklari.md`'ye); Ahmet'e A3.
5. Taşıma: H5'ten sonra klasör olduğu gibi ilgili reponun `agent-os/specs/`'ine; `karar.md` `planning/`'e kopyalanır;
   Autopilot cevabında klasör, dal ve öneklerdeki m20 → m06.

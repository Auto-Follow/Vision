# Spec Requirements: m00 — Pi deploy aracı ve Hailo ile insan tespiti

## Initial Description

Kaynak: `planning/raw-idea.md` (yol haritası maddesi m00, kullanıcı onayıyla; branch `ozellik/m00-pi-deploy`, main'den).

İlk fikir: Vision kodunun laptoptan Raspberry Pi 5'e deploy edilmesi ve m10 (piksel → body frame) kodunun Pi'de çalıştırılıp doğrulanması.

**Kapsam değişikliği (2026-12-05).** Kullanıcının sözleri (birebir):

> "bu özellik şu an için sadece model tespiti yapan bir deploy kodu olarak dursun sonrasında m10 main'e merge edilince oradan devam edebiliriz"

> "burada kastım şuydu yolov8'in nano veya small modellerinin birinde .hef uzantılı yani hailonun çalıştırabileceği bir modeli internetten bul daha sonrasında (resmi reposunda vardır muhtemelen), Pi'de sadece insan tespiti yapan bir deploy kodu yazalım"

Güncel kapsam:
1. Laptoptan çalışan bir deploy aracı.
2. Pi'de Camera Module 3'ten kare alıp Hailo-8 üzerinde YOLOv8 ile **yalnızca insan** (COCO sınıf 0 `person`) tespit eden program. Program sonradan ekranda kutulu önizleme, ham kamera kaydı ve açılışta otomatik başlama da kazandı (aşağıdaki cevaplar).

m10 dönüşümü ve süre ölçümü bu spec'ten çıktı. m10 ayrı PR (#8) ile main'e merge edildikten sonra ayrı bir işte ele alınacak.

## Requirements Discussion

### First Round Questions

İlk tur, eski kapsam (deploy + m10 doğrulaması) için soruldu. Cevaplar birebir verilmiştir; kapsam değişikliğinden sonra geçerli kalıp kalmadığı her cevabın altında not edilmiştir.

**Q1:** Kodu Pi'ye taşıma yöntemi: laptoptan SSH üzerinden `git push` mu, Pi'nin GitHub'dan `git fetch` yapması mı?
**Answer:** "Pi'nin Github'dan git fetch yapması"
Geçerli. Laptop aracı SSH ile Pi'de komut çalıştırır, push yok. Pi, repo public olduğu için kodu GitHub'dan HTTPS ile `git clone`/`git fetch` yapar. Sonuç: deploy Pi'de internet ister; sahada internet yoksa deploy çalışmaz ve bu kabul edildi. İlk kurulum Pi'de GitHub'dan `git clone` ile yapılır.

**Q2:** İlk kurulum ve Pi'deki klasör yolu: README'deki `~/Desktop/Projects/Auto-Follow/Vision` mu, `~/Vision` mu?
**Answer:** "Önerdiğin şekilde kalsın"
Geçerli. Pi yolu `~/Desktop/Projects/Auto-Follow/Vision`. Not: Q1 cevabı nedeniyle ilk kurulum `git init` + push değil, GitHub'dan `git clone`.

**Q3:** Hangi commit'ler deploy edilebilir? Önerilen kurallar: laptopta commit'lenmemiş değişiklik varsa dur; commit origin'de yoksa dur (`--yerel` ile izin); Pi'de elle yapılmış değişiklik varsa dur.
**Answer:** "Önerdiğin şekilde kalsın"
Geçerli. Q1 cevabı nedeniyle Pi kodu yalnızca GitHub'dan alabilir. Bu yüzden commit'in origin'de olması zorunlu, `--yerel` seçeneği kaldırıldı (koordinatör yorumu). Diğer iki kural kalır.

**Q4:** Pi'de venv ve paket kurulumu: requirements hash'i değişmediyse `pip install` atlanır, her deploy'da `pip install -e . --no-deps`, picamera2 + numpy 2.4.6 import kontrolü yapılır, çevrimdışı wheel yok. Yoksa laptopta aarch64 wheel indirip taşımak bu spec'e mi girsin?
**Answer:** "yok girmesin bu işlem pi'de halledilsin"
Geçerli. Çevrimdışı wheel yok; pip kurulumu Pi'de internetle yapılır. Hash ile atlama, `-e . --no-deps` ve import kontrolü önerildiği gibi.

**Q5:** Deploy sonrası Pi'de pytest çalışsın. Pytest ayrı bir Pi test requirements dosyasından (pi.txt + `pytest==9.1.1`) kurulsun. Testler başarısız olursa geri alma olmasın. `--testsiz` bayrağı olsun mu?
**Answer:** "Hayır testler atlanmasın"
Geçerli. `--testsiz` yok; testler her deploy'da çalışır. Ayrı Pi test requirements dosyası ve FAIL'de geri almama önerisi kabul edildi.

**Q6:** Deploy log'u Pi'de `~/auto-follow-kayitlar/deploy.log` olsun, laptop terminaline özet basılsın. Laptopta da kopya tutulsun mu?
**Answer:** "Gerek yok"
Geçerli. Log yalnızca Pi'de tutulur.

**Q7:** Deploy sadece kodla ilgilensin, `kamera-kayit` dahil hiçbir servise dokunmasın. Yoksa kamerayı boşaltma seçeneği de sunsun mu?
**Answer:** "hayır"
Deploy aracı için geçerli: deploy aracı servislere dokunmaz, kamerayı boşaltma seçeneği yoktur. Servis kurulumu ve değişimi sonradan kapsama girdi (aşağıda "Follow-up 4"), ama bu iş deploy aracının değil, ayrı bir kurulum adımının işidir.

**Q8:** Host ve kullanıcı ayarı: varsayılan `dronepi.local`, `--host` ile değiştirilebilir, script'te `yusuf` sabit yazılmaz. Tek Pi ve tek kullanıcı varsayımı yeterli mi?
**Answer:** "Tek kullanıcı yeterli"
Geçerli. Tek Pi, tek kullanıcı; varsayılan host `dronepi.local`, `--host` ile değiştirilebilir.

**Q9:** m10 doğrulaması (Pi'de testler ve çağrı başına süre ölçümü) bu spec'te mi olsun, m10'un kendi notlarında mı?
**Answer:** "süre ölçümü de girsin"
**Kapsam değişikliğiyle geçersiz.** m10 ve süre ölçümü bu spec'ten çıktı.

**Q10:** Deploy script'i hangi dilde olsun: Python (sadece standart kütüphane, `pi/deploy/`, pytest ile test) mi, bash mı?
**Answer:** "Python"
Geçerli. Deploy aracı Python ile, yalnızca standart kütüphane kullanılarak, `pi/deploy/` altında yazılır ve pytest ile test edilir.

**Q11:** `pi.txt` ve README'deki imaj tarihi uyumsuzluğu (2026-09-15 / 2026-12-05) bu spec'te yalnızca not mu edilsin, yoksa bu PR'da güncellensin mi?
**Answer:** "Evet"
**Kapsam değişikliğiyle geçersiz.** Bu güncelleme m02 PR'larında yapıldı (Vision #10, Autopilot #17, çatı #12).

**Q12:** Kapsam dışı önerisi: çevrimdışı wheel, Pi'de otomatik başlayan Vision servisi, `tez-*` tag'inin otomatik açılması, GitHub Actions ile deploy, Hailo yazılımı, birden çok Pi'ye deploy.
**Answer:** (Cevap verilmedi; kullanıcı itiraz etmedi.)
Sonradan iki değişiklik oldu:
- Hailo kapsam dışı değil: çıkarım için kullanılır. Ancak Hailo kurulumu m02'de yapıldı, bu spec Hailo kurmaz.
- Pi'de otomatik başlayan servis artık **kapsamda** (Follow-up 4).

### Existing Code to Reference

**Similar Features Identified:**
- **Kamera kayıt servisi:** `pi/kamera-kayit/` (branch `ozellik/m00-pi-ucus-hazirligi`, PR #9, henüz main'de değil).
  - `kamera_kayit.sh`: kayıt biçimi, oturum klasörü, parça, disk ve sıcaklık izleme. Yeni kaydın uyacağı biçim buradan alınır.
  - `kamera-kayit.service`: system servisi; `User=yusuf`, `Restart=on-failure`, `KillSignal=SIGINT`, `WantedBy=multi-user.target`.
  - `kur.sh`: Pi'de `sudo` ile kurulum deseni.
  - `README.md`: kayıt ayarları ve kapasite.
  - Okumak için: `git show origin/ozellik/m00-pi-ucus-hazirligi:pi/kamera-kayit/<dosya>`
- **Hailo kurulum notları:** branch `ozellik/m02-hailo-kurulum` → `agent-os/specs/2026-12-05-m02-hailo-kurulum/kurulum-notlari.md` (main'de değil). İçeriği: kurulu sürümler, Pi'de venv + `hailo_platform` + `picamera2` uyum testi, benchmark, karşılaşılan sorunlar.
- **Pi'de çalıştığı kanıtlanmış çıkarım örneği** (m02 sırasında Pi'de denendi, repoda yok):
  ```python
  picam2 = Picamera2()
  picam2.configure(picam2.create_video_configuration(main={"size": (640, 640), "format": "RGB888"}))
  hef = HEF(hef_yolu)
  vd = VDevice()
  ng = vd.configure(hef, ConfigureParams.create_from_hef(hef, interface=HailoStreamInterface.PCIe))[0]
  iv = InputVStreamParams.make(ng, format_type=FormatType.UINT8)
  ov = OutputVStreamParams.make(ng, format_type=FormatType.FLOAT32)
  with InferVStreams(ng, iv, ov) as pipe, ng.activate(ng.create_params()):
      out = pipe.infer({input_name: frame[None]})
  # list(out.values())[0][0] -> 80 elemanlı liste (sınıf başına);
  # her eleman (N, 5): [y_min, x_min, y_max, x_max, skor], normalize
  ```
- **Ortam testi deseni:** `tests/test_ortam.py`. Sabit sürüm kontrolleri için örnek.
- **Kurulum adımları:** `README.md`, "Raspberry Pi 5" bölümü. Pi yolu ve venv kurulumu burada.

### Follow-up Questions

**Follow-up 1** (eski kapsam): Soru 11'e verilen "Evet" hangi seçeneğe? Ayrıca m10 kodu bu branch'te yokken süre ölçümü nasıl yapılsın? (A) m10 merge edilince branch güncellenip ölçüm eklensin, ya da (B) ölçüm aracı şimdi yazılıp SSH ile gönderilsin.
**Answer:** Kullanıcı kapsamı değiştirdi: "bu özellik şu an için sadece model tespiti yapan bir deploy kodu olarak dursun sonrasında m10 main'e merge edilince oradan devam edebiliriz". Koordinatörün önerisi kabul edildi: deploy branch'i main'den bağımsız kalır, m10 ayrı PR (#8) ile merge edilir. İmaj tarihi m02'de çözüldü.

**Follow-up 2** (yeni kapsam, 9 soru):

1. Model yolov8s olsun (Hailo Model Zoo v2.18.0, Hailo-8). yolov8n argümanla seçilebilir olsun. Seçim geçici/deneme olarak yazılsın. apt'nin `/usr/share/hailo-models/yolov8s_h8.hef` dosyası kullanılmasın.
   **Answer:** "evet yolov8s gayet iyi"
2. Deploy aracı model indirmesin. Tespit programı HEF yolunu ayardan okusun, sha256'yı doğrulasın; dosya yoksa ya da tutmuyorsa indirme adresini gösteren bir hata mesajıyla dursun.
   **Answer:** "evet"
3. Kamera 16:9 kare versin (30 FPS, tam görüş açısı). Kare 640x640'a letterbox ile getirilsin. Kutular tam kare piksel koordinatına geri çevrilsin.
   **Answer:** "evet"
4. Çıktı: repo dışında `~/auto-follow-kayitlar/tespit/` altında, her çalıştırma için bir JSON Lines dosyası (kare no, zaman damgası, aşama süreleri, insan kutuları piksel + skor). Terminalde saniyede bir özet. Kutulu kare/video kaydı yok.
   **Answer:** "evet sadece bboxları çizilmiş insanları çizsin aşağıya cx,cy ve conf score'larını versin (ekrana bassa daha iyi olur hatta sağ üste felan)"
5. Skor eşiği 0.4; kare başına bütün insanlar yazılsın; ayarlar YAML'de dursun, CLI argümanıyla değiştirilebilsin.
   **Answer:** Birinci turda cevap verilmedi. Follow-up 4'te "diğerleri önerilen gibi kalsın" dendi, yani önerildiği gibi.
6. Çalışma şekli: elle başlatılan komut, servis yok. Eşzamanlı çıkarım. Kamera meşgulse açık hata ve sıfır olmayan çıkış kodu. Deploy aracı tespiti başlatmaz.
   **Answer:** (Kullanıcı "5" diye numaralandırdı) "servis kısmını ben halledeceğim bu kod rpi açıldığında otomatik başlayacak". Ayrıntı Follow-up 4'te.
7. Kod yerleşimi: saf kısım `src/vision/` altında, CI'da test edilir. Kamera ve Hailo'ya erişen ince katman ayrı modülde, kütüphaneler içeride import edilir. Pi'de Hailo duman testi olur (cihaz aç, HEF yükle, boş kareyle çıkarım); `hailo_platform` yoksa atlanır, kamera kullanmaz.
   **Answer:** "Evet"
8. Kabul testi:
   - deploy edilir, testler geçer
   - `kamera-kayit` durdurulup program ~60 sn çalıştırılır
   - kadrajdaki kişinin tespit edildiği görülür
   - FPS, aşama gecikmeleri (medyan/p95), sıcaklık ve `throttled` kaydedilir
   - `dmesg` WARN izlenir
   - sonuçlar `implementation/` notlarına yazılır
   - bu bir mAP ölçümü değildir

   **Answer:** "evet"
9. Ek kapsam dışı listesi: m10, hedef seçimi (madde 11), MAVLink, görüntü aktarımı ve kutulu kayıt, kendi model eğitimi/dönüşümü, asenkron pipeline, laptopta Hailo'suz tespit.
   **Answer:** Birinci turda cevap verilmedi. Follow-up 4'te "diğerleri önerilen gibi kalsın" dendi. Ham kayıt artık kapsamda (Follow-up 4); kutulu kayıt ve görüntü aktarımı kapsam dışı kalır.

**Follow-up 3** (koordinatör sordu):
- **A)** Görüntü Pi'nin HDMI ekranında, picamera2 önizleme penceresinde, üzerine bilgi çizilerek (overlay) gösterilsin:
  - sadece insan kutuları
  - her kutunun altında `cx, cy, conf`
  - sağ üstte bütün kişilerin listesi ve FPS
  - çizim OpenCV ile yapılır, pencereyi picamera2 açar
  - kutulu görüntü dosyaya kaydedilmez, JSONL tutulur
  - ekran yoksa program pencere olmadan çalışır
- **B)** Açılışta kamerayı kim alsın? (a) `kamera-kayit` kapatılsın, (b) tespit programı aynı zamanda kayıt yapsın, (c) ikisi ayrı kalsın.
- **C)** Soru 5 ve 9 önerildiği gibi mi kalsın?

**Follow-up 4** (Follow-up 3'ün cevabı, birebir):
"tamam şu anda rpinin çalışma modunu tekrardan ekranlı şekilde açılacak şekilde değiştirelim ayrıca servisler vardı servisi de bu kod ile (yazacağımız) açılacak şekilde güncellemeyi unutmayalım. Başlangıçta bu açılacak şekilde değiştir ek olarak bu kısım da kayıt yapacak zaten aynı şekilde bunları unutma kayıt olacak, diğerleri önerilen gibi kalsın."

Koordinatörün yorumu (yorum/varsayım olarak işaretli):
- **A kabul edildi.** Pi ekranlı (masaüstü oturumu açılan) modda açılır, program ekranda önizleme ve overlay gösterir.
  - Durum: Pi zaten `graphical.target`, lightdm autologin `yusuf`, `rpd-labwc` (Wayland) ile açılıyor; koordinatör bunu doğruladı.
  - Gereksinim: açılış modu ekranlı kalır, değilse ekranlı moda alınır.
- **B = (b).** Tespit programı aynı zamanda kayıt yapar. "Aynı şekilde" = mevcut `kamera-kayit` ile aynı biçim (yorum).
- **Kaydın ham olması varsayımdır.** Kayıt kutusuz, ham kamera görüntüsüdür (**VARSAYIM**, kullanıcı teyit etmedi). Kutulu kayıt yoktur.
- **Servis (yorum).** Bu spec, açılışta tespit + kayıt programını başlatan servisi içerir ve mevcut `kamera-kayit` servisinin yerini alır: eski servis disable edilir, çünkü kamerayı aynı anda tek süreç kullanabilir.
  - Servisi kurmak ve değiştirmek deploy aracının değil, ayrı bir kurulum adımının işidir; deploy aracı yine servise dokunmaz (Q7).
- **C:** 5 ve 9 önerildiği gibi kalır.

## Visual Assets

### Files Provided:
`planning/visuals/` klasörü üç kez kontrol edildi (bash ile); görsel dosya yok.

### Visual Insights:
No visual assets provided.

Kullanıcının sözlü tarif ettiği ekran düzeni:
- kadrajdaki her insanın etrafında kutu
- kutunun altında `cx, cy, conf`
- sağ üst köşede tespit listesi ve FPS

## Requirements Summary

### Functional Requirements

**1. Deploy aracı (laptopta çalışır)**
- **Dil ve yer:** Python, yalnızca standart kütüphane, `pi/deploy/` altında. Laptopta Python 3.12 ile çalışır.
- **Hedef:** varsayılan host `dronepi.local`, `--host` ile değiştirilebilir. Kullanıcı adı ve yollar script'te sabit yazılmaz; Pi tarafında `$HOME`'a göre yazılır. Tek Pi, tek kullanıcı.
- **Ne deploy edilir:** branch, commit veya `tez-*` tag. Laptop SSH ile Pi'de komut çalıştırır. Pi kodu GitHub'dan HTTPS ile alır (public repo, kimlik bilgisi gerekmez). Push yok.
- **İlk kurulum:** Pi'de klon yoksa `~/Desktop/Projects/Auto-Follow/Vision` yoluna `git clone` yapılır.
- **Durma kuralları:**
  - laptopta commit'lenmemiş değişiklik varsa
  - istenen commit origin'de yoksa (`--yerel` yok)
  - Pi'deki çalışma ağacında elle değişiklik varsa (üzerine yazmaz)
- **Pi'de ortam:**
  - `.venv --system-site-packages` kullanılır.
  - Requirements dosyalarının hash'i önceki deploy'dan beri değişmediyse `pip install` atlanır, değiştiyse Pi'de internetle kurulur.
  - Her deploy'da `pip install -e . --no-deps` yapılır.
  - Import kontrolü: venv'deki numpy 2.4.6 ile `picamera2` ve `hailo_platform` import edilebiliyor mu.
- **Test:**
  - Pi'de pytest her deploy'da çalışır; `--testsiz` yok.
  - Pytest ayrı bir Pi test requirements dosyasından kurulur: `-r pi.txt` + `pytest==9.1.1`. Sürüm laptop/CI ile aynı.
  - Test başarısızsa geri alma yok: Pi yeni commit'te kalır, araç sıfır olmayan kodla çıkar, log'a FAIL yazılır.
- **Log:** Pi'de `~/auto-follow-kayitlar/deploy.log`, satırlar sadece sona eklenir. Her satırda:
  - sıra numarası (Pi'de saat pili yok)
  - tarih, commit SHA, ref adı
  - requirements değişti mi, pytest sonucu, Python sürümü

  Laptop terminaline özet basılır, laptopta kopya tutulmaz.
- **Servisler:** Deploy aracı servislere dokunmaz (durdurmaz, başlatmaz, kurmaz). Tespit programını da başlatmaz.

**2. İnsan tespiti programı (Pi'de)**
- **Model** (geçici/deneme, madde 7 kararı değil):
  - Varsayılan: Hailo Model Zoo v2.18.0 Hailo-8 `yolov8s.hef`, sha256 `69540ff855740371d229f4caca1ab908635a72fec55fdc1541e73f2fc17ec43b`.
  - Alternatif: `yolov8n.hef` (sha256 `eebaf6e491f8c182c095d2a2fd38d8fc6efbc55d595be1bbec75338f55751917`), argümanla seçilir.
  - apt'nin `/usr/share/hailo-models/yolov8s_h8.hef` dosyası kullanılmaz.
- **HEF dosyası:**
  - Yol ayardan okunur. Varsayılan: `~/auto-follow-modeller/hailo-model-zoo-v2.18.0/hailo8/yolov8s.hef`.
  - Program başlarken sha256'yı doğrular. Dosya yoksa ya da sha256 tutmuyorsa indirme adresini gösteren açık bir hata mesajıyla durur.
  - İndirme adresi kalıbı: `https://hailo-model-zoo.s3.eu-west-2.amazonaws.com/ModelZoo/Compiled/v2.18.0/hailo8/<model>.hef`
  - Deploy aracı model indirmez.
- **Kamera ve ön işleme:**
  - Camera Module 3, 16:9 kare, 30 FPS, tam görüş açısı.
  - Kare oranı korunarak 640x640'a letterbox ile getirilir; model girişi UINT8 NHWC.
- **Çıkarım:** Hailo-8 üzerinde, eşzamanlı (`InferVStreams`).
- **Çıktıyı işleme:**
  - "HAILO NMS BY CLASS" çıktısından yalnızca sınıf 0 (`person`) alınır.
  - Skor eşiği 0.4.
  - Kare başına bütün insanlar tutulur.
  - Kutular letterbox'tan geri çevrilir; tam kare piksel koordinatında `x1, y1, x2, y2`, merkez `cx, cy` ve `conf` hesaplanır.
- **Ayarlar:** repodaki bir YAML dosyası. İçinde model yolu, sha256, eşik, kamera çözünürlüğü/FPS ve kayıt ayarları bulunur. Hepsi komut satırı argümanıyla değiştirilebilir. Dosya adını uygulayan belirler.
- **Ekran:**
  - Pi'nin HDMI ekranında picamera2 önizleme penceresi.
  - Overlay OpenCV ile çizilir:
    - sadece insan kutuları
    - her kutunun altında `cx, cy, conf`
    - sağ üstte bütün tespitlerin listesi ve FPS
  - Ekran veya masaüstü oturumu yoksa pencere olmadan çalışmaya devam eder.
- **Tespit kaydı:**
  - Her çalıştırma için repo dışında bir JSON Lines dosyası, varsayılan `~/auto-follow-kayitlar/tespit/`.
  - Her satır bir kare: kare numarası, zaman damgası, aşama süreleri (kare alma, ön işleme, çıkarım, son işleme) ve insan kutuları (piksel `x1, y1, x2, y2`, `cx, cy`, `conf`).
  - Terminalde/log'da saniyede bir özet: FPS, kişi sayısı, gecikme.
- **Ham kamera kaydı** (yorum: "aynı şekilde" = mevcut `kamera-kayit` biçimi; kaydın ham olması **varsayım**):
  - 1920x1080, 30 FPS, MJPEG kalite 75, tam görüş açısı.
  - ~60 sn'lik parçalar: `parca_NNNN.mjpeg`.
  - Her başlatmada yeni bir `oturum_NNNN_<tarih>` klasörü; sıra numarası esas, çünkü saat güvenilmez.
  - Kare zaman damgaları `pts.txt` benzeri bir dosyaya yazılır.
  - Odak sonsuza sabit (lens position 0).
  - Boş alan 500 MB'a inince kayıt düzgünce durur.
  - Periyodik durum satırı: parça sayısı, boyut, boş alan, sıcaklık, `throttled`.
  - Kayıt kökü `~/kayitlar` (kamera-kayit ile aynı).
  - Kutulu görüntü kaydedilmez.
  - Kayıt ve tespit aynı süreçte, tek kamera açılışıyla yapılır.
- **Kamera meşgulse:** açık bir hata mesajı ve sıfır olmayan çıkış kodu. Program servisi durdurmaz.

**3. Açılışta otomatik başlama** (yorum/varsayım; kullanıcı: "Başlangıçta bu açılacak şekilde değiştir")
- Pi açılışta ekranlı modda (masaüstü oturumuyla) açılır. Şu an böyle (`graphical.target`, lightdm autologin `yusuf`, labwc/Wayland); değilse bu duruma getirilir.
- Tespit + kayıt programı açılışta otomatik başlar ve mevcut `kamera-kayit` servisinin yerini alır. Eski servis disable edilir, çünkü kamerayı aynı anda tek süreç kullanabilir.
- Kurulum, deploy aracından ayrı bir kurulum adımıdır (örneğin `pi/` altında bir kurulum script'i); deploy aracı servise dokunmaz.
- Pencere açabilmek için masaüstü oturumunda başlamalıdır (ör. systemd `--user` servisi veya labwc autostart). Hangisi olacağına spec-writer karar verir. Oturum yoksa penceresiz çalışır.
- Hata olursa yeniden başlar; `kamera-kayit.service`'teki `Restart=on-failure` deseni referans alınır.

### Reusability Opportunities
- **Kayıt biçimi ve davranışı:** `pi/kamera-kayit/kamera_kayit.sh`. Oturum numaralama, parça, disk eşiği ve durum satırı aynen korunacak.
- **Servis desenleri:** `pi/kamera-kayit/kamera-kayit.service` (yeniden başlatma, SIGINT ile durdurma) ve `kur.sh` (Pi'de `sudo` ile kurulum).
- **Hailo + picamera2 çağrı sırası:** m02'de Pi'de çalışan örnek ("Existing Code to Reference").
- **Ortam doğrulama:** `tests/test_ortam.py` deseni.
- **Pi kurulum adımları:** README "Raspberry Pi 5" bölümü.

### Scope Boundaries

**In Scope:**
- Laptoptan çalışan deploy aracı. Pi GitHub'dan çeker; venv, requirements, pytest ve deploy log'u.
- Ayrı Pi test requirements dosyası (pi.txt + `pytest==9.1.1`).
- Pi'de Hailo-8 + YOLOv8s (Model Zoo v2.18.0) ile yalnızca insan tespiti. Model geçici/deneme.
- HEF yolu ayardan okunur ve sha256 doğrulanır.
- Letterbox ön işleme ve kutuların tam kare piksel koordinatına çevrilmesi.
- HDMI ekranda önizleme ve overlay (kutu, `cx, cy, conf`, sağ üstte liste + FPS); ekran yoksa penceresiz çalışma.
- JSON Lines tespit kaydı ve terminal özeti.
- Ham kamera kaydı, mevcut `kamera-kayit` biçiminde, aynı süreçte.
- Açılışta otomatik başlama: `kamera-kayit`'in yerini alan servis ve kurulum adımı. Pi'nin ekranlı modda açılması.
- CI'da çalışan saf testler: NMS çıktısını ayrıştırma, sınıf 0 süzgeci, eşik, letterbox/koordinat dönüşümü, deploy aracının kontrol mantığı.
- Pi'de Hailo duman testi (CI'da atlanır).
- Kabul testi; sonuçlar `implementation/` notlarına yazılır.

**Out of Scope:**
- m10 dönüşümü (piksel → body frame) ve süre ölçümü. m10 PR #8 merge edildikten sonra ayrı iş.
- Hedef seçimi ve takip (madde 11), MAVLink gönderimi (madde 12).
- Kutulu kare/video kaydı ve yer istasyonuna görüntü aktarımı (madde 24).
- Kendi modelimizi eğitmek veya `.hef`'e dönüştürmek (madde 7, 28). Kesin model seçimi de madde 7'de.
- Asenkron çıkarım pipeline'ı.
- Laptopta Hailo olmadan tespit (madde 8).
- Çevrimdışı wheel taşıma.
- `tez-*` tag'inin otomatik açılması; GitHub Actions ile deploy; birden çok Pi'ye deploy.
- Hailo yazılımının kurulumu (m02'de yapıldı).
- Uçuş bilgisi (irtifa, attitude) kaydı, kaydın uçuşta FPS'e etkisinin madde 26 kapsamında raporlanması ve kişi izni süreci. Ham kayıt madde 26 ile örtüşür, ama madde 26 bu spec'te kapanmaz.
- Doğruluk (mAP) ölçümü.

### Technical Considerations
- **CI'da Pi kütüphaneleri yok.** `hailo_platform` (apt, 4.23.0) ve `picamera2` (apt, 0.3.39-1) CI'da (x86) bulunmaz.
  - `src/` içinde koşulsuz import edilemezler; donanım katmanı ayrı modülde, import içeride yapılır.
  - Saf kısım CI'da (3.12/3.13) test edilir.
  - Kodda `if simulation:` dalı olmaz; seçimler ayar ve argümanla yapılır.
- **Sürümler.** Kod Python 3.12 ve 3.13'te çalışır (`ruff` hedefi `py312`). Yeni pip paketi eklenmez. picamera2, `hailo_platform` ve OpenCV önizleme bağımlılıkları (python3-pyqt5 5.15.11, python3-opengl 3.1.9, python3-kms++) Pi'de apt'den gelir.
- **Bilinen uyarı.** hailort metadata `numpy<2` istiyor (pip uyarısı). numpy 2.4.6 ile çıkarım çalıştı; uzun koşuda izlenmeli.
- **HEF giriş/çıkışı.**
  - Giriş: UINT8 NHWC 640x640x3.
  - Çıkış: `yolov8_nms_postprocess`, FLOAT32 "HAILO NMS BY CLASS".
  - 80 sınıf, sınıf başına ≤100 kutu; kutu = `[y_min, x_min, y_max, x_max, skor]`, normalize (letterbox'lı 640x640'a göre).
- **Ölçülmüş performans** (Pi'de). Model Zoo'daki yolov8s hailortcli'da 491 FPS, 5.83 ms. Kamera + eşzamanlı çıkarım: medyan 9.9 ms (640x640 doğrudan, kayıt yokken).
- **Kayıt yükü riski.** Ham kayıt + MJPEG kodlama + tespit + önizleme aynı süreçte. Pi 5'te donanım JPEG kodlayıcı yok, kodlama yazılımla yapılır. CPU yükü ve FPS'e etkisi kabul testinde ölçülür.
- **Önceki kabul testinin güncellenmiş hali** (kayıt ve ekran sonradan eklendiği için):
  1. Deploy edilir, testler geçer.
  2. Program açılışta ve elle çalıştırılır.
  3. Kişi tespit edilir ve ekranda görülür.
  4. Kayıt parçaları oluşur.
  5. FPS, aşama gecikmeleri (medyan/p95), sıcaklık, `throttled` ve `dmesg` WARN kaydedilir.
- **Bilinen Hailo sorunları** (m02):
  - `rpicam-vid` + Hailo ile `hailo_vdma_buffer_map` çekirdek WARN; süreç çökmedi.
  - `rpicam-still` + Hailo ile kamera zaman aşımı.
  - Sürücü DKMS'siz kurulu; çekirdek ve Hailo paketleri `apt-mark hold`.
- **Bağımlı olunan merge edilmemiş PR'lar** (varsayım olarak not):
  - `pi/kamera-kayit/` (PR #9) henüz main'de değil. Bu spec onun yerine geçen servisi ve onun kayıt biçimini varsayar. Eski servisin disable edilmesi PR #9'un Pi'deki kurulumuna dayanır.
  - Hailo sürüm sabitleme PR'ları (Vision #10 vb.) main'de değilse `requirements/pi.txt` ve README'nin Hailo ile ilgili satırları farklı olabilir.
- **Çelişen not.** `pi/kamera-kayit/README.md`'deki "Uçuştan önce masaüstünü açılışta kapatmak" önerisi bu spec'teki "ekranlı açılış" kararıyla çelişir. Spec'te açıkça ele alınmalı.
- **İki kayıt kökü.** Pi'de iki kök oluşuyor: `~/kayitlar` (ham video) ve `~/auto-follow-kayitlar` (deploy.log, tespit JSONL). Tespit JSONL'inin ham kayıtla aynı oturuma bağlanabilmesi (oturum no / kare zaman damgası) spec-writer'ın ele alması gereken bir nokta (yorum).
- **Kullanıcı adı.** Tek kullanıcı (`yusuf`). Mevcut `kamera-kayit` dosyaları `/home/yusuf` yolunu sabit yazıyor; yeni kod ve servis mümkün olduğunca `$HOME` / `%h` kullanmalı.
- **Repo kuralları.** Model dosyaları, videolar ve JSONL kayıtları repoya girmez (kural 9). Pi'ye yalnızca Vision reposu klonlanır; `src/` `../` yoluna başvurmaz.
- **Ortak spec yok.** `../agent-os/specs/` yok. Bu spec bir ortak arayüzü değiştirmiyor; tespit çıktısının biçimi ICD (madde 5) değildir ve kesinleşmiş arayüz gibi sunulmaz.

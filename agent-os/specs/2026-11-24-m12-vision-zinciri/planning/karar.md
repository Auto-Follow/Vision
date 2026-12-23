# Vision zinciri: kapsam kararı (s1, 24.11.2026)

Bu belge, tasarım belgesindeki yapım sırasının 3. adımının ("Vision zinciri") hangi yol haritası maddelerine ve kaç
spec'e bölüneceğini kararlaştırır. Taslaktır: Vision reposuna yazmak Hüseyin'in H3 onayını bekliyor; onay gelince ana
oturum spec klasörlerini olduğu gibi `Vision/agent-os/specs/` altına taşır.

Dayanaklar: `agent-os/product/roadmap.md` (m08, m10, m11, m12), çatı `CLAUDE.md` kural 11 (her iş tek numaraya bağlı;
dal, klasör, commit, PR başlığı o numarayla), tasarım belgesi çalışma arşivi: `m06_Bloklar_ve_Arayuz_Tasarimi.pdf` Bölüm 2–5,
10.1 (kodun yeri tablosu) ve 11 (yapım sırası), `Bloklar_Arastirmasi/kararlar.md` K1–K4, K8, a1 raporu §4.5.

## 1. Karar

**Üç ayrı spec, üç ayrı dal, sırayla: m12 → m08 → m11.** m10 Yusuf Ortatepe'nindir; zincir onun işlevini çağırır,
koduna dokunmaz.

| Sıra | Madde | Spec klasörü | Dal | PR başlığı | Ne |
|---|---|---|---|---|---|
| 1 | **m12** | `2026-11-24-m12-vision-zinciri` | `ozellik/m12-vision-zinciri` | `[M12] Vision zinciri ve AF_LOS gönderici` | Zincirin ev sahibi: blok sözleşmeleri, deneme tarifi ve profiller (`sim`, `pi`), kare kaynakları, kusursuz kutu (sim), pikselden yön (m10'un işlevi), basit seçici, bozucu, AF_LOS gönderici, gölge/etkin kip, durum JSON (UDP 5610), canlı ayar kanalı (`vision-ayar`), blok dosyası yükleyici, kayıt CSV'leri |
| 2 | **m08** | `2026-11-24-m08-laptop-algilama` | `ozellik/m08-laptop-algilama` | `[M08] Laptop'ta Hailo'suz algılama` | OpenCV DNN + ONNX algılayıcı (varsayılan), Ultralytics + `.pt` algılayıcı, "Model yükle" denetimi, güven eşiğinin canlı değişmesi, laptop yöntemi kararının gerekçesi |
| 3 | **m11** | `2026-11-24-m11-hedef-secici` | `ozellik/m11-hedef-secici` | `[M11] Hedef seçici ve hedef kaybı` | Yerleşik seçici (K4: kilitlen, en yakın kutu, 0,3 s bekle, "hedef yok", 1 s'de bırak), kenar kutusu işareti, çoklu kişi testleri, uçtan uca AUTO FOLLOW koşusu |

Commit önekleri spec klasörünün adıdır (`2026-11-24-m12-vision-zinciri: Görev grubu 1 — ...`). Tarih, taslağın
yazıldığı gündür; Vision'a taşınırken değiştirilmez (klasör adı ile commit önekleri tutarlı kalsın).

## 2. Gerekçe

1. **Kural 11 bire bir.** Kural her işin *bir* yol haritası numarasına bağlanmasını ve dal, spec klasörü, commit ve
   PR başlığının o numarayı taşımasını ister. Üç maddeyi tek spec'e koymak ya iki maddeyi adsız bırakır ya da tek dalda
   üç numara ister.
2. **Her maddenin "Doğrulama"sı ayrı ve ayrı ayrı yapılabilir.** Hüseyin maddeleri PR merge edildikten sonra `[x]`
   yapar; ayrı spec'ler ayrı işaretlemeye izin verir:
   - m12: "SITL'de PX4 tarafında mesajlar alınır ve loglanır; ulaşan frekans ve gecikme ölçülür." Bu, hiçbir model
     olmadan, **kusursuz kutu + Ortatepe'nin yönü** ile yapılabilir. Tasarım belgesinin "önce kusursuz kutu +
     Ortatepe'nin yönüyle sim-yon'un sonucunu tekrar etmeli" sırası tam budur: zincirin doğruluğu model riskinden ayrı
     kanıtlanır.
   - m08: "SITL'deki insan hedefi laptop'ta algılanır" (gölge kipinde, gerçek değerlere karşı ölçülerek). Ayrıca m08
     bir **karar** maddesidir (`tech-stack.md`: "Laptop'ta Hailo olmadan algılama: Karar bekliyor"); kararın gerekçesi
     kendi spec'inde durmalı.
   - m11: "hedef kaybı ve çoklu kişi senaryolarında beklenen çıktılar testlerle doğrulanır." Hedef kaybının etkisi ancak
     kare kaçıran gerçek bir algılayıcıyla görülür; bu yüzden m08'den sonra gelir.
3. **Ekibin iş bölümü.** Algılama, seçim ve yön Yusuf Ortatepe'nin alanıdır (Hüseyin: "Ortatepe'nin yazması gereken kod
   kısımlarını projeye ekle"). Ayrı PR'lar onun m08'i (model) ve m11'i (seçim) ayrı ayrı gözden geçirmesini ve
   isterse m11'i ileride kendi seçicisiyle değiştirmesini kolaylaştırır (zincir zaten kendi `.py` seçicisini takmaya
   izin verir). Yusuf Kurt'un girdisini doğrudan etkileyen iki yer (AF_LOS göndericisi m12'de, "hedef yok" kuralı
   m11'de) ayrı PR'larda onun gözüne ayrı ayrı gelir.
4. **Tasarım belgesiyle tutarlı.** Belgenin 10.1 tablosu ve H3 sorusu zaten "m08/m10/m11/m12 dallarında" diyor.
5. **Küçük PR, kolay geri dönüş** (kural 10'un ruhu): bir madde yanlış giderse ötekiler bozulmaz.

## 3. Değerlendirilen seçenekler

| Seçenek | Artı | Eksi | Sonuç |
|---|---|---|---|
| A. Tek spec, m12 numarasıyla (m08 ve m11 içinde) | Tek dal, tek PR, belgeler tek yerde; 3. adım tek parça | m08'in kararı m12 içinde kaybolur; m08/m11 maddeleri ayrı işaretlenemez; kural 11'in tek numara düzenine uymaz; büyük PR | alınmadı |
| **B. Üç spec (m12 → m08 → m11)** | Kural 11; her madde ayrı doğrulanır; iş bölümüne uygun; küçük PR'lar | Üç PR; dallar art arda (aşağıda) | **alındı** |
| C. İki spec: m12 (seçici içinde) + m08 | Bir PR az | Hedef kaybı kuralı (ICD'ye en yakın kısım) m12'de kaybolur; m11 işaretlenemez | alınmadı |

## 4. Bağımlılıklar ve dalların sırası

```
Ortatepe m10 (PR yok, 91cf65a) ──► m12 ──► m08 ──► m11
Ahmet m06: sim-kutu (yeni, Autopilot) ─┘
Kurt m15 (yerel deney dalı) ── etkin kip ve AUTO FOLLOW denemeleri (m12 GG5, m11 GG3)
```

- **m10 önce main'e girmeli.** Zincir `vision.gorus_dogrultusu` ve `vision.kamera_modeli`'ni içe aktarır; bunlar yalnız
  Ortatepe'nin dalında. Öneri: m12 dalı, m10 main'e girdikten sonra main'den açılır. m10'un PR'ı gecikirse m12 dalı
  `origin/ozellik/m10-piksel-body-frame`'in ucundan (`91cf65a`) açılır ve m12'nin PR'ı m10'dan sonra açılır.
  **Karar bekliyor (H14, Hüseyin + Ortatepe).**
- **Kusursuz kutu simden mesaj olarak gelir** (a1 §4.6, kural 7): bugün bunu yayınlayan bir şey yok. m06'ya (Autopilot,
  Ahmet'in `ozellik/m06-sim-v2` dalı) küçük bir yayıncı eklenmeli: her kamera karesinde, karenin sim saatiyle,
  `seen_by_camera` (`tez/sim/sim_ortak.py`) sonucunu bir gz konusuna yazan betik (öneri `kutu_paylas.py`, kısa komutu
  `sim-kutu`). Ayrı betik olmalı, `sim-yon`'un içinde değil: zincir etkin kipteyken `sim-yon` kapalıdır ama kutu yine
  gerekir. Arayüzü m12 spec'inin "Varsayımlar"ında. **Ahmet'e (A1): m06'da Adım 44 olarak yapılsın mı?** Öneri: evet,
  m12'nin 2. görev grubundan önce.
- **Dallar art arda.** Öneri: her dal bir öncekinin PR'ı main'e girince main'den açılır (yeniden düzenleme gerekmez).
  İnceleme gecikirse sonraki dal öncekinin ucundan açılır; PR öncesi main'e taşımak `rebase` ister ve kural 10 gereği
  yalnız Ahmet'in açık izniyle yapılır. (Squash merge'den sonra üstteki dalın PR'ı önce öncekinin değişikliklerini de
  gösterir; içerik aynı olduğu için çakışma çıkmaz, yalnız fark kalabalıklaşır.)
- **Push yok.** Commit'ler yerelde; push ve PR yalnız Ahmet "push et" deyince (bellek `push-sozunu-bekle`).

## 5. Süre

| Spec | Görev grupları | Tahmin |
|---|---|---|
| m12 | 6 | ~3,5 iş günü (p1 prototipinin kodu büyük ölçüde taşınır) |
| m08 | 4 | ~1,5 iş günü |
| m11 | 3 | ~1 iş günü |
| Toplam | 13 | **~6 iş günü** |

Tasarım belgesi 3. adım için 4–5 gün diyor (Bölüm 11). Fark: kusursuz kutu yayıncısı (m06), canlı ayar kanalı, Pi
profili ve testler belgedeki kaba tahminde yoktu. Onay ve inceleme beklemeleri dahil değil.

## 6. Açık kararlar (bu taslağın dayandığı)

Tasarım belgesindeki H1–H13 aynen geçerli; bu üç spec'i doğrudan etkileyenler ve yeni sorular:

| # | Kime | Soru | Claude'un önerisi |
|---|---|---|---|
| H3 | Hüseyin | Claude Vision'a m08/m11/m12 dallarında yazabilir mi? (Ahmet: evet, H3 onaylanınca) | evet; bu taslak onaydan sonra taşınır |
| H8 | Hüseyin | torch ve Ultralytics nerede sabitlensin? | Vision'da laptop'a özel, isteğe bağlı ayrı bir dosya (öneri `requirements/laptop-pt.txt`: `ultralytics==8.4.174`, `torch==2.14.1+cpu`, `torchvision==0.29.2+cpu`, PyTorch'un CPU dizini); Pi ve CI dosyalarına girmez. Karar gelene kadar `.pt` bloğu yalnız paket kuruluysa çalışır, değilse Türkçe nedenle reddeder (m08) |
| H9 | Hüseyin | Model dosyalarının ortak yeri (kural 9) | geçici olarak `~/auto-follow-modeller/` (önceki sim ve tasarım belgesi 3.2 örneği); tarifler bu yolu gösterir |
| H10 | Hüseyin | AGPL (Ultralytics) | `.pt` bloğu isteğe bağlı kaldığı için varsayılan zincir AGPL paketine bağlı değil (OpenCV + ONNX) |
| H11 | Hüseyin | Blok sözleşmeleri ve deneme klasörü şimdi ortak spec mi? | şimdilik m12 spec'inin "Varsayımlar"ında; m03/m05 yazılınca oraya taşınır |
| H12 | Hüseyin | AF_LOS'un `DEBUG_FLOAT_ARRAY` olması kalıcı mı? | m05'te karar; m12 göndericisi mesaj biçimini tek bir modülde tutar ki değişirse yalnız o değişsin |
| **H14** (yeni) | Hüseyin + Ortatepe | m10'un PR'ı ne zaman? m12 dalı neyin üstüne açılsın? | m10 önce main'e; olmazsa m12 m10'un ucundan |
| **H15** (yeni) | Hüseyin | Durum JSON (UDP 5610) ve canlı ayar kanalı (UDP 5611) arayüz (m20) ile zincir arasındaki sözleşme: m05 ICD'ye mi, m20 spec'ine mi girsin? | m12 "Varsayımlar"ında başlar; m20 yazılınca orada kesinleşir (yer istasyonu ↔ Pi arayüzü m24 ile birlikte) |
| **H16** (yeni) | Ortatepe | m10'un ertelenen SITL doğrulaması (görev grubu 5–6) m12'nin kusursuz kutu ölçümüyle karşılanabilir mi? `sitl.yaml`'daki montaj ötelemesi 0,09 m'ye düzeltilsin | evet: m12 GG5'teki yön hatası ölçümü m10'un "Ölçüm B" sorusunu yanıtlar; sonucu Ortatepe'ye iletilir |
| **A1** (yeni) | Ahmet | m06'ya `sim-kutu` (kusursuz kutu yayını) eklensin mi? | evet, m06 Adım 44 |

## 6a. Sürüm sabitliği (kural 4)

| Paket | Nerede kullanılır | Sabit mi | Bu spec'lerde |
|---|---|---|---|
| NumPy 2.4.6, OpenCV 5.0.0.93, PyYAML 6.0.3, pymavlink 2.4.50 | zincirin her yeri (Vision `.venv`) | evet, `Vision/requirements/` | değişmez |
| `python3-gz-transport13`, `python3-gz-msgs10` (apt) | `gz` kare kaynağı, kusursuz kutu (laptop) | evet, `VERSIONS.md` | değişmez; venv `--system-site-packages` |
| `python3-picamera2` (apt) | `picamera2` kare kaynağı (Pi) | Pi'de apt; sürümü m02/m23'te | değişmez |
| `onnx` 1.17.0 | `.pt` → `.onnx` çevirme, yalnız `.venv-tez` | evet, `VERSIONS.md` + `analiz-requirements.txt` (Adım 43) | Vision'a **girmez** (zincir ONNX'i OpenCV ile okur) |
| Ultralytics 8.4.174, torch 2.14.1+cpu, torchvision 0.29.2+cpu | m08'in isteğe bağlı `.pt` bloğu | **hayır** (bugün yalnız `.venv-tez`'de kurulu) | **H8**; öneri Vision `requirements/laptop-pt.txt` (laptop'a özel, isteğe bağlı); Pi ve CI'ya girmez |

m12 ve m11 yeni paket eklemez. m08'in varsayılan yolu (OpenCV + ONNX) da eklemez; yalnız `.pt` yolu H8'e bağlıdır.
Bir sürüm eklenince kural 4 gereği Vision `requirements/`, Autopilot `VERSIONS.md`, çatı `docs/02-...` ve
`tech-stack.md` birlikte güncellenir (repo başına bir PR, birbirine bağlı; çatıyı repo sorumlusu günceller).

## 7. Tasarım belgesiyle çelişen ya da eksik bulunan yerler

1. **"Aynı süreç" ile "ayrı süreç".** 2.2 "kamera ile algılayıcı aynı süreçte kalır" der; 4.1 "algılayıcı ayrı süreçte
   çalışır" der. p1 prototipi ikisini birleştirdi: tek program (Vision zinciri), algılayıcı onun alt süreci, kare
   paylaşılan bellekle tek kopyayla geçer. Spec bunu yazar; belgedeki cümle "aynı programda" diye düzeltilmeli.
2. **"Art arda 30 kare (1 sn) hata."** Algılayıcıyla zincir saniyede ~11–12 kare işliyor (p1); 30 kare ~2,7 s eder.
   Spec kuralı süreyle yazar: **1 s boyunca art arda hata** → gönderim durur.
3. **Kusursuz kutunun kaynağı** belgenin yapım sırasında yok: m06'da bir yayıncı gerekiyor (§4).
4. **Sim hızı hedefi.** Belge (4.5) "sim hızı ≥ 0,99" hedefini anıyor. p1'in ön ölçümünde (24.11, `olcumler.md` henüz
   yok) zincir modelle çalışırken sim hızı 0,88–0,90; zincirsiz 0,986. Hedef tutmuyor; m08'in doğrulamasında ölçülür ve
   sınır olarak yazılır (iş parçacığı sayısı, öncelik, giriş boyu ayarlanabilir; çözüm uydurulmaz).
5. **Başlatma komutu.** Belgedeki `vision-zinciri --profil sim --model <yol> --guven 0.4` gibi bayrak dizileri yerine
   (koordinatör düzeltmesi, 24.11): `vision-zinciri <tarif adı>` (tarif git'te) ve canlı ayar için
   `vision-ayar <ad> <değer>`. `--profil` ve `--etkin` yalnız tarifteki değeri ezmek için vardır.
6. **Blok denemesi kimde.** 3.1 "arayüz bloğu önce ayrı süreçte sınar" der. Spec'te sınamayı zincirin kendisi yapar;
   böylece terminalden çalışan da aynı güvenceyi alır, arayüz yalnız komutu gönderir ("arayüz yalnız önyüz" ilkesiyle
   tutarlı).
7. **`.pt` → `.onnx` çevirme** zincire konmadı: Ultralytics'in kendi `export` komutuyla bir kez yapılır (Adım 43'teki
   yol). Zincirin varsayılan yolu torch'suz kalır.
8. **Gölge kipinde MAVLink.** Simde gölge kipinde zincir 14540'ı açmaz (sim-yon kullanıyor). Belge bunu açıkça
   yazmıyor; spec yazar.

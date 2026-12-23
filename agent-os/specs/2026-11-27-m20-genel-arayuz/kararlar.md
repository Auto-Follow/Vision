# Kararlar: bloklar, simülasyon ve genel arayüz

Koddaki ve spec'lerdeki "K6", "K12" gibi göndermelerin karşılığı. Her madde bugün geçerli olan kararı ve kısa
gerekçesini söyler; ayrıntı ilgili spec'tedir (m06, m12, m20).

## K1. Mimari: ayrı süreçler ve değiştirilebilir bloklar

- Vision zinciri tek programdır; laptop'ta ve Pi'de aynı çalışır (`--profil sim|pi`). Yalnız kamera kaynağı ve algılayıcı
  değişir.
- Her blok yerleşik bir seçenek, kullanıcının `.py` dosyası ya da bir model dosyasıdır.
- Arayüz yalnız gösterir ve komut verir; blok kodu onun içinde çalışmaz.
- Yeni bir blok önce shadow mode'da (PX4'e bir şey göndermeden) çalışır. Bozuk bir dosyada eski blok çalışmayı sürdürür.
  Yön hatasının medyanı 1°'yi aşarsa arayüz uyarır.
- Gerçek uçuşta, motorlar çalışırken blok değiştirilmez.

## K2. Algılayıcı

- Laptop'ta varsayılan: OpenCV DNN + ONNX, ayrı süreçte, hep en yeni kareyle. Hailo'ya dönüştürülecek ONNX dosyasının
  aynısını kullanır ve PyTorch istemez.
- Simde varsayılan model COCO ile eğitilmiş YOLOv8s'tir: herkeste aynı karşılaştırma noktası.
- Tek sınıflı bir modelde sınıf 0 insan sayılır.

## K3. Pikselden yön

- m10'un `pikselden_govde_dogrultusu` işlevi olduğu gibi çağrılır; ikinci bir sürüm yazılmaz. Kutunun ortası kullanılır.

## K4. Hedef seçici

- Tek insan olduğu için confidence'ı en yüksek kutu seçilir. Birden çok insan arasında kilitli seçim m11'in işidir.
- 0,3 saniyeden kısa kopmalar kayıp sayılmaz (`LOSS_MIN_S`).

## K5. Kayıt

- Her deneme deponun dışında tek klasördür: kart (`deneme.yaml`), PX4 ULog'u, ground truth, algılama ve AF_LOS tabloları,
  kamera videosu, özet. Hepsi sim saatindedir.
- Kayıt başlarken PX4'ün logger'ı yeniden başlatılır; yoksa Follow Target'ın topic'leri ULog'a girmez.
- Eski kayıtlar kendiliğinden silinmez.

## K6. Arayüz

- Tek uygulama, üst şeritte **Simülasyon | Gerçek uçuş**. Üst şerit sadedir: her şey yolundaysa tek yeşil lamba, bir şey
  bozuksa o öne çıkar.
- Uçuş komutları (Takeoff, Land, mod) yalnız simdedir. Gerçek uçuşta uçuş QGroundControl'de ve kumandadadır.
- PX4 bilgisi QGroundControl'ün tek yönlü MAVLink yönlendirmesinden gelir.
- Dosya seçimi Ubuntu'nun kendi penceresiyle yapılır.

## K7. İnsan boyu

- Sim açılırken `INSAN_BOYU` ile seçilir (1,50–2,00 m; verilmezse 1,72 m). Gazebo açık bir simde insanı değiştiremez.
- Boy kayda yazılır. `AF_TGT_HGT` boya göre değişmez, çünkü gerçek uçuşta insanın boyu bilinmez.

## K8. Kodun yeri

- Sime özgü bloklar Autopilot `tez/sim`'de, Vision zinciri ve arayüz Vision'dadır.

## K9. Yapım sırası

- Takip modu simde → Vision zinciri → kayıt ve karşılaştırma → arayüz → insan boyu. Hepsi yapıldı.

## K10. Gecikmeli kapalı döngü

- Takip denemeleri gecikmesiz ground truth'la ve zincirin gecikmesiyle (`--gecikme 130 --kare-araligi 3`) ayrı ayrı
  yapılır. Tek koşu yanıltabilir; her ayar en az üç kez koşulur.

## K11. Komutlar ve sınırlar

- Komut adları alt çizgilidir ve Türkçe harf taşımaz (`sim_rota`, `sim_kayit`).
- Takip modunun (m15) ve algılamanın (m10) kodu simülasyon işinde değiştirilmez; yalnız çalıştırılır ve ölçülür.
- Follow Target arayüzden, PX4 köprüsünün ayrı MAVLink bağlantısıyla açılır: PX4'ün komut satırında bu mod yok, paylaşılan
  portlara yazmak da yön akışını bozar.

## K12. Açık bloklar

- Sabit sıralı sekiz kutu: Kamera → İnsanı bul → Hedefi seç → Pikselden yön → Gecikme / gürültü → PX4'e gönder →
  Takip modu → Dron. Her kutunun seçenekleri vardır; serbest bağlantı çizilmez.
- Zincir resim yollamaz: durum mesajı sürüm 2 sayıları ve karenin sim zamanını taşır, arayüz kendi karesine çizer.
- Takip modunun içi simde ULog'un MAVLink akışından okunur (PX4 köprüsü).
- Kişisel blok dosyaları deponun dışındadır: `~/auto-follow-bloklar/`.

## K13. Terimler

- Yerleşik İngilizce terim daha açıksa İngilizcesi kullanılır: ground truth, shadow / active mode, confidence, pipeline,
  preset, slot, IoU, FPS. Uçuş terimleri QGroundControl'deki gibidir.
- Durum mesajında ve kartlarda dört alan Türkçedir: `yuvalar`, `metrikler`, `gercek`, `ayarlar`. Öbürleri İngilizcedir.

## K14. Görünümler

- Sol kenar çubuğu dört görünüm seçer: **Uçuş · Bloklar · Kayıtlar · Kurulum** (QGroundControl'ün düzeni gibi). Arayüz hep
  Uçuş'la açılır.

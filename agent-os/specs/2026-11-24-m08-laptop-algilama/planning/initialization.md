# Başlangıç fikri: m08 — Simülasyonda Hailo olmadan algılama

Yol haritası maddesi: **m08** ("Laptop'ta Hailo cihazı olmadan Gazebo görüntüsünde algılamanın nasıl yapılacağına
karar verilir (seçilen modelle tutarlılık dahil) ve uygulanır"). Dal `ozellik/m08-laptop-algilama`, PR başlığı
`[M08] Laptop'ta Hailo'suz algılama`. Kapsam kararı: `../2026-11-24-m12-vision_zinciri/planning/karar.md`. m12'nin (Vision zinciri) ardından gelir ve onun
sözleşmelerini, algılayıcı alt sürecini ve ayar kanalını kullanır.

## Fikrin kaynağı (aynen)

Hüseyin'in 23.11.2026 toplantısı (Ahmet'in aktarımı, çalışma arşivi: `devir.md` bölüm 000):

> Modeli çıkartıp onun yerine başka bir model dosyasını plug in yapmak gibi. [...] Arayüzde model yükle diye bir
> seçeneğine bastığımda istediğim bir modeli seçip içine yükleyip kullanabilmem iyi olur. Modeldeki confidence yüzdesi
> değerini değiştirebilmek iyi olabilir. Bu dediklerimin hepsi uygulanması kolay ve basit olmalı mesela arayüz
> üzerinden tıklayıp ubuntudaki dosya gezgini üzerinden bir dosyaya tıklayıp seçmek gibi.

## Kısa tanım

Vision zincirine iki model algılayıcısı eklemek: varsayılan **OpenCV DNN + ONNX** ve isteğe bağlı **Ultralytics +
`.pt`**. Çalışan zincirde modeli değiştirmek ("Model yükle": önce ayrı süreçte sınanır, geçerse kare sınırında takılır,
geçmezse eski model sürer) ve güven eşiğini canlı değiştirmek. Arayüzün düğmesi m20'nin; bu spec zincirin sağladığı
yüzü (`vision_ayar model <dosya>`, `vision_ayar guven <değer>`) kurar. Laptop yönteminin kararı gerekçesiyle belgelenir
ve Yusuf Ortatepe'nin üç modeli ile COCO karşılaştırması simde, gölge kipinde, gerçek değerlere karşı ölçülür.

## Dayanaklar

- Tasarım: çalışma arşivi: `m06_Bloklar_ve_Arayuz_Tasarimi.pdf` Bölüm 4 (algılayıcı ve model), 3.4–3.5 (takas, güvenlik).
- Kararlar: `Bloklar_Arastirmasi/kararlar.md` K2; `v1_dogrulama/rapor.md` (K2 düzeltmesi: hız farkı küçük).
- Araştırma: `a2_algilama/rapor.md` §2.1–2.4, §4.1–4.3; p1 prototipi `algilayici.py`; m06 Adım 43 (`onnx` 1.17.0).

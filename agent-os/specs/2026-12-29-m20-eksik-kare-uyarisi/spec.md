# Videosu geciken kayıtta Kayıtlar ve oynatma uyarır (öneri Ö8'in ilk kısmı, Vision tarafı)

**Madde:** m20 · **Tarih:** 29.12.2026 · **Onay:** Ahmet, 29.12

## Amaç

Bilgisayar yetişemeyince kayıt videosu kendi saatinden ~2,2 saniye geri kalıyor. Oynatmada gerçek kutu insanın üstünde durmuyor, kayıttan
karşılaştırmada iyi bir model kötü görünüyor. Arayüz bunu söylemiyor.

## Yapılacaklar

Gazebo'nun karelerinin **%2'sinden fazlası** videoda yoksa (`deneme.yaml`: `gazebo_karesi`, `eksik_kare`):

1. **Kayıtlar:** satırın son sütununda turuncu "videoda karelerin %5,5'i eksik"; ipucunda ne anlama geldiği yazar. Başka not varsa yanına eklenir.
2. **Oynatma:** zaman çizgisinin altında, turuncu ayrı bir satır.

Kare sayısı bilinmiyorsa (eski kayıt) uyarı yoktur. Eşiğin ölçümü ve özetin uyarısı Autopilot'ta: `2026-12-29-m06-eksik-kare-uyarisi`.

## Kapsam dışı

Gecikmenin düzeltilmesi (Ö8'in ikinci kısmı, onaylanmadı).

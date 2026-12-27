# Arayüzün genel gözden geçirilmesi

Yol haritası m20 (arayüz). Önceki iş: `2026-12-26-m20-arayuz-ozellikleri` (özellikler bitti; çizilen şey artık değişmeyecek).

## Amaç

Bütün ekranlara (Uçuş, Bloklar, Kayıtlar, Kurulum), panellere ve pencerelere baştan sona bakmak; okunmayan, kesilen, yanıltan ya da birbiriyle tutarsız olanı düzeltmek.

## Ne yapılacak

1. **Bulgu listesi** (`bulgular.md`): 1920 × 1080, 1437 × 732 ve 1370 × 724 pencerede, veri varken ve yokken alınmış resimlerden.
2. **Açık kusurlar** doğrudan düzeltilir: olmayan ölçümü gösteren, kesilen, yanlış yazılan, etkisiz olan.
3. **Görünüşü değiştirenler** ayrı dalda denenir, önce / sonra resmiyle arayüz sorumlusuna gösterilir; seçilen birleştirilir.

## Sınırlar

- Temel, beğenilen tasarımdır: renkler, yazı tipi, sekmeler, panellerin yeri aynı kalır.
- Yeni özellik ve panel eklenmez. Takip modu kartının parametre satırlarına dokunulmaz.
- Pencere iş parçacığına yeni sürekli iş eklenmez; hız iyileştirmesi bu işin konusu değildir (sırada).

## Bitti sayılması için

- Doğrudan düzeltilen her kusurun testi var; bütün testler geçiyor.
- Üç pencere boyunda resimle bakıldı; elle bırakılan "…" kalmadı ya da ipucuyla tamamı okunuyor.

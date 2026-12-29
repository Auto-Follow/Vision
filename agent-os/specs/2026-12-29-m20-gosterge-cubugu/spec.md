# Küçük göstergede çubuk yazının üstüne binmesin (öneri Ö9)

**Madde:** m20 · **Tarih:** 29.12.2026 · **Onay:** Ahmet, 29.12

## Sorun

Değerler'deki küçük kartta (92 piksel, varsayılan düzen) alttaki çubuk gri yazının üstüne çiziliyor. Ölçüm (altı pencere: 1366×768, 1920×1080,
2560×1440; simülasyon ve gerçek uçuş; hepsinde aynı):

| Parça | Kartın üstünden |
|---|---|
| Gri yazı ("istenen 12 · fark −3,0") | 67–83 |
| Çubuk | 79–82 |
| Çubuğun işareti | 76–85 |

Neden: çubuk yazıya bakmadan kartın altından 10 piksel yukarı konuyor. Yer, ancak 102 pikselden yüksek kartta yetiyor.

## Yapılacak (`Gauge.qml`)

102 pikselden alçak kartta satırların arası ve üst boşluk azalır; çubuk yazının altında kalır. Yazı boyutları, renkler, kartın boyu ve 102 piksel ve
üstündeki kartlar değişmez. Çubuğu olmayan küçük kartlar da aynı düzeni kullanır: yan yana kartların yazıları aynı hizada kalır.

Kart büyütülmedi: sağ sütun 1080 piksellik ekranda dolu, kart büyürse ya kaydırma çubuğu çıkar ya da Üstten görünüm küçülür.

## Kapsam dışı

Yapay ufuk ve 3B yönelim kartları, göstergelerin değerleri.

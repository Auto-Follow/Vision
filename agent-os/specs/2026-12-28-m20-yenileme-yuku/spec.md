# Arayüzün yenileme yükü (m20)

**Neden:** 26.12 ölçümünde pencerenin en uzun işi `main.qml`'deki `refreshPipeline` çıktı: saniyede 5 kez, canlıda 8–15 ms, en kötü 39 ms. Bloklar kapalıyken de bütün kutuları yeniden kuruyor, blok kataloğunu her çağrıda QML'den C++'a çeviriyor.

**İstenen:** aynı görünüş ve davranış, daha az iş.

## Gereksinimler

1. Bloklar görünmüyorken kutular, oklar, SİM satırı ve blok kartının verisi kurulmaz. Bloklar açılınca ilk karede güncel hâliyle gelir, eski veri görünmez.
2. Uçuş görünümünün aynı yenilemeden aldıkları sürer: kayıt süresi, Rota'nın kalan süresi ve bölümü, üstten görünümde yol ve paylaşılan konum, oynatmanın bölümü, Follow Target / AUTO FOLLOW bilgisi.
3. Katalog C++'a bir kez, değişince verilir.
4. `rota` iletisi bir yenilemede bir kez çevrilir (şimdi Rota ve üstten görünüm ayrı ayrı çeviriyor).
5. Bütün testler geçer; 1 ve 2'nin kendi senaryosu olur.

## Ölçüm

Aynı canlı simde eski ve yeni sürüm: bir `refreshPipeline` çağrısının süresi ve arayüzün işlemci yükü, Uçuş ve Bloklar görünümlerinde.
**Varsayım:** güçlü ekran kartı 27.12'den beri yok, sim zayıf kartta yavaş koşuyor. Bu yüzden sayılar yalnız birbirleriyle karşılaştırılır; 26.12'nin sayılarıyla karşılaştırılmaz. Pencere gecikmesi kart gelince yeniden ölçülür.

## Kapsam dışı

Sim, zincir ve kaydın yükü; açılış ve derleme süresi (sıra 19'un kalanı).

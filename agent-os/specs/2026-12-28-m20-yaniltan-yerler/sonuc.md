# Sonuç (28.12.2026)

## İki bağlantı
Yapay telsiz kareleriyle ölçüldü (gerçek telsiz kaydı değil). USB 30. saniyede çekildi, 120 saniye izlendi, her ayar 20 koşu.

| | Eski kural | Yeni kural |
|---|---|---|
| "İki bağlantı"dan teke dönüş, en uzun | 120 sn (izleme bitene dek dönmeyen koşular var) | 12,6 sn |
| Telsiz tek başına yeşil değilken yeşil görünen süre, en kötü ayar | %11,8 | %3,4 |
| Gerçekten iki bağlantı varken yanlış sayı, en kötü ayar | %1,3 | %1,3 |
| Baştan beri tek bağlantıdayken yanlış "iki" | yok | yok |

**Neden:** 8 bitlik sıra sayacı 256 karede bir başa döner; telsizin karesi, USB'nin bıraktığı diziye denk gelip "iki bağlantı sürüyor" saydırıyordu.
**Kural:** 1 sn'den uzun susmuş diziye dönüş sayılmaz. 2 sn'den uzun susan bağlantı "iyisi" diye gösterilmez, yeniden duyulunca sayacı baştan başlar.

**Dokunulmayan, bilinen sınır:** iki bağlantı sürerken listedeki ikinci (telsizin) yüzde, çok kayıplı telsizde gerçeğinden çok yüksek görünebiliyor (yapay karelerde ortalama ~19, en çok ~55 puan). Bu eskiden de böyleydi. Gösterilen ana yüzde iyi bağlantınınki.

## Öbürleri
Penceresiz canlı simde gerçek zincir ve köprüyle denendi (`Follow/3_m06_Simulasyon/Deneme/2026-12-28-yaniltan-yerler/canli.py`):
- `sim_kutu_paylas` durdurulunca Durum ~1 sn'de "Ground truth kutusu yok" dedi, yeniden başlayınca uyarı kalktı.
- Sim kapanınca "PX4 kabul etti: Follow Target" silindi.
- Hedef yokken Gecikme "hedef yok (yön yok)" yazdı.
- Oynatmada klasör yolu yerine denemenin adı yazdı.

Aynı numarada iki araç yalnız kayıtlı MAVLink örnekleriyle denendi (`scenario_two_vehicles`). USB + telsiz gerçek donanımda denenmedi.

**Testler:** 333 (yeni: `twoLinksEndAfterTheUsbCableIsPulled`, `scenario_truth_box_gone`, `scenario_truth_box_there`). Bağlantı testi eski kuralda düşüyor.

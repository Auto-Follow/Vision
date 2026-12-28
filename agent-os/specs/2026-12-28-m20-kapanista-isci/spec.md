# Kapanışta geride kalan okuyucu

## Amaç
Kayıttan oynatırken dosyası 2 sn'den uzun cevap vermeyen okuyucu, arayüz kapanırken geride bırakılıyor. Dosya tam program biterken
cevap verirse okuyucu, o anda silinmiş ortak nesnelere dokunabilir ve arayüz kapanışta çöker. Olasılığı düşük; kayıtların
harici diskten açılmasıyla artar.

## Kapsam
- `TrialTimeline::read()`: bölüm satırını tanıyan `static` düzenli ifade.
- `FlightLog::read()`: iki `static` tablo (alan boyları, topic türleri).
- Kapsam dışı: Kayıtlar okuyucusu (testi var), oynatma videosu (iptali her adımda kendisi denetliyor).

## Kararlar
- Düzenli ifade yerine elle okuma: Qt'nin düzenli ifade motoru da kapanışta silinen kendi ortak belleğini kullanıyor; nesneyi hiç
  silmemek bu yüzden yetmez.
- Tablolar derleme anında hazır, silinmeyen sabit diziler olur. Davranış değişmez.

## Test
`test_closing`'in program sonu düzeneği (bellek denetimli derleme): iki yeni durum önce düşmeli, sonra geçmeli. Bölüm satırının
okunuşu `test_replay`'de sınanır.

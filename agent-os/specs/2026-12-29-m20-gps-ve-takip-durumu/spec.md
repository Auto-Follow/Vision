# Arayüz: GPS ve takip durumu göstergeleri

**Madde:** m20 (yer istasyonu arayüzü) · **Tarih:** 29.12.2026

## Amaç

OSD'de (m24) görünecek bilgilerin hepsi yer arayüzünde de bulunsun. Batarya, hız, yükseklik ve bağlantı zaten var. GPS hiç yok;
takip durumu yalnız simde, Takip modu kartı açılınca görünüyor.

## Yapılacaklar

1. **Değerler'de "GPS" göstergesi.** Uydu sayısı; altında konum türü (3D, 2D, yok) ve HDOP. Kaynak PX4'ün `GPS_RAW_INT` mesajı,
   OSD'nin okuyacağı mesajla aynı. "QGC'deki değerleri ekle" düğmesi bunu da ekler.
2. **Durum'da "GPS" satırı.** Gerçek uçuşta her zaman, simde yalnız sorun varken.
3. **Değerler'de "Takip durumu" göstergesi.** Simde takip modunun kendi durumu (PASİF, TAKİP, KAYIP_BEKLE, HOLD isteği).
4. **Kayıttan oynatma.** İkisi de denemenin `px4.ulg` dosyasından o anki değeri gösterir (`sensor_gps`, `auto_follow_status`).

## Kararlar

- **Renk eşikleri PX4'ün kendi varsayılanları:** 3D'den kötü konum kırmızı; 6'dan az uydu (`EKF2_REQ_NSATS`) ya da 2,5'ten büyük
  HDOP turuncu. PX4 2,5'i PDOP'a uygular (`EKF2_REQ_PDOP`); HDOP PDOP'tan büyük olamaz, yani HDOP aşınca PDOP da aşmıştır.
- **Kesilen mesaj canlı sayılmaz:** üç aralık (en az 5 sn, en çok 20 sn) gelmezse gösterge "GPS bilgisi kesildi" yazar.
- **Gerçek uçuşta takip durumu yalnız "açık / kapalı":** PX4 bugün iç durumu MAVLink ile yollamıyor. Gösterge bunu açıkça yazar,
  tahmin yürütmez.
- Varsayılan Değerler düzeni değişmez; iki gösterge "✎ Düzenle" listesinden eklenir.

## Varsayımlar

- m24 kapsamında takip durumunu yollayan yeni bir MAVLink mesajı planlanıyor. Yazılınca gerçek uçuştaki gösterge ona bağlanır.

## Kapsam dışı

- PX4 kodu, takip modu, OSD.

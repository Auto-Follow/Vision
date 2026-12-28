# Sonuç (28.12.2026)

Şüphe doğruymuş. Bellek denetimli derlemede, düzeltmeden önce iki yeni test de düştü: zaman çizgisi okuyucusu düzenli ifadede
çöktü, ULog okuyucusu silinmiş tabloyu okudu. Düzeltmeden sonra ikisi de geçiyor.

- Bölüm satırı elle okunuyor. Eski okuyuşla 703 gerçek kaydın 7829 olayında karşılaştırıldı: 1489 bölüm, fark yok.
- ULog'un iki tablosu sabit dizi oldu.
- İki yeni test yalnız bellek denetimli derlemede bir şey sınar; olağan derlemede atlanır (Kayıtlar okuyucusunun testi gibi).

**Denenmeyen:** gerçekten takılan bir harici disk.

**Testler:** arayüz 345, hepsi geçti. Python kodu değişmedi.

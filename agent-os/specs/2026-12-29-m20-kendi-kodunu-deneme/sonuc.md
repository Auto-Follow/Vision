# Sonuç (29.12.2026)

Dört iyileştirme de çalışıyor. Penceresiz, gerçek sim ve gerçek zincirle, bilerek bozulmuş bloklar takılarak denendi
(`Follow/3_m06_Simulasyon/Deneme/2026-12-29-kendi-kodunu-deneme/canli.py`):

| Blok | Kartta görünen |
|---|---|
| Takarken hata veren | "Takılmadı: 1_takarken_hata.py satır 8: IndexError: tuple index out of range · eski blok çalışmayı sürdürüyor" |
| Yalnız gerçek karede hata veren | DURUM'da "algılayıcı: 2_calisirken_hata.py satır 8: ValueError: ..." |
| Kutuyu ~36 piksel aşağıda veren | IoU 0,52 ve 0,55 (iki koşu); kutunun metrik satırı turuncu, kartta nedeni |
| Doğru blok | Uyarı yok (IoU 0,64 ve 0,69; ilk 30 saniyede bir önceki bloğun kareleri de sayılır) |

- Zincirin ret cevabı kartta bir kez yazıyor (`scenario_chain_late_answer_other_file`).
- Karşılaştırma hangi sırayla seçilirse seçilsin eskiden yeniye gidiyor (`scenario_records`, `scenario_record_options`).

**Bu arada bulunan:** sözcük testi, aynı gün eklenen GPS ipucundaki "yükseklik" sözcüğünü yakaladı; arayüzün her yerindeki gibi "Altitude" oldu.
GPS işi birleştirilirken bu Python testleri koşulmamıştı.

**Denenmeyen:** çok uzaktaki insanda iyi bir modelin IoU'su.

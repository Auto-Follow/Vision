# Sonuç (28.12.2026)

Aynı canlı simde sırayla eski, yeni, yine eski arayüz (penceresiz, 1920×1080, zincir ve Follow Target açık, insan rotada).

| Bir yenilemenin süresi (ortanca / %95) | eski | yeni | eski (yine) |
|---|---|---|---|
| Uçuş | 5,6 / 7,4 ms | **0,4 / 1,6 ms** | 4,8 / 6,2 ms |
| Bloklar | 6,0 / 8,2 ms | **3,8 / 6,0 ms** | 5,4 / 7,8 ms |

- Yenileme saniyede 5 kez çalışıyor. Uçuş görünümünde neredeyse bütünüyle kalktı, Bloklar'da yaklaşık üçte biri azaldı.
- **Arayüzün toplam işlemci yükünde ayırt edilebilir bir fark yok:** Uçuş'ta yeni %66, eski %67 ve %72; Bloklar'da yeni %72, eski %72 ve %73. Yükün büyük kısmı görüntünün çizilmesi. Kazanç, pencerenin tek seferde daha kısa meşgul olması.
- Pencere gecikmesinin %99'u yeni 7,7–8,3, eski 9,0–11,9 ms; tek koşu olduğu için kesin sayılmaz.

**Koşul:** güçlü ekran kartı yok, sim gerçek zamanın 0,60–0,66'sında. Sayılar yalnız kendi aralarında karşılaştırılır; 26.12'nin 8–15 ms'siyle değil. Kart gelince `sirayla.sh` ile yeniden ölçülecek.

**Testler:** 327 (yeni: `scenario_refresh_load`; eski sürümde 4 denetimi düşüyor). Beş senaryo kutuları Bloklar ekranda değilken okuyordu; denetimden hemen önce Bloklar'a geçiyorlar, beklenen değerler aynı.

Betik: `Follow/3_m06_Simulasyon/Deneme/2026-12-28-yenileme-yuku/canli_olc.py`.

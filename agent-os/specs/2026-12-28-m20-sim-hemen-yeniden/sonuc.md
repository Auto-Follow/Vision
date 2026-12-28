# Sonuç (28.12.2026)

"Simi aç", kapanan simin yardımcıları hâlâ çalışıyorsa onları durduruyor, bitince yenilerini başlatıyor. Olaylar'da "Kapanan simin
yardımcıları durunca yenileri başlar" yazıyor. Eski simin kapanış sayacı yeni yardımcılara dokunmuyor.

**Gerçek simle deneme** (başsız; PX4 kapatıldı, düğme gelir gelmez "Simi aç", ikinci PX4 8 sn sonra):

| | Eski arayüz | Yeni arayüz |
|---|---|---|
| Gazebo da hemen kapandı ("Gazebo'yu kapat" ya da çökme) | yeni sim 0 yardımcıyla kaldı | üçü de çalışıyor, köprü ve kamera canlı |
| Yalnız PX4 penceresi kapandı | sorun yok | sorun yok |

Yani hata yalnız ilk yolda görülüyordu. İkincisinde Gazebo ~5 sn daha açık kalıyor, düğme o sürede "Simi aç" olmuyor; yardımcılar da o
arada duruyor.

**Yan değişiklikler**
- 5 sn'de durmayan yardımcının uyarısı artık "yeniden başlatılmadı" diyor (eskisi "yeni ayarla başlatılmadı"): iki durumda da geçerli.
- `test_sim_helpers`'in her durumu ayrı test oldu, aynı anda koşuyorlar (tek başına ~50 sn yerine ~17 sn). Durumlar kaynaktan okunuyor.
- Kapanıp hemen (5 sn içinde) yeniden açılan simde açık zincire de Ctrl+C gitmez. Bu, açık zincirle denenmedi.

**Testler:** arayüz 363 (345 + yeni birim testi ve senaryo, bölünen durumlarla), zincir 534; hepsi geçti.

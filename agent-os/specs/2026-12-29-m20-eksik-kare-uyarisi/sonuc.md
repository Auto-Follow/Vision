# Sonuç (29.12.2026)

Uyarı Kayıtlar'da ve oynatmada çıkıyor. Penceresiz, gerçek zincirle ve üç gerçek kayıtla denendi
(`Follow/3_m06_Simulasyon/Deneme/2026-12-29-eksik-kare-uyarisi/canli.py`):

| Kayıt | Eksik kare | Uyarı | Oynatmada (kare 701) gerçek kutu |
|---|---|---|---|
| 2026-12-05_14-03-39 | %14,2 | var | insanın üstünde değil, yaklaşık iki insan boyu aşağıda |
| 2026-12-05_04-21-48 | %0,4 | yok | insanın üstünde |
| 2026-12-01_23-23-55 | %5,5 | var | oynatılmadı, yalnız Kayıtlar'daki notuna bakıldı |

- Senaryo: `scenario_replay_missing_file` (eksik kareli üçüncü deneme test sırasında üretilir). Arayüz testleri 370/370; zincir testleri 538 geçti,
  2 atlandı (Ultralytics ve Hailo bu bilgisayarda yok).
- Gecikmenin kendisi düzelmedi; arayüz yalnız haber veriyor (Ö8'in ikinci kısmı, onaylanmadı).
- %0,4 ile %5,5 arasında gerçek kayıt yok; eşik (%2) o aralıkta denenmedi.

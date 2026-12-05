# Uygulama notları — 2026-12-05-m00-pi-deploy

Her görev grubu bittiğinde o gruptaki kararlar, gerekçeler, test sonuçları ve sorunlar buraya eklenir (kural 11). Grup 13 bu dosyayı toparlar.

## Görev Grubu 1 — Deploy aracının Pi tarafı (`pi/deploy/pi_tarafi.py`)

Commit: `9e5259b`. Tam kontrol: 19 passed (grubun 14 testi + mevcut 5).

### Kararlar

- **Çıkış kodları 10–20.** 1 ve 2, Python'un kendi hata kodlarıyla karışmasın diye kullanılmadı. Laptop aracının kodları (Grup 2) bu aralık ve SSH'nin 255'i dışında kalmalı.

  | Kod | Durum | `sonuc=` |
  |---|---|---|
  | 0 | TAMAM | `TAMAM` |
  | 10 | pytest başarısız (Pi yeni commit'te kalır) | `FAIL` |
  | 11 | argüman hatası | `DURDU:arguman` |
  | 12 | klasör var ama depo kökü değil | `DURDU:depo_degil` |
  | 13 | origin farklı | `DURDU:origin_farkli` |
  | 14 | Pi çalışma ağacı kirli | `DURDU:agac_kirli` |
  | 15 | commit Pi'de yok | `DURDU:commit_yok` |
  | 16 | git komutu başarısız | `DURDU:clone_basarisiz` / `fetch_basarisiz` / `status_basarisiz` / `checkout_basarisiz` |
  | 17 | venv oluşturulamadı | `DURDU:venv_kurulamadi` |
  | 18 | pip başarısız | `DURDU:pip_kurulamadi` / `DURDU:editable_kurulamadi` |
  | 19 | import kontrolü başarısız | `DURDU:import_hatasi` |
  | 20 | beklenmeyen hata | `DURDU:beklenmeyen_hata` |

- **Argümanlar:** `python3 - <sha> <ref> [<klon_adresi>]`. SHA tam 40 hex olmalı (değilse 11). `--help` log'a satır yazmaz.
- **Log satırı:** `no=0001 saat=<ISO, saniye, saat dilimli> sha=... ref=... req=degisti|ayni|kurulamadi|- pytest=passed:N,failed:N,skipped:N,errors:N python=<sürüm> sonuc=...`
  - Bilinmeyen alan `-`; pytest özeti okunamazsa `pytest=ayristirilamadi`.
  - `errors` alanı eklendi: toplama hatasında `failed:0` görünüp yanıltmasın diye.
  - Son satırdaki `no=` okunamazsa sıra no "satır sayısı + 1".
- **Pip hatası durdurur** (kod 18, `req=kurulamadi`, hash saklanmaz). Spec "durur" demiyordu; eksik bağımlılıkla test çalıştırmamak için seçildi.
- **pytest çıkış kodu sıfır değilse FAIL** ("no tests ran", kod 5, dahil).
- **Requirements hash'i** `.venv/auto-follow-requirements.sha256` dosyasında; dosya adı + içerik, ada göre sıralı; checkout'tan sonraki `requirements/` klasöründen hesaplanır.
- venv `sys.executable -m venv --system-site-packages` ile (SSH'de sistem `python3`).
- Kirli ağaç kontrolü `git status --porcelain --untracked-files=normal` (Pi'deki git ayarı izlenmeyenleri gizleyemesin).
- Origin karşılaştırmasında sondaki `/` ve `.git` atılır.
- Alt süreçler stdin kapalı, `GIT_TERMINAL_PROMPT=0`, `PYTHONUNBUFFERED=1`; çıktı satır satır akar.
- Beklenen sürümler sabit: `BEKLENEN_NUMPY = "2.4.6"`, `BEKLENEN_OPENCV = "5.0.0"`. Kural 4 gereği sürüm değişirse `pi_tarafi.py` de güncellenir.

### Denemeler

- Git adımları yerel bir bare kopyayla gerçek git üzerinden denendi (pip, venv, pytest sahte): clone, temiz/kirli ağaç, olmayan commit, farklı origin, argüman hatası, iki kez TAMAM (`req=degisti` sonra `req=ayni`).
- `python -I -S - --help` ile stdin'den, site-packages olmadan çalıştığı test edildi.

### Açık noktalar

- `requirements/pi-test.txt`'den önceki commit'ler bu araçla deploy edilemez (pip adımı 18 ile durur). Spec'e not düşülmesi gerekebilir.
- Pi'deki pytest Grup 8'in Hailo duman testini de çalıştırır; servis Hailo'yu tutarken bu test `skip` etmeli.
- argparse'ın kendi hata mesajları İngilizce; log'a yalnızca `DURDU:arguman` yazılır.

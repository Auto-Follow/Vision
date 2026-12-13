# mavlink-router (Pi ↔ Pixhawk mesaj dağıtıcısı)

Pixhawk'ın TELEM2 kablosunu yalnız **mavlink-router** açar. Router gelen MAVLink mesajlarını Pi'deki programlara dağıtır, programların mesajlarını da Pixhawk'a iletir. Böylece birden çok program aynı kabloyu birbirini bozmadan kullanır.

Kaynak: çatı repodaki ICD spec'i `agent-os/specs/2026-12-08-m04-m05-pi-pixhawk-icd/spec.md` (Bölüm 2, 6.6, 7.4). Sürüm: **mavlink-router v4** (`42529d55b6`), kaynaktan derlenir.

## Dosyalar

| Dosya | Ne işe yarar |
|---|---|
| `main-pi.conf` | Pi ayarı. PX4 ucu seri hat: `/dev/ttyAMA0`, 921600 baud |
| `main-sitl.conf` | Laptop ayarı (Gazebo SITL). PX4 ucu UDP 14540 |
| `mavlink-router.service` | Pi'de sistem servisi: açılışta başlar, çökerse 1 s sonra yeniden başlar |
| `kur.sh` | Pi'de router'ı derler, ayarı ve servisi kurar |

İki ayar dosyası arasındaki **tek fark PX4 ucudur**. Program uçları ikisinde de aynıdır:

| Port (127.0.0.1) | Program | compid |
|---|---|---|
| 14601 | algılama/gönderici (test göndericisi de bunu kullanır) | 191 |
| 14602 | OSD | 157 |
| 14603 | kayıt | 155 |
| 14604 | bench / hata ayıklama | 25 |

Router bu portlara **kendisi gönderir**; program o portta dinler (pymavlink: `udpin:127.0.0.1:1460x`). Hiçbir program 14540'a ya da seri porta doğrudan bağlanmaz.

PX4'e yalnız şu mesaj türleri geçer (çıkış süzgeci): HEARTBEAT (0), PARAM_REQUEST_READ (20), COMMAND_LONG (76), TIMESYNC (111), DEBUG_FLOAT_ARRAY (350). Süzgeç `COMMAND_LONG`'un içindeki komutu ayıramaz; "yalnız akış hızı komutu" kuralına programlar kendileri uyar.

## Laptopta (SITL)

Router'ı bir kez derleyip kurun: `Autopilot/tez/env/VERSIONS.md` → "mavlink-router". Sonra üç terminal açın:

```bash
# 1) PX4 SITL
cd ~/Desktop/Projects/Auto-Follow/Autopilot && make px4_sitl gz_x500
# 2) Router
cd ~/Desktop/Projects/Auto-Follow/Vision && mavlink-routerd -c pi/mavlink-router/main-sitl.conf
# 3) Test programı (örnek: bench ucunu 10 s dinle)
cd ~/Desktop/Projects/Auto-Follow/Vision && .venv/bin/python -m vision.icd_dogrulama dinle --port 14604 --sure 10
```

## Raspberry Pi 5'te

```bash
bash ~/Desktop/Projects/Auto-Follow/Vision/pi/mavlink-router/kur.sh
systemctl status mavlink-router      # active (running) olmalı
journalctl -u mavlink-router -f      # günlük
```

`kur.sh` UART ayarına (`/boot/firmware/config.txt`) dokunmaz. Adım adım doğrulama ve sonuç formu çatı repodadır: `agent-os/specs/2026-12-08-m04-m05-pi-pixhawk-icd/ekip-dogrulama/`.

## Test programı

`python -m vision.icd_dogrulama` üç alt komut içerir (`--help` ile açıklamaları):

- `gonder`: 14601'den 10 Hz örnek `KISI_BRG` (TV1) ve 1 Hz heartbeat gönderir.
- `dinle`: bir portta gelen mesajları kaynağa ve türe göre sayar.
- `zaman-olc`: TIMESYNC gidiş-dönüş süresini ölçer, hat gecikmesini tahmin eder (D14 Aşama 1).

`gonder` ve `zaman-olc` aynı anda çalıştırılmaz: ikisi de gönderici rolündedir ve 14601'i kullanır.

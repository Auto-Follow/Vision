# Kumanda stickleri paneli (yalnız sim)

**İstek (Ahmet, 29.12):** QGC'deki sanal kumanda gibi stickler arayüze de eklensin; yalnız simülasyon için, gerçek uçuş için değil. Hold,
Mission ve AUTO FOLLOW sürerken stickle dokununca aracın tepkisi gözlensin.

Köprü tarafı: Autopilot `agent-os/specs/2026-12-29-m06-kumanda-stickleri`.

## Ne yapılacak

1. Uçuş ekranının alt bölümünde yeni sekme: **Kumanda** (☰ Paneller'den açılır, başta kapalı). Yalnız simde vardır.
2. İki stick, QGC'deki gibi Mode 2: solda throttle (yukarı/aşağı) ve yaw, sağda pitch (yukarı = ileri) ve roll. Fareyle sürüklenir, bırakınca
   ortaya döner.
3. "Stickler kapalı / açık" düğmesi. Açıkken değerler saniyede 20 kez köprüye gider (`sticks` isteği). Kapalıyken hiçbir şey gitmez.
4. Panelde yazanlar: yollanan dört değer, PX4'ün kabul ettiği dört değer (Dron mesajının `manual_control`'ü) ve o anki uçuş modu.
   - Stickler açık ama PX4 almıyorsa nedeni yazar (köprü yok; eski köprü; başka kumanda).
   - Stickler kapalıyken PX4 başka bir kumanda alıyorsa "QGC'nin sanal kumandası açık" uyarısı çıkar: PX4 önce geleni dinler.
5. Motorlar çalışırken kapatmak onay ister: PX4 bunu kumanda kopması sayar ve failsafe başlatır.
6. Gerçek uçuş kipine geçince ve sim kapanınca stickler kendiliğinden kapanır. Köprü susunca kapanmaz, nedeni yazar: kısa bir duraklama
   uçuşta kumandayı koparmasın.

## Varsayımlar

Throttle da bırakınca ortaya döner (Position ve Hold'da orta = yükseklik sabit). Gerçek kumandada throttle çoğu zaman bırakıldığı yerde kalır.

## Kapsam dışı

Takılı gerçek bir kumanda ya da oyun kolu, klavyeyle stick, düğmeler.

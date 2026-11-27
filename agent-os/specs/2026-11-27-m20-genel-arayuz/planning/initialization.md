# Başlangıç fikri: m20 — Genel arayüz (simde ve gerçek uçuşta)

Yol haritası maddesi: **m20** ("Yer istasyonunda takip bilgisinin izlenmesi"). Dal `ozellik/m20-genel-arayuz`, PR
başlığı `[M20] Genel arayüz (sim ve gerçek uçuş)`. Kapsam, yer (H5) ve yığın kararı: `karar.md` (taslak klasörünün
kökünde; repoya taşınırken bu spec'in `planning/` klasörüne kopyalanır).

## Fikrin kaynağı (aynen)

Hüseyin'in 23.11.2026 toplantısı (Ahmet'in aktardığı sözler, `Follow/devir.md` bölüm 000):

> Simülasyon arayüzündeki bazı panelleri istersem kapatıp açabiliyor olmak istiyorum. [...] Mimarideki, stackdek,
> diyagramdaki, döngüdeki her bir kısmı bir blok olarak düşün, istersen arayüzde bile bu şekilde kullanabilirsin, nasıl
> basit olacağını düşünüyorsan iyice düşün ve öyle yap. Bu blokları istediğim zaman alternatifleriyle değiştirebiliyorum
> gibi düşün. [...] Arayüzde model yükle diye bir seçeneğine bastığımda istediğim bir modeli seçip içine yükleyip
> kullanabilmem iyi olur. Modeldeki confidence yüzdesi değerini değiştirebilmek iyi olabilir. Bu dediklerimin hepsi
> uygulanması kolay ve basit olmalı mesela arayüz üzerinden tıklayıp ubuntudaki dosya gezgini üzerinden bir dosyaya
> tıklayıp seçmek gibi. Bu arada yapacağımız arayüz genel arayüz olacak, istersem gerçek uçuşta istersem simülasyon için
> kullanabilmeliyim. Arayüz şu an biraz karmaşık görünüyor, gerekli olmayan bazı paneller başta default olarak kapalı
> gelip sonra istersem açabildiğim bir yapı olabilir. Bir de v4 gibi biraz daha basit görünümlü olması iyi olur. Şöyle
> düşün her şeyi arayüz üzerinden yapabileceğim ve arayüzün kullanımı çok basit olmalı, herkese uygun olmalı. [...]
> Ulog, video kaydı vb. aklıma gelmeyen birçok kayıt dosyaları olmasını istiyorum. Tüm bu kayıtların kolay bir şekilde
> bir insan tarafından incelenebilir ve başka kayıtlarla karşılaştırılabilir olmasını istiyorum. [...] Ayrıca ben mesela
> px4_sitl üzerinden commander takeoff, commander land gibi kısa komutlarla zaten istediğim şeyleri yapabiliyorken neden
> ayrı bir terminalde sim-in, sim-kalk diyeyim ki çok saçma. [...] İstediğimde gazebodaki insanın boyunu değiştirebilmek
> mantıklı olabilir yani insanı değiştirmek.

## Kısa tanım

Yer bilgisayarında (Ubuntu 24.04 laptop) çalışan **tek bir yerel pencere uygulaması**: simde ve gerçek uçuşta aynı
arayüz, üst şeritte **Simülasyon | Gerçek uçuş** seçimiyle. Dronun kamerasını, takip bilgisini (algılama kutuları,
seçilen hedef, yön, durum) ve PX4'ün durumunu tek ekranda gösterir; panelleri açılıp kapanır, gereksizleri başta kapalı
gelir, düzen hatırlanır. **Bloklar** paneli Vision zincirinin bloklarını ve yön/konum kaynaklarını gösterir ve
değiştirir: "Model yükle…" Ubuntu'nun kendi dosya penceresini açar, güven eşiği kaydırıcıyla canlı değişir. Simde simi
açar ve kapatır (standart `make px4_sitl …` komutuyla, insanın boyu seçilerek), kalkış / iniş / mod düğmeleri (PX4'ün
kendi `commander` komutu), rota ve klavye ile insanı yürütür, denemeyi kaydeder ve kayıtları karşılaştırır.

Arayüz **yalnız önyüzdür**: hiçbir programın sahibi değildir, blok kodunu içine almaz, uzun komut göstermez. Çökse de
sim, dron, zincir ve kayıt sürer; her işin terminalde kısa bir karşılığı vardır.

## Dayanaklar

- Tasarım: `Follow/m06_Bloklar_ve_Arayuz_Tasarimi.pdf` Bölüm 1 (istek tablosu), 2–3 (bloklar, takas, gölge kipi,
  güvenlik), 7 (kayıt), 8 (arayüz), 9 (insan boyu), 10.3 (H1–H16), 11 (yapım sırası).
- Kararlar: `Follow/3_m06_Simulasyon/Bloklar_Arastirmasi/kararlar.md` K1, K5, K6, K7, K9.
- Araştırma: `Bloklar_Arastirmasi/a4_arayuz/rapor.md` (+ `v11a/`, `v11b/` taslakları).
- Prototip: `Bloklar_Arastirmasi/u1_arayuz_iskelet/` (Qt Quick 5.15.13 iskeleti, `rapor.md`, `ekran/`, kasmama ölçümü).
- Eski panel tasarımı: Autopilot `ozellik/m06-sim-v2` `agent-os/specs/2026-11-16-m06-sim-v2/panel.md` (v10).
- Komşu taslaklar: `Deneme/vision_zinciri_spec/` (m12, m08, m11), `Deneme/kayit/spec_md_notu.md` (k2),
  `Deneme/insan_boyu/rapor.md` (b1), kt'nin `sim_kutu_paylas`'su (`deney/m06-sim-kutu`).

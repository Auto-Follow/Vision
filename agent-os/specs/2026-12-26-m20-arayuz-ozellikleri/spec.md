# Arayüz özellikleri

Yol haritası m20 (arayüz). Sim tarafı: Autopilot `agent-os/specs/2026-12-26-m06-rota-kaliplari/`. Kaynak: ekibin ve arayüz sorumlusunun birikmiş istekleri.

## Ne yapılacak

1. **Rota paneli:** kalıp seçme (ad + boyut), kendi rotaların listede görünmesi, kalan süre, bölüm çubuğunda sürükleyip bölümün içinden başlatma.
2. **Üstten görünüm:** insanın yürüyeceği yol (rota çizgisi, kalan kısmı belirgin).
3. **Kamera:** "Kareyi kaydet (PNG)".
4. **Vision zinciri kartı:** Gecikme, Her N kare ve Görünen eşiği kaydırıcıları (zincir bunları çalışırken alıyor: `vision_ayar`).
5. **Oynatma:** telemetrinin kayıtta olan değerleri ULog'dan okunur; "kayıtta yok" yalnız gerçekten olmayana yazılır.
6. **Küçükler:** "Şablondan başla" her basışta yeni dosya açmasın; hız okunun sayısı iki satıra bölünmesin; eski terminal günlükleri birikmesin; klavye panelinde hız.
7. **Kararsız testler:** yük altında ara sıra düşen testlerin nedeni.

## Sınırlar

- Beğenilen düzen değişmez: yeni denetimler var olan panellerin içine girer, panel ve sekme eklenmez.
- Pencere iş parçacığına yeni sürekli iş eklenmez (hız ölçümü: `refreshPipeline`).
- Sonraya: Model yükle'de sınıf seçimi (ekibin modeli belli olunca), Karşılaştır'da video seçenekleri, kayıttan oynatmayı başka tarifle açmak, Durum'da ekran kartı kalemi.

## Bitti sayılması için

Her özelliğin testi var, ekran görüntüsüyle bakıldı, küçük pencerede de sığıyor; canlı simde bir kez kullanıldı.

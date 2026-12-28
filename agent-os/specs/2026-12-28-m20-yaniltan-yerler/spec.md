# Arayüzün yanıltabildiği beş yer (m20)

**Neden:** eski incelemelerde bulunup açık kalan küçük kusurlar. Ortak yanları: ekranda yazan, o an doğru olmayabiliyor.

## Gereksinimler

1. **Takılı kalan "iki bağlantı":** USB çekilince, kayıplı ve hızlı telsizde gösterge dakikalarca "iki bağlantı" diyebiliyor ve yüzdeyi yüksek gösterebiliyor (inceleme bulgusu B5, prototiple görüldü). Bağlantı teke inince en geç ~10 sn'de teke dönmeli; susmuş bağlantının yüzdesi "iyisi" diye gösterilmemeli. Gerçekten iki bağlantı varken ve baştan beri tek bağlantıdayken sonuç değişmemeli.
2. **Aynı numarada iki araç:** Durum'da "Uçuş modu" ve "Motorlar" yeşil kalmamalı; hangi aracın değeri olduğu bilinmediği yazılmalı.
3. **Ground truth kutusu kesilince:** İnsanı bul bloğu simin gerçek kutusunu kullanırken `sim_kutu_paylas` çalışmıyorsa Durum uyarmalı.
4. **Eski simin cevabı:** PX4 kapanınca "Follow Target: PX4 kabul etti" silinmeli.
5. **Yazılar:** hedef yokken Gecikme bloğunun girdisi "yön" dememeli; süreç adında dosya yolunun tamamı yerine dosyanın (kayıttan oynatmada denemenin) adı yazmalı.

Zincirde ve sim programlarında değişiklik yok.

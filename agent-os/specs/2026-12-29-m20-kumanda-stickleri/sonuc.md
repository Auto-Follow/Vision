# Sonuç (29.12.2026)

Uçuş ekranının altında **Kumanda** sekmesi: iki stick, açma düğmesi, yollanan ve PX4'ün aldığı değerler. Penceresiz, gerçek PX4 ve Gazebo ile
üç uçuşta denendi (`Follow/3_m06_Simulasyon/Deneme/2026-12-29-kumanda-stickleri/canli.py hold | oto | af`):

| Uçarken | Stick | PX4 ne yaptı |
|---|---|---|
| Hold | ani %30 ileri | Position'a geçti, dron ileri gitti; bırakınca durdu, Position'da kaldı |
| Hold | ani %2 ve %4 | Hold'da kaldı |
| Hold | ani %6 ve %10 | Position'a geçti |
| Hold | saniyede %5 ile yavaşça %30'a | Hold'da kaldı, dron kımıldamadı |
| Mission (4,7 m/s) | ani %30 ileri | Position'a geçti, görev bırakıldı |
| AUTO FOLLOW (TAKİP) | saniyede %5 ile yavaşça %20'ye | AUTO FOLLOW sürdü |
| AUTO FOLLOW (TAKİP) | fareyle sürükleme (%48) | Position'a geçti; modu yeniden seçince takip sürdü |
| Hold ve AUTO FOLLOW | stickler kapatıldı | "Failsafe activated: entering Hold for 5 seconds", sonra Return |

PX4 stickin ne kadar değil ne kadar **hızlı** oynadığına bakar (`COM_RC_STICK_OV`, varsayılan %30/sn). Bu yüzden ani ama küçük bir dokunuş
(%6) modu bıraktırır, büyük ama yavaş bir hareket bıraktırmaz. Yavaş hareket otomatik modda drona hiç etki etmez.

**Her satır bir kez denendi**; sayılar kesin sınır değildir (%4 ile %6 arası denenmedi).

**`oto` uçuşundaki AUTO FOLLOW kısmı sayılmaz:** görevden sonra insan görüntüde olmadığından mod kendisi Hold'a döndü. AUTO FOLLOW satırları
`af` uçuşundandır.

**Kararlar**
- Köprü susunca stickler kapanmaz, nedeni panelde yazar: kısa bir duraklama uçuşta kumandayı koparmasın.
- Motorlar çalışırken kapatmak onay ister, çünkü PX4 kumanda koptu sayar.

**Denenmeyen:** gerçek QGC'nin sanal kumandasıyla aynı anda kullanım (uyarısı yalnız sahte köprüyle sınandı) ve arayüz uçuşta kapanırsa ne
olduğu (koda göre kumanda kopmasıyla aynı).

**Testler:** 367, hepsi geçti.

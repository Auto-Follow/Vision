# Sim kapanır kapanmaz yeniden açılınca yardımcılar

## Amaç
Sim kapandıktan sonraki birkaç saniyede "Simi aç"a basılırsa yeni sim yardımcısız kalıyor (köprü, Ground truth, Konum kaynağı):
- "Simi aç" anında eski yardımcılar hâlâ çalıştığı için yenileri başlatılmıyor ("zaten çalışıyor").
- Hemen ardından eskiler duruyor: arayüzün 5 sn'lik Ctrl+C'siyle ya da PX4'süz 10 sn dolunca kendiliğinden.

Kullanıcı bunu kartların boş kalmasından anlıyor ve yardımcıları elle başlatması gerekiyor.

## Kapsam
- `SimHelpers::startAll()` ("Simi aç"): kapanan simin yardımcıları hâlâ çalışıyorsa durdurulur, bitince yenileri başlatılır.
- `HelperWatch`: yeni sim açılınca eski simin kapanış sayacı bırakılır; yeni başlatılanlara Ctrl+C gitmez.
- Kapsam dışı: "Simi kapat" düğmesi (yardımcıların durmasını zaten bekliyor); terminalden açılmış ve simi kapanmamış yardımcı
  (eskisi gibi ikincisi başlatılmaz).

## Kararlar
- Eskiyi sürdürmek yerine yeniden başlatmak: eski yardımcı PX4'süz 10 sn sonra kendisi durur, yeni PX4 ise daha geç gelebilir.
- Var olan "durdur, bitince başlat" yolu kullanılır (Konum hatası seçimi böyle çalışıyor). 5 sn'de durmayan için ikincisi açılmaz,
  Olaylar'a yazılır.

## Test
Önce düşen testler (`test_sim_helpers`): kapanıştan sonraki 5 sn içinde ve Ctrl+C yollandıktan hemen sonra "Simi aç". Sonra gerçek sim.

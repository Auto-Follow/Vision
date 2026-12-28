#!/bin/sh
# Runs a scenario whose last step is "Uygula" of Arayüz ölçeği (Ayarlar) and checks what the interface did after its
# window closed: the stand-in restarter (samples/bin/sahte_yeniden_baslat, given with --yeniden-baslatici) was started
# with the interface's own arguments, and the chosen scale is in the layout file. A failed scenario step fails it too.
#   restart_check.sh <record file> <layout file> <line expected in the layout file> -- <interface> [arguments...]
record="$1"
layout="$2"
line="$3"
shift 4
rm -f "$record"
AF_RESTART_RECORD="$record"
export AF_RESTART_RECORD
"$@" > "$record.cikti" 2>&1
rc=$?
cat "$record.cikti"
[ "$rc" -eq 0 ] || { echo "BAŞARISIZ: arayüzün çıkışı $rc"; exit 1; }
grep -q "BAŞARISIZ" "$record.cikti" && exit 1
n=0
while [ ! -s "$record" ] && [ "$n" -lt 50 ]; do
	sleep 0.1
	n=$((n + 1))
done
[ -s "$record" ] || { echo "BAŞARISIZ: arayüz yeniden açılmadı (sahte yeniden başlatıcı çalışmadı)"; exit 1; }
shift 1
printf '%s\n' "$@" > "$record.beklenen"
cmp -s "$record.beklenen" "$record" || { echo "BAŞARISIZ: yeniden açılış başka argümanlarla:"; diff "$record.beklenen" "$record"; exit 1; }
echo "geçti: arayüz kapandıktan sonra aynı argümanlarla yeniden açıldı (sahte yeniden başlatıcı)"
[ "$(cat "$record.ortam")" = 1 ] || { echo "BAŞARISIZ: açılan arayüze yeniden açıldığı söylenmedi"; exit 1; }
echo "geçti: açılan arayüz yeniden açıldığını biliyor (önceki oturumdan kalanları sormaz)"
grep -qx "$line" "$layout" || { echo "BAŞARISIZ: ayar dosyasında '$line' yok"; exit 1; }
echo "geçti: ayar dosyasında $line"

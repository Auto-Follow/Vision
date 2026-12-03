#!/bin/sh
# Runs a scenario that shows the lines a user would copy into a terminal (record_purpose_terminal.json: the record
# window's and the event's) and gives each to bash, with history expansion on as in a terminal: sim_kayit must get the
# purpose as it was typed, in one word. What the interface itself started must have got it too (its log).
#   terminal_line_check.sh <the purpose> <log folder> -- <interface> [arguments...]
want="--amac=$1"
logs="$2"
shift 3
out="$logs.cikti"
mkdir -p "$(dirname "$out")"
"$@" > "$out" 2>&1
rc=$?
cat "$out"
failed=0
[ "$rc" -eq 0 ] || { echo "BAŞARISIZ: arayüzün çıkışı $rc"; failed=1; }
grep -q "BAŞARISIZ" "$out" && failed=1
check() { # <what> <the line>
	[ -n "$2" ] || { echo "BAŞARISIZ: $1 bulunamadı"; failed=1; return; }
	got=$(printf '%s\n' 'sim_kayit() { printf "%s\n" "$#" "$2"; }; sahte_sim_kayit() { sim_kayit "$@"; }' \
		'set -o history -o histexpand' "$2" | HISTFILE=/dev/null bash --norc --noprofile 2>&1)
	if [ "$got" = "$(printf '2\n%s' "$want")" ]; then printf 'geçti: %s terminalde aynı metni veriyor: %s\n' "$1" "$2"
	else printf 'BAŞARISIZ: %s terminalde başka şey veriyor: %s\nbeklenen:\n2\n%s\nolan:\n%s\n' "$1" "$2" "$want" "$got"; failed=1; fi
}
check "kayıt penceresinin satırı" "$(sed -n 's/^qml: Terminalde: //p' "$out")"
check "olaydaki satır" "$(sed -n 's/^qml: Kayıt başlıyor: \(.*\) (günlük .*/\1/p' "$out")"
if grep -rhqxF -e "sahte sim_kayit: deneme $want" "$logs"; then echo "geçti: arayüzün başlattığı sim_kayit metni olduğu gibi aldı"
else echo "BAŞARISIZ: arayüzün başlattığı sim_kayit'in günlüğünde metin yok ($logs)"; failed=1; fi
exit $failed

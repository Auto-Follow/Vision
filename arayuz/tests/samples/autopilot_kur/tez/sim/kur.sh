#!/usr/bin/env bash
# Stand-in for m06's tez/sim/kur.sh in the tests of "Simi aç"'s opening (sim_acilis, 06.12). The tests copy this folder
# into their work folder (a fresh copy every run); the copy's name says what it is:
#   *_yeniden  PX4 was built again: the airframe's link in the build folder is gone; kur.sh puts it back
#   *_bozuk    the same, but kur.sh fails (a plugin that does not build)
#   *_derlenmemis  PX4 was never built
# "--denetle --json" prints a setup check in m06's format (only the groups the sim needs), exit 1 with an error as the
# real one; without arguments it is kur.sh: some lines, ~1.5 s, then "kuruldu" in the copy (the next check is clean).
root="$(cd "$(dirname "$0")/../.." && pwd)"
case "$(basename "$root")" in
*_bozuk) mode=bozuk ;;
*_derlenmemis) mode=derlenmemis ;;
*) mode=yeniden ;;
esac
check() { # <group> <name> <status> <text> <details json>
	printf '{"group": "%s", "name": "%s", "status": "%s", "text": "%s", "fix": [], "details": %s}' "$@"
}
if [ "${1:-}" = --denetle ]; then
	build="$root/build/px4_sitl_default"
	airframe="$build/etc/init.d-posix/airframes/22001_gz_x500_kamera_35"
	if [ "$mode" = derlenmemis ]; then
		px4=$(check px4 px4_derlemesi error "PX4 derlenmemiş ($build yok ya da eksik): sim açılmaz, kur.sh çalışmaz." "{\"build\": \"$build\"}")
		links=$(check baglar "airframe 22001_gz_x500_kamera_35" error "airframe 22001_gz_x500_kamera_35: PX4'e tanıtılmamış ($airframe yok)" "{\"at\": \"$airframe\"}")
		error=1
	elif [ -e "$root/kuruldu" ]; then
		px4=$(check px4 px4_derlemesi ok "PX4 derlenmiş ($build)" "{\"build\": \"$build\"}")
		links=$(check baglar "airframe 22001_gz_x500_kamera_35" ok "airframe 22001_gz_x500_kamera_35: bu depoyu gösteriyor" "{\"at\": \"$airframe\"}")
		error=0
	else
		px4=$(check px4 px4_derlemesi ok "PX4 derlenmiş ($build)" "{\"build\": \"$build\"}")
		links=$(check baglar "airframe 22001_gz_x500_kamera_35" error "airframe 22001_gz_x500_kamera_35: PX4'e tanıtılmamış ($airframe yok)" "{\"at\": \"$airframe\"}")
		error=1
	fi
	commands=$(check kisa_komutlar kisa_komutlar error "yok: sim_kur (sınama: simin açılmasına engel değil)" "{}")
	printf '{"surum": 1, "repo": {"path": "%s"}, "checks": [%s, %s, %s], "counts": {}}\n' "$root" "$px4" "$links" "$commands"
	exit $error
fi
[ $# -eq 0 ] || { echo "sınama kopyası: yalnız --denetle --json ya da argümansız" >&2; exit 2; }
echo "PX4'e tanıtıldı: duz_alan.sdf"
echo "PX4'e tanıtıldı: 22001_gz_x500_kamera_35"
sleep 1.5
if [ "$mode" = bozuk ]; then
	echo "CMake Error at CMakeLists.txt:12 (find_package):"
	echo "  Could not find a package configuration file provided by \"gz-sim8\""
	echo "HATA: insan_hareket eklentisi derlenemedi"
	exit 1
fi
echo "derlendi insan_hareket"
touch "$root/kuruldu"
echo "bitti"

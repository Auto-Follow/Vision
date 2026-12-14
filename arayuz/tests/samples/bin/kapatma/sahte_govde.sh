# Body of the stand-ins of the easy shutdown's tests (05.12), sourced by the scripts beside it. Those are named as
# the real programs are, because the interface knows a program by its command line (process_finder.cpp), not by its
# short name: their own short name stays "bash" or the script's, so no lock check (^px4$, ^gz$) takes one for a real sim.
# Writes what happens to it into $AF_SAHTE_KLASOR/olaylar.txt ("<time> <name> <event> <pid>"), and leaves on Ctrl+C
# (SIGINT) or SIGTERM like the real ones; leaves by itself after 90 s, so a failed test leaves nothing running.
#   SAHTE_AD                     its name in olaylar.txt (set by the script that sources this)
#   AF_SAHTE_AD_BASKA=<name>     another name in olaylar.txt (one of another partition beside one of the run's own)
#   AF_SAHTE_INATCI=zincir,gz    names that do not leave on Ctrl+C (only SIGTERM stops them)
#   AF_SAHTE_GECIKME_<name>=1.5  seconds between Ctrl+C and leaving (sim_kayit writing its summary); 0.3 otherwise
[ -n "${AF_SAHTE_AD_BASKA:-}" ] && SAHTE_AD=$AF_SAHTE_AD_BASKA
sahte_log() {
	if [ -n "${AF_SAHTE_KLASOR:-}" ]; then
		printf '%s %s %s %s\n' "$(date +%s.%N)" "$SAHTE_AD" "$1" "$$" >> "$AF_SAHTE_KLASOR/olaylar.txt"
	fi
}
sahte_inatci=no
case ",${AF_SAHTE_INATCI:-}," in *",$SAHTE_AD,"*) sahte_inatci=yes ;; esac
eval "sahte_gecikme=\${AF_SAHTE_GECIKME_${SAHTE_AD}:-0.3}"
sahte_kesme() {
	sahte_log SIGINT
	[ "$sahte_inatci" = yes ] && return
	sleep "$sahte_gecikme"
	sahte_log cikti
	exit 0
}
trap 'sahte_kesme' INT
trap 'sahte_log SIGTERM; sahte_log cikti; exit 0' TERM
trap 'sahte_log SIGHUP' HUP
echo "sahte $SAHTE_AD: başladı ($*)"
sahte_log basladi
for _ in $(seq 450); do sleep 0.2; done
sahte_log sure_doldu

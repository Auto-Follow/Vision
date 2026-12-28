#!/usr/bin/env bash
# Two made-up git repositories for the Kurulum page's versions (rule 6: a trial's commits carry the same tez-* tag in
# Autopilot and in Vision), made at test time:   make_tag_repos.sh <samples/autopilot> <destination> <kind>
# <destination>/autopilot holds the stand-in kur.sh (the setup check still runs), <destination>/vision one file. Both
# have three commits on deney/ekip-denemesi, tez-deneme-1 on the first, and Autopilot PX4's own tez-base-1.17.0 on the last:
#   ayni       both on tez-deneme-2 (lightweight in Autopilot, annotated in Vision; Vision has tez-yalniz-v there too)
#   ilerde     tez-deneme-2 on the second commit of both
#   farkli     tez-deneme-2 on Vision's last commit, not in Autopilot
#   etiketsiz  no tag at all
#   eksik      Autopilot without a tag, Vision as in "farkli"
# The user's git settings are not read; the dates are fixed, so the commits are the same in every run.
set -eu
src="$1" dst="$2" kind="$3"
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1 GIT_AUTHOR_NAME=sinama GIT_AUTHOR_EMAIL=sinama@ornek \
	GIT_COMMITTER_NAME=sinama GIT_COMMITTER_EMAIL=sinama@ornek GIT_AUTHOR_DATE="2026-12-04T18:00:00+0300" \
	GIT_COMMITTER_DATE="2026-12-04T18:00:00+0300"
rm -rf "$dst"
mkdir -p "$dst/autopilot" "$dst/vision"
cp -R "$src/." "$dst/autopilot/"
echo "vision" > "$dst/vision/README.md"
tagged() { # <repository> <tag> <commit>: is this one tagged in this kind?
	case "$kind" in
	etiketsiz) return 1 ;;
	eksik) [ "$1" = vision ] ;;
	esac
}
for repo in autopilot vision; do
	g() { git -C "$dst/$repo" "$@"; }
	g init -q -b deney/ekip-denemesi
	for commit in 1 2 3; do
		echo "$repo $commit" > "$dst/$repo/sira.txt"
		g add -A
		g commit -q -m "commit $commit"
		if tagged "$repo"; then
			case "$kind $repo $commit" in
			*" 1") g tag -a tez-deneme-1 -m "eski deneme" ;;
			"ayni autopilot 3") g tag tez-deneme-2 ;;
			"ayni vision 3") g tag -a tez-deneme-2 -m "deneme"; g tag tez-yalniz-v ;;
			ilerde\ *\ 2 | "farkli vision 3" | "eksik vision 3") g tag -a tez-deneme-2 -m "deneme" ;;
			esac
		fi
	done
	if [ "$repo" = autopilot ] && [ "$kind" != etiketsiz ]; then g tag -a tez-base-1.17.0 -m "PX4"; fi
done

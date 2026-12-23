#!/bin/sh
# Runs a command with GStreamer's plugins but some, as on a computer without their packages (nothing is uninstalled):
#   gst_eklentisiz.sh <work folder> <plugin file names without lib and .so, comma separated> <command...>
work="$1"; hidden=",$2,"; shift 2
rm -rf "$work"; mkdir -p "$work/eklentiler"
for f in "$(pkg-config --variable=pluginsdir gstreamer-1.0)"/*.so; do
	name=$(basename "$f" .so); name=${name#lib}
	case "$hidden" in *,"$name",*) ;; *) ln -s "$f" "$work/eklentiler/" ;; esac
done
GST_PLUGIN_SYSTEM_PATH_1_0="$work/eklentiler" GST_REGISTRY_1_0="$work/kayit.bin" exec "$@"

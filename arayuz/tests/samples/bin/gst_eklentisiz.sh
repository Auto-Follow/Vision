#!/bin/sh
# Runs a command with GStreamer's plugins but one, as on a computer without its package (nothing is uninstalled):
#   gst_eklentisiz.sh <work folder> <plugin file name without lib and .so> <command...>
work="$1"; hidden="$2"; shift 2
rm -rf "$work"; mkdir -p "$work/eklentiler"
for f in "$(pkg-config --variable=pluginsdir gstreamer-1.0)"/*.so; do
	case "$f" in */lib"$hidden".so) ;; *) ln -s "$f" "$work/eklentiler/" ;; esac
done
GST_PLUGIN_SYSTEM_PATH_1_0="$work/eklentiler" GST_REGISTRY_1_0="$work/kayit.bin" exec "$@"

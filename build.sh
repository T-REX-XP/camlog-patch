#!/bin/sh
# Builds build/camera-log.zip, an addon for the BB10 root installer (/var/rootdata/installer):
# src/camlog.c compiled with the Native SDK 10.3.1's qcc, and addon/ (MANIFEST, init/start.sh, perms, trusted).
# Needs Docker; the SDK image is BB10_NDK_IMAGE (default yamsergey/bb10-ndk:0.6).
set -eu
ROOT=$(cd "$(dirname "$0")" && pwd)
IMAGE=${BB10_NDK_IMAGE:-yamsergey/bb10-ndk:0.6}
docker run --rm -v "$ROOT:/src" -w /src "$IMAGE" bash -c '
	source /root/bbndk/bbndk-env_10_3_1_995.sh >/dev/null
	set -eu
	qcc -Vgcc_ntoarmv7le -O2 -Wall -std=gnu99 -o addon/init/camlog src/camlog.c
'
mkdir -p "$ROOT/build"
rm -f "$ROOT/build/camera-log.zip"
(cd "$ROOT/addon" && zip -q -r "$ROOT/build/camera-log.zip" MANIFEST init)
unzip -l "$ROOT/build/camera-log.zip"

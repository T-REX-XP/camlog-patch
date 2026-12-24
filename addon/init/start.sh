#!/bin/sh
# Switches off the camera service's encrypted debug log, for every app that uses the camera (camlog-patch, README.md).
# Run in the background by the addon installer at install and at every boot once root is up. The library may be
# loaded only when the camera is first used, so this waits for it. A reboot, or a restart of the service, turns the log
# back on until this runs again.
DIR=$(cd "$(dirname "$0")" && pwd)
LOG=/var/log/installer.log
waited=0
while :; do
    OUT=$("$DIR/camlog" off 2>&1)
    RC=$?
    [ $RC -eq 2 ] || break
    [ $waited -gt 0 ] || echo "[CAMLOG] $(date) waiting: $OUT" >> $LOG
    waited=$((waited + 1))
    # Often at first: the install may be followed by a video call at once.
    if [ $waited -le 60 ]; then sleep 3; else sleep 60; fi
done
echo "[CAMLOG] $(date) $OUT" >> $LOG
exit $RC

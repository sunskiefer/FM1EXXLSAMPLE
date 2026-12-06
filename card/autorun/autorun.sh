#!/bin/sh
# SMPLFM1 - the FM1 engines on the Akai MPC Sample. Started by the firmware's script runner from the SD card
# (or by SampleBoot from mods/). Runs smplfm1/smplfm1.sh once per power-on as its own unit.
# This file is signed by autorun.check: do not edit.
D=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
[ -e /run/smplfm1.started ] && exit 0
: > /run/smplfm1.started
mkdir -p /run/smplfm1
cp "$D/smplfm1/smplfm1.sh" /run/smplfm1/smplfm1.sh 2>/dev/null || exit 0
if command -v systemd-run >/dev/null 2>&1; then
    systemd-run --unit=smplfm1 --no-block --property=Type=simple \
        /bin/sh /run/smplfm1/smplfm1.sh "$D" > /dev/null 2>&1 && exit 0
fi
setsid /bin/sh /run/smplfm1/smplfm1.sh "$D" > /dev/null 2>&1 &

#!/bin/sh
# FM1EXXLSAMPLE - the FM1 engines on the Akai MPC Sample. Started by the firmware's script runner from the SD card
# (or by SampleBoot from mods/). Runs fm1exxlsample/fm1exxlsample.sh once per power-on as its own unit.
# This file is signed by autorun.check: do not edit.
D=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
[ -e /run/fm1exxlsample.started ] && exit 0
: > /run/fm1exxlsample.started
mkdir -p /run/fm1exxlsample
cp "$D/fm1exxlsample/fm1exxlsample.sh" /run/fm1exxlsample/fm1exxlsample.sh 2>/dev/null || exit 0
if command -v systemd-run >/dev/null 2>&1; then
    systemd-run --unit=fm1exxlsample --no-block --property=Type=simple \
        /bin/sh /run/fm1exxlsample/fm1exxlsample.sh "$D" > /dev/null 2>&1 && exit 0
fi
setsid /bin/sh /run/fm1exxlsample/fm1exxlsample.sh "$D" > /dev/null 2>&1 &

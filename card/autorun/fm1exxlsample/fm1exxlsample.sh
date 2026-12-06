#!/bin/sh
# FM1EXXLSAMPLE start-up. $1 = the autorun folder on the SD card.
# 1. finds the FM1EXXLSAMPLE folder (engines, saves) at the card root, walking up from the autorun folder;
# 2. copies the program to RAM (the card is exFAT: no exec rights), stops the stock app, runs FM1EXXLSAMPLE;
# 3. if FM1EXXLSAMPLE cannot start or stops, the stock app starts again.
D=${1:?}
R=/run/fm1exxlsample
C=$D; S=
for i in 1 2 3 4 5; do
    [ -d "$C/FM1EXXLSAMPLE/engines" ] && { S="$C/FM1EXXLSAMPLE"; break; }
    C=$(dirname -- "$C")
done
exec > "${S:-$D}/fm1exxlsample-boot.log" 2>&1
echo "FM1EXXLSAMPLE start-up, autorun folder $D"
stock() { echo "$*: starting the stock app"; systemctl start ac50.service 2>/dev/null; exit 0; }
[ -n "$S" ] || stock "no FM1EXXLSAMPLE/engines folder on the card"
cp "$D/fm1exxlsample/fm1exxlsample" "$R/fm1exxlsample" && chmod 755 "$R/fm1exxlsample" || stock "could not copy the program"
echo "FM1EXXLSAMPLE folder: $S"
systemctl stop ac50.service 2>/dev/null
i=0
while pidof "MPC Sample" > /dev/null 2>&1 && [ $i -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
"$R/fm1exxlsample" "$S"
stock "FM1EXXLSAMPLE stopped (exit $?)"

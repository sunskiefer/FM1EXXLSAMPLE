#!/bin/sh
# SMPLFM1 start-up. $1 = the autorun folder on the SD card.
# 1. finds the SMPLFM1 folder (engines, saves) at the card root, walking up from the autorun folder;
# 2. copies the program to RAM (the card is exFAT: no exec rights), stops the stock app, runs SMPLFM1;
# 3. if SMPLFM1 cannot start or stops, the stock app starts again.
D=${1:?}
R=/run/smplfm1
C=$D; S=
for i in 1 2 3 4 5; do
    [ -d "$C/SMPLFM1/engines" ] && { S="$C/SMPLFM1"; break; }
    C=$(dirname -- "$C")
done
exec > "${S:-$D}/smplfm1-boot.log" 2>&1
echo "SMPLFM1 start-up, autorun folder $D"
stock() { echo "$*: starting the stock app"; systemctl start ac50.service 2>/dev/null; exit 0; }
[ -n "$S" ] || stock "no SMPLFM1/engines folder on the card"
cp "$D/smplfm1/smplfm1" "$R/smplfm1" && chmod 755 "$R/smplfm1" || stock "could not copy the program"
echo "SMPLFM1 folder: $S"
systemctl stop ac50.service 2>/dev/null
i=0
while pidof "MPC Sample" > /dev/null 2>&1 && [ $i -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
"$R/smplfm1" "$S"
stock "SMPLFM1 stopped (exit $?)"

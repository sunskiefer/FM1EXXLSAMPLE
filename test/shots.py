#!/usr/bin/env python3
"""README / poster pictures: FM1EXXLSAMPLE itself, run under QEMU in the MPC Sample 1.3.0.12 firmware's files with the
full card (same stand-ins as run_qemu_test.py), driven to each engine and screenshotted (the Sample's 320 x 240 screen).
Usage: sudo python3 shots.py ROOTFS CARD_DIR OUT_DIR"""
import os, re, subprocess, sys, threading, time
import numpy as np
from PIL import Image

ROOTFS, CARD, OUT = sys.argv[1], sys.argv[2], sys.argv[3]
HERE = os.path.dirname(os.path.abspath(__file__))
SHIM = os.path.join(HERE, "..", "build", "pcmshim.so")
os.makedirs(OUT, exist_ok=True)
T = os.path.join(ROOTFS, "tmp/smpltest")
SD = os.path.join(ROOTFS, "media/az01-internal-sd")
PADNOTE = [37, 36, 42, 82, 40, 38, 46, 44, 48, 47, 45, 43, 49, 55, 51, 53]
sh = lambda c: subprocess.run(c, shell=True, check=False)

sh(f"rm -rf '{T}' '{SD}'; mkdir -p '{T}/snd' '{SD}'; cp -r '{CARD}/.' '{SD}/'; rm -f '{SD}/FM1EXXLSAMPLE/last.txt'")
open(f"{T}/cards", "w").write(" 0 [I2S            ]: I2S\n 8 [Surface        ]: Surface\n")
open(f"{T}/fb0", "wb").write(b"\0" * 320 * 240 * 4)
open(f"{T}/snd/pcmC0D0p", "wb").close()
sh(f"cp '{SHIM}' '{T}/pcmshim.so'")
master, slave = os.openpty()
os.symlink(os.ttyname(slave), f"{T}/snd/midiC8D0")
for m in ("proc", "dev", "run"):
    sh(f"mountpoint -q '{ROOTFS}/{m}' && umount -R -l '{ROOTFS}/{m}'")
sh(f"mount -t proc proc '{ROOTFS}/proc'; mount --rbind /dev '{ROOTFS}/dev'; mount --make-rslave '{ROOTFS}/dev'; mount -t tmpfs tmpfs '{ROOTFS}/run'")
env = ("FM1EXXLSAMPLE_CARDS=/tmp/smpltest/cards FM1EXXLSAMPLE_SND=/tmp/smpltest/snd FM1EXXLSAMPLE_FB=/tmp/smpltest/fb0 "
       "LD_PRELOAD=/tmp/smpltest/pcmshim.so PCMSHIM_LOG=/tmp/smpltest/pcmshim.log")
proc = subprocess.Popen(["chroot", ROOTFS, "/bin/sh", "-c", f"env {env} /bin/sh /media/az01-internal-sd/autorun/autorun.sh; sleep 900"],
                        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
threading.Thread(target=lambda: [os.read(master, 4096) for _ in iter(int, 1)], daemon=True).start()

def midi(*b): os.write(master, bytes(b)); time.sleep(0.06)
def pad(i, hold=0.25): midi(0x99, PADNOTE[i - 1], 110); time.sleep(hold); midi(0x89, PADNOTE[i - 1], 0)
def shift_pad(i): midi(0x90, 49, 127); pad(i); midi(0x80, 49, 0)
LOG = os.path.join(SD, "FM1EXXLSAMPLE/fm1exxlsample.log")
def wait_log(n, secs=120):
    t = time.time()
    while time.time() - t < secs:
        try:
            if open(LOG).read().count("engine: running") >= n: return True
        except OSError: pass
        time.sleep(0.3)
    return False
def shot(name, settle=1.0):
    time.sleep(settle)
    raw = np.frombuffer(open(f"{T}/fb0", "rb").read(), np.uint8).reshape(240, 320, 4)
    Image.fromarray(raw[:, :, [2, 1, 0]].copy()).save(f"{OUT}/{name}.png")
    print("shot", name, flush=True)

# the list order, as the program sorts it (the covers' names)
names = []
for f in os.listdir(os.path.join(CARD, "FM1EXXLSAMPLE/engines")):
    s = f[:-5]
    n = s.upper()
    try:
        for l in open(os.path.join(CARD, "FM1EXXLSAMPLE/covers", s + ".txt")):
            if l.startswith("name="): n = l[5:].strip().upper()
    except OSError: pass
    names.append((n, s))
names.sort()
order = [s for _, s in names]
sel = 0
def goto(slug):
    global sel
    d = order.index(slug) - sel
    while d:
        st = max(-60, min(60, d))
        midi(0xB0, 100, st if st > 0 else 128 + st)
        d -= st
    sel = order.index(slug)

time.sleep(2)
wait_t = time.time()
while not os.path.exists(LOG) and time.time() - wait_t < 60: time.sleep(0.3)
time.sleep(2)
midi(0xB0, 20, 127); midi(0xB0, 16, 64); midi(0xB0, 17, 64); midi(0xB0, 18, 64)

loaded = 0
def load(slug):
    global loaded
    goto(slug); time.sleep(0.4); midi(0x90, 82, 127); time.sleep(0.1); midi(0x80, 82, 0)
    loaded += 1; wait_log(loaded); time.sleep(3)
def back(): shift_pad(16); time.sleep(2)

# the loader: COVERS (RHINOTIGER, starred), then two more stars and the LIST
goto("rhinotiger-1.1"); shift_pad(1); shot("loader_covers", 1.5)
goto("k-wasub-1.1.03"); shift_pad(1); goto("kawa-0.9"); shift_pad(1)
shift_pad(3); shot("loader_list", 1.5); shift_pad(3); time.sleep(0.5)
# each picture its own engine
load("smileyface-1.1.5"); pad(15); time.sleep(3); shot("engine_smileyface"); back()
load("castletunia-1.4.1"); shift_pad(14); shot("bank2_castletunia"); back()
load("fmlarynx-0.4.2"); shift_pad(15); time.sleep(0.5)
midi(0x99, PADNOTE[4], 110); shot("keys_fmlarynx", 0.8); midi(0x89, PADNOTE[4], 0); back()
load("glitch-2.0.2"); shot("names_glitch"); back()
load("zen1-1.2"); shot("names_zen1"); back()
load("amb-pond-0.1.2"); pad(15); time.sleep(3); shot("hero_ambpond"); back()
load("insert-coin-0.9"); midi(0x99, PADNOTE[6], 110); time.sleep(2); midi(0x89, PADNOTE[6], 0); shot("hero_insertcoin"); back()
load("blues-box-2.3.0"); pad(15); time.sleep(3); shot("hero_bluesbox"); back()
load("rainbow-mode-1.1.5-rb"); pad(15); time.sleep(2); shot("hero_rainbow"); back()

proc.terminate()
sh("pkill -f /run/fm1exxlsample/fm1exxlsample; sleep 1")
for m in ("run", "dev", "proc"): sh(f"umount -R -l '{ROOTFS}/{m}'")

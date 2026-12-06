#!/usr/bin/env python3
"""FM1EXXLSAMPLE test under QEMU (aarch64 user mode) inside the MPC Sample 1.3.0 firmware's own root file system.

The card's autorun/autorun.sh is started as the firmware's script runner would; it starts fm1exxlsample.sh, which runs
FM1EXXLSAMPLE from RAM. The MPC Sample hardware is stood in for by files (this workspace has no display or sound device):
  screen  -> a 320x240 BGRX frame file (FM1EXXLSAMPLE_FB)          -> PNG screenshots
  surface -> a pseudo-terminal (card 8 "Surface")            <- scripted pads, buttons, knobs, encoder, fader
  sound   -> test/pcmshim.so on card 0 "I2S" (real-time pacing) -> WAV
Usage: sudo python3 run_qemu_test.py ROOTFS CARD_DIR OUT_DIR"""
import os, re, subprocess, sys, threading, time, wave
import numpy as np
from PIL import Image

ROOTFS, CARD, OUT = sys.argv[1], sys.argv[2], sys.argv[3]
HERE = os.path.dirname(os.path.abspath(__file__))
SHIM = os.path.join(HERE, "..", "build", "pcmshim.so")
os.makedirs(OUT, exist_ok=True)
T = os.path.join(ROOTFS, "tmp/smpltest")
SD = os.path.join(ROOTFS, "media/az01-internal-sd")
SLUG = os.environ.get("ENGINE", "dub-1.5.0")
PADNOTE = [37, 36, 42, 82, 40, 38, 46, 44, 48, 47, 45, 43, 49, 55, 51, 53]

def sh(c): subprocess.run(c, shell=True, check=False)

# ---------------------------------------------------------------- the stand-in hardware and the card
sh(f"rm -rf '{T}' '{SD}'; mkdir -p '{T}/snd' '{SD}'")
sh(f"cp -r '{CARD}/.' '{SD}/'")
open(f"{T}/cards", "w").write(" 0 [I2S            ]: simple-card - I2S\n                      I2S\n"
                              " 8 [Surface        ]: USB-Audio - MPC Sample Control Surface\n                      Surface\n")
open(f"{T}/fb0", "wb").write(b"\0" * 320 * 240 * 4)
open(f"{T}/snd/pcmC0D0p", "wb").close()
sh(f"cp '{SHIM}' '{T}/pcmshim.so'")
master, slave = os.openpty()
slave_name = os.ttyname(slave)
os.symlink(slave_name, f"{T}/snd/midiC8D0")
for m in ("proc", "dev", "run"):
    sh(f"mountpoint -q '{ROOTFS}/{m}' && umount -R -l '{ROOTFS}/{m}'")
sh(f"mount -t proc proc '{ROOTFS}/proc'; mount --rbind /dev '{ROOTFS}/dev'; mount --make-rslave '{ROOTFS}/dev'; mount -t tmpfs tmpfs '{ROOTFS}/run'")

env = ("FM1EXXLSAMPLE_CARDS=/tmp/smpltest/cards FM1EXXLSAMPLE_SND=/tmp/smpltest/snd FM1EXXLSAMPLE_FB=/tmp/smpltest/fb0 "
       "LD_PRELOAD=/tmp/smpltest/pcmshim.so PCMSHIM_LOG=/tmp/smpltest/pcmshim.log")
proc = subprocess.Popen(["chroot", ROOTFS, "/bin/sh", "-c",
                         f"env {env} /bin/sh /media/az01-internal-sd/autorun/autorun.sh; echo autorun.sh exit $?; sleep 600"],
                        stdout=open(f"{OUT}/chroot.out", "w"), stderr=subprocess.STDOUT)

# ---------------------------------------------------------------- what FM1EXXLSAMPLE sends back (lights)
lights = {}
sent_log = open(f"{OUT}/surface-out.log", "w")
def reader():
    buf = b""
    while True:
        try: d = os.read(master, 4096)
        except OSError: return
        if not d: return
        buf += d
        for m in re.finditer(rb"\xf0\x47\x7f\x5c\x65\x00\x04(.)(.)(.)(.)\xf7", buf, re.S):
            lights[m.group(1)[0]] = (m.group(2)[0], m.group(3)[0], m.group(4)[0])
        sent_log.write(d.hex(" ") + "\n"); sent_log.flush()
        buf = buf[-64:]
threading.Thread(target=reader, daemon=True).start()

def midi(*b): os.write(master, bytes(b)); time.sleep(0.05)
def btn(note, hold=0.15): midi(0x90, note, 127); time.sleep(hold); midi(0x80, note, 0)
def pad(i, hold=0.2): midi(0x99, PADNOTE[i - 1], 110); time.sleep(hold); midi(0x89, PADNOTE[i - 1], 0)
def shift_pad(i): midi(0x90, 49, 127); pad(i); midi(0x80, 49, 0)
def cc(n, v): midi(0xB0, n, v)

LOGF = os.path.join(SD, "FM1EXXLSAMPLE/fm1exxlsample.log")
def log():
    try: return open(LOGF).read()
    except OSError: return ""
def wait_log(pat, secs):
    t = time.time()
    while time.time() - t < secs:
        if re.search(pat, log()): return True
        time.sleep(0.25)
    return False

shots = []
def shot(name, note):
    time.sleep(0.6)
    raw = np.frombuffer(open(f"{T}/fb0", "rb").read(), np.uint8).reshape(240, 320, 4)
    Image.fromarray(raw[:, :, [2, 1, 0]].copy()).resize((640, 480), Image.NEAREST).save(f"{OUT}/{name}.png")
    shots.append((name, note, dict(lights)))
    print("shot", name, "-", note, flush=True)

steps = []
def step(name, ok, detail=""):
    steps.append((name, ok, detail)); print(("PASS " if ok else "FAIL ") + name, detail, flush=True)

# ---------------------------------------------------------------- the test
t0 = time.time()
step("autorun.sh starts FM1EXXLSAMPLE (setsid path, no systemd here)", wait_log(r"engines", 60), "")
step("finds the engines in FM1EXXLSAMPLE/engines", (os.environ.get("NENG", "3") + " engines") in log())
shot("01_picker", "loader at start-up (COVERS)")
cc(100, 1); shot("02_picker_encoder_right", "encoder one step right")
cc(100, 127); shot("03_picker_encoder_left", "encoder one step left: back on the first engine")
FAVF = os.path.join(SD, "FM1EXXLSAMPLE/favourites.txt")
shift_pad(1); time.sleep(0.6)
step("SHIFT + pad 1 stars the engine (favourites.txt)", os.path.exists(FAVF) and open(FAVF).read().strip() == SLUG)
shot("03b_starred", "starred: gold star on the cover")
shift_pad(2); shot("03c_favourites_only", "SHIFT + pad 2: favourites only (1/1)")
shift_pad(2); shift_pad(3); shot("03d_list_view", "SHIFT + pad 3: LIST view, star beside the name")
LDF = os.path.join(SD, "FM1EXXLSAMPLE/loader.txt")
step("view kept on the card (loader.txt)", os.path.exists(LDF) and "view=list" in open(LDF).read())
shift_pad(3); time.sleep(0.4)
btn(82)
step("PLAY loads the highlighted engine (" + SLUG + ")", wait_log(r"engine: running", 120), re.findall(r"engine: .*", log())[-1:] )
time.sleep(3)
cc(20, 127); cc(16, 64); cc(17, 64); cc(18, 64)   # what the surface answers to the position request
shot("04_engine", SLUG + " running: firmware screen 1:1 + knob strip")
pad(7); shot("04b_env_page", "pad 7 = FM-1 ENV: the engine changes page, the knob names follow")
pad(5); shot("04c_fx_page", "pad 5 = FM-1 FX: next page, names follow")
audio_mark = {}
pcm = f"{T}/snd/pcmC0D0p"
audio_mark["before_play"] = os.path.getsize(pcm)
pad(15)   # BUTTONS mode: pad 15 = FM-1 PLAY
time.sleep(6)
audio_mark["after_play"] = os.path.getsize(pcm)
shot("05_fm1_play", "pad 15 = FM-1 PLAY (sequencer)")
for v in range(66, 96, 2): cc(16, v)
shot("06_k1_turned", "K1 turned (bank 1 = KNOB 1)")
shift_pad(14); shot("07_bank2", "SHIFT + pad 14 = bank 2 (KNOB 4 / PRESET / ALGO)")
midi(0x90, 49, 127); shot("08_shift_held_lights", "SHIFT held: pad lights show the SHIFT functions"); midi(0x80, 49, 0)
pad(15); time.sleep(1)   # FM-1 PLAY again: stop
shift_pad(15); shot("09_keys_mode", "SHIFT + pad 15 = KEYS mode")
audio_mark["before_keys"] = os.path.getsize(pcm)
for p in (1, 5, 8, 13, 16): pad(p, 0.5); time.sleep(0.2)
time.sleep(1)
audio_mark["after_keys"] = os.path.getsize(pcm)
shift_pad(2); shot("10_keys_up", "SHIFT + pad 2 = keys up (second range)")
for p in (1, 8): pad(p, 0.5)
shift_pad(16)
step("SHIFT + pad 16 goes back to the PICKER and saves", wait_log(r"saved .*" + re.escape(SLUG) + r"\.flash", 30), "")
shot("11_back_to_picker", "SHIFT + pad 16 = back to PICKER")
time.sleep(1)

# ---------------------------------------------------------------- results
proc.terminate()
sh("pkill -f /run/fm1exxlsample/fm1exxlsample; sleep 1")
for m in ("run", "dev", "proc"): sh(f"umount -R -l '{ROOTFS}/{m}'")
step("program log written", bool(log()))
open(f"{OUT}/fm1exxlsample.log", "w").write(log())
try: open(f"{OUT}/fm1exxlsample-boot.log", "w").write(open(os.path.join(SD, "FM1EXXLSAMPLE/fm1exxlsample-boot.log")).read())
except OSError: pass
try: open(f"{OUT}/pcmshim.log", "w").write(open(f"{T}/pcmshim.log").read())
except OSError: pass
step("save file written to the card", os.path.exists(os.path.join(SD, "FM1EXXLSAMPLE/saves/" + SLUG + ".flash")))
step("last engine remembered (last.txt)", open(os.path.join(SD, "FM1EXXLSAMPLE/last.txt")).read().strip() == SLUG
     if os.path.exists(os.path.join(SD, "FM1EXXLSAMPLE/last.txt")) else False)

a = np.frombuffer(open(pcm, "rb").read(), np.int32).reshape(-1, 2)
w = wave.open(f"{OUT}/fm1exxlsample-test-audio.wav", "wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100)
w.writeframes((a >> 16).astype(np.int16).tobytes()); w.close()
def rms(lo, hi):
    s = a[lo // 8: hi // 8].astype(np.float64) / 2**31
    return float(np.sqrt(np.mean(s * s))) if len(s) else 0.0
peak_db = lambda r: 20 * np.log10(max(r, 1e-9))
r_play = rms(audio_mark["before_play"], audio_mark["after_play"]); r_keys = rms(audio_mark["before_keys"], audio_mark["after_keys"])
step("sound after FM-1 PLAY", r_play > 1e-4, "RMS %.1f dBFS" % peak_db(r_play))
step("sound from the pads in KEYS mode", r_keys > 1e-4, "RMS %.1f dBFS" % peak_db(r_keys))
step("audio total", len(a) > 0, "%.1f s of audio at 44.1 kHz" % (len(a) / 44100))

with open(f"{OUT}/results.txt", "w") as f:
    for n, ok, d in steps: f.write(("PASS " if ok else "FAIL ") + n + (" - " + str(d) if d else "") + "\n")
    f.write("\nscreenshots:\n")
    for n, note, l in shots:
        f.write(f"  {n}: {note}\n     pad lights (pad index: r,g,b): " + ", ".join(f"{k + 1}:{v}" for k, v in sorted(l.items()) if k < 16) + "\n")
print(open(f"{OUT}/results.txt").read())
print("elapsed %.0f s" % (time.time() - t0))

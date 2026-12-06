#!/usr/bin/env python3
"""Assembles the SD card contents for FM1EXXLSAMPLE:  pack_card.py OUT_DIR [--covers COVERS_DIR] ENGINE.fm1x [ENGINE.fm1x ...]
OUT_DIR/autorun/   autorun.sh, autorun.json, autorun.check (signed for the stock script runner), fm1exxlsample/
OUT_DIR/FM1EXXLSAMPLE/   engines/ (the .fm1x files given), covers/ (per engine: .txt name/version/author, .cov the cover
                         picture as 140 x 140 RGB for the loader), saves/
The Sample asks "Start FM1EXXLSAMPLE?" at boot (askQuestion): Cancel keeps the stock MPC.
The firmware runs autorun/autorun.sh only when autorun.check == sha256(autorun.json + autorun.sh + SALT)
(the 1.3.0 salt, as used by SampleBoot, Melodee and mpc-fm)."""
import hashlib, json, os, shutil, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SALT = b"f7bed1c9-7e90-4731-9194-c996666b4331"
MANIFEST = json.dumps({"value0": {"scripts": [{"path": "autorun.sh", "askQuestion": True, "message": "Start FM1EXXLSAMPLE?",
                       "yesButtonText": "Start", "noButtonText": "Cancel"}], "files": []}}, indent=2) + "\n"

def main():
    args = sys.argv[1:]
    out = args.pop(0)
    covers = None
    if args and args[0] == "--covers":
        args.pop(0); covers = args.pop(0)
    engines = args
    ar = os.path.join(out, "autorun"); sm = os.path.join(ar, "fm1exxlsample")
    os.makedirs(sm, exist_ok=True)
    stub = open(os.path.join(ROOT, "card/autorun/autorun.sh"), "rb").read()
    open(os.path.join(ar, "autorun.sh"), "wb").write(stub)
    open(os.path.join(ar, "autorun.json"), "w").write(MANIFEST)
    open(os.path.join(ar, "autorun.check"), "w").write(hashlib.sha256(MANIFEST.encode() + stub + SALT).hexdigest())
    shutil.copy(os.path.join(ROOT, "card/autorun/fm1exxlsample/fm1exxlsample.sh"), sm)
    shutil.copy(os.path.join(ROOT, "build/fm1exxlsample"), sm)
    eng = os.path.join(out, "FM1EXXLSAMPLE", "engines"); os.makedirs(eng, exist_ok=True)
    os.makedirs(os.path.join(out, "FM1EXXLSAMPLE", "saves"), exist_ok=True)
    for e in engines: shutil.copy(e, eng)
    if covers:
        from PIL import Image
        cdir = os.path.join(out, "FM1EXXLSAMPLE", "covers"); os.makedirs(cdir, exist_ok=True)
        n = 0
        for e in engines:
            slug = os.path.basename(e)[:-5]
            t = os.path.join(covers, slug + ".txt")
            if os.path.exists(t): shutil.copy(t, cdir)
            png = os.path.join(covers, slug + ".png")
            if os.path.exists(png):
                im = Image.open(png).convert("RGB").resize((140, 140), Image.LANCZOS)
                open(os.path.join(cdir, slug + ".cov"), "wb").write(im.tobytes()); n += 1
        print("covers:", n)
    print("card:", out, "| engines:", len(engines), "| autorun.check", open(os.path.join(ar, "autorun.check")).read())

if __name__ == "__main__":
    main()

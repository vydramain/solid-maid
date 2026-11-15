#!/usr/bin/env python3
"""Budget check: recomputes the worst case from assets and src/ and compares it with disc.toml [budget.*].

Run: python3 tests/check-budgets.py [--disc DIR] [--play-log FILE]   (exit 0 = no FAIL)
One PASS/FAIL/SKIP/INFO line per check, each naming its [budget.<section>] key.
The primitive count of a frame is built by code and cannot be derived statically, so it comes from
the `prims= N/M` trace lines of a `tools/build.sh play` log; without a log that check is SKIP.
"""
import argparse, glob, os, re, struct, tomllib, wave

ap = argparse.ArgumentParser()
ap.add_argument("--disc", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
ap.add_argument("--play-log")
args = ap.parse_args()
root = args.disc
def path(p): return os.path.join(root, p)
def read(p): return open(path(p), encoding="utf-8").read()

results = []
def check(ok, key, text): results.append((ok, f"{'PASS' if ok else 'FAIL'} budget.{key}: {text}"))
def note(tag, key, text): results.append((None, f"{tag} budget.{key}: {text}"))

manifest_text = read("disc.toml")
budget = tomllib.loads(manifest_text).get("budget", {})

# ---- pcca.sound_memory_size: resident bytes = effects except the six steps + two shared step slots
KEY = "pcca.sound_memory_size"
src = read("src/sm_sound.cpp")
body = re.search(r"SM_EFFECTS\[[^\]]*\]\s*=\s*\{(.*?)\};", src, re.S)
names = re.findall(r'"(sfx_[a-z0-9_]+)\.pcm"', body.group(1)) if body else []
if not names:
    check(False, KEY, "no sfx_*.pcm found in SM_EFFECTS of src/sm_sound.cpp (parser broke)")
else:
    sizes, bad = {}, []
    for n in names:
        try:
            with wave.open(path(f"assets/snd/{n}.wav")) as w:
                if (w.getnchannels(), w.getsampwidth(), w.getframerate()) != (1, 2, 44100):
                    bad.append(n)
                sizes[n] = w.getnframes() * 2
        except (OSError, wave.Error) as e:
            bad.append(f"{n} ({e})")
    steps = {n: s for n, s in sizes.items() if re.fullmatch(r"sfx_step_[a-z]+_[ab]", n)}
    slot = {v: max((s for n, s in steps.items() if n.endswith("_" + v)), default=0) for v in "ab"}
    if bad:
        check(False, KEY, "not a readable mono 16-bit 44100 wav: " + ", ".join(bad))
    elif len(steps) != 6 or not all(slot.values()):
        check(False, KEY, f"expected six step samples in SM_EFFECTS, found {len(steps)}")
    else:
        resident = sum(s for n, s in sizes.items() if n not in steps) + slot["a"] + slot["b"]
        have = budget.get("pcca", {}).get("sound_memory_size", 512 * 1024)
        check(have >= 1.2 * resident, KEY,
              f"{have} >= 1.2 x resident {resident} = {1.2 * resident:.0f} "
              f"({len(sizes) - len(steps)} effects + step slots {slot['a']}+{slot['b']})")

# ---- pccv.video_memory_size and texture_max_*
pccv = budget.get("pccv", {})
max_w, max_h = pccv.get("texture_max_width", 256), pccv.get("texture_max_height", 256)
tex_src = re.search(r"SM_TEXTURES\[[^\]]*\]\s*=\s*\{(.*?)\};", read("src/sm_assets.cpp"), re.S)
tiered = dict(re.findall(r'\{"([a-z0-9_]+)\.mppctex",\s*(true|false)\}', tex_src.group(1))) if tex_src else {}
tiers = int(re.search(r"SM_TIER_COUNT\s*=\s*(\d+)", read("src/sm_common.hpp")).group(1))
PAL = 16 * 2  # idx4: at most 16 entries of 2 bytes (the cut-out hole is one of them)
ALIGN, HEAD = 4, 16  # rv_pcvram: RV_PCVRAM_ALIGN, RV_PCVRAM_RESERVED_HEAD
up = lambda n: -(-n // ALIGN) * ALIGN
pngs = sorted(glob.glob(path("assets/tex/*.png")))
vram, oversize = HEAD, []
if not tiered or not pngs:
    check(False, "pccv.video_memory_size", "no textures found (SM_TEXTURES or assets/tex/*.png parser broke)")
else:
    for f in pngs:
        stem = os.path.basename(f)[:-4]
        with open(f, "rb") as fh:
            w, h = struct.unpack(">II", fh.read(24)[16:24])
        if w > max_w or h > max_h:
            oversize.append(f"{stem} {w}x{h}")
        n_pal = tiers if tiered.get(stem) == "true" else 1
        vram += up(((w + 1) // 2) * h) + n_pal * up(PAL)  # console: ((w+1)/2)*h bytes per idx4 texture
    check(not oversize, "pccv.texture_max_width/texture_max_height",
          f"limits {max_w}x{max_h}; " + (", ".join(oversize) if oversize else f"all {len(pngs)} textures fit"))
    have = pccv.get("video_memory_size", 1024 * 1024)
    check(have >= vram, "pccv.video_memory_size",
          f"{have} >= texels + {tiers} palettes x {PAL} B (tiered, else 1), {ALIGN}-aligned, + {HEAD} head = {vram}")

# ---- pccv.frame_capacity
explicit = "frame_capacity" in pccv
check(explicit, "pccv.frame_capacity", "key is stated explicitly" if explicit else "not stated, the console default 4096 would apply")
if args.play_log:
    worst = max((int(m) for m in re.findall(r"prims=\s*(\d+)/", open(args.play_log, errors="replace").read())), default=None)
    if worst is None:
        check(False, "pccv.frame_capacity", f"no `prims= N/M` lines in {args.play_log}")
    else:
        have = pccv.get("frame_capacity", 4096)
        check(have >= 1.25 * worst, "pccv.frame_capacity",
              f"{have} ({'explicit' if explicit else 'default'}) >= 1.25 x worst sampled {worst} = {1.25 * worst:.0f}")
else:
    note("SKIP", "pccv.frame_capacity", "no --play-log, worst primitives per frame not checked")

# ---- pccg
calls = [os.path.relpath(f, root) for f in glob.glob(path("src/**/*"), recursive=True)
         if os.path.isfile(f) and "rv_cg_" in open(f, errors="replace").read()]
if calls and "pccg" not in budget:
    check(False, "pccg", "src/ calls rv_cg_ (" + ", ".join(calls) + ") but no [budget.pccg] is stated")
else:
    note("INFO", "pccg", "the disc makes no rv_cg calls, no section needed" if not calls else "rv_cg_ used, [budget.pccg] stated")

# ---- every key in a [budget.*] section has a comment directly above it or on its line
section, prev = None, ""
for line in manifest_text.splitlines():
    s = line.strip()
    if m := re.match(r"\[([^\]]+)\]", s):
        section = m.group(1)
    elif section and section.startswith("budget.") and re.match(r"[A-Za-z_]\w*\s*=", s):
        key = s.split("=")[0].strip()
        check("#" in s.split("=", 1)[1] or prev.startswith("#"), f"{section[7:]}.{key}", "has a comment with its calculation")
    prev = s

for _, line in results:
    print(line)
raise SystemExit(1 if any(ok is False for ok, _ in results) else 0)

"""Pack each story's voice take into main/speech_<id>.adpcm + main/speech_<id>.h.

Usage: python3 assets/speech.py      (needs ffmpeg; no other dependencies)

Takes and cue boundaries come from stories.TAKES (find boundaries with assets/cuts.py).
Audio: highpass + loudnorm at 16 kHz (cue times are 16 kHz samples, the badge's I2S rate), stored
at 12 kHz as IMA ADPCM (4 bit/sample, low nibble first, predictor and step index start at 0).
The badge decodes and upsamples 3:4 (linear) in decode_speech() in demo.c; `--preview DIR`
writes what the badge will play as WAVs for listening.
"""
import json
import subprocess
import sys
import tempfile
from array import array
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
from stories import STORIES, TAKES

root = here.parent
voice = root.parents[1] / "voice"
SCENES = ["HOOK", "ACT", "ACT", "ACT", "ACT", "PROOF", "CLOSE"]
BEATS = ["HOOK", "PROMPT1", "RESPONSE1", "PROMPT2", "RESPONSE2", "PROOF", "CLOSE"]
STEPS = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66,
         73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408,
         449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
         2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
         9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
INDEX = [-1, -1, -1, -1, 2, 4, 6, 8]


def resample(pcm, rate):
    out = subprocess.run(["ffmpeg", "-v", "error", "-f", "s16le", "-ar", "16000", "-ac", "1", "-i", "pipe:0",
                          "-af", "aresample=resampler=soxr", "-ar", str(rate), "-f", "s16le", "pipe:1"],
                         input=pcm.tobytes(), stdout=subprocess.PIPE, check=True).stdout
    res = array("h")
    res.frombytes(out)
    return res


def badge_playback(code, samples):
    """Mirror of demo.c decode_speech(): ADPCM at 12 kHz, linear 3:4 upsampling to 16 kHz."""
    low = array("h")
    predicted = index = 0
    for i in range(len(code) * 2):
        nibble = (code[i // 2] >> (4 * (i & 1))) & 15
        step = STEPS[index]
        delta = step >> 3
        if nibble & 4: delta += step
        if nibble & 2: delta += step >> 1
        if nibble & 1: delta += step >> 2
        predicted = max(-32768, min(32767, predicted - delta if nibble & 8 else predicted + delta))
        index = max(0, min(88, index + INDEX[nibble & 7]))
        low.append(predicted)
    out = array("h")
    for j in range(samples):
        i, frac = (j * 3) >> 2, (j * 3) & 3
        a, b = low[i], low[i + 1] if i + 1 < len(low) else low[i]
        v = (b - a) * frac
        out.append(a + (v // 4 if v >= 0 else -(-v // 4)))   # C truncates toward zero
    return out


def pcm16k(take, skip):
    with tempfile.TemporaryDirectory() as tmp:
        if skip:  # drop a span of the take first, then normalise the joined audio
            trimmed = Path(tmp) / "take.wav"
            subprocess.check_call(["ffmpeg", "-v", "error", "-i", str(take), "-filter_complex",
                f"[0]atrim=0:{skip[0]},asetpts=N/SR/TB[a];[0]atrim=start={skip[1]},asetpts=N/SR/TB[b];"
                "[a][b]concat=n=2:v=0:a=1", str(trimmed)])
            take = trimmed
        raw = subprocess.check_output(["ffmpeg", "-v", "error", "-i", str(take), "-af",
            "highpass=f=75,loudnorm=I=-18:TP=-2:LRA=7", "-ar", "16000", "-ac", "1", "-f", "s16le", "pipe:1"])
    pcm = array("h")
    pcm.frombytes(raw)
    if sys.byteorder != "little":
        pcm.byteswap()
    return pcm


def adpcm(pcm):
    out = bytearray((len(pcm) + 1) // 2)
    predicted = index = 0
    for i, sample in enumerate(pcm):
        step = STEPS[index]
        diff = sample - predicted
        code = 8 if diff < 0 else 0
        diff = abs(diff)
        delta = step >> 3
        if diff >= step: code |= 4; diff -= step; delta += step
        if diff >= step >> 1: code |= 2; diff -= step >> 1; delta += step >> 1
        if diff >= step >> 2: code |= 1; delta += step >> 2
        predicted = max(-32768, min(32767, predicted - delta if code & 8 else predicted + delta))
        index = max(0, min(88, index + INDEX[code & 7]))
        out[i // 2] |= code << (4 * (i & 1))
    return bytes(out)


def pack(item, preview=None):
    sid = item["id"]
    take, cuts, *rest = TAKES[sid]
    pcm = pcm16k(voice / take, rest[0] if rest else None)
    marks = [0] + [round(t * 16000) for t in cuts] + [len(pcm)]
    assert len(marks) == 8 and all(b - a >= 4000 for a, b in zip(marks, marks[1:])), f"{sid}: bad cuts"
    rows = []
    for k, ((spoken, caption), a, b) in enumerate(zip(item["cues"], marks, marks[1:])):
        rows.append(f"    {{SCENE_{SCENES[k]}, BEAT_{BEATS[k]}, {json.dumps(caption or spoken)}, {a}, {b - a}}},")
    low = resample(pcm, 12000)
    need = (len(pcm) * 3 + 3) // 4 + 1   # 12 kHz samples the 3:4 upsampler reads
    low = (low + array("h", [0] * need))[:need]
    code = adpcm(low)
    (root / f"main/speech_{sid}.adpcm").write_bytes(code)
    if preview:
        import wave
        with wave.open(str(Path(preview) / f"{sid}.wav"), "wb") as w:
            w.setparams((1, 2, 16000, 0, "NONE", "not compressed"))
            w.writeframes(badge_playback(code, len(pcm)).tobytes())
    up = sid.upper()
    (root / f"main/speech_{sid}.h").write_text(
        f"/* Generated by assets/speech.py from voice/{take}. */\n#pragma once\n"
        f'extern const uint8_t speech_{sid}[] asm("_binary_speech_{sid}_adpcm_start");\n'
        f'extern const uint8_t speech_{sid}_end[] asm("_binary_speech_{sid}_adpcm_end");\n'
        f"static const story_cue_t {sid}_cues[STORY_CUES] = {{\n" + "\n".join(rows) + "\n};\n"
        f"#define SPEECH_{up} .cues = {sid}_cues, .adpcm = speech_{sid}, .adpcm_end = speech_{sid}_end, "
        f".samples = {len(pcm)}\n")
    print(f"{sid}: {len(pcm) / 16000:.2f}s, {len(code)} bytes")


if __name__ == "__main__":
    preview = sys.argv[sys.argv.index("--preview") + 1] if "--preview" in sys.argv else None
    for item in STORIES:
        pack(item, preview)

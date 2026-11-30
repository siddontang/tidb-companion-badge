"""Find the six cue boundaries in a story take and check the words (dev tool, not part of the build).

Usage: python cuts.py STORY TAKE.wav     (needs faster-whisper with the small.en model cached)
Prints a transcript per cue and a TAKES entry for stories.py. A boundary is the middle of the
silence between the last word of one cue and the first word of the next.
"""
import re
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from stories import story

ALIASES = {"tidb": {"tidb", "db"}, "mysql": {"mysql", "sql", "l"}, "byebye": {"byebye", "bye"}}

def norm(word):
    return re.sub(r"[^a-z0-9]", "", word.lower())

def main(story_id, take):
    from faster_whisper import WhisperModel
    model = WhisperModel("small.en", device="cpu", compute_type="int8", local_files_only=True)
    segments, _ = model.transcribe(take, beam_size=5, word_timestamps=True)
    words = [w for s in segments for w in s.words]
    cues = [spoken for spoken, _ in story(story_id)["cues"]]
    # Word counts per cue from the script; whisper may merge/split a few, so anchor on cue ends.
    cuts, at = [], 0
    for line in cues[:-1]:
        last = norm(line.split()[-1])
        n = len(line.split())
        # Search near the expected position for the cue's final word.
        lo, hi = max(at + n - 6, at), min(at + n + 6, len(words) - 2)
        hits = [i for i in range(lo, hi + 1) if norm(words[i].word) in ALIASES.get(last, {last})]
        end = min(hits, key=lambda i: abs(i - (at + n - 1))) if hits else at + n - 1
        cuts.append(round(float(words[end].end + words[end + 1].start) / 2, 2))
        print(f"cue {len(cuts)}: {''.join(w.word for w in words[at:end + 1]).strip()}")
        at = end + 1
    print(f"cue 7: {''.join(w.word for w in words[at:]).strip()}")
    print(f'    "{story_id}": ("{Path(take).name}", {cuts}),')

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])

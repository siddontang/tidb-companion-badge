"""Render one story as a single continuous take (Qwen3-TTS VoiceDesign via MLX).

Usage (tia-voice-design env):  render_style.py OUT.wav STYLE STORY [SEED [SEMITONES]]
One take per story keeps the timbre steady; speech.py then cuts it into cues.
SEMITONES raises pitch and formants together (younger timbre) at the same duration.
"""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from stories import story, speak
from voice import directions, model_id

STYLES = dict(directions)  # 'spark' = the 2.2.x voice
STYLES.update({
    # siddontang 2026-11-29: an original voice in a soft, clear virtual-singer style.
    "crystal": (
        "A gentle, sweet young anime girl speaking native American English to one friend. "
        "Soft, clear, crystalline head voice with a light airy shimmer; calm and kind rather than bubbly. "
        "Tender smile, unhurried pace, delicate articulation, soft onsets and rounded vowels. "
        "Quietly cheerful, like a friendly virtual singer chatting with a fan between songs. "
        "Keep the same character and timbre throughout. Clean solo speech, no music."
    ),
    "dew": (
        "A soft-spoken, pure young anime heroine in native American English. "
        "Light, clear and bright like a small silver bell, slightly breathy and very gentle, "
        "with a sweet innocent warmth. Relaxed, even conversational pace; small happy lifts on "
        "exclamations, soft calm landings on statements. Same character throughout. Clean close-mic speech."
    ),
    "idol": (
        "A youthful virtual idol girl introducing something she loves, native American English. "
        "Bright, clear, sweet tone with a soft gentle edge; composed and graceful, never shouty. "
        "Clean, precise diction, a warm smile in every line, light lilting rhythm. "
        "Same character and timbre throughout. Solo speech, no music."
    ),
    # Round 2 (siddontang: "not Tianyi enough"): higher, cuter, younger; optional light Mandarin accent.
    "moe": (
        "A cute fifteen-year-old anime girl, a Chinese virtual singer, talking to a fan in English. "
        "High-pitched, soft and sweet moe voice, light and a little childlike, slightly nasal, "
        "with a crystal-clear singer's tone. Playful and innocent, smiling, gentle little bounces. "
        "Clear, slow, careful English. Same character and timbre throughout. Clean solo speech, no music."
    ),
    "moe_cn": (
        "A cute fifteen-year-old Chinese anime girl, a virtual singer from Shanghai, speaking English "
        "with a light, charming Mandarin accent. High-pitched, soft, sweet and slightly childlike moe voice, "
        "slightly nasal, crystal-clear singer's tone. Innocent and cheerful, gentle smile, careful even pace. "
        "Same character and timbre throughout. Clean solo speech, no music."
    ),
    # Round 3 (siddontang: F's pitch + a lighter accent than D). Pitch is raised after rendering.
    "moe_lite": (
        "A cute fifteen-year-old anime girl, a Chinese virtual singer, speaking fluent English "
        "with only a very faint, subtle hint of a Mandarin accent. High-pitched, soft, sweet and slightly "
        "childlike moe voice, a little nasal, crystal-clear singer's tone. Innocent and cheerful, gentle "
        "smile, careful even pace. Same character and timbre throughout. Clean solo speech, no music."
    ),
})


def raise_pitch(path, semitones):
    import subprocess, tempfile, shutil
    factor = 2 ** (semitones / 12)
    with tempfile.NamedTemporaryFile(suffix=".wav") as tmp:
        subprocess.check_call(["ffmpeg", "-v", "error", "-y", "-i", str(path), "-af",
                               f"asetrate=24000*{factor},aresample=24000,atempo={1 / factor}", tmp.name])
        shutil.copyfile(tmp.name, path)


def render(out, style, story_id, seed=42, semitones=0):
    import mlx.core as mx
    import numpy as np
    from scipy.io import wavfile
    from mlx_audio.tts.utils import load_model
    from huggingface_hub import snapshot_download
    model = load_model(snapshot_download(model_id, local_files_only=True,
                                         allow_patterns=["*.json", "*.txt", "*.safetensors"]))
    mx.random.seed(seed)
    text = " ".join(spoken for spoken, _ in story(story_id)["cues"])
    parts = list(model.generate_voice_design(text=speak(text), instruct=STYLES[style], language="English",
                                             temperature=.72, top_p=.92, max_tokens=1400))
    audio = mx.concatenate([p.audio.reshape(-1) for p in parts])
    assert parts[0].sample_rate == 24000
    wavfile.write(str(out), parts[0].sample_rate, np.asarray(audio).astype(np.float32))
    if semitones:
        raise_pitch(out, semitones)


if __name__ == "__main__":
    render(sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 42,
           float(sys.argv[5]) if len(sys.argv) > 5 else 0)

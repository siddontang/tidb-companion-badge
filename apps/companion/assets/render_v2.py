"""Render the v2 script as one continuous take with the approved 'spark' direction (from voice.py)."""
import sys, importlib.util
spec = importlib.util.spec_from_file_location("voice", sys.argv[1]); voice = importlib.util.module_from_spec(spec); spec.loader.exec_module(voice)
lines = [
    "Hi, I'm Tia! AI agents multiply fast. Can your database keep up?",
    "Tap to launch a thousand agents!",
    "TiDB scales out instantly. Every agent gets its own database. No noisy neighbors.",
    "Rush hour is over. Tap to let them rest.",
    "Now TiDB scales to zero, so you only pay for real work.",
    "Manus runs over a million databases on TiDB.",
    "That's TiDB! Scan to start free. Bye-bye!",
]
voice.cues = [("X", "Y", l) for l in lines]
seed = int(sys.argv[3]) if len(sys.argv) > 3 else 42
import mlx.core as mx
orig = mx.random.seed
voice.mx_seed = seed
mx.random.seed = lambda s: orig(seed)
voice.render(sys.argv[2], "spark", False)

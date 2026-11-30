"""The value stories Tia can tell. Single source for narration text, captions, prompts and cuts.

Every story has the same seven cues (see main/story.h):
  HOOK, PROMPT1 (visitor taps), RESPONSE1, PROMPT2 (visitor taps), RESPONSE2, PROOF, CLOSE.
Each cue is (spoken line, on-screen caption). Prompt cues are the ones the visitor answers.

`take` is the recorded performance in voice/ (render_style.py renders one from `lines`),
`cuts` are the 6 cue boundaries in seconds within that take (tools: assets/cuts.py).
Claims follow pingcap.com / customer posts (checked 2026-11-29) or figures siddontang gave
(Manus 1M+ instances, Kimi 1M+ filesystems); keep them sourced.
"""

CLOSE = ("That's TiDB! Bye-bye!", "Scan to connect.")

STORIES = [
    {
        "id": "agents",
        "cues": [
            ("Hi, I'm Tia! AI agents multiply fast. Can your database keep up?",
             "AI agents multiply fast. Can your database keep up?"),
            ("Tap to launch a thousand agents!", None),
            ("TiDB scales out instantly. Every agent gets its own database. No noisy neighbors.", None),
            ("Rush hour is over. Tap to let them rest.", None),
            ("Now TiDB scales to zero, so you only pay for real work.", None),
            ("Manus runs over a million database instances on TiDB.",
             "Manus runs over 1 million database instances on TiDB."),
            CLOSE,
        ],
    },
    {
        "id": "mysql",
        "cues": [
            ("Hi, I'm Tia! Your MySQL is maxed out. Sharding again?",
             "Your MySQL is maxed out. Sharding again?"),
            ("Tap to double the traffic!", None),
            ("TiDB adds nodes online. No sharding, no downtime. Still MySQL compatible.", None),
            ("Now tap to unplug a node!", None),
            ("Replicas take over and data rebalances. Your app keeps running.", None),
            ("Plaid moved two hundred thirty-four databases off Aurora MySQL to TiDB.",
             "Plaid moved 234 databases off Aurora MySQL to TiDB."),
            CLOSE,
        ],
    },
    {
        "id": "tenants",
        "cues": [
            ("Hi, I'm Tia! One database per customer? That's hundreds of clusters to run.",
             "One database per customer? That's hundreds of clusters to run."),
            ("Tap to bring them into TiDB!", None),
            ("Every tenant keeps its own schema, all in one TiDB cluster. Millions of tables, no problem.",
             "Every tenant keeps its own schema, all in one TiDB cluster."),
            ("Now tap to add a new customer!", None),
            ("A new tenant is just a new schema, ready in seconds.", None),
            ("Atlassian folded over seven hundred fifty Postgres clusters into just sixteen TiDB clusters.",
             "Atlassian folded 750+ Postgres clusters into 16 TiDB clusters."),
            CLOSE,
        ],
    },
    {
        "id": "files",
        "cues": [
            ("Hi, I'm Tia! Agent sandboxes vanish. Where does the work go?",
             "Agent sandboxes vanish. Where does the work go?"),
            ("Tap to let the agent code!", None),
            ("Its files and git history live in TiDB Cloud Filesystem, outside the sandbox.", None),
            ("Now tap to kill the sandbox!", None),
            ("A new one picks up right where it left off. Execution is disposable. State is not.", None),
            ("Kimi runs over a million agent filesystems on TiDB Cloud.",
             "Kimi runs over 1 million agent filesystems on TiDB Cloud."),
            CLOSE,
        ],
    },
]

# Recorded takes (voice/): (file, 6 cue boundaries in s[, (skip_from, skip_to) removed first]).
# 3.0.0 voice "H" (siddontang 2026-11-29): render_style.py voice/tia-<id>.wav moe_lite <id> SEED SEMITONES,
# seeds chosen for clean words, semitones so every story's median pitch is ~364 Hz.
TAKES = {
    "agents": ("tia-agents.wav", [7.25, 9.62, 17.47, 20.96, 26.22, 31.02]),     # seed 13, +2.23
    "mysql": ("tia-mysql.wav", [6.68, 8.59, 17.09, 19.71, 24.91, 31.5]),        # seed 11, +0.78
    "tenants": ("tia-tenants.wav", [6.46, 9.1, 17.51, 20.02, 24.58, 33.21]),    # seed 13, +2.56
    "files": ("tia-files.wav", [5.18, 7.05, 13.5, 16.24, 23.43, 29.1]),         # seed 11, +1.86
}


def speak(text):
    """Spoken forms that keep the TTS on the right pronunciation."""
    for word, said in (("TiDB", "Tie Dee Bee"), ("MySQL", "My Ess Cue Ell"), ("Tia", "Tee-ah"),
                       ("ETL", "E T L"), ("Moonshot AI", "Moonshot A I"),
                       ("Manus", "Man-us"), ("Plaud", "Plawd")):
        text = text.replace(word, said)
    return text


def story(story_id):
    return next(s for s in STORIES if s["id"] == story_id)

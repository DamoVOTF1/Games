"""Who comes to sit by the fire, and what they sound like: whose voice it is, how fast, and how much deeper it is made afterwards, which also
slows it down. The words are in Content/Tuning/Afterlife.ini."""
import os
import re

WORDS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Content", "Tuning", "Afterlife.ini")
CAST = {
    "Golem": ("bm_daniel", 1.12, 1.24), "Broodmother": ("bf_isabella", 1.12, 1.0), "Warden": ("bm_fable", 0.98, 1.05), "Queen": ("af_bella", 1.05, 0.96),
    "Tyrant": ("bm_george", 1.25, 1.18), "Shade": ("bm_fable", 0.98, 0.98), "King": ("bm_daniel", 0.92, 1.10),
    "Sheep": ("bf_lily", 0.75, 0.90), "Puppy": ("am_puck", 0.85, 0.80), "Mother": ("bf_emma", 1.05, 1.12), "Bear": ("bm_george", 1.05, 1.24),
    "DaddyBear": ("bm_daniel", 1.12, 1.18), "Mole": ("bm_fable", 0.82, 0.86), "Bats": ("bf_lily", 0.85, 0.78), "Mimic": ("bf_alice", 1.0, 1.10),
    "Snatcher": ("bm_fable", 0.98, 0.88), "Doorman": ("bm_george", 1.12, 1.16), "Snowman": ("am_santa", 1.0, 1.0), "Penguin": ("bm_daniel", 0.92, 0.80),
    "Yeti": ("am_onyx", 1.05, 1.18), "Icicle": ("bf_alice", 0.90, 0.92), "Slime": ("am_echo", 0.95, 1.08), "Moneyburner": ("bm_george", 1.08, 0.95),
    "Kettle": ("bf_emma", 0.88, 0.86), "Priest": ("bm_fable", 0.92, 1.10), "Meter": ("bf_isabella", 0.95, 1.03), "Ghost": ("bm_daniel", 0.92, 1.0),
    "Rival": ("bm_george", 1.05, 1.0)}


def lines():
    """The name of each line, who says it, the words, whose voice and how fast."""
    who = None
    for row in open(WORDS, encoding="utf-8"):
        if found := re.match(r"\[Guest\.(\w+)\]", row):
            who = found.group(1)
        elif found := re.match(r"Say(\d+)=(.*)", row):
            yield f"Guest{who}{found.group(1)}", who, found.group(2).strip(), CAST[who][0], CAST[who][1]

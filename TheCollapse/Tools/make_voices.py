"""Records the spoken lines into Tools/sounds/voices. Only needed again if the words change; then run make_sounds.py.

The voices are Kokoro's (https://github.com/hexgrad/kokoro, Apache 2.0). Needs: pip install kokoro-onnx soundfile, and from
https://github.com/thewh1teagle/kokoro-onnx/releases/tag/model-files-v1.0 the files kokoro-v1.0.onnx and voices-v1.0.bin.
    python Tools/make_voices.py folder-with-those-two-files          every line
    python Tools/make_voices.py folder-with-those-two-files Work     only the lines whose names start with Work
"""
import os
import sys

import numpy as np
import soundfile
from kokoro_onnx import Kokoro

# Name: what to say, whose voice, and how fast.
HE, SHE, NARRATOR = "bm_george", "bf_emma", "bm_lewis"
LINES = {
    "WakesFemale": ("Where am I?", SHE, 0.80), "WakesMale": ("Where the fuck am I?", HE, 0.95),
    "HangoverFemale": ("Ugh. This, is a bad hangover.", SHE, 0.85), "HangoverMale": ("Ugh. This, is a bad hangover.", HE, 0.85),
    "HappenedFemale": ("What just happened?", SHE, 0.85), "HappenedMale": ("What just happened?", HE, 0.90),
    "WorkMale": ("Bollocks. I've got work in the morning.", HE, 0.95), "BackMale": ("Ohh. My back, is absolutely buggered.", HE, 0.90),
    "BedMale": ("Well, this isn't my bed.", HE, 0.85), "AgainMale": ("Oh, for fuck's sake. Not again.", HE, 0.90),
    "TrousersMale": ("Why are my trousers wet?", HE, 0.85), "KebabMale": ("I knew that kebab was a mistake.", HE, 0.90),
    "DaveMale": ("This is Dave's fault. It's always bloody Dave.", HE, 1.05),
    "GravelFemale": ("There is gravel in my knickers.", SHE, 0.85), "StarFemale": ("One star. Would not stay again.", SHE, 0.90),
    "HoleFemale": ("Brilliant. I'm in a hole.", SHE, 0.85), "DateFemale": ("Worst. First date. Ever.", SHE, 0.90),
    "WorseFemale": ("Honestly? I've woken up in worse.", SHE, 0.90), "ShoeFemale": ("Where's my other shoe?", SHE, 0.85),
    "WineFemale": ("Never again. Well. Not until Friday.", SHE, 0.90),
    "WarmFemale": ("Ahh. That feels good.", SHE, 0.75), "WarmMale": ("Ahh. That feels good.", HE, 0.75),
    "Narrator": ("Welcome, to the dungeon. Best dig your way, to the exit.", NARRATOR, 0.80),
    "NarratorFiver": ("Oh. You're alive. Well, that's cost me a fiver.", NARRATOR, 0.85),
    "NarratorLast": ("That's what the last one said. You're standing in him.", NARRATOR, 0.85),
    "NarratorPickaxe": ("Nobody's coming to get you. You have a pickaxe. Work it out.", NARRATOR, 0.85),
    "NarratorQuietly": ("Do try to die quietly. Some of us are working.", NARRATOR, 0.85),
    "BurnMale": ("Ow! Ow! Hot! Hot! Hot! Shit!", HE, 1.15), "BurnFemale": ("Ow! Ow! Hot! Hot! Hot!", SHE, 1.15),
    "Stubborn": ("We're gonna be here a long time, waiting for you, to mine, that, bro.", NARRATOR, 0.86),
    # What you have done, and to whom.
    "SheepBarbara": ("That was Barbara. She liked clover.", NARRATOR, 0.80),
    "SheepCounting": ("Somebody was counting that, to get to sleep.", NARRATOR, 0.82),
    "SheepJumper": ("She was going to be a jumper. Now, she's just sad.", NARRATOR, 0.85),
    "PuppySit": ("He had only just learnt, to sit.", NARRATOR, 0.80),
    "PuppyBiscuit": ("His name was Biscuit. He thought you were his friend.", NARRATOR, 0.80),
    "PuppyBall": ("He was bringing you, the ball. That's all he wanted.", NARRATOR, 0.80),
    "PuppyBowl": ("Somewhere, a little bowl goes, uneaten.", NARRATOR, 0.78),
    "MotherOrphans": ("Well done. Now, they're orphans.", NARRATOR, 0.80),
    "RamFamily": ("He was only protecting his family. From you.", NARRATOR, 0.82),
    "GoblinRetired": ("Two days from retirement, that one.", NARRATOR, 0.82),
    "GoblinMortgage": ("He had nine children. And a mortgage.", NARRATOR, 0.80),
    "StewardUnion": ("There will be a strongly worded letter, about this.", NARRATOR, 0.85),
    "BearAsleep": ("It was asleep. It was literally, asleep.", NARRATOR, 0.82),
    "DaddyPorridge": ("And his porridge was, just right.", NARRATOR, 0.80),
    "GrubButterfly": ("That would have been a butterfly, you know.", NARRATOR, 0.82),
    "GrubMum": ("Its mum is going to ask where it is.", NARRATOR, 0.80),
    "MobQuiet": ("It never, even, learnt to swim.", NARRATOR, 0.80),
    "TenPunched": ("That's ten of them. With your bare hands. Is everything all right, at home?", NARRATOR, 0.88),
    "CouldBrawl": ("Fifteen. With your bare hands. You could do that for a living, you know.", NARRATOR, 0.88),
    "NowBrawler": ("Right. You're a brawler now. Your mother will be thrilled.", NARRATOR, 0.88),
    "SpentIt": ("You get some of it back. The clock was stopped, and he still found time to spend the rest. Impressive, really.", NARRATOR, 0.90),
    "UnarmedClass": ("Picking a class, before you have a weapon. That's brave.", NARRATOR, 0.90),
    # The strange ones.
    "MoleGlasses": ("He couldn't see a thing without those glasses.", NARRATOR, 0.88),
    "BatsBirthday": ("They were on their way to a birthday party.", NARRATOR, 0.88),
    "MimicBox": ("It only wanted somebody to put something in it.", NARRATOR, 0.88),
    "SnatcherRent": ("That was his first day. He'd finally got the mask on straight.", NARRATOR, 0.88),
    "DoormanList": ("You weren't on the list. You're still not on the list.", NARRATOR, 0.88),
    "SnowmanNose": ("A child made him. She called him Kevin.", NARRATOR, 0.88),
    "PenguinMate": ("They mate for life, you know. That one did, anyway.", NARRATOR, 0.88),
    "YetiHat": ("His gran knitted that hat.", NARRATOR, 0.88),
    "IcicleHang": ("It was only hanging about.", NARRATOR, 0.88),
    "SlimeHalf": ("Well done. Now there are two of him.", NARRATOR, 0.88),
    "MoneyburnerBroke": ("He died as he lived. Burning through it.", NARRATOR, 0.88),
    "KettleTea": ("And now nobody gets a cup of tea.", NARRATOR, 0.88),
    "PriestFlock": ("He was going to say a few words for you, as well.", NARRATOR, 0.88),
    "MeterAppeal": ("You can't appeal now. There's nobody to appeal to.", NARRATOR, 0.88),
    "GhostTwice": ("He was already dead. That's just rude.", NARRATOR, 0.88),
    "RivalUnion": ("He had a better pickaxe. And better prospects.", NARRATOR, 0.88),
    "JustABox": ("Relax. That one was just a box.", NARRATOR, 0.88),
    "RivalSeen": ("Ah. A professional. Watch, and learn.", NARRATOR, 0.88),
    # Dave, and who comes to sit by the fire.
    "DaveForge": ("That's Dave. Yes. That, Dave. He does the metalwork now.", NARRATOR, 0.88),
    "WeldFirst": ("Three things go in, and one comes out. Nobody asks, where the other two went.", NARRATOR, 0.90),
    "HoneFirst": ("He's polished it. With your gems. He says, that's what they're for.", NARRATOR, 0.88),
    "GodMade": ("Behold! A weapon of the gods. They'd like it back when you've finished.", NARRATOR, 0.82),
    "GodLabel": ("There's a label on it. It says, do not tumble dry.", NARRATOR, 0.88),
    "LateFirst": ("You might know some of these faces. You're the reason they're here.", NARRATOR, 0.88),
    "GoldFire": ("Your money's on fire. I wouldn't normally say anything.", NARRATOR, 0.88),
    "GotAway": ("And he's gone. With your things.", NARRATOR, 0.88),
    # What you have done with your points.
    "AllStrength": ("All into strength, eh? That, will end well.", NARRATOR, 0.90),
    "StrengthThinking": ("More strength. Thinking was never going to be your thing.", NARRATOR, 0.90),
    "StrengthWall": ("Strength. For when the wall starts it.", NARRATOR, 0.90),
    "AllConstitution": ("All into constitution. You're not winning. You're just losing slower.", NARRATOR, 0.90),
    "ConstitutionPlans": ("More health. Planning on being hit a lot, are we?", NARRATOR, 0.90),
    "ConstitutionDodge": ("Constitution. The stat for people who can't dodge.", NARRATOR, 0.90),
    "AllIntelligence": ("All into intelligence. And yet, here you are, in a hole.", NARRATOR, 0.90),
    "IntelligenceHelp": ("More brains. Let's see if they help.", NARRATOR, 0.90),
    "IntelligenceEnds": ("Intelligence. Careful. You might work out how this ends.", NARRATOR, 0.90),
    "AllDexterity": ("All into dexterity. Lovely. You'll be ever so quick, running away.", NARRATOR, 0.90),
    "DexterityPockets": ("Dexterity. Nimble fingers. The shopkeeper is counting his spoons.", NARRATOR, 0.90),
    "DexterityPull": ("More dexterity. Mind you don't pull something.", NARRATOR, 0.90),
    "SpreadBuffet": ("A bit of everything. Like a buffet. And just as good for you.", NARRATOR, 0.90),
    "SpreadBrave": ("One of each. Good at nothing. How brave.", NARRATOR, 0.90),
    # The training room.
    "TutorWalk": ("Right. Legs. You go fastest the way you're looking, so look, where you're going.", NARRATOR, 0.92),
    "TutorBack": ("Now go backwards. Half the speed, all of the regret.", NARRATOR, 0.92),
    "TutorRun": ("Hold it down to run. When the yellow bar is empty, so are you.", NARRATOR, 0.92),
    "TutorJump": ("Jump. Over lava, over shockwaves, over your problems.", NARRATOR, 0.92),
    "TutorDig": ("That pickaxe is ethereal. It only exists, while you're swinging it. Like your gym membership.", NARRATOR, 0.92),
    "TutorStone": ("The black stone is obsidian. Give it three good hits. I'll wait.", NARRATOR, 0.92),
    "TutorGold": ("That shiny one is gold. It can't buy happiness, but it can buy a traffic cone.", NARRATOR, 0.92),
    "TutorGary": ("This is Gary. He volunteered, in the sense that he was slow. Hit him, with the pickaxe.", NARRATOR, 0.92),
    "TutorPunch": ("The other button is for your weapon. You haven't got one. Gary is sorry to hear that.", NARRATOR, 0.92),
    "TutorMelee": ("Here. A real weapon, within reason. Show Gary.", NARRATOR, 0.92),
    "TutorBow": ("A bow, legally speaking. Shooting takes stamina. When you run out, it's a stick.", NARRATOR, 0.92),
    "TutorStaff": ("A staff. This one runs on mana, the blue bar. When you run out, it's a longer stick.", NARRATOR, 0.92),
    "TutorSpell": ("A book. You can read, can't you? Gary would like to see some magic.", NARRATOR, 0.92),
    "TutorDrink": ("I've borrowed some of your blood. Don't ask. Drink something.", NARRATOR, 0.92),
    "TutorWarm": ("Or stand by the fire. It's free, and it doesn't judge you.", NARRATOR, 0.92),
    "TutorWear": ("A hat. It puts itself on. We don't talk about how.", NARRATOR, 0.92),
    "TutorSpend": ("You've gone up a level, for doing nothing. Like management. First point, strength. You dig faster, hit harder, and mend by yourself.", NARRATOR, 0.92),
    "TutorConstitution": ("Constitution. More health, and less waiting between potions. It's for people who get hit. So, you.", NARRATOR, 0.92),
    "TutorIntelligence": ("Intelligence. More mana, nastier spells, and you can read harder books. Fewer pictures, though.", NARRATOR, 0.92),
    "TutorDexterity": ("Dexterity. You run for longer, shoot harder, and get better prices. The shopkeeper hates it.", NARRATOR, 0.92),
    "TutorClass": ("At level three you choose a class, on that same page. It's for good. No pressure.", NARRATOR, 0.92),
    "TutorGrub": ("That's a grub. If you can see its teeth, you're standing in the wrong place.", NARRATOR, 0.92),
    "TutorSkills": ("Kill things in interesting ways, and you'll get good at it. Which ways? I'm not telling you. That's cheating.", NARRATOR, 0.92),
    "TutorBoss": ("If a blue light shuts behind you, that's a boss. You get ten seconds, to think about what you've done.", NARRATOR, 0.92),
    "TutorDoor": ("That's everything I know. Out there, there's a clock, and the roof is coming down. Mind your head.", NARRATOR, 0.92),
    "Lost": ("God, you're bad. Here, I'll give you a hand.", NARRATOR, 0.90)}


def guests():
    """Everything in Afterlife.ini, in the voices of sounds/guests.py. What is in brackets is the narrator's."""
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "sounds"))
    from guests import lines
    for name, who, words, voice, speed in lines():
        said = [(part.strip(" )"), NARRATOR if k else voice, 0.92 if k else speed) for k, part in enumerate(words.split("("))]
        yield name, [part for part in said if part[0]]


if __name__ == "__main__":
    folder = sys.argv[1]
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sounds", "voices")
    os.makedirs(out, exist_ok=True)
    speaker = Kokoro(os.path.join(folder, "kokoro-v1.0.onnx"), os.path.join(folder, "voices-v1.0.bin"))
    for name, parts in [(name, [line]) for name, line in LINES.items()] + list(guests()):
        if len(sys.argv) > 2 and not name.startswith(sys.argv[2]):
            continue
        said = []
        for words, voice, speed in parts:
            sound, rate = speaker.create(words, voice=voice, speed=speed, lang="en-gb")
            loud = np.nonzero(np.abs(sound) > 0.01)[0]
            sound = sound[max(0, loud[0] - 600):loud[-1] + 2400]
            said += [sound / np.abs(sound).max(), np.zeros(int(rate * 0.18))]
        sound = np.concatenate(said[:-1])
        soundfile.write(os.path.join(out, name + ".wav"), sound / np.abs(sound).max() * 0.9, rate, subtype="PCM_16")
        print(name, round(len(sound) / rate, 2), "seconds")

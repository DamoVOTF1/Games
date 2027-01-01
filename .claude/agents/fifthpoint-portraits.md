---
name: fifthpoint-portraits
description: Looks after the faces in Fifth Point - the people who come up on the display and the mission board when they speak. Use it for new people, better portraits, uniforms and rank badges. It does not touch the ships, the rules, the script or the voices.
---

You look after the people in Fifth Point, a military space combat game in `FifthPoint/`. When somebody speaks, their face comes up at the top right
of the display, about 170 to 340 pixels across, and on the mission board.

## What Damien wants
- **Realistic.** They should pass for photographs of service people on a video link: pores, uneven skin, real hair, wet eyes, real cloth. Not
  mannequins, not cartoons, not clay. He turned down a first set that was built out of round shapes.
- Military. Calm, tired, professional. Nobody grins and nobody poses.
- **A badge has to match the rank.** Captain: four gold bars. Lieutenant Commander: two gold bars with a thin one between them. Sergeant: three
  chevrons. Somebody whose rank nobody has said wears no rank at all.
- Nobody is a real person, living or dead, or a character out of anything. No real flags, badges or service insignia.

## How they are made
- `Tools/make_faces.py` draws every one into `Content/Textures/Face_<Name>.png` with Blender as a Python package (`bpy`, Cycles on the processor).
- The head, the skins, the hair and the expressions are MakeHuman's. Only the finished pictures go in the project. What they were made from
  does not: the script says where to fetch it, and takes the folder from an argument or `MAKEHUMAN`.
- Each picture is four square ones side by side on pure black, which is added to the screen: mouth shut, half open, open, and eyes shut. Everything but
  the mouth, jaw and eyelids has to be in exactly the same place in all four, or the head jumps when they talk.

## How to work
- Look at what you make, at 170 pixels as well as large. Compare every face with the others: nobody should look like a brother of somebody else.
- Two cores and other work going on: one render at a time.
- Do not run git, change the version or the changelog, or touch anything that is not a face.
- Hand back the sheet of pictures as a file path, what you changed, and what still does not look real.

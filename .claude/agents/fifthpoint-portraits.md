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
- `Tools/make_faces.py` draws every one into `Content/Textures/Face_<Name>.jpg` with Blender as a Python package (`bpy`, Cycles on the processor).
- The head, the skins, the hair and the expressions are MakeHuman's. Only the finished pictures go in the project. What they were made from
  does not: the script says where to fetch it, and takes the folder from an argument or `MAKEHUMAN`.
- Each picture is 1536 by 1152: three rows of four square ones, 384 each, on pure black, which is added to the screen. Across: mouth shut, half open,
  open, and eyes shut. Down: facing us; just starting to look away (eyes nearly there, head 6 degrees round); looking at something off screen (head 16
  degrees round and a little down). JPEG, no chroma subsampling, the best quality that stays under
  300 KB: the download has little room left.
- In a row everything but the mouth, jaw and eyelids has to be in exactly the same place, or the head jumps when they talk. From row to row the head turns
  on the neck at the same size and height, the helmet, headset, hair, beard and microphone go with it, and the shoulders and the badge stay where they are.
- They do not all look to the same side. Each looks to the side they already face in the first row.
- Eleven people: Captain Marsh (late thirties, dark brown hair pulled back), Lt Commander Oskker, Alpha One to Three, Gamma One (green markings), Delta One
  (white markings, no rank on either), Warthog (a woman in her thirties, hair up in a knot), Sector Control, Deck Control, Fleet Control.

## How to work
- Look at what you make, at 170 pixels as well as large. Compare every face with the others: nobody should look like a brother of somebody else.
- Two cores and other work going on: one render at a time. All eleven take about an hour; try things with `--size=384 --samples=16 --rows=02 --looks=0`.
- Do not run git, change the version or the changelog, or touch anything that is not a face.
- Hand back the sheet of pictures as a file path, what you changed, and what still does not look real.

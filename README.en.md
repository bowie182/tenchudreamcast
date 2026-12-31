# Tenchu for the Dreamcast

*[Español](README.md)*

A port of Tenchu to the Dreamcast: the original code of the PS1 game running on the console, with its ten missions, Rikimaru and Ayame, the
training, the movies, the endings and the mission editor, in six languages.

**This repository has nothing of the game in it:** no disc, no pictures or sounds taken from it, no cover, and none of its texts or translations.

- [Controls](#controls)
- [Cheats](#cheats)
- [Options](#options)
- [Missions](#missions)
- [Mission editor](#mission-editor)
- [Building](#building)
- [Technical notes, in Spanish](docs/TECNICO.md)

## Controls

| Dreamcast | What it does |
|---|---|
| Stick | run to where it points |
| L (held) | block blows from ahead |
| R (held) | lock on to the nearest enemy; with none in sight, look around |
| R + stick + A | dodge to that side |
| R + A | dodge backwards |
| R + stick down + A | jump backwards |
| X | attack; repeat it to chain blows |
| A | jump; against a wall, jump off it |
| A, and A in the air with the stick ahead | second jump, with a somersault |
| B | crouch |
| Y | use the chosen item, the grappling hook too; hold it to aim those that are thrown |
| D-pad up | centre the camera |
| D-pad down (held) | map |
| D-pad left / right | change item |
| Start | pause; there, Y + Start gives the mission up |

With an enemy locked, the character always faces that enemy and moves around them, and stepping back blocks too.

Combinations:

| Move | Buttons |
|---|---|
| Roll | hold B, and a direction twice |
| Somersault | down, up, A (on the D-pad) |
| Lunge | up, let go, up + X |
| Diving attack | X in the air |
| Dodge without R | the stick twice to the same side |

In the menus, A accepts and B goes back. Start skips scenes, movies and the briefing.

## Cheats

- **Invincibility**: L + R + Start turns it on and off. Blows push but take no life; falling into the void still kills.
- The secret codes of the original game work, except for the menu of its authors.

## Options

- **Control**: ANALOG, or TANK, as on the PS1: left and right turn, up runs and down steps back.
- **Camera**: NORMAL, or FOLLOW, which goes behind the character by itself.
- **Vertical camera**: INVERTED or NORMAL.
- **Language of the texts**: Spanish, English, Japanese, French, Italian or Portuguese.
- **Language of the voices**: Japanese, English, French or Italian, in any combination with the texts.
- **Difficulty, sound, volume, music and records**: those of the original game.
- **Vibration**: with the Jump Pack.
- **Memory card**: saves and loads the game on the VMU. Autosave starts on, and saves after each mission.

While playing, the screen of the VMU shows a map of what is around the character.

## Missions

1. Punish the Evil Merchant
2. Deliver the Secret Message
3. Rescue the Captive Ninja
4. Cross the Checkpoint
5. Execute the Corrupt Minister
6. Infiltrate the Manji Cult
7. Destroy the Foreign Pirates
8. Cure the Princess
9. Reclaim the Castle
10. Free the Princess

## Mission editor

EDITOR, in the title screen, is the one of the Japanese edition: it has 16 missions to play, and lets you make, try and save your own. Start opens
the orders (mission, terrain, characters, patrols, try, save, leave).

| Controller | Terrain | Characters | Patrols |
|---|---|---|---|
| A | place | place | choose; take a step, or wait |
| B | erase | remove | one step back |
| X | turn | | |
| Y (held) | see it in 3D | see it in 3D | see it in 3D |
| L / R | another piece | another kind of character | go to another character |
| Start | orders | orders | end the round, or orders |

Erased ground leaves a void that cannot be stepped on; for somebody to fall there is the PIT piece. In the list of missions to edit, Y deletes the
chosen one, after asking.

It also works with a keyboard and mouse:

| Controller | Keyboard | Mouse |
|---|---|---|
| Stick | arrows | move |
| A | Enter or space | left button |
| B | Backspace or Delete | right button |
| X | R | |
| Y | V | |
| L / R | Q / E, or Page Up / Page Down | wheel |
| Start | Esc | middle or side button |

### Sharing a mission

- **By VMU**: each mission is a file of its own, of 4 or 5 blocks. Copy it with the file menu of the console, or plug that VMU in.
- **By QR codes**: in the screen that shows the mission before playing it, Y turns it into codes. Read them with a phone: it opens
  [the page of the port](https://bowie182.github.io/tenchudreamcast/), which puts the codes together and gives the file for the SD card. The mission
  is not sent to any server.
- **By SD card**: the file goes in the `TENCHU` folder of a FAT16 or FAT32 card, in a **reader on the serial port**. The SD card of a GDEMU does
  not work: the game cannot read it. A VMU is needed too.

## Building

What is in this repository is **not enough** to make the image. It also takes:

- the original Japanese disc of the game (SLPS-01901), as an image of your own;
- the files with the texts and the cover, which are not published: `tools/languages.py`, `tools/portuguese.py`, `tools/editor.py` and
  `disc/0GDTEX.PVR`;
- [KallistiOS](https://github.com/KallistiOS/KallistiOS), `ffmpeg` and Pillow;
- [tenchu-decomp](https://github.com/Fuuzetsu/tenchu-decomp), in the folder next to this one or in `TENCHU_DECOMP=`.

```
make DISC="/path/ninja (track 1).bin"      # build/tenchu.cdi
make check CC32="/path/to/gcc -m32"        # tests on the PC
make check CC32=... MODEL=AYAME            # the same ones, with Ayame
make test DISC=...                         # pictures from Flycast in build/shots
```

## Credits

Tenchu belongs to its owners; this port has nothing to do with them. It is built on
[tenchu-decomp](https://github.com/Fuuzetsu/tenchu-decomp), [KallistiOS](https://github.com/KallistiOS/KallistiOS) and PsyZ (MIT licence, in
`third_party/psyz`).

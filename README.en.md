# Tenchu for the Dreamcast

*[Español](README.md)*

A port of Tenchu to the Dreamcast: the original PS1 game code runs on the console, with its ten missions, the
training, the movies, the endings and the mission editor, all in six languages.

**This repository contains nothing from the game:** no disc, no images or sounds taken from it, no cover art, and none of its text or translations.

- [Features](#features)
- [Cheats](#cheats)
- [Missions](#missions)
- [Mission editor](#mission-editor)
- [Building](#building)
- [Technical notes, in Spanish](docs/TECNICO.md)

## Features

- **New combat, inspired by Tenchu 3**: R locks on to an enemy; the character always faces that enemy, moves around them, blocks
  attacks from the front and dodges in any direction.
- **Map on the VMU**: while playing, its screen shows what is around the character.
- **Mission editor with QR codes**: missions made in the editor can be [shared by QR code](#sharing-a-mission), read with a phone.
- **Keyboard and mouse in the editor**: the mission editor works with a keyboard and mouse, as well as the controller.
- **Control**: ANALOG, or TANK, as on the PS1: left and right turn, up runs and down steps back.
- **Camera**: NORMAL, or FOLLOW, which goes behind the character by itself.
- **Vertical camera**: INVERTED or NORMAL.
- **Text language**: Spanish, English, Japanese, French, Italian or Portuguese.
- **Voice language**: Japanese, English, French or Italian, in any combination with the text.
- **Difficulty, sound, volume, music and records**: same as in the original game.
- **Vibration**: with the Jump Pack.
- **Memory card**: saves and loads the game on the VMU. Autosave is on by default and saves after each mission.

## Cheats

These are the codes of the original game, except for invincibility, which belongs to this port. If there is a button to hold, keep it held for
the whole sequence; the directions are on the D-PAD.

| Where | Cheat | Hold | Sequence |
|---|---|---|---|
| Mission selection | Unlock all the missions | Y | L, R, ←, ↓, →, ↑ |
| Mission selection | Unlock all the enemy layouts | X | L, R, →, ↓, ←, ↑ |
| Item selection | Carry 30 items instead of 15 | Y | L, R, ↑, →, ↓, ← |
| Item selection | Add one of each item, up to its limit | Y | L, R, ↑, ↓, →, ← |
| Item selection | Unlock the special items, including the armour | X | L, R, ←, ↓, →, ↑ |
| Item selection | Another look for Ayame's armour; you need to have the armour | — | L, R, ↓, ↑, ←, → |
| Pause | Restore all your health | — | L, R, →, ↓, ←, ↑ |
| While playing | Turn invincibility on or off; falling into the void still kills | L + R | START |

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

The EDITOR option on the title screen opens the editor from the Japanese edition. It has 16 missions to play and lets you create, test and save
your own. You can edit the terrain, the characters and their patrols.

### Sharing a mission

- **By VMU**: each mission is a separate file of 4 or 5 blocks. Copy it with the console's file menu, or plug in that VMU.
- **By QR codes**: on the screen that shows the mission before you play it, Y turns it into codes. Read them with a phone: it opens
  [the port's page](https://bowie182.github.io/tenchudreamcast/), which puts the codes together and gives you the file for the SD card. The mission
  is not sent to any server.
- **By SD card**: the file goes in the `TENCHU` folder of a FAT16 or FAT32 card, in a **reader on the serial port**. The SD card of a GDEMU does
  not work: the game cannot read it. A VMU is also required.

## Building

What is in this repository is **not enough** to build the image. You also need:

- the original Japanese disc of the game (SLPS-01901), as your own disc image;
- the files with the text and the cover art, which are not published: `tools/languages.py`, `tools/portuguese.py`, `tools/editor.py` and
  `disc/0GDTEX.PVR`;
- [KallistiOS](https://github.com/KallistiOS/KallistiOS), `ffmpeg` and Pillow;
- [tenchu-decomp](https://github.com/Fuuzetsu/tenchu-decomp), in a folder next to this one or in `TENCHU_DECOMP=`.

```
make DISC="/path/ninja (track 1).bin"      # build/tenchu.cdi
make check CC32="/path/to/gcc -m32"        # tests on the PC
make check CC32=... MODEL=AYAME            # the same tests, with Ayame
make test DISC=...                         # screenshots from Flycast in build/shots
```

## Credits

Tenchu belongs to its owners; this port is not affiliated with them. It is built on
[tenchu-decomp](https://github.com/Fuuzetsu/tenchu-decomp), [KallistiOS](https://github.com/KallistiOS/KallistiOS) and PsyZ (MIT licence, in
`third_party/psyz`).

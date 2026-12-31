# Tenchu for the Dreamcast

*[Español](README.md)*

A port of Tenchu to the Dreamcast: the original PS1 game code runs on the console, with its ten missions, Rikimaru and Ayame, the
training, the movies, the endings and the mission editor, all in six languages.

**This repository contains nothing from the game:** no disc, no images or sounds taken from it, no cover art, and none of its text or translations.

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
| STICK | Run to where it points |
| L (held) | Block attacks from the front |
| R (held) | Lock on to the nearest enemy; with none in sight, look around |
| R + STICK + A | Dodge to that side |
| R + A | Dodge backwards |
| R + STICK DOWN + A | Jump backwards |
| X | Attack; press repeatedly to chain attacks |
| A | Jump; against a wall, jump off it |
| A, then A again in the air with the STICK FORWARD | Do a second jump, with a somersault |
| B | Crouch |
| Y | Use the selected item, including the grappling hook; hold to aim throwable items |
| D-PAD UP | Centre the camera |
| D-PAD DOWN (held) | Show the map |
| D-PAD LEFT / RIGHT | Change item |
| START | Pause; while paused, Y + START abandons the mission |

With an enemy locked, the character always faces that enemy and moves around them; stepping back also blocks.

Combinations:

| Move | Buttons |
|---|---|
| Roll | Hold B and tap a direction twice |
| Somersault | DOWN, UP, A (on the D-PAD) |
| Lunge | UP, release, UP + X |
| Diving attack | X in the air |
| Dodge without R | Tap the STICK twice in the same direction |

In the menus, A accepts and B goes back. START skips cutscenes, movies and the briefing.

## Cheats

- **Invincibility**: L + R + START turns it on and off. Hits push you back but do no damage; falling into the void still kills.
- The secret codes of the original game work, except for the developers' menu.

## Options

- **Control**: ANALOG, or TANK, as on the PS1: left and right turn, up runs and down steps back.
- **Camera**: NORMAL, or FOLLOW, which goes behind the character by itself.
- **Vertical camera**: INVERTED or NORMAL.
- **Text language**: Spanish, English, Japanese, French, Italian or Portuguese.
- **Voice language**: Japanese, English, French or Italian, in any combination with the text.
- **Difficulty, sound, volume, music and records**: same as in the original game.
- **Vibration**: with the Jump Pack.
- **Memory card**: saves and loads the game on the VMU. Autosave is on by default and saves after each mission.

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

The EDITOR option on the title screen opens the editor from the Japanese edition. It has 16 missions to play and lets you create, test and save
your own. START opens the command menu (mission, terrain, characters, patrols, test, save, exit).

| Controller | Terrain | Characters | Patrols |
|---|---|---|---|
| A | Place | Place | Select; take a step or wait |
| B | Erase | Remove | Go one step back |
| X | Rotate | | |
| Y (held) | See it in 3D | See it in 3D | See it in 3D |
| L / R | Another piece | Another kind of character | Go to another character |
| START | Command menu | Command menu | End the route, or command menu |

Erased ground leaves a void that cannot be stepped on; use the PIT piece if you want someone to fall. In the list of missions to edit, Y deletes the
selected one after asking for confirmation.

The editor also works with a keyboard and mouse:

| Controller | Keyboard | Mouse |
|---|---|---|
| STICK | ARROWS | MOVE |
| A | ENTER OR SPACE | LEFT BUTTON |
| B | BACKSPACE OR DELETE | RIGHT BUTTON |
| X | R | |
| Y | V | |
| L / R | Q / E, OR PAGE UP / PAGE DOWN | WHEEL |
| START | ESC | MIDDLE OR SIDE BUTTON |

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

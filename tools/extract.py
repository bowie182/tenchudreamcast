#!/usr/bin/env python3
"""Copies what the port needs out of the PS1 disc (raw track 1).

usage: extract.py <track1.bin> <output directory> [editor]

With "editor" it only adds to that directory what the mission editor needs.

Writes the ten missions of the game and the training, which is stage9/, the others in stage2/, stage3/, stage10/, stage11/, stage4/, stage5/, stage6/, stage7/ and stage8/, from TENCHU/DATA.VOL, with the models, textures and motions
of its characters, in a folder for each of the two that can be played what is only of it, in menu/ the
screens around the stage, and the tables that drive it all from TENCHU/MAIN.EXE. The volume is
described in tenchu-decomp/tools/voldump.py: names carry an "@N_" prefix, and a file belongs to the last directory before it. The first
match wins, as the ones after it are of the demo. es/, en/, ja/, fr/, it/ and pt/ have what is different in each language of the text,
with the same names, and voice/ what is in each one of the voices: see languages.py.
The movies are acquire.mov, open.mov, training.mov and, of the end, endriki.mov, endaya.mov and credits.mov, see movie.h, with their sound in stereo/, or in
voice/ when somebody speaks."""
import hashlib
import itertools
import os
import re
import struct
import subprocess
import sys
import tempfile

from languages import LANGUAGES, briefing, dubbed, ending, letters, solid_bars, tims, training, translated
from editor import share_image, table as texts_of_the_editor # after that one, which it is a part of

SECTOR, RAW, HEADER = 2048, 2352, 24
STAGES = (1, 'AKINDO', ''), (2, 'JOUKA', 'stage2/'), (3, 'CAVE', 'stage3/'), (10, 'SEKISHO', 'stage10/'), (11, 'BUKEYA', 'stage11/'), (4, 'TEMPLE', 'stage4/'), (5, 'JOUKA2', 'stage5/'), (6, 'CAVE2', 'stage6/'), (7, 'CASTLE', 'stage7/'), (8, 'YAMIJOU', 'stage8/'), (9, 'TANREN', 'stage9/') # their number and folder in the game, and here


# MAIN.EXE of SLPS-01901; addresses from tenchu-decomp/config/symbols.main.exe.txt
MAIN_SHA256 = '0690a5c14ff3e975ebcb3de26e196a4dbb6afc992677d0de2cbcf86af9993558'
HUMAN_DATA, HUMAN_STRIDE = 0x80088A8C, 24
WEAPON_MODEL, WEAPON_STRIDE = 0x8008986C, 12
LAYOUT_ENEMIES, LAYOUT_STRIDE = 30, 136
DISGUISES = 0x8008E3EC # HensinT: for each stage and player
APPEARANCE = 0x8008F188 # StageAppearance: for each stage number, a list
NINKEN = 0xA9
LORD_OR_PRINCESS = 6, 5 # TONO and HIME: who the player trains for
MUSIC, MUSIC_IDS = 0x80012980, 0x8008ea2c # MusicTable, MusicIdByTrack
EVENT_VOICES = 0x800134E0 # EventVoiceTables
# The voices, by their folder in voice/: which of the tables, their file, and the folders of the sounds and the scenes
VOICES = {'en': (0, b'EVENT_E.XA', 'ENGLISH', 'ENGLISH'), 'ja': (3, b'EVENT_J.XA', 'SOUND', 'ANIM'),
          'fr': (1, b'EVENT_F.XA', 'FRENCH', 'FRENCH'), 'it': (2, b'EVENT_I.XA', 'ITALIAN', 'ITALIAN')}
STAGE_CHARACTERS = 0x8008E6DC # StageChar
INTRO_VOICES, INTRO_FIRST = 0x8008E82C, 18 # IntroVoiceTable, and the number of its cue 0
BRIEFINGS_AT = 0x8008EA90 # BriefingAssets: 11 stages for each language, in the order of EventVoiceTables
NARRATION, TRAINING, MOVIE_BLOCK = 90, 91, 65536 # as in menu.c, main.c and movie.h
MOVIES = ('ACQUIRE', 'acquire', 122), ('OPEN06', 'open', 120), ('TRAINING', 'training', None), ('ENDRIKI', 'endriki', 140), ('ENDAYA', 'endaya', 141), ('ENDING', 'credits', 142) # as in main.c; the third one is silent
ENDINGS = {140: ('ENDR', 'STAGE12R'), 141: ('ENDA', 'STAGE12A'), 142: ('ENDC', 'STAGE13R')} # the voices of the last three, and when: the movie only has the music
MUSIC_RATE = 22050 # as in main.c
ITEM_MODELS = 20, 21, 25, 26, 27, 28, 31 # MODEL_SYURIKEN... of main.exe.h
DOOR_DATA, PITFALL_DATA = 0x8008E624, 0x8008E6A8 # DoorData, PitfallData
SCROLL_NAMES = 0x80012788 # MiscTimNames
ROW_EFFECT, DOOR, PITFALL, SCROLL = 11, 1, 2, 5 # STAGE.CON and MiscType
PLAYERS = 'RIKIMARU', 'AYAME'
MENU_MUSIC = 109, 110, 112, 113 # lost, won, the title and the choice of character
ALL_MUSIC = {*range(100, 116), 126, 127, 130} # what the options play: track_ids of menu.c
# The screens, with the names that their code asks for, in lower case
MENU = ('OPEN/TITLE.ARC', 'START/FADEIO.TIM', 'PLAYER/PLAY_E.ARC', 'MOTION/STAGE9.AMD', 'HUMAN/RIKIMARU.TPD',
        'HUMAN/AYAME.TPD', 'DEMO/ITEMSELE.TIM', 'DEMO/ITEMHELP.ARC', 'DEMO/NUMBER.TIM', 'DEMO/RS_ENG.TIM',
        'DEMO/RANKS_E.ARC', 'DEMO/GOV_E.ARC', 'DEMO/GOV_E_R.ARC', 'DEMO/GOV_E_A.ARC',
        'PLAYER/PLAY_J.ARC', 'DEMO/ITEMSELJ.TIM', 'DEMO/ITEMHELJ.ARC', 'DEMO/RS_JAP.TIM',
        'DEMO/RS_E_ENG.TIM', 'DEMO/RS_E_JAP.TIM', 'DEMO/RANKS_J.ARC', 'DEMO/GOV_J.ARC', 'DEMO/GOV_J_R.ARC', 'DEMO/GOV_J_A.ARC',
        'DEMO/TRN_ENG.TIM', 'DEMO/TRN_JAP.TIM', 'SCORE/SELSTG_E.ARC', 'SCORE/SELSTG_J.ARC', 'MENU/MENU_J.ARC')
SLICES = (0x80011000, 0x3000), (0x80086000, 0x12000) # the same ones as in walk.c
# The mission editor, TRIAL.EXE; addresses from tenchu-decomp/config/symbols.trial.exe.txt
TRIAL_SLICES = (0x80011000, 0x1000), (0x80085000, 0xB000), (0x80097000, 0x1000) # the same ones as in trial.c
TRIAL_APPEARANCE, TRIAL_HUMANS, TRIAL_TORA = 0x80087dbc, 0x80089dc0, 0x8008d49c # StageAppearance, HumanData, ToraVoiceTable
THEMES, PRESETS = 12, 16
HERB = 0xAA
TRIAL_IMAGES = ('TRIAL.ARC', 'MAPMAKE.ARC', 'INPJP.ARC', 'NINSET.ARC', 'SUCCESS.ARC', 'FAIL.ARC', 'ROUSOKU.ARC', 'NUMFONT.ARC', 'MPRV.ARC', 'NEWREC.ARC',
                'TRIALCMN.TPD', 'ENEMYIMG.TPD', 'TIME.TIM', 'BAR.TIM', 'FAIL.TIM', 'DRAGON.TIM', 'NEWAYA.TIM', 'NEWRIKI.TIM')
TRIAL_CUES = 2, 4, 8, 10, 37, 38 # what is said when a mission of the editor ends, besides TORA.XA


def as_model(tmd):
    """A model archive of a single piece"""
    return struct.pack('<I2h6hI', 0, 1, 0, -1, 0, 0, 0, 0, 0, 16) + tmd


def images_of(archive):
    at = tims(archive) + [len(archive)]
    return [archive[start:end] for start, end in zip(at, at[1:])]


def packed(images):
    """A texture pack of those TIM files"""
    offsets = [4 * len(images) + sum(map(len, images[:i])) for i in range(len(images))]
    return struct.pack(f'<I2H{len(images)}I', 0, len(images), 0, *offsets) + b''.join(images)


def poem(pack):
    """The six verses of ANIM/TANKA.TPD, of 16 colours, to a part of the VRAM where nothing of the port is: there the subtitles were"""
    at = [offset + 8 for offset in struct.unpack_from('<6I', pack, 8)] + [len(pack)]
    images = [bytearray(pack[a:b]) for a, b in zip(at, at[1:])]
    for i, image in enumerate(images):
        assert struct.unpack_from('<2I', image) == (16, 8) and struct.unpack_from('<I', image, 8)[0] == 44
        assert struct.unpack_from('<2h', image, 60) == (5, 160)
        struct.pack_into('<2h', image, 12, 928, 416 + i)
        struct.pack_into('<2h', image, 56, 928 + 5 * i, 256)
    return images


def archived(archive, index):
    """One of the TMDs of a model archive"""
    offset = lambda i: struct.unpack_from('<I', archive, 4 + 4 * i)[0] + 4
    count = struct.unpack_from('<h', archive)[0]
    return archive[offset(index):offset(index + 1) if index + 1 < count else len(archive)]


def main(image, out, only=None):
    disc = open(image, 'rb')

    def read(lba, offset, size):
        first, last = offset // SECTOR, (offset + size + SECTOR - 1) // SECTOR
        disc.seek((lba + first) * RAW)
        raw = b''.join(disc.read(RAW)[HEADER:HEADER + SECTOR] for _ in range(first, last))
        data = raw[offset - first * SECTOR:][:size]
        if len(data) != size:
            sys.exit(f'{image}: truncated')
        return data

    def find(lba, size, name):
        directory, pos = read(lba, 0, size), 0
        while pos < size:
            length = directory[pos]
            if not length:
                pos = (pos // SECTOR + 1) * SECTOR
                continue
            entry = directory[pos:pos + length]
            if entry[33:33 + entry[32]].split(b';')[0] == name:
                return struct.unpack_from('<I', entry, 2)[0], struct.unpack_from('<I', entry, 10)[0]
            pos += length
        sys.exit(f'{image}: no {name.decode()}')

    pvd = read(16, 0, SECTOR)
    if pvd[1:6] != b'CD001':
        sys.exit(f'{image}: not a raw MODE2/2352 track')
    root = struct.unpack_from('<I', pvd, 158)[0], struct.unpack_from('<I', pvd, 166)[0]
    tenchu = find(*root, b'TENCHU')
    volume, _ = find(*tenchu, b'DATA.VOL')
    exe = read(find(*tenchu, b'MAIN.EXE')[0], 0, find(*tenchu, b'MAIN.EXE')[1])
    if hashlib.sha256(exe).hexdigest() != MAIN_SHA256:
        sys.exit('MAIN.EXE: not the Japanese release (SLPS-01901)')

    head = read(volume, 0, 20)
    if head[:11] != b'AFS_VOL_200':
        sys.exit('DATA.VOL: not an AFS volume')
    count, index = struct.unpack_from('>II', head, 12)
    table, files, directory, folders = read(volume, index, count * 36), {}, '', {}
    for i in range(count):
        mark, kind, pos, _, size, name = struct.unpack_from('>2sHIII20s', table, i * 36)
        if mark != b'IX':
            sys.exit('DATA.VOL: bad index')
        inside, name = re.fullmatch(r'(?:@(\d+)_)?(.*)', name.split(b'\0')[0].decode('latin-1')).groups()
        if kind == 2: # inside the folder of that row, from the fourth one on, as all of them are in the first three
            directory, folders[i] = name, folders.get(int(inside or 0), '') + name + '/' if i > 2 else ''
        else:
            files.setdefault(f'{directory}/{name}', (pos, size))
            # with all of its path, as TRIAL has people, motions and images with the names of those of the game that are others
            files.setdefault(f'{folders[max(folders)]}{name}', (pos, size))

    def contents(path):
        if path not in files:
            sys.exit(f'DATA.VOL: no {path}')
        return read(volume, *files[path])

    def write(name, data):
        name = os.path.join(out, name)
        os.makedirs(os.path.dirname(name), exist_ok=True)
        with open(name, 'wb') as f:
            f.write(data)

    def save(name, path, change=bytes):
        write(name, change(contents(path)))
        for language in LANGUAGES:
            if (data := translated(language, path, contents)) is not None:
                write(f'{language}/{name}', change(data))

    base = struct.unpack_from('<I', exe, 0x18)[0] - 0x800
    assert all(address >= base for address, _ in SLICES)

    def names(table, stride, kind, name, exe=exe):
        """{kind: name} for the rows of a table, up to the one of kind -1"""
        found, row = {}, table - base
        while (key := struct.unpack_from('<h', exe, row + kind)[0]) != -1:
            start = struct.unpack_from('<I', exe, row + name)[0] - base
            found[key] = exe[start:exe.index(b'\0', start)].decode('ascii')
            row += stride
        return found

    def editor():
        """The mission editor: its screens in menu/, the pieces of the maps in theme/, and sounds, people and motions in trial/. MAIN.EXE
        and it share the rest"""
        trial = read(find(*tenchu, b'TRIAL.EXE')[0], 0, find(*tenchu, b'TRIAL.EXE')[1])
        write('trial.dat', b''.join(trial[address - base:][:size].ljust(size, b'\0') for address, size in TRIAL_SLICES))
        for language in LANGUAGES:
            write(f'{language}/menu/trial.txt', texts_of_the_editor(language))
        for name in TRIAL_IMAGES:
            save(f'menu/{name.lower()}', f'IMAGE/{name}')
        for name in 'CARD_J.TXT', 'MCARD.TIM', 'MBUTTONJ.TIM', 'XTOSELJ.TIM', 'FADEIO.TIM':
            save(f'menu/{name.lower()}', f'START/{name}')
        for language in LANGUAGES:
            with open(os.path.join(out, language, 'menu/trial.arc'), 'rb') as f:
                write(f'{language}/menu/qr.tim', share_image(bytearray(f.read()), bytearray(contents('START/XTOSELJ.TIM'))))
        for i in range(PRESETS):
            save(f'menu/preset{i}.msn', f'PRESET/PRESET{i}.MSN')
        everybody, kinds = names(TRIAL_HUMANS, HUMAN_STRIDE, 0, 16, trial), {HERB, *LORD_OR_PRINCESS}
        for i in range(THEMES):
            for end in 'LND', 'TPD':
                save(f'menu/theme{i}.{end.lower()}', f'THEME/THEME{i}.{end}')
            save(f'menu/trial{i + 1}.tpd', f'IMAGE/TRIAL{i + 1}.TPD')
            save(f'menu/prv{i + 1:02}.tim', f'IMAGE/PRV{i + 1:02}.TIM')
            save(f'trial/{i + 1}.amd', f'MOTION/TRIAL{i + 1}.AMD')
            for player in 'RA':
                save(f'trial/{i + 1}{player.lower()}.vab', f'TRIAL/TRIAL{i + 1}{player}.VAB')
            row = struct.unpack_from('<I', trial, TRIAL_APPEARANCE + 4 * (i + 1) - base)[0] - base
            while (kind := struct.unpack_from('<h', trial, row)[0]) != -1:
                kinds.add(kind)
                row += 2
        for path in files:
            if path.startswith('THEME/') and path.endswith('.TMD'):
                save(f'theme/{path[6:-4].lower()}.mad', path, as_model)
        # Its people have their textures in other places of the VRAM, those of its own packs, and not where the game has them
        for name in sorted({everybody[kind] for kind in kinds} | set(PLAYERS)):
            save(f'trial/human/{name}.mad', f'TRIAL/HUMAN/{name}.MAD')
        for name in set(names(WEAPON_MODEL, WEAPON_STRIDE, 4, 0).values()):
            if f'TRIAL/HUMAN/WEAPON/{name}.TMD' in files:
                save(f'trial/weapon/{name}.mad', f'TRIAL/HUMAN/WEAPON/{name}.TMD', as_model)
        save('trial/common.tpd', 'TRIAL/IMAGE/COMMON.TPD')
        save('trial/common.amd', 'TRIAL/HUMAN/MOTION/COMMON.AMD')
        for player in PLAYERS:
            save(f'trial/{player}.amd', f'TRIAL/HUMAN/MOTION/{player}.AMD')
        row = TRIAL_TORA - base
        while trial[row] != 0xFF:
            song(b'TORA.XA', trial[row + 1], trial[row + 2:row + 6], f'mono/{200 + trial[row]}.adpcm', 1)
            row += 6
        for voice, (number, file, _, _) in VOICES.items():
            for cue in TRIAL_CUES:
                row = struct.unpack_from('<I', exe, EVENT_VOICES + 4 * number - base)[0] - base
                while exe[row] != cue:
                    row += 6
                song(file, exe[row + 1], exe[row + 2:row + 6], f'voice/{voice}/mono/{cue}.adpcm', 1)

    # The parts of the XA files, where a time is of 150 sectors per second
    def song(name, channel, times, path, sides, most=999):
        first, last = (150 * (60 * int(f'{m:x}') + int(f'{s:x}')) for m, s in (times[:2], times[2:]))
        last = min(last, first + 150 * most) # seconds
        disc.seek((find(*find(*tenchu, b'XA'), name)[0] + first) * RAW)
        sectors = (disc.read(RAW) for _ in range(first, last))
        adpcm(b''.join(sector for sector in sectors if sector[17] == channel and sector[18] & 4), path, sides)

    def adpcm(data, path, sides, form='psxstr'):
        path = os.path.join(out, path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-f', form, '-i', '-', '-ar', str(MUSIC_RATE),
                        '-ac', str(sides), '-c:a', 'adpcm_yamaha', '-f', 'data', '-map', '0:a', path],
                       input=data, check=True)

    editor()
    if only == 'editor':
        return

    # The players, everybody in the three layouts of the stages or that comes later, and any weapon
    people, kinds = names(HUMAN_DATA, HUMAN_STRIDE, 0, 16), {NINKEN}
    for stage, folder, there in STAGES:
        for n in (1, 2, 3):
            save(f'{there}layout{n}', f'{folder}/IE_{n}')
            with open(os.path.join(out, f'{there}layout{n}'), 'rb') as f:
                kinds |= {kind for kind, in struct.iter_unpack(f'<h{LAYOUT_STRIDE - 2}x',
                                                               f.read(LAYOUT_ENEMIES * LAYOUT_STRIDE))}
        row = STAGE_CHARACTERS - base
        while (one := struct.unpack_from('<2h', exe, row))[0] != -1:
            kinds |= set(LORD_OR_PRINCESS if one[1] == -2 else one[1:]) if one[0] == stage else set()
            row += 14
        kinds |= set(exe[DISGUISES - base + 2 * (stage - 1):][:2])
        row = struct.unpack_from('<I', exe, APPEARANCE + 4 * stage - base)[0] - base
        while stage > 1 and (kind := struct.unpack_from('<h', exe, row)[0]) != -1:
            kinds |= {kind & 0xFF}
            row += 2
    for name in set(PLAYERS) | {people[kind] for kind in kinds - {-1}}:
        save(f'human/{name}.mad', f'HUMAN/{name}.MAD')
    for name in set(names(WEAPON_MODEL, WEAPON_STRIDE, 4, 0).values()):
        if f'WEAPON/{name}.TMD' in files: # some were left out of the game
            save(f'weapon/{name}.mad', f'WEAPON/{name}.TMD', as_model)

    def text(address):
        return exe[address - base:exe.index(b'\0', address - base)]

    # The doors of the stages, and their water
    models = set(ITEM_MODELS)
    for _, folder, there in STAGES:
        construction, scrolls = read(volume, *files[f'{folder}/STAGE.CON']), []
        for kind, _, effect, number, _, _, _, model_kind, _ in struct.iter_unpack('<2h7i', construction[:len(construction) // 32 * 32]):
            if kind == ROW_EFFECT and effect in (DOOR, PITFALL):
                row = (DOOR_DATA if effect == DOOR else PITFALL_DATA) + 12 * model_kind - base
                models |= set(struct.unpack_from('<2i', exe, row)) - {-1}
            elif kind == ROW_EFFECT and effect == SCROLL:
                name = text(struct.unpack_from('<I', exe, SCROLL_NAMES + 4 * number - base)[0]).decode('ascii').upper()
                scrolls.append(read(volume, *files[f'IMAGE/{name}']))
        write(f'{there}scroll.tpd', packed(scrolls + (poem(contents('ANIM/TANKA.TPD')) if folder == 'BUKEYA' else [])))
    for i in models:
        save(f'item/{i}.mad', 'IMAGE/MODELS.ARC', lambda archive: as_model(archived(archive, i)))
    save('images.tpd', 'IMAGE/IMAGES.ARC', lambda archive: packed(solid_bars(images_of(archive))))
    write('font.bin', letters())
    for path in MENU:
        save(f"menu/{path.split('/')[1].lower()}", path)
    save('common.amd', 'MOTION/COMMON.AMD')
    save('common.tpd', 'IMAGE/COMMON.TPD')
    for stage, folder, there in STAGES:
        for path, name in ((f'MOTION/STAGE{stage}.AMD', 'stage.amd'), (f'ANIM/STAGE{stage}.ESD', 'stage.esd'),
                           (f'{folder}/MAP.MAD', 'map.mad'), (f'{folder}/OBJECTS.MAD', 'objects.mad'),
                           (f'{folder}/STAGE.CON', 'stage.con'), (f'{folder}/STAGE.ACM', 'stage.acm'),
                           (f'{folder}/TIM.TPD', 'stage.tpd'),
                           (f'{folder}/TITLE_E.TIM', 'menu/title_e.tim'), (f'{folder}/TITLE_J.TIM', 'menu/title_j.tim')):
            save(there + name, path)
        save(f'{there}chart.tpd', f'{folder}/CHIZU.TIM', lambda image: packed([image])) # the map that select shows
        for path in (f'ST{stage:03}.TIM', f'MOJO{stage}.TIM'): # what is said before the mission
            if f'DEMO/{path}' in files: # not before the training
                save(f'{there}menu/{path.lower()}', f'DEMO/{path}')
        for language in LANGUAGES:
            write(f'{language}/{there}briefing.txt', briefing(language, stage))
    save('stage5/boss.acm', 'JOUKA2/BALMER.ACM') # the ship, where only its captain walks
    for player in PLAYERS:
        save(f'{player}/model.tpd', f'HUMAN/{player}.TPD')
        save(f'{player}/model.amd', f'MOTION/{player}.AMD')
    for voice, (_, _, sounds, scenes) in VOICES.items():
        save(f'voice/{voice}/menu/stage9r.vab', f'{sounds}/STAGE9R.VAB')
        for (stage, _, there), player in itertools.product(STAGES, PLAYERS):
            who = f'STAGE{stage}{player[0]}'
            save(f'voice/{voice}/{there}{player}/sounds.vab', f'{sounds}/{who}.VAB') # with the voices of the player too
            for language in LANGUAGES: # the subtitles are of one language and what is heard, and when, of the other
                spoken = language if language in VOICES else 'en'
                path = f'{VOICES[spoken][3]}/{who}.CAD'
                lines = translated(language, path, contents) or contents(path)
                script = contents(f'{scenes}/{who}.CAD')
                write(f'{language}/{there}{player}/{voice}.cad', lines if voice == spoken else dubbed(script, voice, lines, spoken))

    # What they play: music, from 100 on, and voices. Each one is a part of one of the channels of an
    # XA file, of which 150 sectors are read per second
    def commands(name, form):
        with open(os.path.join(out, name), 'rb') as f:
            data = f.read()
        size = struct.calcsize(form)
        return struct.iter_unpack(form, data[:len(data) // size * size])

    def spoken(sound, bank, script, path):
        """The sound of a movie with the voices of a bank over it, each one from the frame that the script says, of 15 per second"""
        path = os.path.join(out, path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        tones, body = 32 + 128 * 16, 32 + 128 * 16 + 512 + 512
        sizes, time, said = struct.unpack_from('<256H', bank, tones + 512), 0, []
        for kind, value, number, *_ in struct.iter_unpack('<6h', script[:len(script) // 12 * 12]):
            if kind == 1 and value == 0:
                break
            time = value if kind == 1 else time
            if kind == 5:
                vag, = struct.unpack_from('<H', bank, tones + 32 * number + 22)
                if vag == 0: # the Japanese one has a gap
                    continue
                start = body + 8 * sum(sizes[:vag])
                said.append((time, bank[start:start + 8 * sizes[vag]]))
        with tempfile.TemporaryDirectory() as folder:
            files = [os.path.join(folder, 'movie.str')]
            with open(files[0], 'wb') as f:
                f.write(sound)
            for i, (_, voice) in enumerate(said):
                files.append(os.path.join(folder, f'{i}.vag'))
                with open(files[-1], 'wb') as f:
                    f.write(b'VAGp' + struct.pack('>4I', 32, 0, len(voice), 22050) + bytes(28) + voice)
            late = ''.join(f'[{i + 1}]pan=stereo|c0=c0|c1=c0,adelay={time * 1000 // 15}:all=1[v{i}];' for i, (time, _) in enumerate(said))
            subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', *itertools.chain(*(('-f', 'vag' if name.endswith('vag') else 'psxstr', '-i', name) for name in files)),
                            '-filter_complex', late + '[0:a]' + ''.join(f'[v{i}]' for i in range(len(said))) + f'amix=inputs={len(files)}:normalize=0:duration=first[a]',
                            '-map', '[a]', '-ar', str(MUSIC_RATE), '-ac', '2', '-c:a', 'adpcm_yamaha', '-f', 'data', path], check=True)

    music = set(MENU_MUSIC) | ALL_MUSIC | {cue for *_, there in STAGES for _, mode, cue in commands(f'{there}stage.esd', '<4xBBh12x') if mode == 8}
    for voice, (number, file, _, _) in VOICES.items():
        cues = set()
        for (*_, there), player in itertools.product(STAGES, PLAYERS):
            for mode, _, cue in commands(f'en/{there}{player}/{voice}.cad', '<2h6xh'):
                if mode == -1:
                    break
                if mode == 0 and cue > 1: # 1 is that of the movie of the training, which has its own
                    cues.add(cue)
        music |= {cue for cue in cues if cue >= 100}
        voices = struct.unpack_from('<I', exe, EVENT_VOICES + 4 * number - base)[0] - base
        for cue in sorted(cue for cue in cues if cue < 100):
            row = voices
            while exe[row] != cue:
                if exe[row] == 0xFF:
                    sys.exit(f'MAIN.EXE: no voice {cue}')
                row += 6
            song(file, exe[row + 1], exe[row + 2:row + 6], f'voice/{voice}/mono/{cue}.adpcm', 1)
        for stage, folder, there in STAGES:
            if folder == 'TANREN':
                continue
            cue, = struct.unpack_from('<H', exe, BRIEFINGS_AT + 12 * (11 * number + stage - 1) + 8 - base)
            row = INTRO_VOICES - base
            while exe[row] != cue - INTRO_FIRST:
                if exe[row] == 0xFF:
                    sys.exit(f'MAIN.EXE: no narration {cue}')
                row += 6
            song(b'INTRO.XA', exe[row + 1], exe[row + 2:row + 6], f'voice/{voice}/{there}mono/{NARRATION}.adpcm', 1,
                 57 if (voice, stage) == ('ja', 6) else 999) # and then 6 s of silence, for which the subtitles would be late
        # The movie of the training has its voice in a bank of a single sound, which the game plays an octave below its 44100 Hz
        bank = contents(f'{VOICES[voice][2]}/TRAINING.VAB')
        assert struct.unpack_from('<3H', bank, 18)[:2] == (1, 1)
        said = bank[32 + 128 * 16 + 512 + 512:]
        assert struct.unpack_from('<2H', bank, 32 + 128 * 16 + 512) == (0, len(said) // 8)
        adpcm(b'VAGp' + struct.pack('>4I', 32, 0, len(said), 22050) + bytes(28) + said, f'voice/{voice}/mono/{TRAINING}.adpcm', 1, 'vag')
        for language in LANGUAGES:
            write(f'{language}/training/{voice}.txt', training(language, voice, contents))
            for name, number in ('endriki', '12R'), ('endaya', '12A'):
                write(f'{language}/{name}/{voice}.txt', ending(language, number, contents))
    for cue in sorted(music):
        row = exe.index(bytes([cue - 100]), MUSIC_IDS - base) - (MUSIC_IDS - base)
        name, channel, *times = struct.unpack_from('<I5B', exe, MUSIC + 12 * row - base)
        song(text(name), channel, times, f'stereo/{cue}.adpcm', 2)
    # The movies: sectors of their sound and of the pieces of their frames, which are all in order
    for name, short, cue in MOVIES:
        lba, size = find(*find(*tenchu, b'MOVIE'), f'{name}.STR'.encode())
        disc.seek(lba * RAW)
        sound, frames = [], []
        for sector in (disc.read(RAW) for _ in range(size // SECTOR)):
            if sector[18] & 4:
                sound.append(sector)
            elif sector[HEADER:HEADER + 4] == b'\x60\x01\x01\x80':
                piece, _, _, bytes_, wide, high = struct.unpack_from('<2H2I2H', sector, HEADER + 4)
                assert (wide, high) == (320, 240)
                if piece == 0:
                    frames.append((bytes_, []))
                frames[-1][1].append(sector[HEADER + 32:HEADER + SECTOR])
        if cue in ENDINGS:
            for voice, (_, _, sounds, scenes) in VOICES.items():
                spoken(b''.join(sound), contents(f'{sounds}/{ENDINGS[cue][0]}.VAB'), contents(f'{scenes}/{ENDINGS[cue][1]}.CAD'), f'voice/{voice}/stereo/{cue}.adpcm')
        elif cue:
            adpcm(b''.join(sound), f'stereo/{cue}.adpcm', 2)
        film = [b'']
        for bytes_, pieces in frames:
            bytes_ = (bytes_ + 3) & ~3
            frame = struct.pack('<I', bytes_) + b''.join(pieces)[:bytes_]
            assert len(frame) == 4 + bytes_
            if len(film[-1]) + len(frame) > MOVIE_BLOCK:
                film.append(b'')
            film[-1] += frame
        write(f'{short}.mov', b''.join(block.ljust(MOVIE_BLOCK, b'\0') for block in film))
    for folder, folders, names_there in os.walk(out): # on the disc they are the same
        assert len({name.lower() for name in folders + names_there}) == len(folders + names_there), folder
    with open(os.path.join(out, 'main.dat'), 'wb') as f:
        for address, size in SLICES:
            f.write(exe[address - base:][:size].ljust(size, b'\0'))


if __name__ == '__main__':
    if len(sys.argv) not in (3, 4) or sys.argv[3:] not in ([], ['editor']):
        sys.exit(__doc__)
    main(*sys.argv[1:])

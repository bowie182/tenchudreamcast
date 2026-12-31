# Tenchu for the Dreamcast.
#   make DISC="/path/ninja (track 1).bin"            # build/tenchu.cdi, for a CD-R or a GDEMU
#   make -j2 check                                   # host tests, with what has been taken from the disc
#   make -j2 check MODEL=AYAME                       # and with the other playable character
#   make test DISC=...                               # pictures from Flycast in build/shots
KOS_ENVIRON ?= /opt/toolchains/dc/kos/environ.sh
MODEL ?= RIKIMARU
JOBS ?= 2
# ON: tells where it is through the serial port, which stops the console for some 20 ms per second
TRACE ?= OFF
# "make check" needs a compiler for 32-bit x86 with its address sanitizer
CC32 ?= gcc -m32
TENCHU_DECOMP ?= $(CURDIR)/../tenchu-decomp
DATA := $(CURDIR)/build/disc
OUT := build/dc# another one with CFLAGS="-DCHARACTER=1 -DSTART_STAGE=9 -DLAYOUT=2", to go straight there
ELF = $(OUT)/tenchu-dc.elf
CDI := build/tenchu.cdi

.PHONY: all elf cdi test check check-movie check-adpcm check-mad check-motion check-atlas check-qr check-walk check-story clean
all: cdi

# Its last file. Each time that what is taken changes, as all of the folder goes on the disc
$(DATA)/main.dat: tools/extract.py tools/languages.py tools/portuguese.py
	@test -f "$(DISC)" || { echo 'set DISC="/path/ninja (track 1).bin"'; exit 1; }
	rm -rf $(DATA) && mkdir -p $(DATA)
	tools/extract.py "$(DISC)" $(DATA)

elf:
	. $(KOS_ENVIRON) && cmake -Wno-dev -S . -B $(OUT) -DCMAKE_BUILD_TYPE=Release -DTENCHU_DECOMP=$(TENCHU_DECOMP) -DTRACE=$(TRACE) \
		-DCMAKE_TOOLCHAIN_FILE=$$KOS_BASE/utils/cmake/kallistios.toolchain.cmake
	. $(KOS_ENVIRON) && cmake --build $(OUT) --parallel $(JOBS)

# The console descrambles what it boots from a CD-R, whose second session starts at sector 11702
cdi: elf $(DATA)/main.dat
	rm -rf build/cd && mkdir -p build/cd
	. $(KOS_ENVIRON) && $$KOS_OBJCOPY -R .stack -O binary $(ELF) build/cd/plain.bin && \
		$$KOS_BASE/utils/scramble/scramble build/cd/plain.bin build/cd/1ST_READ.BIN && \
		$$KOS_BASE/utils/makeip/makeip -f -g "TENCHU" build/cd/IP.BIN && \
		mkisofs -quiet -C 0,11702 -V TENCHU -G build/cd/IP.BIN -l -o build/cd/tenchu.iso build/cd/1ST_READ.BIN disc/0GDTEX.PVR $(DATA) && \
		$$KOS_BASE/../img4dc/cdi4dc/cdi4dc build/cd/tenchu.iso $(CDI)
	rm -r build/cd

test: TRACE = ON
test: CDI = build/trace.cdi
test: cdi
	tools/fly.sh $(CDI) build/shots/title 15 20 25 30 35 40
	grep -a tenchu: build/shots/title.log | tail -20

check: check-mad check-movie check-adpcm check-motion check-atlas check-qr check-walk

check-qr:
	mkdir -p build
	$(CC) -g -O1 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover tests/test_qr.c src/qr.c -o build/test_qr
	env -u LD_PRELOAD build/test_qr

check-mad:
	mkdir -p build
	$(CC) -g -O1 -Wall -Wextra -D__psyz -Ithird_party/psyz/psyz/include -fsanitize=address,undefined -fno-sanitize-recover \
		-fno-sanitize=alignment tests/test_mad.c src/mad.c src/stage.c -lm -o build/test_mad
	env -u LD_PRELOAD build/test_mad $(DATA)/human/$(MODEL).mad $(DATA)/$(MODEL)/model.tpd $(addprefix $(DATA)/,map.mad objects.mad stage.con) \
		$(DATA)/human/*.mad $(DATA)/weapon/*.mad $(DATA)/item/*.mad $(DATA)/stage*/*.mad

check-movie:
	mkdir -p build
	$(CC) -g -O2 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover tests/test_movie.c src/movie.c -o build/test_movie
	env -u LD_PRELOAD build/test_movie $(DATA)

check-adpcm:
	mkdir -p build
	$(CC) -g -O2 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover tests/test_adpcm.c -o build/test_adpcm
	set -e; for one in stereo/100:2 stereo/105:2 voice/ja/mono/91:1; do from=$(DATA)/$${one%:*}.adpcm; sides=$${one#*:}; \
		ffmpeg -loglevel error -y -f s8 -ar 22050 -ac $$sides -c:a adpcm_yamaha -i $$from -f s16le build/adpcm.pcm; \
		env -u LD_PRELOAD build/test_adpcm $$from build/adpcm.pcm $$sides; done; rm build/adpcm.pcm

# The part of PsyZ that keeps the textures, as it is there
DC_GPU := third_party/psyz/psyz/src/dc/dc_gpu.c
check-atlas:
	mkdir -p build/walk
	sed -n '/^#define ATLAS_W 1024/,/^static uint32_t prim_argb/p' $(DC_GPU) | sed '$$d' >build/walk/atlas.inc
	sed -n '/^static int prims_place/,/^\/\/ 0x1C in the highest/p' $(DC_GPU) >>build/walk/atlas.inc
	$(CC) -O2 -g -fwrapv -fsanitize=address,undefined -fno-sanitize-recover -Ibuild/walk tests/test_atlas.c -o build/test_atlas
	env -u LD_PRELOAD ASAN_OPTIONS=detect_leaks=0 build/test_atlas

# Files of the game, as CMakeLists.txt compiles them. The rest of it, which they do not get to use
# here, is left undefined
WALK_GAME := ACTION.C eval_spline_gte_.c HUMAN.C MOTION.C CONFLICT.C CAMERA.C PADCMD.C APPEAR.C WORLD.C THINK.C \
	ITEM.C EFFECT.C INFOVIEW.C MISC.C AUDIO.C SEMNG.C STAGE.C CHRANIM.C check_cheat_command_.c load_balma_area_map_.c swap_balma_area_map_.c
WALK_SCREENS := StageEndScreen.c game_over_screen_.c BriefingAndInventorySelectionScreen.c award_stage_items_.c \
	return_to_menu_.c ResetInventory.c draw_time_.c tile_sprite_.c TITLE.C TITLEMESH.C CHARACTER.C FRONTEND.C briefing_screen_.c RESULTS.C \
	mission_score_screen.c score_screen_input_.c MISSION.C IMAGEGRID.C SetupMenuImageGrid.c OPTIONS.C
# The mission editor, by TRIAL.EXE: all but what trial.c does, or what MAIN.EXE has. Its FRONTEND.C and CHARACTER.C are not those of MENU.EXE
TRIAL_GAME := $(filter-out main.c SCORE.C TELOP.C MEMCARD.C DrawTrialTerrainChunks.c DrawTrialTerrainOrnaments.c UploadTrialGlyph.c PrepareTrialCardIcon.c,$(shell cat src/trial.txt))
GAME_C := $(CC32) -g -O1 -x c -std=gnu89 -nostdinc -w -fwrapv -funsigned-char -fno-strict-aliasing -fsanitize=address -include game.h \
	-DNON_MATCHING -DM2CTX -Dvalloc=tenchu_valloc -I$(TENCHU_DECOMP)/include -I$(TENCHU_DECOMP)/src/main.exe -Isrc
GAME_O := $(patsubst %,build/walk/%.o,$(WALK_GAME) $(WALK_SCREENS) motion.c walk.c draw.c menu.c trial.c qr.c draw_card_help_.c) $(patsubst %,build/walk/trial/%.o,$(TRIAL_GAME))
TEST_WALK := build/test_walk
$(patsubst %,build/walk/%.o,$(WALK_SCREENS)): GAME_C += -DSound=MenuSound -DSoundEx=MenuSoundEx -DSetupAppearance=MenuFreeStage -DSetupSoundEffect=MenuNoSounds -DFindSETone=MenuTone
build/walk/briefing_screen_.c.o: GAME_C += -Dbriefing_screen_=BriefingScreen
build/walk/RESULTS.C.o: GAME_C += -DDrawEndingBackground=DrawMenuBackground -DClearEndingPages=ClearMenuPages -Dcalculate_score=EndingScore
TRIAL_C = $(GAME_C) -include src/trial_game.h
build/walk/trial/THINK.C.o: TRIAL_C += -DTRIAL_THINK
build/walk/INFOVIEW.C.o: GAME_C += -Dreturn_to_menu_=LeavePause
build/walk/trial/PREVIEW.C.o build/walk/trial/ValidateTrialEditorMap.c.o: TRIAL_C += -DTRIAL_REPLACED
build/walk/trial/HUMAN.C.o: TRIAL_C += -DTRIAL_HUMAN
build/walk/trial/RunTrialMission.c.o: TRIAL_C += -DTRIAL_MISSION
build/walk/trial/SetupTrialMission.c.o: TRIAL_C += -DTRIAL_SETUP
build/walk/trial/PreviewTrialTerrain.c.o: TRIAL_C += -DTRIAL_PREVIEW
build/walk/trial/LoadTrialEditorTheme.c.o: TRIAL_C += -DTRIAL_THEME
build/walk/trial/EditTrialTerrain.c.o build/walk/trial/EditTrialCharacters.c.o: TRIAL_C += -DTRIAL_EDITOR
build/walk/trial/EditTrialPatrols.c.o: TRIAL_C += -DTRIAL_PATROLS
build/walk/trial/UpdateTrialTextEntry.c.o build/walk/trial/ShowTrialTextEntry.c.o: TRIAL_C += -DTRIAL_TEXT
build/walk/trial/UpdateTrialEditorCommands.c.o: TRIAL_C += -DTRIAL_COMMANDS
build/walk/trial/ConfirmTrialMission.c.o: TRIAL_C += -DTRIAL_CONFIRM
build/walk/trial/%.o: $(TENCHU_DECOMP)/src/trial.exe/% src/game.h src/trial_game.h
	mkdir -p build/walk/trial
	$(TRIAL_C) -c $< -o $@
build/walk/draw_card_help_.c.o: GAME_C += -include src/trial_game.h
build/walk/draw_card_help_.c.o: GAME_C += -DTRIAL_CARD
RUN32 := env -u LD_PRELOAD ASAN_OPTIONS=detect_leaks=0

build/walk/%.o: $(TENCHU_DECOMP)/src/main.exe/% src/game.h
	mkdir -p build/walk
	$(GAME_C) -c $< -o $@
build/walk/%.o: $(TENCHU_DECOMP)/src/menu.exe/% src/game.h
	mkdir -p build/walk
	$(GAME_C) -c $< -o $@
build/walk/%.o: $(TENCHU_DECOMP)/src/ending.exe/% src/game.h
	mkdir -p build/walk
	$(GAME_C) -c $< -o $@
build/walk/%.o: src/% src/game.h src/walk.h src/motion.h
	mkdir -p build/walk
	$(GAME_C) -c $< -o $@
build/walk/walk.c.o: src/walk.c src/game.h src/walk.h src/motion.h
	mkdir -p build/walk
	$(GAME_C) -c $< -o $@
build/walk/test_motion.c.o: tests/test_motion.c src/motion.h
	mkdir -p build/walk
	$(GAME_C) -c $< -o $@

# The PC cannot read the address 0, as ActSTICKON() does at the end of a wall
build/walk/MOTION.C.o: $(TENCHU_DECOMP)/src/main.exe/MOTION.C src/game.h
	mkdir -p build/walk
	sed 's/if (y != RefrectVector\[map->vector\])/if (map == 0 || y != RefrectVector[map->vector])/' $< >build/walk/MOTION.C
	grep -q 'map == 0 || y' build/walk/MOTION.C
	$(GAME_C) -c build/walk/MOTION.C -o $@

# And these read what is before a table, or around the map, and then do not use it
build/walk/trial/BuildTrialTerrainModel.c.o build/walk/trial/BuildTrialCollisionMap.c.o build/walk/trial/EditTrialMissionSettings.c.o: build/walk/trial/%.o: $(TENCHU_DECOMP)/src/trial.exe/% src/game.h src/trial_game.h Makefile
	mkdir -p build/walk/trial
	sed -e 's/vertex = \(TrialEditorMap\[neighbor_z\]\[neighbor_x\]\[0\]\);/vertex = (u16)neighbor_x < 32 \&\& (u16)neighbor_z < 32 ? \1 : 0xff;/' \
		-e 's/((TrialEditorMap\[neighbor_z\]\[neighbor_x\]\[1\] == TRIAL_EMPTY_TILE/((u16)neighbor_x >= 32 || (u16)neighbor_z >= 32 || &/; s/32 || ((Trial/32 || (Trial/' \
		-e 's/(row, values\[row - TRIAL_OPTION_FIRST_ROW\]/(row, row < TRIAL_OPTION_FIRST_ROW ? 0 : values[row - TRIAL_OPTION_FIRST_ROW]/' $< >build/walk/trial/$*
	! cmp -s $< build/walk/trial/$*
	$(TRIAL_C) -I$(TENCHU_DECOMP)/src/trial.exe -c build/walk/trial/$* -o $@

# It goes by where the PS1 has its variables in the stack; and the last one is a font that is not used
build/walk/mission_score_screen.c.o: $(TENCHU_DECOMP)/src/main.exe/mission_score_screen.c src/game.h
	mkdir -p build/walk
	sed -e 's/sizeof(ScoreResult) + sizeof(u32));/0), initSprite = \&rankSprites[i];/' -e 's/^ *N_STAGE_RANKS \* sizeof(GsSPRITE));/0), initSprite = \&characterSprites[i];/' -e '/LoadTIMAndFree(PathFileRead(path_image_3/d' $< >build/walk/mission_score_screen.c
	test $$(grep -c '0), initSprite = &' build/walk/mission_score_screen.c) = 2
	$(GAME_C) -c build/walk/mission_score_screen.c -o $@

check-motion: build/walk/test_motion.c.o build/walk/motion.c.o build/walk/ACTION.C.o build/walk/eval_spline_gte_.c.o
	$(CC32) -fsanitize=address $^ -o build/test_motion
	$(RUN32) build/test_motion $(DATA) $(MODEL)

# with one of the three layouts of the enemies each
check-walk: check-walk-1 check-walk-2 check-walk-3 check-story check-story-2 check-story-3 check-story-4 check-story-5 check-story-6 check-story-7 check-story-8 check-story-9 check-story-t check-story-e check-story-g check-story-f check-story-w check-radar check-trial-m check-trial-n check-trial-r check-trial-c check-trial-s check-trial-t check-trial-e check-trial-v0 check-trial-v1 check-trial-v2 check-trial-v3
check-story: check-story-0 check-story-1 check-language-10 check-language-21 check-language-00 check-language-02 check-language-23 check-language-32 check-language-43 check-language-30 check-language-51 check-no-poem
check-story-%: $(TEST_WALK)
	$(RUN32) $< $(DATA) $(MODEL) 1 $*
# The other languages, with the screens and the scenes: that of the text and that of the voices, see walk.h
check-language-%: $(TEST_WALK)
	$(RUN32) $< $(DATA) $(MODEL) 1 0 $*
# The fifth mission with the English voices, where Rikimaru does not get a poem
check-no-poem: $(TEST_WALK)
	$(RUN32) $< $(DATA) $(MODEL) 1 5 00
$(TEST_WALK): tests/test_walk.c src/walk.h third_party/psyz/psyz/src/dc/dc_trigger.h $(GAME_O)
	$(CC32) -g -O1 -w -fno-builtin -fsanitize=address -no-pie -Wl,--unresolved-symbols=ignore-all -Wl,--wrap=GetTargetDistance,--wrap=DrawConstruction,--wrap=PadProc,--wrap=MoveHumanoid,--wrap=GetRealPad,--wrap=HumanActionControl,--wrap=PlayMotion,--wrap=RunTrial,--wrap=GetItemType $< $(GAME_O) -lm -o $@
# The mission editor: the missions of the disc, those that are not right, and its screens
TEST_TRIAL := $(patsubst build/test_walk%,build/test_trial%,$(TEST_WALK))
check-trial-%: $(TEST_TRIAL)
	$(RUN32) $< $(DATA) $(MODEL) $*
$(TEST_TRIAL): tests/test_trial.c tests/test_walk.c src/walk.h $(GAME_O)
	$(CC32) -g -O1 -w -Itests -fno-builtin -fsanitize=address -no-pie -Wl,--unresolved-symbols=ignore-all -Wl,--wrap=RunMissionEditor,--wrap=TrialDrawTelop,--wrap=GetTargetDistance,--wrap=DrawConstruction,--wrap=PadProc,--wrap=MoveHumanoid,--wrap=GetRealPad,--wrap=HumanActionControl,--wrap=PlayMotion,--wrap=GetItemType $< $(GAME_O) -lm -o $@
# What the VMU shows at the start of each mission
check-radar: $(TEST_WALK)
	$(RUN32) $< $(DATA) $(MODEL) 1 r
check-walk-%: $(TEST_WALK)
	$(RUN32) $< $(DATA) $(MODEL) $*

clean:
	rm -rf build

cmake_minimum_required(VERSION 3.21)
project(tenchu-dc C CXX)
include($ENV{KOS_BASE}/utils/cmake/kallistios.cmake)

set(CMAKE_DL_LIBS "") # no libdl in KOS
# newlib hides POSIX (flockfile, fileno) under strict -std=c11
add_compile_definitions(_POSIX_C_SOURCE=200809L)
add_subdirectory(third_party/psyz/psyz)

# Files of the game as they are in the decompilation. They, and motion.c which completes
# them, are compiled with its headers and its dialect of C.
set(TENCHU_DECOMP ${CMAKE_CURRENT_SOURCE_DIR}/../tenchu-decomp CACHE PATH "tenchu-decomp checkout")
set(GAME ${TENCHU_DECOMP}/src/main.exe)
set(MENU ${TENCHU_DECOMP}/src/menu.exe)
set(GAME_SCREENS ${MENU}/TITLE.C ${MENU}/TITLEMESH.C ${MENU}/CHARACTER.C ${MENU}/FRONTEND.C
    ${GAME}/StageEndScreen.c ${GAME}/game_over_screen_.c ${GAME}/BriefingAndInventorySelectionScreen.c
    ${GAME}/award_stage_items_.c ${GAME}/return_to_menu_.c ${GAME}/ResetInventory.c ${GAME}/draw_time_.c
    ${GAME}/tile_sprite_.c ${GAME}/briefing_screen_.c ${TENCHU_DECOMP}/src/ending.exe/RESULTS.C
    ${GAME}/score_screen_input_.c ${MENU}/MISSION.C ${MENU}/IMAGEGRID.C ${MENU}/SetupMenuImageGrid.c ${MENU}/OPTIONS.C)
set_source_files_properties(${GAME_SCREENS} PROPERTIES
    COMPILE_DEFINITIONS "Sound=MenuSound;SoundEx=MenuSoundEx;SetupAppearance=MenuFreeStage;briefing_screen_=BriefingScreen;SetupSoundEffect=MenuNoSounds;FindSETone=MenuTone") # see menu.c
set_source_files_properties(${GAME}/BriefingAndInventorySelectionScreen.c PROPERTIES
    COMPILE_DEFINITIONS "Sound=MenuSound;SoundEx=MenuSoundEx") # which calls the one of menu.c
set_source_files_properties(${TENCHU_DECOMP}/src/ending.exe/RESULTS.C PROPERTIES
    COMPILE_DEFINITIONS "SetupSoundEffect=MenuNoSounds;DrawEndingBackground=DrawMenuBackground;ClearEndingPages=ClearMenuPages;calculate_score=EndingScore")
# It goes by where the PS1 has its variables in the stack, so this is a copy with their names; and its last picture is a font that is not used
file(READ ${GAME}/mission_score_screen.c SCORE_SCREEN)
string(REPLACE "sizeof(ScoreResult) + sizeof(u32));" "0), initSprite = &rankSprites[i];" SCORE_SCREEN "${SCORE_SCREEN}")
string(REPLACE "N_STAGE_RANKS * sizeof(GsSPRITE));" "0), initSprite = &characterSprites[i];" SCORE_SCREEN "${SCORE_SCREEN}")
string(REPLACE "LoadTIMAndFree(PathFileRead(path_image_3, path_font_tim));" "" SCORE_SCREEN "${SCORE_SCREEN}")
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/mission_score_screen.c CONTENT "${SCORE_SCREEN}" @ONLY)
list(APPEND GAME_SCREENS ${CMAKE_CURRENT_BINARY_DIR}/mission_score_screen.c)
set(GAME_SOURCES ${GAME_SCREENS} ${GAME}/ACTION.C ${GAME}/eval_spline_gte_.c
    ${GAME}/HUMAN.C ${GAME}/MOTION.C ${GAME}/CONFLICT.C ${GAME}/CAMERA.C
    ${GAME}/PADCMD.C ${GAME}/APPEAR.C ${GAME}/WORLD.C ${GAME}/THINK.C
    ${GAME}/ITEM.C ${GAME}/EFFECT.C ${GAME}/INFOVIEW.C ${GAME}/MISC.C
    ${GAME}/AUDIO.C ${GAME}/SEMNG.C ${GAME}/STAGE.C ${GAME}/CHRANIM.C
    ${GAME}/check_cheat_command_.c ${GAME}/load_balma_area_map_.c ${GAME}/swap_balma_area_map_.c)
set_source_files_properties(${GAME}/INFOVIEW.C PROPERTIES COMPILE_DEFINITIONS return_to_menu_=LeavePause)
# The mission editor, by TRIAL.EXE: all but what trial.c does. The PC's build has the same list and the same definitions
set(TRIAL ${TENCHU_DECOMP}/src/trial.exe)
file(STRINGS src/trial.txt TRIAL_SOURCES)
list(REMOVE_ITEM TRIAL_SOURCES main.c SCORE.C TELOP.C MEMCARD.C DrawTrialTerrainChunks.c DrawTrialTerrainOrnaments.c UploadTrialGlyph.c PrepareTrialCardIcon.c)
list(TRANSFORM TRIAL_SOURCES PREPEND ${TRIAL}/)
list(APPEND TRIAL_SOURCES ${GAME}/draw_card_help_.c)
set_source_files_properties(${TRIAL_SOURCES} PROPERTIES COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/src/trial_game.h")
foreach(PAIR THINK.C=THINK PREVIEW.C=REPLACED ValidateTrialEditorMap.c=REPLACED HUMAN.C=HUMAN RunTrialMission.c=MISSION SetupTrialMission.c=SETUP
        PreviewTrialTerrain.c=PREVIEW LoadTrialEditorTheme.c=THEME EditTrialTerrain.c=EDITOR EditTrialCharacters.c=EDITOR EditTrialPatrols.c=PATROLS
        UpdateTrialTextEntry.c=TEXT ShowTrialTextEntry.c=TEXT UpdateTrialEditorCommands.c=COMMANDS ConfirmTrialMission.c=CONFIRM)
    string(REPLACE "=" ";" PAIR ${PAIR})
    list(GET PAIR 0 FILE)
    list(GET PAIR 1 WHAT)
    set_source_files_properties(${TRIAL}/${FILE} PROPERTIES COMPILE_DEFINITIONS TRIAL_${WHAT})
endforeach()
set_source_files_properties(${GAME}/draw_card_help_.c PROPERTIES COMPILE_DEFINITIONS TRIAL_CARD)
list(APPEND GAME_SOURCES ${TRIAL_SOURCES})
set_source_files_properties(${GAME_SOURCES} PROPERTIES LANGUAGE C)
add_library(game STATIC ${GAME_SOURCES} src/motion.c src/walk.c src/draw.c src/menu.c src/trial.c src/qr.c)
target_include_directories(game PRIVATE ${TENCHU_DECOMP}/include ${GAME} src)
target_compile_definitions(game PRIVATE
    NON_MATCHING M2CTX    # C, no MIPS assembly
    valloc=tenchu_valloc) # KOS has another valloc()
# ActSTICKON() reads through a null pointer at the end of a wall: that is ROM here and RAM on the
# PS1, but the compiler would make it a trap
# and char has no sign, as when the game was compiled: the keyboard of the editor lost the letters whose second byte is from 0x80 on
target_compile_options(game PRIVATE -funsigned-char -fno-delete-null-pointer-checks -include game.h -x c -std=gnu89 -nostdinc -Wno-pointer-sign -fno-strict-aliasing -fwrapv
    -ffunction-sections -fdata-sections)

add_executable(tenchu-dc src/main.c src/mad.c src/stage.c src/movie.c)
target_link_libraries(tenchu-dc PRIVATE game psyz kosfat m)
target_compile_options(tenchu-dc PRIVATE -Wall -Wextra)
option(TRACE "tell where it is through the serial port")
if(TRACE)
    target_compile_definitions(tenchu-dc PRIVATE TRACE)
endif()
# Without what is not used of those files, which needs the rest of the game
target_link_options(tenchu-dc PRIVATE -Wl,--gc-sections -Wl,--wrap=GetTargetDistance,--wrap=DrawConstruction,--wrap=PadProc,--wrap=MoveHumanoid,--wrap=GetRealPad,--wrap=HumanActionControl,--wrap=PlayMotion,--wrap=maple_frame_init,--wrap=maple_vbl_irq_hnd,--wrap=maple_frame_lock,--wrap=vmu_block_read,--wrap=vmu_block_write,--wrap=abort)

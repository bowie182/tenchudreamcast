// Dreamcast startup: the quit flag polled by the game. KOS_INIT_FLAGS lives in
// the host's main (src/main/boot/dc_main.c), next to its romdisk choice.
int Psyz_QuitRequested(void) { return 0; }

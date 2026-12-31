#ifndef DC_CARD_H
#define DC_CARD_H
// dc_card.c. Files of the emulated cards, for dc_file.c: path is "bu00:NAME".
int DcCard_IsPath(const char* path);
int DcCard_Open(const char* path); // a descriptor from DC_CARD_FD on, or -1
int DcCard_Read(int fd, void* buf, int n);
int DcCard_Seek(int fd, int offset);
void DcCard_Close(int fd);
#define DC_CARD_FD 0x7000
// For libcard.c. 0 no card, 1 ready, 2 not formatted.
int DcCard_State(int port);
// Writes a save beside the one it replaces, reads it back, then deletes that
// one. Blocks the caller for 2-3 s on a real VMU. Returns 0 with the old intact.
int Psyz_DcCardSave(const char* path, const void* data, int size);
#endif

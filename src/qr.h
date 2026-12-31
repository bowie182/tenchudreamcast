/* QR codes, for the missions of the editor: of three sizes, with the letters that take less, 0-9 A-Z space $%*+-./: */
enum { QR_SIZES = 3, QR_MOST = 97 /* modules across */ };
int QrAcross(int size);  /* modules, without the white edge */
int QrLetters(int size); /* that fit */
int QrBits(int size, int link, int letters);
/* What is up to the last letter of another kind, as a link, takes 8 bits a letter. 1 in out[y * across + x] where it is dark. Returns the modules across, or 0 if it does not fit */
int QrMake(int size, const char *text, unsigned char *out);

/* The codes of src/qr.c. Those sums are of codes that a reader (jsQR) read well; with an argument, it prints them all for one to try again */
#include "../src/qr.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    (void)argv;
    static const char all[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";
    static const unsigned good[QR_SIZES][3] = {{0xB0F387FD, 0x49613E37, 0x6AA4ED03}, {0x3D8F91CF, 0xB65462C3, 0x08C5C5B3}, {0x049729AB, 0xD33FA2D1, 0x43A066AF}};
    static unsigned char out[QR_MOST * QR_MOST + 1];
    static char text[1300];
    unsigned luck = 1;
    int wrong = 0;
    for (int size = 0; size < QR_SIZES; size++) {
        const int most = QrLetters(size), lengths[3] = {most, most / 2, 1};
        for (int n = 0; n < 3; n++) {
            unsigned sum = 2166136261u;
            for (int i = 0; i < lengths[n]; i++) text[i] = all[(luck = luck * 1103515245 + 12345) >> 16 & 31];
            text[lengths[n]] = 0;
            out[QR_MOST * QR_MOST] = 77;
            int across = QrMake(size, text, out);
            assert(across == QrAcross(size) && out[QR_MOST * QR_MOST] == 77);
            for (int i = 0; i < across * across; i++) sum = (sum ^ out[i]) * 16777619;
            if (sum != good[size][n]) wrong++;
            if (argc > 1) {
                printf("%s %d 0x%08X ", text, across, sum);
                for (int i = 0; i < across * across; i++) putchar('0' + out[i]);
                puts("");
            }
        }
        memset(text, 'A', most + 1), text[most + 1] = 0;
        assert(!QrMake(size, text, out));
        /* a link before them: as many letters as say QrBits(), and not one more */
        static const char link[] = "https://example.org/a/#";
        int more = 0, data = QrBits(size, 0, most) + 7;
        while (QrBits(size, sizeof(link) - 1, more + 1) <= data / 8 * 8) more++;
        memcpy(text, link, sizeof(link) - 1), text[sizeof(link) - 1 + more] = 0;
        assert(more > 100 && QrMake(size, text, out) == QrAcross(size));
        if (argc > 1) {
            printf("%s %d 0 ", text, QrAcross(size));
            for (int i = 0; i < QrAcross(size) * QrAcross(size); i++) putchar('0' + out[i]);
            puts("");
        }
        text[sizeof(link) - 1 + more] = 'A', text[sizeof(link) + more] = 0;
        assert(!QrMake(size, text, out));
    }
    assert(argc > 1 || !wrong);
    if (argc == 1) puts("qr: 9 codes, as those that were read");
    return 0;
}

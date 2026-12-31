#include "qr.h"
#include <string.h>

/* ISO/IEC 18004, with the least correction (L), which is that of the largest squares: a screen has no dirt */
enum { MOST_CODES = 1085, MOST_BLOCKS = 8, MOST_CHECK = 28 };
static const struct { int version, codes, check, blocks, letters, align[4]; } sizes[QR_SIZES] = {
    {7, 196, 20, 2, 224, {6, 22, 38}}, {11, 404, 20, 4, 468, {6, 30, 54}}, {20, 1085, 28, 8, 1249, {6, 34, 62, 90}}};

int QrAcross(int size) { return 17 + 4 * sizes[size].version; }
int QrLetters(int size) { return sizes[size].letters; }

static int Value(int letter)
{
    static const char all[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";
    int i;

    for (i = 0; all[i] != 0; i++)
        if (all[i] == letter)
            return i;
    return -1;
}

static void Put(unsigned char *codes, int *at, int value, int bits)
{
    while (bits-- > 0)
    {
        codes[*at / 8] |= (value >> bits & 1) << (7 - *at % 8);
        ++*at;
    }
}

static int Times(int a, int b) /* in the field of 256 of the QR */
{
    int out = 0;

    for (; b != 0; b >>= 1, a = a << 1 ^ (a & 0x80 ? 0x11D : 0))
        if (b & 1)
            out ^= a;
    return out;
}

static void Check(const unsigned char *data, int count, unsigned char *out, int many)
{
    unsigned char by[MOST_CHECK + 1] = {1};
    int i, j, root = 1, first;

    for (i = 0; i < many; i++, root = Times(root, 2))
        for (j = i + 1; j > 0; j--)
            by[j] ^= Times(by[j - 1], root);
    memset(out, 0, many);
    for (i = 0; i < count; i++)
    {
        first = data[i] ^ out[0];
        for (j = 0; j < many; j++)
            out[j] = (j + 1 < many ? out[j + 1] : 0) ^ Times(by[j + 1], first);
    }
}

static int Remainder(int value, int by, int bits) /* with its own bits before */
{
    int rest = value << bits, i;

    for (i = 17; i >= bits; i--)
        if (rest >> i & 1)
            rest ^= by << (i - bits);
    return value << bits | rest;
}

/* Of a text that starts with so many letters of any kind, and then has so many of the others */
int QrBits(int size, int link, int letters)
{
    int large = sizes[size].version >= 10;

    return (link > 0 ? 4 + (large ? 16 : 8) + 8 * link : 0) + 4 + (large ? 11 : 9) + letters / 2 * 11 + letters % 2 * 6;
}

int QrMake(int size, const char *text, unsigned char *out)
{
    static unsigned char codes[MOST_CODES], mixed[MOST_CODES], checks[MOST_BLOCKS][MOST_CHECK], fixed[QR_MOST * QR_MOST];
    const int version = sizes[size].version, across = QrAcross(size), blocks = sizes[size].blocks, check = sizes[size].check;
    const int data = sizes[size].codes - blocks * check, less = data / blocks, longer = data % blocks; /* the last ones have one more */
    int length = strlen(text), at = 0, link = 0, i, j, k, x, y, up;

#define SET(px, py, dark) (out[(py) * across + (px)] = (dark), fixed[(py) * across + (px)] = 1)
    if (length > sizes[size].letters)
        return 0;
    for (i = 0; i < length; i++)
        if (Value(text[i]) < 0)
            link = i + 1;
    if (link > 255 || QrBits(size, link, length - link) > data * 8)
        return 0;
    memset(codes, 0, sizeof(codes));
    if (link > 0)
    {
        Put(codes, &at, 4, 4);
        Put(codes, &at, link, version < 10 ? 8 : 16);
        for (i = 0; i < link; i++)
            Put(codes, &at, (unsigned char)text[i], 8);
        text += link;
        length -= link;
    }
    Put(codes, &at, 2, 4);
    Put(codes, &at, length, version < 10 ? 9 : 11);
    for (i = 0; i + 1 < length; i += 2)
        Put(codes, &at, Value(text[i]) * 45 + Value(text[i + 1]), 11);
    if (i < length)
        Put(codes, &at, Value(text[i]), 6);
    at += data * 8 - at < 4 ? data * 8 - at : 4;
    for (i = (at + 7) / 8, j = 0; i < data; i++, j++)
        codes[i] = j & 1 ? 0x11 : 0xEC;

    for (i = at = 0; i < blocks; at += less + (i >= blocks - longer), i++)
        Check(codes + at, less + (i >= blocks - longer), checks[i], check);
    for (i = k = 0; i <= less; i++)
        for (j = at = 0; j < blocks; at += less + (j >= blocks - longer), j++)
            if (i < less + (j >= blocks - longer))
                mixed[k++] = codes[at + i];
    for (i = 0; i < check; i++)
        for (j = 0; j < blocks; j++)
            mixed[k++] = checks[j][i];

    memset(out, 0, across * across);
    memset(fixed, 0, sizeof(fixed));
    for (i = 0; i < across; i++)
    {
        SET(6, i, !(i & 1));
        SET(i, 6, !(i & 1));
    }
    for (k = 0; k < 3; k++) /* the three corners, with the white around them */
        for (y = -1; y < 8; y++)
            for (x = -1; x < 8; x++)
            {
                int px = x + (k == 1 ? across - 7 : 0), py = y + (k == 2 ? across - 7 : 0);
                int in = x >= 0 && x < 7 && y >= 0 && y < 7, middle = x > 1 && x < 5 && y > 1 && y < 5;

                if (px >= 0 && px < across && py >= 0 && py < across)
                    SET(px, py, in && (middle || x == 0 || x == 6 || y == 0 || y == 6));
            }
    for (i = 0; i < 4 && sizes[size].align[i] != 0; i++)
        for (j = 0; j < 4 && sizes[size].align[j] != 0; j++)
        {
            int cx = sizes[size].align[i], cy = sizes[size].align[j];

            if ((cx == 6 && (cy == 6 || cy == across - 7)) || (cy == 6 && cx == across - 7))
                continue;
            for (y = -2; y < 3; y++)
                for (x = -2; x < 3; x++)
                    SET(cx + x, cy + y, x == -2 || x == 2 || y == -2 || y == 2 || (x == 0 && y == 0));
        }
    /* shortcut: always the mask 0, change it by the rules of the standard if a reader has trouble with some mission */
    k = Remainder(1 << 3, 0x537, 10) ^ 0x5412;
    for (i = 0; i < 15; i++)
    {
        int dark = k >> i & 1;

        SET(8, i < 6 ? i : i < 8 ? i + 1 : across - 15 + i, dark);
        SET(i < 8 ? across - 1 - i : i == 8 ? 7 : 14 - i, 8, dark);
    }
    SET(8, across - 8, 1);
    k = Remainder(version, 0x1F25, 12);
    for (i = 0; i < 18; i++)
    {
        SET(across - 11 + i % 3, i / 3, k >> i & 1);
        SET(i / 3, across - 11 + i % 3, k >> i & 1);
    }
    for (at = 0, up = 1, x = across - 1; x > 0; x -= 2, up = !up)
    {
        if (x == 6)
            x--;
        for (i = 0; i < across; i++)
            for (j = 0; j < 2; j++)
            {
                y = up ? across - 1 - i : i;
                if (fixed[y * across + x - j])
                    continue;
                k = at < sizes[size].codes * 8 ? mixed[at / 8] >> (7 - at % 8) & 1 : 0;
                out[y * across + x - j] = k ^ ((x - j + y) % 2 == 0);
                at++;
            }
    }
    return across;
#undef SET
}

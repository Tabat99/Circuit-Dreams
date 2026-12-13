/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Small baseline JPEG encoder for opaque RGB screenshots. Independent 8x8
   Y/Cb/Cr blocks (4:4:4), quality-95 quantization, and custom canonical
   Huffman tables. No external encoder or runtime dependency is required. */
typedef struct {
  SDL_IOStream *io;
  unsigned bits, used;
  bool ok;
} JpegBits;
/* Write one byte to the JPEG stream. */
static void je_byte(JpegBits *j, unsigned value) {
  unsigned char b = (unsigned char)value;
  if (SDL_WriteIO(j->io, &b, 1) != 1)
    j->ok = false;
}
/* Write a big-endian word to the JPEG stream. */
static void je_word(JpegBits *j, unsigned value) {
  je_byte(j, value >> 8);
  je_byte(j, value);
}
/* Write a JPEG marker to the output stream. */
static void je_marker(JpegBits *j, unsigned marker) {
  je_byte(j, 255);
  je_byte(j, marker);
}
/* Append encoded bits to the JPEG entropy stream. */
static void je_bits(JpegBits *j, unsigned value, unsigned count) {
  for (unsigned i = count; i > 0; i--) {
    j->bits = (j->bits << 1) | ((value >> (i - 1)) & 1);
    j->used++;
    if (j->used == 8) {
      je_byte(j, j->bits);
      if ((j->bits & 255) == 255)
        je_byte(j, 0);
      j->used = 0;
      j->bits = 0;
    }
  }
}
/* Return the JPEG magnitude category for a coefficient. */
static unsigned je_category(int value) {
  unsigned n = (unsigned)abs(value), count = 0;
  while (n) {
    count++;
    n >>= 1;
  }
  return count;
}
/* Encode a coefficient's amplitude in its assigned bit width. */
static void je_value(JpegBits *j, int value, unsigned count) {
  if (count)
    je_bits(j, (unsigned)(value < 0 ? value - 1 : value) & ((1u << count) - 1),
            count);
}
/* Save the jpeg to disk. */
static bool save_jpeg(SDL_Surface *image, const char *path) {
  static const unsigned zigzag[] = {
      0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,
      12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
      35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
      58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
  /* ITU-T T.81 Annex K luminance example, scaled for quality 95.
     Use the fine colour sampling and this same table for all channels. */
  static const unsigned base[64] = {
      16, 11, 10, 16, 24,  40,  51,  61,  12, 12, 14, 19, 26,  58,  60,  55,
      14, 13, 16, 24, 40,  57,  69,  56,  14, 17, 22, 29, 51,  87,  80,  62,
      18, 22, 37, 56, 68,  109, 103, 77,  24, 35, 55, 64, 81,  104, 113, 92,
      49, 64, 78, 87, 103, 121, 120, 101, 72, 92, 95, 98, 112, 100, 103, 99};
  unsigned quant[64];
  for (unsigned i = 0; i < 64; i++) {
    quant[i] = (base[i] * 10 + 50) / 100;
    if (!quant[i])
      quant[i] = 1;
  }

  if (image->w < 1 || image->h < 1 || image->w > 65535 || image->h > 65535)
    return SDL_SetError("JPEG dimensions out of range");
  SDL_Surface *rgb = SDL_ConvertSurface(image, SDL_PIXELFORMAT_RGB24);
  if (!rgb)
    return false;
  SDL_IOStream *io = SDL_IOFromFile(path, "wb");
  if (!io) {
    SDL_DestroySurface(rgb);
    return false;
  }
  JpegBits j = {io, 0, 0, true};
  je_marker(&j, 0xd8);
  je_marker(&j, 0xe0);
  je_word(&j, 16);
  const unsigned char jfif[] = {'J', 'F', 'I', 'F', 0, 1, 1,
                                0,   0,   1,   0,   1, 0, 0};
  for (unsigned i = 0; i < sizeof jfif; i++)
    je_byte(&j, jfif[i]);
  je_marker(&j, 0xdb);
  je_word(&j, 67);
  je_byte(&j, 0);
  for (unsigned i = 0; i < 64; i++)
    je_byte(&j, quant[zigzag[i]]);
  je_marker(&j, 0xc0);
  je_word(&j, 17);
  je_byte(&j, 8);
  je_word(&j, (unsigned)rgb->h);
  je_word(&j, (unsigned)rgb->w);
  je_byte(&j, 3);
  for (unsigned c = 1; c <= 3; c++) {
    je_byte(&j, c);
    je_byte(&j, 0x11);
    je_byte(&j, 0);
  }
  je_marker(&j, 0xc4);
  je_word(&j, 210);
  je_byte(&j, 0);
  for (unsigned length = 1; length <= 16; length++)
    je_byte(&j, length == 4 ? 12 : 0);
  for (unsigned symbol = 0; symbol < 12; symbol++)
    je_byte(&j, symbol);
  je_byte(&j, 0x10);
  for (unsigned length = 1; length <= 16; length++)
    je_byte(&j, length == 8 ? 162 : 0);
  je_byte(&j, 0);
  je_byte(&j, 0xf0);
  for (unsigned run = 0; run < 16; run++)
    for (unsigned size = 1; size <= 10; size++)
      je_byte(&j, (run << 4) | size);
  je_marker(&j, 0xda);
  je_word(&j, 12);
  je_byte(&j, 3);
  for (unsigned c = 1; c <= 3; c++) {
    je_byte(&j, c);
    je_byte(&j, 0);
  }
  je_byte(&j, 0);
  je_byte(&j, 63);
  je_byte(&j, 0);

  float basis[8][8];
  for (unsigned u = 0; u < 8; u++)
    for (unsigned x = 0; x < 8; x++)
      basis[u][x] = cosf((2 * x + 1) * u * 3.14159265358979323846f / 16) *
                    (u ? 1 : .7071067811865475f);
  int previous[3] = {0};
  for (int by = 0; by < rgb->h; by += 8)
    for (int bx = 0; bx < rgb->w; bx += 8)
      for (unsigned channel = 0; channel < 3; channel++) {
        float samples[8][8], temp[8][8];
        int block[64];
        for (unsigned y = 0; y < 8; y++)
          for (unsigned x = 0; x < 8; x++) {
            int xx = bx + (int)x, yy = by + (int)y;
            if (xx >= rgb->w)
              xx = rgb->w - 1;
            if (yy >= rgb->h)
              yy = rgb->h - 1;
            unsigned char *p =
                (unsigned char *)rgb->pixels + yy * rgb->pitch + 3 * xx;
            samples[y][x] =
                channel == 0 ? .299f * p[0] + .587f * p[1] + .114f * p[2] - 128
                : channel == 1 ? -.168736f * p[0] - .331264f * p[1] + .5f * p[2]
                               : .5f * p[0] - .418688f * p[1] - .081312f * p[2];
          }
        for (unsigned y = 0; y < 8; y++)
          for (unsigned u = 0; u < 8; u++) {
            float sum = 0;
            for (unsigned x = 0; x < 8; x++)
              sum += samples[y][x] * basis[u][x];
            temp[y][u] = sum;
          }
        for (unsigned v = 0; v < 8; v++)
          for (unsigned u = 0; u < 8; u++) {
            float sum = 0;
            for (unsigned y = 0; y < 8; y++)
              sum += temp[y][u] * basis[v][y];
            int value = (int)roundf(sum * .25f / quant[v * 8 + u]);
            block[v * 8 + u] = value < -1023  ? -1023
                               : value > 1023 ? 1023
                                              : value;
          }
        int difference = block[0] - previous[channel];
        previous[channel] = block[0];
        unsigned size = je_category(difference);
        je_bits(&j, size, 4);
        je_value(&j, difference, size);
        unsigned run = 0;
        for (unsigned k = 1; k < 64; k++) {
          int value = block[zigzag[k]];
          if (!value) {
            run++;
            continue;
          }
          while (run >= 16) {
            je_bits(&j, 1, 8);
            run -= 16;
          }
          size = je_category(value);
          je_bits(&j, 2 + run * 10 + size - 1, 8);
          je_value(&j, value, size);
          run = 0;
        }
        if (run)
          je_bits(&j, 0, 8);
      }
  if (j.used)
    je_bits(&j, (1u << (8 - j.used)) - 1, 8 - j.used);
  je_marker(&j, 0xd9);
  bool ok = j.ok;
  if (!SDL_CloseIO(io))
    ok = false;
  SDL_DestroySurface(rgb);
  if (!ok)
    SDL_SetError("Could not write JPEG file");
  return ok;
}

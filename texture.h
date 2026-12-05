#ifndef TEXTURE_H
#define TEXTURE_H

// Textures + BMP loader.
//
// Whatever the source format, textures are stored as 32-bit 0xFFRRGGBB (the
// same format as the framebuffer, so the inner loop is a plain load) with
// power-of-two dimensions (so wrapping is a mask). A BMP whose size is not a
// power of two is stretched up to the next power of two (nearest neighbour).
//
// Supported BMP files (Windows 3.x/95/98 era and later):
//    1, 4, 8 bit   palettised, BI_RGB
//    16 bit        BI_RGB (5-5-5) and BI_BITFIELDS (e.g. 5-6-5)
//    24 bit        BI_RGB
//    32 bit        BI_RGB and BI_BITFIELDS (alpha is ignored)
//    bottom-up and top-down (negative height) files, BITMAPCOREHEADER,
//    BITMAPINFOHEADER and the V4/V5 headers.
// Not supported: RLE4/RLE8, JPEG/PNG-in-BMP (TEX_ERR_COMPRESSED).

#include <stdint.h>
#include <stddef.h>

typedef struct {

    int width;        // power of two
    int height;       // power of two
    int wshift;       // log2(width)
    uint32_t wmask;   // width  - 1
    uint32_t hmask;   // height - 1
    uint32_t *pixels; // width * height, 0xFFRRGGBB, top row first

} Texture;

enum {
    TEX_OK = 0,
    TEX_ERR_OPEN,        // file could not be opened
    TEX_ERR_READ,        // read error / empty file
    TEX_ERR_MEMORY,      // out of memory
    TEX_ERR_NOT_BMP,     // no 'BM' signature
    TEX_ERR_TRUNCATED,   // headers / palette / pixel data run past the end of the file
    TEX_ERR_FORMAT,      // unknown or inconsistent header
    TEX_ERR_COMPRESSED,  // RLE / JPEG / PNG compression
    TEX_ERR_BITDEPTH,    // bit depth other than 1, 4, 8, 16, 24, 32
    TEX_ERR_SIZE         // width/height of zero or larger than TEX_MAX_SIZE
};

#define TEX_MAX_SIZE 4096 // largest accepted source width / height

int  Texture_LoadBMP(Texture *tex, const char *path);
int  Texture_LoadBMPMem(Texture *tex, const uint8_t *data, size_t size);
int  Texture_CreateChecker(Texture *tex, int size, uint32_t color0, uint32_t color1); // size = power of two, 2..4096
void Texture_Free(Texture *tex);
const char *Texture_ErrorString(int code);

#endif

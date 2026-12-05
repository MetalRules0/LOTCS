#include "texture.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BI_RGB            0
#define BI_RLE8           1
#define BI_RLE4           2
#define BI_BITFIELDS      3
#define BI_JPEG           4
#define BI_PNG            5
#define BI_ALPHABITFIELDS 6

static uint32_t rd16(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8);
}

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

// ---------------------------------------------------------------------------
// colour channel described by a bit mask (16/32 bit BI_BITFIELDS)
// ---------------------------------------------------------------------------
typedef struct {
    uint32_t mask;
    int shift;
    int bits;
} Channel;

static Channel make_channel(uint32_t mask) {
    Channel c;
    uint32_t m;
    c.mask = mask;
    c.shift = 0;
    c.bits = 0;
    if (mask == 0) return c;
    while (((mask >> c.shift) & 1u) == 0) c.shift++;
    m = mask >> c.shift;
    while (m & 1u) { c.bits++; m >>= 1; }
    return c;
}

// pull one channel out of a pixel and scale it to 0..255
static uint32_t channel8(uint32_t px, Channel c) {
    uint32_t v;
    if (c.bits == 0) return 0;
    v = (px & c.mask) >> c.shift;
    if (c.bits == 8) return v;
    if (c.bits > 8) return v >> (c.bits - 8);
    return (v * 255u) / ((1u << c.bits) - 1u);
}

static uint32_t pack_rgb(uint32_t r, uint32_t g, uint32_t b) {
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

static int next_pow2(int v) {
    int p = 1;
    while (p < v) p <<= 1;
    return p;
}

static int log2_int(int pow2) {
    int s = 0;
    while ((1 << s) < pow2) s++;
    return s;
}

// ---------------------------------------------------------------------------
// BMP decoder
// ---------------------------------------------------------------------------
int Texture_LoadBMPMem(Texture *tex, const uint8_t *d, size_t size) {

    uint32_t dataOff, hdrSize, comp = BI_RGB, clrUsed = 0, palEntry;
    int32_t w, h;
    int bpp, topdown = 0, x, y;
    uint32_t stride;
    uint32_t pal[256];
    Channel cr, cg, cb;
    uint32_t *src, *out;
    int nw, nh;

    memset(tex, 0, sizeof(*tex));

    if (!d || size < 26 || d[0] != 'B' || d[1] != 'M') return TEX_ERR_NOT_BMP;

    dataOff = rd32(d + 10);
    hdrSize = rd32(d + 14);

    if (hdrSize == 12) { // BITMAPCOREHEADER (OS/2 1.x, Windows 2.x)
        w = (int32_t)rd16(d + 18);
        h = (int32_t)rd16(d + 20);
        bpp = (int)rd16(d + 24);
        palEntry = 3;
    } else if (hdrSize >= 40) { // BITMAPINFOHEADER and the V4 / V5 extensions
        if ((uint64_t)14 + 40 > size) return TEX_ERR_TRUNCATED;
        w = (int32_t)rd32(d + 18);
        h = (int32_t)rd32(d + 22);
        bpp = (int)rd16(d + 28);
        comp = rd32(d + 30);
        clrUsed = rd32(d + 46);
        palEntry = 4;
    } else {
        return TEX_ERR_FORMAT;
    }

    if (h == INT32_MIN || w <= 0 || h == 0) return TEX_ERR_SIZE;
    if (h < 0) { topdown = 1; h = -h; }
    if (w > TEX_MAX_SIZE || h > TEX_MAX_SIZE) return TEX_ERR_SIZE;

    if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32) return TEX_ERR_BITDEPTH;

    if (comp == BI_RLE8 || comp == BI_RLE4 || comp == BI_JPEG || comp == BI_PNG) return TEX_ERR_COMPRESSED;
    if (comp != BI_RGB && comp != BI_BITFIELDS && comp != BI_ALPHABITFIELDS) return TEX_ERR_FORMAT;
    if (comp != BI_RGB && bpp != 16 && bpp != 32) return TEX_ERR_FORMAT;

    if ((uint64_t)dataOff < (uint64_t)14 + hdrSize) return TEX_ERR_FORMAT;

    // palette (1/4/8 bit)
    memset(pal, 0, sizeof(pal));
    if (bpp <= 8) {
        uint32_t n = clrUsed ? clrUsed : (1u << bpp);
        uint64_t palOff = (uint64_t)14 + hdrSize;
        uint64_t palEnd = dataOff < size ? dataOff : size;
        uint32_t avail, i;
        if (n > (1u << bpp)) n = 1u << bpp;
        avail = palEnd > palOff ? (uint32_t)((palEnd - palOff) / palEntry) : 0;
        if (n > avail) n = avail;
        if (n == 0) return TEX_ERR_TRUNCATED;
        for (i = 0; i < n; i++) {
            const uint8_t *e = d + palOff + (uint64_t)i * palEntry; // B, G, R, (unused)
            pal[i] = pack_rgb(e[2], e[1], e[0]);
        }
        // indices past the end of a short palette stay black
        for (; i < (1u << bpp); i++) pal[i] = 0xFF000000u;
    }

    // channel masks (16/32 bit)
    if (bpp == 16) {
        cr = make_channel(0x7C00); cg = make_channel(0x03E0); cb = make_channel(0x001F); // 5-5-5
    } else {
        cr = make_channel(0x00FF0000); cg = make_channel(0x0000FF00); cb = make_channel(0x000000FF);
    }
    if (comp == BI_BITFIELDS || comp == BI_ALPHABITFIELDS) {
        if ((uint64_t)14 + 40 + 12 > size) return TEX_ERR_TRUNCATED;
        // the masks sit at the same place for a plain 40 byte header (they follow it)
        // and for V2+ headers (they are part of it)
        cr = make_channel(rd32(d + 54));
        cg = make_channel(rd32(d + 58));
        cb = make_channel(rd32(d + 62));
        if (cr.bits == 0 && cg.bits == 0 && cb.bits == 0) return TEX_ERR_FORMAT;
    }

    // pixel data
    stride = (((uint32_t)w * (uint32_t)bpp + 31u) / 32u) * 4u;
    if ((uint64_t)dataOff + (uint64_t)stride * (uint64_t)h > (uint64_t)size) return TEX_ERR_TRUNCATED;

    src = (uint32_t *)malloc((size_t)w * (size_t)h * sizeof(uint32_t));
    if (!src) return TEX_ERR_MEMORY;

    for (y = 0; y < h; y++) {
        const uint8_t *row = d + dataOff + (uint64_t)(topdown ? y : (h - 1 - y)) * stride;
        uint32_t *dst = src + (size_t)y * (size_t)w;

        switch (bpp) {
        case 1:
            for (x = 0; x < w; x++) dst[x] = pal[(row[x >> 3] >> (7 - (x & 7))) & 1];
            break;
        case 4:
            for (x = 0; x < w; x++) dst[x] = pal[(x & 1) ? (row[x >> 1] & 15) : (row[x >> 1] >> 4)];
            break;
        case 8:
            for (x = 0; x < w; x++) dst[x] = pal[row[x]];
            break;
        case 16:
            for (x = 0; x < w; x++) {
                uint32_t px = rd16(row + (size_t)x * 2);
                dst[x] = pack_rgb(channel8(px, cr), channel8(px, cg), channel8(px, cb));
            }
            break;
        case 24:
            for (x = 0; x < w; x++) {
                const uint8_t *p = row + (size_t)x * 3; // B, G, R
                dst[x] = pack_rgb(p[2], p[1], p[0]);
            }
            break;
        default: // 32
            if (comp == BI_RGB) {
                for (x = 0; x < w; x++) {
                    const uint8_t *p = row + (size_t)x * 4; // B, G, R, A (alpha ignored)
                    dst[x] = pack_rgb(p[2], p[1], p[0]);
                }
            } else {
                for (x = 0; x < w; x++) {
                    uint32_t px = rd32(row + (size_t)x * 4);
                    dst[x] = pack_rgb(channel8(px, cr), channel8(px, cg), channel8(px, cb));
                }
            }
            break;
        }
    }

    // power-of-two dimensions
    nw = next_pow2(w);
    nh = next_pow2(h);
    if (nw == w && nh == h) {
        out = src;
    } else {
        out = (uint32_t *)malloc((size_t)nw * (size_t)nh * sizeof(uint32_t));
        if (!out) { free(src); return TEX_ERR_MEMORY; }
        for (y = 0; y < nh; y++) {
            const uint32_t *srow = src + (size_t)((long)y * h / nh) * (size_t)w;
            uint32_t *drow = out + (size_t)y * (size_t)nw;
            for (x = 0; x < nw; x++) drow[x] = srow[(long)x * w / nw];
        }
        free(src);
    }

    tex->width = nw;
    tex->height = nh;
    tex->wshift = log2_int(nw);
    tex->wmask = (uint32_t)nw - 1u;
    tex->hmask = (uint32_t)nh - 1u;
    tex->pixels = out;
    return TEX_OK;
}

int Texture_LoadBMP(Texture *tex, const char *path) {

    FILE *f;
    long len;
    uint8_t *buf;
    int rc;

    memset(tex, 0, sizeof(*tex));

    f = fopen(path, "rb");
    if (!f) return TEX_ERR_OPEN;

    if (fseek(f, 0, SEEK_END) != 0 || (len = ftell(f)) <= 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return TEX_ERR_READ;
    }

    buf = (uint8_t *)malloc((size_t)len);
    if (!buf) { fclose(f); return TEX_ERR_MEMORY; }

    if (fread(buf, 1, (size_t)len, f) != (size_t)len) {
        free(buf);
        fclose(f);
        return TEX_ERR_READ;
    }
    fclose(f);

    rc = Texture_LoadBMPMem(tex, buf, (size_t)len);
    free(buf);
    return rc;
}

int Texture_CreateChecker(Texture *tex, int size, uint32_t c0, uint32_t c1) {

    int x, y, cell;

    memset(tex, 0, sizeof(*tex));
    if (size < 2 || size > TEX_MAX_SIZE || (size & (size - 1)) != 0) return TEX_ERR_SIZE;

    tex->pixels = (uint32_t *)malloc((size_t)size * (size_t)size * sizeof(uint32_t));
    if (!tex->pixels) return TEX_ERR_MEMORY;

    cell = size >= 16 ? size / 8 : 1;
    for (y = 0; y < size; y++)
        for (x = 0; x < size; x++)
            tex->pixels[y * size + x] = (((x / cell) + (y / cell)) & 1) ? c1 : c0;

    tex->width = size;
    tex->height = size;
    tex->wshift = log2_int(size);
    tex->wmask = (uint32_t)size - 1u;
    tex->hmask = (uint32_t)size - 1u;
    return TEX_OK;
}

void Texture_Free(Texture *tex) {
    free(tex->pixels);
    memset(tex, 0, sizeof(*tex));
}

const char *Texture_ErrorString(int code) {
    switch (code) {
    case TEX_OK:             return "ok";
    case TEX_ERR_OPEN:       return "file not found / cannot be opened";
    case TEX_ERR_READ:       return "read error";
    case TEX_ERR_MEMORY:     return "out of memory";
    case TEX_ERR_NOT_BMP:    return "not a BMP file";
    case TEX_ERR_TRUNCATED:  return "BMP file is truncated";
    case TEX_ERR_FORMAT:     return "unsupported or invalid BMP header";
    case TEX_ERR_COMPRESSED: return "compressed BMP (RLE/JPEG/PNG) is not supported";
    case TEX_ERR_BITDEPTH:   return "unsupported bit depth";
    case TEX_ERR_SIZE:       return "bad or too large image size";
    default:                 return "unknown error";
    }
}

// Win32 encoder for the six block formats used by bitmap/colorconversion.cpp.
// Pixels arrive as little-endian ARGB (B, G, R, A bytes).
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <limits.h>
#include <string.h>
typedef unsigned int uint32;
#include "ati_compress.h"

namespace
{
typedef unsigned char Byte;
struct Pixel { Byte b, g, r, a; };
struct Color { int r, g, b; };

int Clamp(int value)
{
    return value < 0 ? 0 : (value > 255 ? 255 : value);
}

unsigned Pack(Color c)
{
    return ((Clamp(c.r) * 31 + 127) / 255 << 11) |
           ((Clamp(c.g) * 63 + 127) / 255 << 5) |
           ((Clamp(c.b) * 31 + 127) / 255);
}

Color Unpack(unsigned bits)
{
    int r = bits >> 11, g = (bits >> 5) & 63, b = bits & 31;
    Color c = { (r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2) };
    return c;
}

Color Mix(Color a, Color b, int i, int n)
{
    Color c = { (a.r * (n-i) + b.r * i) / n, (a.g * (n-i) + b.g * i) / n,
                (a.b * (n-i) + b.b * i) / n };
    return c;
}

float Error(Color a, Color b, const float *weights)
{
    int r = a.r - b.r, g = a.g - b.g, blue = a.b - b.b;
    return weights[0]*r*r + weights[1]*g*g + weights[2]*blue*blue;
}

// Fit the two RGB565 endpoints to the assigned palette indices by least squares.
// BC1 reserves index 3 for transparent pixels when the lower endpoint comes first.
void EncodeColor(const Pixel *pixels, Byte *dst, const float *weights, int threshold)
{
    Color rgb[16];
    bool alpha = false;
    int first = -1;
    for (int i = 0; i < 16; ++i)
    {
        Color c = { pixels[i].r, pixels[i].g, pixels[i].b };
        rgb[i] = c;
        if (pixels[i].a < threshold) alpha = true;
        else first = i;
    }
    if (first < 0)
    {
        memset(dst, 0, 4);
        memset(dst + 4, 255, 4);
        return;
    }

    // Start from the most distant pair in the block.
    int lo = first, hi = first;
    float greatest = 0;
    for (int i = 0; i < 16; ++i)
    {
        if (pixels[i].a < threshold) continue;
        for (int j = 0; j < i; ++j)
        {
            if (pixels[j].a < threshold) continue;
            float d = Error(rgb[i], rgb[j], weights);
            if (d > greatest) { lo = i; hi = j; greatest = d; }
        }
    }

    unsigned a = Pack(rgb[lo]), b = Pack(rgb[hi]);
    const int steps = alpha ? 2 : 3;
    float best = -1;
    for (int pass = 0; pass < 5; ++pass)
    {
        if (alpha ? a > b : a < b) { unsigned temp = a; a = b; b = temp; }
        if (!alpha && a == b) { if (a < 65535) ++a; else --b; }
        Color palette[4] = { Unpack(a), Unpack(b) };
        palette[2] = Mix(palette[0], palette[1], 1, steps);
        if (!alpha) palette[3] = Mix(palette[0], palette[1], 2, steps);

        int aa = 0, ab = 0, bb = 0;
        Color x = {}, y = {};
        unsigned indices = 0;
        float total = 0;
        for (int i = 0; i < 16; ++i)
        {
            if (pixels[i].a < threshold) { indices |= 3u << (2*i); continue; }
            int index = 0;
            float minimum = Error(rgb[i], palette[0], weights);
            for (int j = 1; j <= steps; ++j)
            {
                float e = Error(rgb[i], palette[j], weights);
                if (e < minimum) { minimum = e; index = j; }
            }
            indices |= unsigned(index) << (2*i);
            total += minimum;
            int v = index == 0 ? 0 : (index == 1 ? steps : index - 1);
            int u = steps - v;
            aa += u*u; ab += u*v; bb += v*v;
            x.r += u*rgb[i].r; x.g += u*rgb[i].g; x.b += u*rgb[i].b;
            y.r += v*rgb[i].r; y.g += v*rgb[i].g; y.b += v*rgb[i].b;
        }
        if (best >= 0 && total >= best) break;
        best = total;
        dst[0] = Byte(a); dst[1] = Byte(a >> 8);
        dst[2] = Byte(b); dst[3] = Byte(b >> 8);
        memcpy(dst + 4, &indices, 4);
        int det = aa*bb - ab*ab;
        if (!det || total == 0) break;
        Color left = { ((bb*x.r-ab*y.r)*steps+det/2)/det, ((bb*x.g-ab*y.g)*steps+det/2)/det,
                       ((bb*x.b-ab*y.b)*steps+det/2)/det };
        Color right = { ((aa*y.r-ab*x.r)*steps+det/2)/det, ((aa*y.g-ab*x.g)*steps+det/2)/det,
                        ((aa*y.b-ab*x.b)*steps+det/2)/det };
        a = Pack(left);
        b = Pack(right);
    }
}

// BC3 alpha, BC4 and each half of BC5 use the same scalar block layout.
void EncodeChannel(const Pixel *pixels, Byte Pixel::*field, Byte *dst)
{
    int low = 255, high = 0, innerLow = 255, innerHigh = 0;
    for (int i = 0; i < 16; ++i)
    {
        int value = pixels[i].*field;
        if (value < low) low = value;
        if (value > high) high = value;
        if (value > 0 && value < innerLow) innerLow = value;
        if (value < 255 && value > innerHigh) innerHigh = value;
    }
    int best = INT_MAX;
    for (int mode = 0; mode < 2; ++mode)
    {
        int palette[8] = { high, low, 0, 0, 0, 0, 0, 255 };
        if (mode)
        {
            if (innerLow > innerHigh) break;
            palette[0] = innerLow;
            palette[1] = innerHigh;
        }
        int steps = mode ? 5 : 7;
        for (int i = 1; i < steps; ++i)
            palette[i+1] = ((steps-i)*palette[0] + i*palette[1]) / steps;
        unsigned __int64 bits = palette[0] | (palette[1] << 8);
        int total = 0;
        for (int i = 0; i < 16; ++i)
        {
            int minimum = INT_MAX, index = 0;
            for (int j = 0; j < 8; ++j)
            {
                int delta = pixels[i].*field - palette[j];
                if (delta*delta < minimum) { minimum = delta*delta; index = j; }
            }
            bits |= static_cast<unsigned __int64>(index) << (16 + 3*i);
            total += minimum;
        }
        if (total < best) { best = total; memcpy(dst, &bits, 8); }
        if (!best) break;
    }
}

unsigned BlockSize(ATI_TC_FORMAT format)
{
    switch (format)
    {
    case ATI_TC_FORMAT_DXT1:
    case ATI_TC_FORMAT_ATI1N: return 8;
    case ATI_TC_FORMAT_DXT3:
    case ATI_TC_FORMAT_DXT5:
    case ATI_TC_FORMAT_ATI2N:
    case ATI_TC_FORMAT_ATI2N_DXT5: return 16;
    default: return 0;
    }
}
}

ATI_TC_DWORD ATI_TC_API ATI_TC_CalculateBufferSize(const ATI_TC_Texture *tex)
{
    if (!tex || !tex->dwWidth || !tex->dwHeight) return 0;
    unsigned rows = tex->dwHeight, pitch;
    if (tex->format == ATI_TC_FORMAT_ARGB_8888)
    {
        if (tex->dwWidth > UINT_MAX / 4) return 0;
        pitch = tex->dwPitch ? tex->dwPitch : tex->dwWidth * 4;
        if (pitch < tex->dwWidth * 4) return 0;
    }
    else
    {
        unsigned bytes = BlockSize(tex->format);
        unsigned columns = 1 + (tex->dwWidth - 1) / 4;
        if (!bytes || columns > UINT_MAX / bytes) return 0;
        pitch = columns * bytes;
        rows = 1 + (rows - 1) / 4;
    }
    return pitch > UINT_MAX / rows ? 0 : pitch * rows;
}

ATI_TC_ERROR ATI_TC_API ATI_TC_ConvertTexture(const ATI_TC_Texture *src, ATI_TC_Texture *dst,
    const ATI_TC_CompressOptions *options, ATI_TC_Feedback_Proc callback, uint32 *user1, uint32 *user2)
{
    if (!src || !src->pData) return ATI_TC_ERR_INVALID_SOURCE_TEXTURE;
    if (!dst || !dst->pData) return ATI_TC_ERR_INVALID_DEST_TEXTURE;
    if (src->format != ATI_TC_FORMAT_ARGB_8888) return ATI_TC_ERR_UNSUPPORTED_SOURCE_FORMAT;
    const unsigned block = BlockSize(dst->format);
    if (!block) return ATI_TC_ERR_UNSUPPORTED_DEST_FORMAT;
    const unsigned width = src->dwWidth, height = src->dwHeight;
    if (width != dst->dwWidth || height != dst->dwHeight) return ATI_TC_ERR_SIZE_MISMATCH;
    const unsigned input = ATI_TC_CalculateBufferSize(src), output = ATI_TC_CalculateBufferSize(dst);
    if (!input || input > src->dwDataSize) return ATI_TC_ERR_INVALID_SOURCE_TEXTURE;
    if (!output || output > dst->dwDataSize) return ATI_TC_ERR_INVALID_DEST_TEXTURE;

    float weights[3] = { 1, 1, 1 };
    if (options && options->bUseChannelWeighting)
    {
        weights[0] = float(options->fWeightingRed);
        weights[1] = float(options->fWeightingGreen);
        weights[2] = float(options->fWeightingBlue);
    }
    int threshold = options && options->bDXT1UseAlpha ? options->nAlphaThreshold : 0;
    const unsigned pitch = src->dwPitch ? src->dwPitch : width*4;
    Byte *out = dst->pData;
    for (unsigned y = 0; y < height; y += 4)
    {
        for (unsigned x = 0; x < width; x += 4, out += block)
        {
            Pixel pixels[16];
            for (unsigned i = 0; i < 16; ++i)
            {
                unsigned u = x + i%4, v = y + i/4;
                if (u >= width) u = width-1;
                if (v >= height) v = height-1;
                memcpy(&pixels[i], src->pData + pitch*v + u*4, 4);
            }
            switch (dst->format)
            {
            case ATI_TC_FORMAT_DXT1:
                EncodeColor(pixels, out, weights, threshold);
                break;
            case ATI_TC_FORMAT_DXT3:
                for (int i = 0; i < 8; ++i)
                    out[i] = Byte((pixels[2*i].a + 8)/17 | (((pixels[2*i+1].a + 8)/17) << 4));
                EncodeColor(pixels, out+8, weights, 0);
                break;
            case ATI_TC_FORMAT_DXT5:
                EncodeChannel(pixels, &Pixel::a, out);
                EncodeColor(pixels, out+8, weights, 0);
                break;
            case ATI_TC_FORMAT_ATI1N:
                EncodeChannel(pixels, &Pixel::r, out);
                break;
            case ATI_TC_FORMAT_ATI2N:
                // The legacy ATI2N layout stores green before red.
                EncodeChannel(pixels, &Pixel::g, out);
                EncodeChannel(pixels, &Pixel::r, out+8);
                break;
            case ATI_TC_FORMAT_ATI2N_DXT5:
                EncodeChannel(pixels, &Pixel::r, out);
                for (int i = 0; i < 16; ++i) pixels[i].r = pixels[i].b = 0;
                EncodeColor(pixels, out+8, weights, 0);
                break;
            default: return ATI_TC_ERR_UNSUPPORTED_DEST_FORMAT;
            }
        }
        if (callback && callback(100.0f * float(y+4 < height ? y+4 : height) / float(height), user1, user2))
            return ATI_TC_ABORTED;
    }
    return ATI_TC_OK;
}

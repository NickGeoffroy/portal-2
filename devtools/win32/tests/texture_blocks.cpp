#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned int uint32;
#include "ati_compress.h"

typedef unsigned char Byte;

// Independent decoders for checking the block layout, channel order and indices.
static int Scalar(const Byte *block, int i)
{
    unsigned __int64 bits;
    memcpy(&bits, block, 8);
    int index = int(bits >> (16 + 3*i)) & 7;
    if (index < 2) return block[index];
    int denominator = block[0] > block[1] ? 7 : 5;
    if (denominator == 5 && index > 5) return index == 6 ? 0 : 255;
    return (block[0]*(denominator + 1 - index) + block[1]*(index - 1)) / denominator;
}

static int Color(const Byte *block, int i, int channel)
{
    int first = block[0] | block[1] << 8, second = block[2] | block[3] << 8;
    int index = (block[4 + i/4] >> (2*(i%4))) & 3;
    int shift = channel == 0 ? 0 : (channel == 1 ? 5 : 11);
    int mask = channel == 1 ? 63 : 31;
    int a = ((first >> shift) & mask) * 255 / mask;
    int b = ((second >> shift) & mask) * 255 / mask;
    if (index < 2) return index == 0 ? a : b;
    if (first <= second) return index == 3 ? -1 : (a + b)/2;
    return index == 2 ? (2*a + b)/3 : (a + 2*b)/3;
}

static int Check(ATI_TC_FORMAT format, int width, int height, bool alpha)
{
    Byte pixels[8*8*4], encoded[80];
    memset(encoded, 0xcd, sizeof(encoded));
    for (int i = 0; i < width*height; ++i)
    {
        pixels[i*4] = 17;
        pixels[i*4+1] = Byte(40 + (i/width)*18);
        pixels[i*4+2] = Byte(222 - (i/width)*18);
        pixels[i*4+3] = alpha ? Byte(127 + (i & 1)) : Byte((i%width)*36);
    }
    ATI_TC_Texture src = {sizeof(src), width, height, 0, ATI_TC_FORMAT_ARGB_8888, width*height*4, pixels};
    int block = format == ATI_TC_FORMAT_DXT1 || format == ATI_TC_FORMAT_ATI1N ? 8 : 16;
    int bytes = ((width+3)/4)*((height+3)/4)*block;
    ATI_TC_Texture dst = {sizeof(dst), width, height, 0, format, bytes, encoded};
    ATI_TC_CompressOptions opts = {};
    opts.dwSize = sizeof(opts);
    opts.bUseChannelWeighting = TRUE;
    opts.fWeightingRed = format == ATI_TC_FORMAT_ATI2N_DXT5 ? 1 : 0.3086;
    opts.fWeightingGreen = format == ATI_TC_FORMAT_ATI2N_DXT5 ? 1 : 0.6094;
    opts.fWeightingBlue = format == ATI_TC_FORMAT_ATI2N_DXT5 ? 0 : 0.0820;
    opts.bDXT1UseAlpha = alpha;
    opts.nAlphaThreshold = 128;
    if (ATI_TC_CalculateBufferSize(&dst) != unsigned(bytes)) return 1;
    bool scalar = format == ATI_TC_FORMAT_ATI1N || format == ATI_TC_FORMAT_ATI2N;
    if (ATI_TC_ConvertTexture(&src, &dst, scalar ? NULL : &opts, NULL, NULL, NULL) != ATI_TC_OK) return 2;
    for (unsigned i = bytes; i < sizeof(encoded); ++i)
        if (encoded[i] != 0xcd) return 3;
    for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x)
    {
        const Byte *p = pixels + 4*(x+y*width);
        const Byte *b = encoded + ((y/4)*((width+3)/4) + x/4)*block;
        int i = (y%4)*4 + x%4;
        if (format == ATI_TC_FORMAT_ATI1N)
        {
            if (abs(Scalar(b,i) - p[2]) > 9) return 4;
        }
        else if (format == ATI_TC_FORMAT_ATI2N)
        {
            if (abs(Scalar(b,i) - p[1]) > 9 || abs(Scalar(b+8,i) - p[2]) > 9) return 5;
        }
        else if (format == ATI_TC_FORMAT_ATI2N_DXT5)
        {
            if (abs(Scalar(b,i) - p[2]) > 9 || abs(Color(b+8,i,1) - p[1]) > 12) return 6;
        }
        else
        {
            if (format == ATI_TC_FORMAT_DXT3 && abs(((b[i/2] >> (4*(i%2))) & 15)*17 - p[3]) > 9)
                return 7;
            if (format == ATI_TC_FORMAT_DXT5 && abs(Scalar(b,i) - p[3]) > 10) return 8;
            const Byte *rgb = b + block - 8;
            bool transparent = alpha && p[3] < 128;
            if ((Color(rgb,i,0) == -1) != transparent) return 9;
            if (!transparent)
                for (int c = 0; c < 3; ++c)
                    if (abs(Color(rgb,i,c) - p[c]) > 14) return 10;
        }
    }
    return 0;
}

int main()
{
    ATI_TC_FORMAT formats[] = {ATI_TC_FORMAT_DXT1, ATI_TC_FORMAT_DXT3, ATI_TC_FORMAT_DXT5,
        ATI_TC_FORMAT_ATI1N, ATI_TC_FORMAT_ATI2N, ATI_TC_FORMAT_ATI2N_DXT5, ATI_TC_FORMAT_DXT1};
    for (int i = 0; i < 7; ++i)
    {
        for (int size = 1; size <= 8; size *= 2)
        {
            int error = Check(formats[i], size, size, i == 6);
            if (error) { printf("Case %d, size %d, error %d\n", i, size, error); return error; }
        }
    }
    // Partial edge blocks must stay within the exact destination size.
    for (int i = 0; i < 7; ++i)
        if (Check(formats[i], 7, 5, i == 6)) return 11;
    Byte input[64] = {}, output[8] = {};
    ATI_TC_Texture src = {sizeof(src), 4, 4, 16, ATI_TC_FORMAT_ARGB_8888, sizeof(input), input};
    ATI_TC_Texture dst = {sizeof(dst), 4, 4, 0, ATI_TC_FORMAT_DXT1, 7, output};
    if (ATI_TC_ConvertTexture(&src, &dst, NULL, NULL, NULL, NULL) != ATI_TC_ERR_INVALID_DEST_TEXTURE)
        return 12;
    src.dwWidth = 0xffffffff;
    if (ATI_TC_CalculateBufferSize(&src) != 0) return 13;
    puts("DXT1, one-bit alpha, DXT3, DXT5, ATI1N, ATI2N and DXT5-GA round trips passed");
    return 0;
}

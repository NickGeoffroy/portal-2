#include <stdio.h>
#include <string.h>
#include <zlib.h>
#include <png.h>

static int check_compression(void)
{
    unsigned char input[8192], compressed[9000], decoded[8192];
    z_stream stream = {0};
    uInt i, length;
    for (i = 0; i < sizeof(input); ++i)
        input[i] = (unsigned char)(i * 13);
    if (strcmp(zlibVersion(), ZLIB_VERSION) != 0) return 1;
    if (crc32(0, (const Bytef *)"123456789", 9) != 0xcbf43926UL) return 2;
    if (deflateInit(&stream, 1) != Z_OK) return 3;
    stream.next_in = input;
    stream.avail_in = sizeof(input);
    stream.next_out = compressed;
    stream.avail_out = sizeof(compressed);
    if (deflate(&stream, Z_FINISH) != Z_STREAM_END) return 4;
    length = stream.total_out;
    if (deflateEnd(&stream) != Z_OK) return 5;

    memset(&stream, 0, sizeof(stream));
    if (inflateInit(&stream) != Z_OK) return 6;
    stream.next_in = compressed;
    stream.avail_in = length;
    stream.next_out = decoded;
    stream.avail_out = sizeof(decoded);
    if (inflate(&stream, Z_FINISH) != Z_STREAM_END || stream.total_out != sizeof(input)) return 7;
    if (inflateEnd(&stream) != Z_OK || memcmp(input, decoded, sizeof(input))) return 8;
    return 0;
}

static int check_png(void)
{
    png_byte pixels[] = {255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 255, 0, 1, 2, 3, 4};
    png_byte decoded[sizeof(pixels)] = {0};
    png_bytep rows[] = {pixels, pixels + 8};
    png_bytep output[] = {decoded, decoded + 8};
    png_structp png;
    png_infop info;
    FILE *file;
    if (png_access_version_number() != PNG_LIBPNG_VER) return 10;
    if (fopen_s(&file, "roundtrip.png", "w+b")) return 11;
    png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png || !(info = png_create_info_struct(png))) return 12;
    if (setjmp(png_jmpbuf(png))) return 13;
    png_init_io(png, file);
    png_set_IHDR(png, info, 2, 2, 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE,
                 PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);
    png_write_image(png, rows);
    png_write_end(png, info);
    png_destroy_write_struct(&png, &info);
    rewind(file);

    png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png || !(info = png_create_info_struct(png))) return 14;
    if (setjmp(png_jmpbuf(png))) return 15;
    png_init_io(png, file);
    png_read_info(png, info);
    if (png_get_image_width(png, info) != 2 || png_get_image_height(png, info) != 2 ||
        png_get_rowbytes(png, info) != 8 || png_get_color_type(png, info) != PNG_COLOR_TYPE_RGBA)
        return 16;
    png_read_image(png, output);
    png_read_end(png, info);
    png_destroy_read_struct(&png, &info, NULL);
    fclose(file);
    return memcmp(pixels, decoded, sizeof(pixels)) ? 17 : 0;
}

int main(void)
{
    int status = check_compression();
    if (status) return status;
    status = check_png();
    if (status) return status;
    printf("zlib %s CRC and stream tests and libpng %s RGBA round trip passed\n",
           zlibVersion(), png_get_libpng_ver(NULL));
    return 0;
}

#include "../puzzlemaker_jpeg.h"
#include "../exportplane.h"
#include "filesystem_passthru.h"
#include "imageutils.h"
#include "bitmap/imageformat.h"

class ICvar;
ICvar *g_pCVar = nullptr;
static int width, height, releases;
enum Failure { None, Resize, OpenFile, ShortWrite };
static Failure failure;

class CaptureFiles : public CFileSystemPassThru
{
public:
	int bytes = 0;
	bool closed = false;
	FileHandle_t Open( const char *path, const char *mode, const char *id ) override
	{
		if ( failure == OpenFile || strcmp( path, "preview.jpg" ) || strcmp( mode, "wb" )
			|| !id || strcmp( id, "LOCAL" ) ) return nullptr;
		closed = false;
		return reinterpret_cast<FileHandle_t>( this );
	}
	int Write( const void *input, int n, FileHandle_t ) override
	{
		auto *p = static_cast<const unsigned char *>( input );
		if ( n < 4 || p[0] != 255 || p[1] != 216 || p[n-2] != 255 || p[n-1] != 217 ) abort();
		unsigned hash = 2166136261u;
		for ( int i = 0; i < n; ++i ) hash = ( hash ^ p[i] ) * 16777619u;
		printf( "jpeg %d %08x\n", n, hash );
		return bytes = n - ( failure == ShortWrite );
	}
	unsigned Tell( FileHandle_t ) override { return bytes; }
	void Flush( FileHandle_t ) override {}
	void Close( FileHandle_t ) override { closed = true; }
};
static CaptureFiles files;
IFileSystem *g_pFullFileSystem = &files;

// The archive uses Win32 thiscall. Supply just the engine calls used by capture.
namespace vgui { class ISurface; }
class IMaterialSystem;
static void *surfaceSlots[43], *materialSlots[114], *contextSlots[14];
static void **surface = surfaceSlots, **systemSlots = materialSlots, **context = contextSlots;
vgui::ISurface *g_pVGuiSurface = reinterpret_cast<vgui::ISurface *>( &surface );
IMaterialSystem *materials = reinterpret_cast<IMaterialSystem *>( &systemSlots );

static void __fastcall ScreenSize( void *, void *, int &w, int &h ) { w = width; h = height; }
static void *__fastcall GetContext( void *, void * ) { return &context; }
static int __fastcall Release( void *, void * ) { ++releases; return 0; }
static void __fastcall Pixels( void *, void *, int x, int y, int w, int h, unsigned char *p, ImageFormat fmt )
{
	if ( x || y || w != width || h != height || fmt != IMAGE_FORMAT_RGBA8888 ) abort();
	for ( int i = 0; i < h; ++i )
		for ( int j = 0; j < w; ++j )
		{
			*p++ = j; *p++ = i; *p++ = i ^ j; *p++ = 255 - j;
		}
}

ConversionErrorType ImgUtl_StretchRGBAImage( const unsigned char *src, int w, int h, unsigned char *dst, int dw, int dh )
{
	printf( "%dx%d to %dx%d\n", w, h, dw, dh );
	if ( failure == Resize ) return CE_MEMORY_ERROR;
	for ( int y = 0; y < dh; ++y )
		for ( int x = 0; x < dw; ++x )
			memcpy( dst + 4*(y*dw+x), src + 4*((y*h/dh)*w+x*w/dw), 4 );
	return CE_SUCCESS;
}

int main( int argc, char ** )
{
	surfaceSlots[42] = reinterpret_cast<void *>( ScreenSize );
	materialSlots[113] = reinterpret_cast<void *>( GetContext );
	contextSlots[13] = reinterpret_cast<void *>( Pixels );
	contextSlots[1] = reinterpret_cast<void *>( Release );
	QString name( "preview.jpg" );
	if ( argc > 1 )
	{
		if ( ScreenCapture_JPEG( name ) ) return 1;
		width = 640; height = 480;
		for ( int i = Resize; i <= ShortWrite; ++i )
		{
			failure = Failure( i );
			if ( ScreenCapture_JPEG( name ) ) return 2;
		}
		return releases == 3 && files.closed ? 0 : 3;
	}
	const int sizes[][2] = { {555,312}, {640,480}, {1280,720}, {1920,1080}, {3440,1440}, {320,480}, {257,133}, {1,1} };
	for ( auto &size : sizes )
	{
		width = size[0]; height = size[1];
		files.bytes = 0;
		if ( !ScreenCapture_JPEG( name ) || !files.closed || files.bytes <= 0 ) return 4;
	}
	return 0;
}

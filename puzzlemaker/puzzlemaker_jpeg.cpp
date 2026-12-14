#include "puzzlemaker_jpeg.h"
#include "exportplane.h"
#include "filesystem.h"
#include "tier1/utlbuffer.h"
#include "vgui/ISurface.h"
#include "materialsystem/imaterialsystem.h"
#include "imageutils.h"
#include "jpeglib/jpeglib.h"
#include <setjmp.h>
#include <limits.h>

extern vgui::ISurface *g_pVGuiSurface;
extern IMaterialSystem *materials;

namespace
{
const int Width = 555, Height = 312;

struct Destination : jpeg_destination_mgr
{
	CUtlBuffer *output;
	JOCTET block[4096];

	static void Begin( j_compress_ptr info )
	{
		auto *d = static_cast<Destination *>( info->dest );
		d->next_output_byte = d->block;
		d->free_in_buffer = sizeof( d->block );
	}
	static boolean Flush( j_compress_ptr info )
	{
		auto *d = static_cast<Destination *>( info->dest );
		d->output->Put( d->block, sizeof( d->block ) );
		Begin( info );
		return TRUE;
	}
	static void Finish( j_compress_ptr info )
	{
		auto *d = static_cast<Destination *>( info->dest );
		d->output->Put( d->block, sizeof( d->block ) - d->free_in_buffer );
	}
};

struct ErrorHandler : jpeg_error_mgr
{
	jmp_buf resume;

	static void Fail( j_common_ptr info )
	{
		char message[JMSG_LENGTH_MAX];
		info->err->format_message( info, message );
		Warning( "Preview JPEG error %s\n", message );
		longjmp( static_cast<ErrorHandler *>( info->err )->resume, 1 );
	}
};

// Keep the owning buffers outside the libjpeg error recovery frame.
bool Encode( jpeg_compress_struct &info, unsigned char *rgb, CUtlBuffer &output )
{
	ErrorHandler error;
	Destination dest;
	info.err = jpeg_std_error( &error );
	error.error_exit = ErrorHandler::Fail;
	if ( setjmp( error.resume ) )
	{
		jpeg_destroy_compress( &info );
		return false;
	}
	jpeg_create_compress( &info );
	dest.output = &output;
	dest.init_destination = Destination::Begin;
	dest.empty_output_buffer = Destination::Flush;
	dest.term_destination = Destination::Finish;
	info.dest = &dest;
	info.image_width = Width;
	info.image_height = Height;
	info.input_components = 3;
	info.in_color_space = JCS_RGB;
	jpeg_set_defaults( &info );
	jpeg_set_quality( &info, 100, TRUE );
	jpeg_start_compress( &info, TRUE );
	while ( info.next_scanline < info.image_height )
	{
		JSAMPROW row = rgb + info.next_scanline * Width * 3;
		jpeg_write_scanlines( &info, &row, 1 );
	}
	jpeg_finish_compress( &info );
	jpeg_destroy_compress( &info );
	return output.IsValid();
}
}

bool ScreenCapture_JPEG( const QString &filename )
{
	int w, h;
	g_pVGuiSurface->GetScreenSize( w, h );
	if ( w <= 0 || h <= 0 || w > INT_MAX / 4 / h ) return false;

	// Scale to cover the preview, then crop the excess equally on both sides.
	const double aspect = double( w ) / h;
	const float target = float( Width ) / Height;
	const double scaledW = float( aspect ) > target ? Height * aspect : Width;
	const double scaledH = aspect < target ? Width / aspect : Height;
	if ( scaledW * scaledH > INT_MAX / 4 ) return false;
	const int dw = int( scaledW ), dh = int( scaledH );

	CUtlMemory<unsigned char> screen( 0, w * h * 4 );
	IMatRenderContext *context = materials->GetRenderContext();
	if ( !context ) return false;
	context->ReadPixels( 0, 0, w, h, screen.Base(), IMAGE_FORMAT_RGBA8888 );
	context->Release();

	CUtlMemory<unsigned char> scaled( 0, dw * dh * 4 );
	if ( ImgUtl_StretchRGBAImage( screen.Base(), w, h, scaled.Base(), dw, dh ) != CE_SUCCESS )
		return false;
	const int offset = ( dh - Height ) / 2 * dw + ( dw - Width ) / 2;
	CUtlMemory<unsigned char> rgb( 0, Width * Height * 3 );
	if ( !ImageLoader::ConvertImageFormat( scaled.Base() + 4 * offset, IMAGE_FORMAT_RGBA8888,
		rgb.Base(), IMAGE_FORMAT_RGB888, Width, Height, dw * 4, Width * 3 ) )
		return false;

	CUtlBuffer encoded;
	jpeg_compress_struct info = {};
	if ( !Encode( info, rgb.Base(), encoded ) ) return false;
	FileHandle_t file = g_pFullFileSystem->Open( filename.Get(), "wb", "LOCAL" );
	if ( !file ) return false;
	const int written = g_pFullFileSystem->Write( encoded.Base(), encoded.TellPut(), file );
	g_pFullFileSystem->Flush( file );
	g_pFullFileSystem->Close( file );
	return written == encoded.TellPut();
}

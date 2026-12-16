#include "../editorfiles.h"
#include "../editorkeyvalues.h"
#include "../utils.h"
#include "filesystem_passthru.h"

static int checks, failures;
static void Check( bool ok, int line )
{
	++checks;
	if ( !ok && ++failures <= 8 ) printf( "Editor file mismatch at line %d\n", line );
}
#define CHECK( value ) Check( ( value ), __LINE__ )

// Capture every filesystem call. No test writes to the game directory.
class Capture : public CFileSystemPassThru
{
public:
	bool reject;
	int reads, writes;
	const char *text;
	bool ReadFile( const char *path, const char *id, CUtlBuffer &out, int maxBytes, int start, FSAllocFunc_t alloc ) override
	{
		CHECK( !id && !maxBytes && !start && !alloc && !out.IsText() );
		printf( "read %s %d\n", path, reject );
		++reads;
		if ( reject ) return false;
		if ( text ) out.Put( text, strlen( text ) );
		else out.Put( "A\0B", 3 );
		return true;
	}
	bool WriteFile( const char *path, const char *id, CUtlBuffer &in ) override
	{
		CHECK( !id && !in.IsText() );
		// Expected payloads from the Win32 file routines, including the open probes.
		static const char *const payloads[] = { "", "", "a\0b\xff", "", "flush" };
		static const int sizes[] = { 1, 1, 4, 1, 5 };
		CHECK( writes < 5 && in.TellPut() == sizes[writes] &&
			!memcmp( in.Base(), payloads[writes], sizes[writes] ) );
		++writes;
		printf( "write %s %d %d", path, reject, in.TellPut() );
		for ( int i = 0; i < in.TellPut(); ++i ) printf( " %02x", ((const unsigned char *)in.Base())[i] );
		puts( "" );
		return !reject;
	}
};

static Capture capture;
class ICvar;
ICvar *g_pCVar = nullptr;
IFileSystem *g_pFullFileSystem = &capture;

static void ReadBinary()
{
	QFile file( "input.bin" );
	CHECK( !file.isOpen && !file.buffer.TellPut() );
	capture.reject = true;
	CHECK( !file.open( QIODevice::ReadOnly ) && !file.isOpen );
	capture.reject = false;
	CHECK( file.open( QIODevice::ReadOnly ) && file.isOpen );
	CHECK( file.buffer.TellPut() == 3 && file.buffer.GetChar() == 'A' );
	QDataStream stream( &file );
	CHECK( stream.file == &file && file.buffer.TellGet() == 0 && stream.status() == QDataStream::Ok );
	CHECK( file.buffer.GetChar() == 'A' && !file.buffer.GetChar() && file.buffer.GetChar() == 'B' );
	file.buffer.GetChar();
	CHECK( stream.status() == QDataStream::ReadPastEnd );
	file.close();
	CHECK( !file.isOpen && !file.buffer.TellPut() && !file.buffer.TellGet() && stream.status() == QDataStream::Ok );
	CHECK( !capture.writes && capture.reads == 2 );
}

static void WriteBinary()
{
	{
		QFile file( "output.bin" );
		capture.reject = true;
		CHECK( !file.open( QIODevice::WriteOnly ) && !file.isOpen );
		file.close();
		CHECK( capture.writes == 1 && !file.buffer.TellPut() );
		capture.reject = false;
		CHECK( file.open( QIODevice::WriteOnly ) && file.isOpen && !file.buffer.TellPut() );
		file.buffer.Put( "old", 3 );
		QDataStream stream( &file );
		CHECK( !file.buffer.TellPut() && stream.status() == QDataStream::Ok );
		file.buffer.Put( "a\0b\xff", 4 );
		file.close();
		file.close();
		CHECK( !file.isOpen && !file.buffer.TellPut() && capture.writes == 3 );
		CHECK( file.open( QIODevice::WriteOnly ) );
		file.buffer.Put( "flush", 5 );
	}
	CHECK( capture.writes == 5 );
}

static void ReadText()
{
	auto *root = new CKeyValues( "puzzle" );
	KeyValues::AutoDelete cleanup( root );
	root->UsesEscapeSequences( true );
	capture.reject = true;
	CHECK( !root->LoadFromFile( "missing.p2c" ) );
	capture.reject = false;
	capture.text = "\"puzzle\"\r\n{\r\n\"Label\" \"line\\nnext\"\r\n\"Voxel\" \"f0010\"\r\n}\r\n";
	CHECK( root->LoadFromFile( "test.p2c" ) );
	CHECK( !strcmp( root->GetString( "Label" ), "line\nnext" ) );
	CHECK( !strcmp( root->GetString( "Voxel" ), "f0010" ) );
}

int main()
{
	ReadBinary();
	WriteBinary();
	ReadText();
	printf( "Editor file checks %d, failures %d\n", checks, failures );
	return failures != 0;
}

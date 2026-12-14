#include "../reader3ds.h"
#include "tier1/utlbuffer.h"
#include "filesystem_passthru.h"

class ICvar;
ICvar *g_pCVar = nullptr;

class MeshFiles : public CFileSystemPassThru
{
public:
	CUtlBuffer bytes;
	bool FileExists( const char *path, const char * ) override { return !strcmp( path, "mesh.3ds" ); }
	bool ReadFile( const char *, const char *, CUtlBuffer &out, int, int, FSAllocFunc_t ) override
	{
		out.Put( bytes.Base(), bytes.TellPut() );
		return true;
	}
};
static MeshFiles files;
IFileSystem *g_pFullFileSystem = &files;

static void Chunk( unsigned id, unsigned length )
{
	files.bytes.PutUnsignedShort( id );
	files.bytes.PutUnsignedInt( length );
}

static void Mesh( int n, bool uv, bool invalid = false )
{
	CUtlBuffer &out = files.bytes;
	out.Clear();
	const int faces = 8 + 8 * ( n - 2 ) + 10;
	const int mesh = 6 + 8 + 12 * n + faces + ( uv ? 8 + 8 * n : 0 );
	Chunk( 0x4d4d, 6 + 10 + 6 + 11 + mesh );
	Chunk( 2, 10 ); out.PutInt( 3 );
	Chunk( 0x3d3d, 6 + 11 + mesh );
	Chunk( 0x4000, 11 + mesh ); out.Put( "item", 5 );
	Chunk( 0x4100, mesh );
	Chunk( 0x4110, 8 + 12 * n ); out.PutShort( n );
	for ( int i = 0; i < n; ++i )
	{
		out.PutFloat( i + 0.125f ); out.PutFloat( -i * 3.f ); out.PutFloat( i % 7 );
	}
	Chunk( 0x4120, faces ); out.PutShort( n - 2 );
	for ( int i = 2; i < n; ++i )
	{
		out.PutShort( invalid ? n : 0 ); out.PutShort( i ); out.PutShort( i - 1 ); out.PutShort( 7 );
	}
	Chunk( 0x4150, 10 ); out.PutInt( 42 );
	if ( !uv ) return;
	Chunk( 0x4140, 8 + 8 * n ); out.PutShort( n );
	for ( int i = 0; i < n; ++i )
	{
		out.PutFloat( i * 0.25f ); out.PutFloat( 1.f - i * 0.5f );
	}
}

int main( int argc, char ** )
{
	Reader3DS reader;
	QString path( "mesh.3ds" );
	if ( argc > 1 )
	{
		for ( int i = 0; i < 7; ++i )
		{
			files.bytes.Clear();
			switch ( i )
			{
			case 0: files.bytes.PutShort( 0 ); break;
			case 1: Chunk( 0x8888, 0 ); break;
			case 2: Chunk( 0x8888, 0xffffffff ); break;
			case 3: Chunk( 0x4000, 7 ); files.bytes.PutChar( 'x' ); break;
			case 4: Chunk( 0x4110, 8 ); files.bytes.PutShort( 1 ); break;
			case 5: Mesh( 4, true, true ); break;
			case 6: Chunk( 2, 10 ); files.bytes.PutInt( 2 ); break;
			}
			if ( !reader.SetFile( path ) || reader.ReadFile() || reader.TriArraySize() ) return 1;
		}
		puts( "Rejected seven malformed or unsupported meshes" );
		return 0;
	}

	const int sizes[] = { 3, 4, 17, 256 };
	for ( int n : sizes )
	{
		Mesh( n, n != 4 );
		if ( !reader.SetFile( path ) || !reader.ReadFile() || reader.TriArraySize() != n - 2 ) return 2;
		for ( int i = 0; i < n; ++i )
		{
			QVector3D p = reader.VertexPosAt( i );
			printf( "p %g %g %g\n", p.v[0], p.v[1], p.v[2] );
			if ( n == 4 ) continue;
			auto t = reader.VertexCoordsAt( i );
			printf( "uv %g %g %g %g %g\n", t.x, t.y, t.z, t.u, t.v );
		}
		for ( int i = 0; i < reader.TriArraySize(); ++i )
		{
			auto f = reader.FaceAt( i );
			printf( "face %d %d %d\n", f.a, f.b, f.c );
		}
		reader.UnloadFile();
		if ( reader.TriArraySize() ) return 3;
	}
	return 0;
}

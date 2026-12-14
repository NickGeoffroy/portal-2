#include "reader3ds.h"
#include "filesystem.h"
#include "tier1/utlbuffer.h"

Reader3DS::Reader3DS() : file( nullptr ), reserved( nullptr ), version( 0 ) {}

void Reader3DS::CloseFile()
{
	delete file;
	file = nullptr;
}

void Reader3DS::UnloadFile()
{
	CloseFile();
	x.Purge(); y.Purge(); z.Purge();
	u.Purge(); v.Purge();
	a.Purge(); b.Purge(); c.Purge();
}

bool Reader3DS::SetFile( const QString &path )
{
	UnloadFile();
	if ( !g_pFullFileSystem->FileExists( path.Get() ) )
		return false;
	file = new CUtlBuffer;
	if ( g_pFullFileSystem->ReadFile( path.Get(), nullptr, *file ) )
		return true;
	CloseFile();
	return false;
}

bool Reader3DS::ParseChunk()
{
	const int remaining = file->GetBytesRemaining();
	if ( remaining < 6 ) return false;
	const unsigned id = file->GetUnsignedShort();
	const unsigned length = file->GetUnsignedInt();
	if ( length < 6 || length > unsigned( remaining ) ) return false;
	const int payload = length - 6;

	// Walk containers in file order. Faces can have child chunks after
	// the index list, so consume only the records we understand.
	switch ( id )
	{
	case 0x4d4d:
		return length == unsigned( file->TellPut() );
	case 0x0002:
		if ( payload < 4 ) return false;
		version = file->GetUnsignedInt();
		return version >= 3;
	case 0x3d3d:
	case 0x4100:
		return true;
	case 0x4000:
		for ( int i = 0; i < payload; ++i )
			if ( !file->GetChar() ) return true;
		return false;
	case 0x4110:
	case 0x4120:
	case 0x4140:
		break;
	default:
		file->SeekGet( CUtlBuffer::SEEK_CURRENT, payload );
		return file->IsValid();
	}

	if ( payload < 2 ) return false;
	const int count = file->GetUnsignedShort();
	const int stride = id == 0x4110 ? 12 : 8;
	if ( count > ( payload - 2 ) / stride ) return false;
	if ( id == 0x4110 )
	{
		x.SetCount( count ); y.SetCount( count ); z.SetCount( count );
		for ( int i = 0; i < count; ++i )
		{
			x[i] = file->GetFloat();
			y[i] = file->GetFloat();
			z[i] = file->GetFloat();
		}
	}
	else if ( id == 0x4120 )
	{
		a.SetCount( count ); b.SetCount( count ); c.SetCount( count );
		for ( int i = 0; i < count; ++i )
		{
			a[i] = file->GetUnsignedShort();
			b[i] = file->GetUnsignedShort();
			c[i] = file->GetUnsignedShort();
			file->GetUnsignedShort(); // edge visibility flags
		}
	}
	else
	{
		u.SetCount( count ); v.SetCount( count );
		for ( int i = 0; i < count; ++i )
		{
			u[i] = file->GetFloat();
			v[i] = file->GetFloat();
		}
	}
	return file->IsValid();
}

bool Reader3DS::ReadFile()
{
	if ( !file ) return false;
	file->SeekGet( CUtlBuffer::SEEK_HEAD, 0 );
	bool ok = file->IsValid() && file->GetBytesRemaining() > 0;
	while ( ok && file->GetBytesRemaining() )
		ok = ParseChunk();
	CloseFile();
	for ( int i = 0; ok && i < a.Count(); ++i )
		ok = a[i] < x.Count() && b[i] < x.Count() && c[i] < x.Count();
	if ( !ok ) UnloadFile();
	return ok;
}

int Reader3DS::TriArraySize() { return a.Count(); }

Reader3DS::Face_t Reader3DS::FaceAt( int i )
{
	return { a[i], b[i], c[i] };
}

QVector3D Reader3DS::VertexPosAt( int i )
{
	return { x[i], y[i], z[i] };
}

Reader3DS::Vertex_t Reader3DS::VertexCoordsAt( int i )
{
	return { x[i], y[i], z[i], i < u.Count() ? u[i] : 0.f, i < v.Count() ? v[i] : 0.f };
}

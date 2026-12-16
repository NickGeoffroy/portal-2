#include "editorkeyvalues.h"
#include "filesystem.h"
#include "tier1/utlbuffer.h"

bool CKeyValues::LoadFromFile( const char *path )
{
	CUtlBuffer buffer;
	if ( !g_pFullFileSystem->ReadFile( path, nullptr, buffer ) ) return false;
	// Filesystem reads are binary. The editor parses them as CRLF text.
	buffer.SetBufferType( true, true );
	return LoadFromBuffer( path, buffer );
}

bool CKeyValues::SaveToFile( const char *path )
{
	return KeyValues::SaveToFile( g_pFullFileSystem, path );
}

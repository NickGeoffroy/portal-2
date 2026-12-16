#include "chamberpuzzle.h"
#include "save_versioning.h"

namespace
{
	using namespace ChamberFile;
	const int extent = CVoxelTestChamber::ChamberSize;
	struct GridRows
	{
		const char *rows[4][extent][extent];

		bool Validate( KeyValues *grid, const IntVector3D &size )
		{
			for ( int i = 0; i < 4; ++i )
			{
				auto *layer = grid->FindKey( fields[i] );
				if ( !layer ) return false;
				auto *slice = layer->GetFirstSubKey();
				for ( int z = 0; z <= size.z(); ++z )
				{
					if ( !slice ) return false;
					for ( int y = size.y(); y >= 0; --y )
					{
						QString row;
						row.Format( "Y%d", y );
						const char *bits = slice->GetString( row.Get() );
						if ( *bits++ != 'f' ) return false;
						for ( int x = 0; x <= size.x(); ++x )
							if ( bits[x] != '0' && bits[x] != '1' ) return false;
						if ( bits[size.x()+1] ) return false;
						rows[i][z][y] = bits;
					}
					slice = slice->GetNextKey();
				}
			}
			return true;
		}
	};

	bool ReadDimensions( const char *text, IntVector3D &size )
	{
		int values[3] = {};
		for ( auto &value : values )
		{
			while ( *text == ' ' ) ++text;
			while ( *text >= '0' && *text <= '9' )
			{
				value = value * 10 + ( *text++ - '0' );
				if ( value >= extent ) return false;
			}
			if ( !value ) return false;
		}
		while ( *text == ' ' ) ++text;
		size = IntVector3D( values[0], values[1], values[2] );
		return !*text;
	}
}

bool CVoxelTestChamber::ReadP2CFile( const QString &path )
{
	using namespace ChamberFile;
	WaitCursor cursor;
	auto *root = new CKeyValues( "portal2_puzzle" );
	KeyValues::AutoDelete cleanup( root );
	root->UsesEscapeSequences( true );
	if ( !root->LoadFromFile( path.Get() ) || root->GetInt( "AppID" ) != AppID ) return false;
	UpdateSaveFileVersionInternal( root, path );
	if ( root->GetInt( "Version" ) != Version ) return false;

	// Keep the current chamber intact until all rows, including the border, are valid.
	IntVector3D size;
	if ( !ReadDimensions( root->GetString( "ChamberSize" ), size ) ) return false;
	auto *grid = root->FindKey( "Voxels" );
	GridRows data;
	if ( grid && !data.Validate( grid, size ) ) return false;

	ResetDirty();
	auto *window = GetMainWindow();
	window->SetPuzzleTitle( QString( root->GetString( "Title" ) ) );
	window->SetPuzzleDescription( QString( root->GetString( "Description" ) ) );
	window->SetPuzzleFileID( unsigned( root->GetUint64( "FileID" ) ) );
	auto timestamp = [&]( const char *key ) {
		uint64 value = root->GetUint64( key );
		return value ? value : uint64( g_pFullFileSystem->GetFileTime( path.Get(), "MOD" ) );
	};
	window->SetTimeStampCreated( timestamp( "Timestamp_Created" ) );
	window->SetTimeStampModified( timestamp( "Timestamp_Modified" ) );
	window->SetPuzzleCoopState( root->GetInt( "Coop" ) != 0 );
	m_lastCompileTime = root->GetFloat( "CompileTime", 15.0f );
	m_previewDirty = root->GetInt( "PreviewDirty", 1 ) != 0;
	InitializeEmpty();
	m_ivChamberSize = size;
	if ( grid )
	{
		for ( int z = 0; z <= size.z(); ++z )
			for ( int y = size.y(); y >= 0; --y )
				for ( int x = 0; x <= size.x(); ++x )
				{
					auto &cell = voxels[x][y][z];
					cell.m_bSolid = data.rows[0][z][y][x] == '1';
					for ( int i = 0; i < 3; ++i )
						cell.portalable[i] = data.rows[i+1][z][y][x] == '1';
				}
	}
	g_ItemManager.ReadDataFromKeyValues( root );
	return true;
}

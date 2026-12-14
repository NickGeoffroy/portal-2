#include "../save_versioning.h"
#include "../exportplane.h"
#include "tier1/KeyValues.h"
#include "filesystem_passthru.h"

// Capture the actual KeyValues serializer and all intermediate saves without
// opening any paths on the host filesystem.
class SaveCapture : public CFileSystemPassThru
{
public:
	int writes = 0;
	bool rejectOpen = false;
	FileHandle_t Open( const char *path, const char *mode, const char * ) override
	{
		printf( "open %s %s\n", path, mode );
		++writes;
		if ( rejectOpen ) return FILESYSTEM_INVALID_HANDLE;
		return reinterpret_cast<FileHandle_t>( this );
	}
	int Write( const void *input, int size, FileHandle_t ) override
	{
		return int( fwrite( input, 1, size, stdout ) );
	}
	void Close( FileHandle_t ) override { puts( "close" ); }
};
static SaveCapture capture;
class ICvar;
ICvar *g_pCVar = nullptr;
IFileSystem *g_pFullFileSystem = &capture;

IntVector3D QStringToIntVector3D( const QString &value )
{
	int x, y, z;
	if ( sscanf( value.Get(), "%d %d %d", &x, &y, &z ) != 3 ) abort();
	return IntVector3D( x, y, z );
}

static KeyValues *Child( KeyValues *parent, const char *name )
{
	auto *key = new KeyValues( name );
	parent->AddSubKey( key );
	return key;
}

static KeyValues *Puzzle( int version )
{
	auto *root = new KeyValues( "Puzzle" );
	root->SetInt( "Version", version );
	root->SetString( "TimeStamp", "2012-01-03" );
	root->SetString( "UGCHandle", "1234567890123456789" );
	root->SetString( "ChamberSize", "4 2 1" );
	auto *items = Child( root, "Items" );
	const char *types[] = {
		"ITEM_BUTTON_WEIGHTED", "ITEM_BUTTON_CUBE", "ITEM_BUTTON_SPHERE",
		"ITEM_CUBE_WEIGHTED", "ITEM_CUBE_COMPANION", "ITEM_CUBE_SPHERE", "ITEM_CUBE_REFLECTOR",
		"ITEM_PAINT_BOUNCE", "ITEM_PAINT_SPEED", "ITEM_PAINT_PORTAL", "ITEM_PAINT_WATER",
		"ITEM_GLASS", "ITEM_ENTRY_DOOR", "ITEM_EXIT_DOOR", "ITEM_TBEAM", "item_glass"
	};
	int index = 80;
	for ( auto *type : types )
	{
		auto *item = Child( items, "Item" );
		item->SetInt( "Index", index-- );
		item->SetString( "Type", type );
	}
	Child( items, "Other" )->SetInt( "Index", 200 );
	auto *voxels = Child( root, "Voxels" );
	Child( voxels, "Extra" )->SetInt( "Keep", 42 );
	const char *positions[] = { "0 0 0", "4 2 1", "2 1 0", "1 0 1", "2 1 0", "5 3 2" };
	int i = 0;
	for ( auto *pos : positions )
	{
		auto *voxel = Child( voxels, "Voxel" );
		voxel->SetString( "Position", pos );
		voxel->SetInt( "Solid", i % 2 );
		voxel->SetInt( "Portal0", i == 0 );
		voxel->SetInt( "Portal1", i == 4 );
		voxel->SetInt( "Portal2", i++ == 1 );
	}
	Child( Child( root, "Connections" ), "Connection" )->SetInt( "Sender", 77 );
	return root;
}

static void TestRejectedSaves()
{
	for ( int scenario = 0; scenario < 6; ++scenario )
	{
		const int versions[] = { 8, 15, 9, 12, 12, 13 };
		int version = versions[scenario];
		auto *root = Puzzle( version );
		capture.rejectOpen = scenario == 2;
		if ( scenario == 3 ) root->SetString( "ChamberSize", "26 2 1" );
		if ( scenario == 4 ) Child( root->FindKey( "Voxels" ), "Voxel" )->SetString( "Position", "0 -1 0" );
		if ( scenario == 5 ) root->FindKey( "Items/Item" )->SetInt( "Index", INT_MAX );
		int before = capture.writes;
		UpdateSaveFileVersionInternal( reinterpret_cast<CKeyValues *>( root ), QString( "reject.p2c" ) );
		if ( root->GetInt( "Version" ) != version || !root->FindKey( "Voxels/Voxel" ) ||
			capture.writes - before != ( scenario < 2 ? 0 : 1 ) ) abort();
		root->deleteThis();
	}
	puts( "Rejected six unsafe upgrades" );
}

int main( int argc, char **argv )
{
	if ( argc == 2 && !strcmp( argv[1], "-reject" ) )
	{
		TestRejectedSaves();
		return 0;
	}
	for ( int i = 9; i <= 14; ++i )
	{
		auto *root = Puzzle( i );
		int before = capture.writes;
		UpdateSaveFileVersionInternal( reinterpret_cast<CKeyValues *>( root ), QString( "test.p2c" ) );
		printf( "version %d -> %d saves %d\n", i, root->GetInt( "Version" ), capture.writes - before );
		root->deleteThis();
	}
	auto *root = new KeyValues( "Empty" );
	auto *data = reinterpret_cast<CKeyValues *>( root );
	UpdateVersionFrom9to10( data );
	UpdateVersionFrom10to11( data );
	UpdateVersionFrom11to12( data );
	UpdateVersionFrom12to13( data );
	UpdateVersionFrom13to14( data );
	root->SaveToFile( &capture, "empty" );
	root->deleteThis();
	return 0;
}

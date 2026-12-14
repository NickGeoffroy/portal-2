#include "save_versioning.h"
#include "exportplane.h"
#include "tier1/KeyValues.h"
#include "filesystem.h"

IntVector3D QStringToIntVector3D( const QString & );

namespace
{
	// The Win32 editor passes a KeyValues tree through its CKeyValues interface.
	KeyValues *Tree( CKeyValues *data ) { return reinterpret_cast<KeyValues *>( data ); }

	IntVector3D ReadPosition( KeyValues *data, const char *name )
	{
		auto *key = data->FindKey( name );
		return key ? QStringToIntVector3D( QString( key->GetString() ) ) : IntVector3D( 0, 0, 0 );
	}

	template <typename F> void ForEachItem( KeyValues *items, F visit )
	{
		if ( !items ) return;
		for ( auto *item = items->GetFirstSubKey(); item; item = item->GetNextKey() )
			if ( QString( "Item" ) == item->GetName() ) visit( item, QString( item->GetString( "Type" ) ) );
	}

	KeyValues *Append( KeyValues *parent, const char *name )
	{
		auto *child = new KeyValues( name );
		parent->AddSubKey( child );
		return child;
	}

	void AddDoor( KeyValues *items, int index, const char *type )
	{
		auto *door = Append( items, "Item" );
		door->SetInt( "Index", index );
		door->SetString( "Type", type );
		door->SetInt( "Deletable", 0 );
		door->SetString( "VoxelPos", "0 0 0" );
		door->SetString( "LocalPos", "0 0 0" );
		door->SetString( "Angles", "0 0 0" );
		door->SetInt( "ITEM_PROPERTY_CONNECTION_COUNT", 0 );
		door->SetInt( "ITEM_PROPERTY_START_OPEN", 1 );
		door->SetString( "Facing", "0 0 0" );
		door->SetInt( "DoorInstanceID", 0 );
		door->SetInt( "Enabled", 0 );
	}

	void ConnectDoor( KeyValues *connections, int sender, int receiver )
	{
		auto *link = Append( connections, "Connection" );
		link->SetInt( "Sender", sender );
		link->SetInt( "Receiver", receiver );
		link->SetString( "Type", "CONNECTION_BARRIER_ANCHOR_TO_EXTENT" );
	}

	const int gridSize = CVoxelTestChamber::ChamberSize;
	bool InGrid( const IntVector3D &v )
	{
		return unsigned( v.x() ) < gridSize && unsigned( v.y() ) < gridSize && unsigned( v.z() ) < gridSize;
	}
}

void UpdateVersionFrom9to10( CKeyValues *data )
{
	auto *root = Tree( data );
	ForEachItem( root->FindKey( "Items" ), []( KeyValues *item, const QString &type )
	{
		if ( type == "ITEM_BUTTON_WEIGHTED" || type == "ITEM_BUTTON_CUBE" || type == "ITEM_BUTTON_SPHERE" )
			item->SetString( "Type", "ITEM_BUTTON_FLOOR" );
		else if ( type == "ITEM_CUBE_WEIGHTED" || type == "ITEM_CUBE_COMPANION" ||
			type == "ITEM_CUBE_SPHERE" || type == "ITEM_CUBE_REFLECTOR" )
			item->SetString( "Type", "ITEM_CUBE" );
		else if ( type == "ITEM_PAINT_BOUNCE" || type == "ITEM_PAINT_SPEED" ||
			type == "ITEM_PAINT_PORTAL" || type == "ITEM_PAINT_WATER" )
			item->SetString( "Type", "ITEM_PAINT_SPLAT" );
	} );
	root->SetInt( "Version", 10 );
}

void UpdateVersionFrom10to11( CKeyValues *data )
{
	auto *root = Tree( data );
	if ( auto *key = root->FindKey( "TimeStamp" ) ) key->SetName( "Timestamp_Created" );
	if ( auto *key = root->FindKey( "UGCHandle" ) ) key->SetName( "FileID" );
	root->SetInt( "Version", 11 );
}

void UpdateVersionFrom11to12( CKeyValues *data )
{
	auto *root = Tree( data );
	ForEachItem( root->FindKey( "Items" ), []( KeyValues *item, const QString &type )
	{
		if ( type == "ITEM_GLASS" ) item->SetString( "Type", "ITEM_BARRIER" );
	} );
	root->SetInt( "Version", 12 );
}

void UpdateVersionFrom12to13( CKeyValues *data )
{
	auto *root = Tree( data );
	auto *voxels = root->FindKey( "Voxels" );
	if ( voxels )
	{
		auto size = ReadPosition( root, "ChamberSize" );
		if ( !InGrid( size ) ) return;
		static const char *fields[] = { "Solid", "Portal0", "Portal1", "Portal2" };
		bool grid[gridSize][gridSize][gridSize][4] = {};
		// Read the entire grid before detaching anything. A bad position
		// must leave the original list available to the loader.
		for ( auto *v = voxels->GetFirstSubKey(); v; v = v->GetNextKey() )
		{
			if ( !( QString( "Voxel" ) == v->GetName() ) ) continue;
			auto pos = ReadPosition( v, "Position" );
			if ( !InGrid( pos ) ) return;
			for ( int i = 0; i < 4; ++i ) grid[pos.x()][pos.y()][pos.z()][i] = v->GetBool( fields[i] );
		}
		for ( auto *v = voxels->GetFirstSubKey(); v; )
		{
			auto *next = v->GetNextKey();
			if ( QString( "Voxel" ) == v->GetName() )
			{
				voxels->RemoveSubKey( v );
				v->deleteThis();
			}
			v = next;
		}

		// Coordinates in the save include both endpoints. Each row begins
		// with 'f' so the KeyValues parser preserves leading zeroes.
		KeyValues *layers[4];
		for ( int i = 0; i < 4; ++i ) layers[i] = Append( voxels, fields[i] );
		for ( int z = 0; z <= size.z(); ++z )
		{
			QString plane;
			plane.Format( "Z%d", z );
			KeyValues *slices[4];
			for ( int i = 0; i < 4; ++i ) slices[i] = Append( layers[i], plane.Get() );
			for ( int y = size.y(); y >= 0; --y )
			{
				QString row;
				row.Format( "Y%d", y );
				for ( int i = 0; i < 4; ++i )
				{
					char bits[gridSize + 2] = { 'f' };
					for ( int x = 0; x <= size.x(); ++x )
						bits[x+1] = grid[x][y][z][i] ? '1' : '0';
					slices[i]->SetString( row.Get(), bits );
				}
			}
		}
	}
	root->SetInt( "Version", 13 );
}

void UpdateVersionFrom13to14( CKeyValues *data )
{
	auto *root = Tree( data );
	int entry = -1, exitDoor = -1, coopEntry = -1, coopExit = -1;
	if ( auto *items = root->FindKey( "Items" ) )
	{
		int last = 0;
		ForEachItem( items, [&]( KeyValues *item, const QString &type )
		{
			int id = item->GetInt( "Index", -1 );
			if ( type == "ITEM_ENTRY_DOOR" ) entry = id;
			if ( type == "ITEM_EXIT_DOOR" ) exitDoor = id;
			if ( id > last ) last = id;
		} );
		if ( last > INT_MAX - 2 ) return;
		coopEntry = last + 1;
		coopExit = last + 2;
		AddDoor( items, coopEntry, "ITEM_COOP_ENTRY_DOOR" );
		AddDoor( items, coopExit, "ITEM_COOP_EXIT_DOOR" );
	}
	auto *connections = root->FindKey( "Connections", true );
	ConnectDoor( connections, entry, coopEntry );
	ConnectDoor( connections, exitDoor, coopExit );
	root->SetInt( "Version", 14 );
}

void UpdateSaveFileVersionInternal( CKeyValues *data, const QString &filename )
{
	using Upgrade = void (*)( CKeyValues * );
	static const Upgrade steps[] = {
		UpdateVersionFrom9to10, UpdateVersionFrom10to11, UpdateVersionFrom11to12,
		UpdateVersionFrom12to13, UpdateVersionFrom13to14
	};
	if ( !data || !g_pFullFileSystem || !filename.Length() ) return;
	auto *root = Tree( data );
	int version = root->GetInt( "Version" );
	if ( version < 9 || version >= 14 ) return;
	for ( ; version < 14; ++version )
	{
		QString backup;
		backup.Format( "%s_%d", filename.Get(), version );
		if ( !root->SaveToFile( g_pFullFileSystem, backup.Get() ) ) return;
		steps[version - 9]( data );
		if ( root->GetInt( "Version" ) != version + 1 ) return;
	}
	root->SaveToFile( g_pFullFileSystem, filename.Get() );
}

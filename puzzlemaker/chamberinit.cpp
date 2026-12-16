#include "editoractions.h"

void CVoxelTestChamber::InitializeEmpty()
{
	m_ivChamberSize.Init( 8, 6, 4 );
	// The last plane on each axis holds shared faces outside the editable volume.
	for ( int x = 0; x < ChamberSize - 1; ++x )
	for ( int y = 0; y < ChamberSize - 1; ++y )
	for ( int z = 0; z < ChamberSize - 1; ++z )
	{
		VoxelData_t &cell = voxels[x][y][z];
		cell.m_bSolid = false;
		cell.m_gooState = GOO_NONE;
		for ( auto &surface : cell.surfaces ) surface = nullptr;
	}
	ClearAllCollisioEntries();
}

static void CreateDefaultItem( const char *type, const IntVector3D &pos, const IntVector3D &angles )
{
	if ( CEditorItemBase *item = g_ItemManager.CreateItem( QString( type ), pos, angles ) )
		item->CreateSubItemsBase();
}

void CVoxelTestChamber::InitializeDefaultChamber()
{
	for ( int x = 0; x < ChamberSize - 1; ++x )
	for ( int y = 0; y < ChamberSize - 1; ++y )
	for ( int z = 0; z < ChamberSize - 1; ++z )
	{
		VoxelData_t &cell = voxels[x][y][z];
		if ( x < 8 && y < 6 && z < 4 ) cell.m_bSolid = false;
		const bool entry = x < 3 && y < 3 && z < 3;
		const bool exit = x >= 5 && x < 9 && y >= 5 && y < 7 && z < 2;
		for ( bool &face : cell.portalable ) face = !entry && !exit;
	}
	for ( int x = 0; x < 8; ++x )
	for ( int y = 0; y < 6; ++y )
		SetPortalable( IntVector3D( x, y, 3 ), ORIENTATION_Z_NEG, false );

	ResetDirty();
	g_ItemManager.ClearData();
	CActionFactory::Get()->ClearData();
	const IntVector3D &size = m_ivChamberSize;
	CreateDefaultItem( "ITEM_ENTRY_DOOR", IntVector3D( 1, 0, 0 ), IntVector3D( -90, -90, 0 ) );
	CreateDefaultItem( "ITEM_EXIT_DOOR", IntVector3D( size.x() - 2, size.y() - 1, 0 ), IntVector3D( -90, 90, 0 ) );
	CreateDefaultItem( "ITEM_OBSERVATION_ROOM", IntVector3D( size.x() - 1, size.y() / 2 - 1, size.z() - 1 ),
		IntVector3D( -90, 0, 0 ) );
	g_ItemManager.ItemsNeedUpdating();
}

void CVoxelTestChamber::NewChamber()
{
	InitializeEmpty();
	InitializeDefaultChamber();
	SetLastCompileTime( 15.0f );
	AntLineNeedsUpdate();
}

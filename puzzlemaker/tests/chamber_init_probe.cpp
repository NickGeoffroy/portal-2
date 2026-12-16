#include "../editoractions.h"
#include "../antline_texture_manager.h"
#include "item_base_probe.h"
#include "chamber_fixture.h"
#include "viewport_fixture.h"

static int checks, failures, phase, subItems, shadingCalls;
static CQP2EditorMainWindow window;
static CQP2EditorViewport viewport;
static CEditorItemBase item;
CEditorItemFactory g_ItemManager;

static void Check( bool ok, int line )
{
	++checks;
	if ( !ok && ++failures <= 8 ) printf( "Chamber initialization mismatch at line %d\n", line );
}
#define CHECK( value ) Check( ( value ), __LINE__ )

CQP2EditorMainWindow *GetMainWindow() { return &window; }
CQP2EditorViewport *GetViewport() { return &viewport; }
void CQP2EditorMainWindow::closeEvent( QEvent * ) { abort(); }
void CQP2EditorMainWindow::ChamberModified() { abort(); }
void CQP2EditorViewport::MarkVoxelDataDirty() { m_voxelDataDirty = true; }
Orientation_t GetOppositeSide( Orientation_t side ) { return Orientation_t( ( side + 3 ) % 6 ); }
ConnectionType_t CEditorItemConnection::GetType() const { abort(); return ConnectionType_t( 0 ); }
unsigned CEditorItemBase::GetID() const { return m_ID; }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const IntVector3D &CEditorItemBase::GetAngles() const { return m_ivAng; }

CAntLineTextureManager::CAntLineTextureManager() = default;
CAntLineTextureManager::~CAntLineTextureManager() = default;
CAntLineTextureManager *GetAntLineTextureManager() { static CAntLineTextureManager manager; return &manager; }
IndicatorSignageType_t CAntLineTextureManager::GetIndicatorSignageType()
{
	return IndicatorSignageType_t( m_nCurrentSignage++ );
}

CActionFactory::CActionFactory() = default;
CActionFactory::~CActionFactory() = default;
CActionFactory *CActionFactory::Get() { static CActionFactory factory; return &factory; }
void CEditorItemFactory::ClearData() { CHECK( viewport.m_voxelDataDirty && phase == 0 ); ++phase; }
void CActionFactory::ClearData() { CHECK( phase == 1 ); ++phase; }
void CEditorItemBase::CreateSubItemsBase() { ++subItems; }
CEditorItemBase *CEditorItemFactory::CreateItem( const QString &type, const IntVector3D &pos, const IntVector3D &angles )
{
	const IntVector3D &size = g_TestChamber.m_ivChamberSize;
	switch ( phase++ )
	{
	case 2:
		CHECK( type == "ITEM_ENTRY_DOOR" && pos == IntVector3D( 1, 0, 0 ) && angles == IntVector3D( -90, -90, 0 ) );
		return &item;
	case 3:
		CHECK( subItems == 1 && type == "ITEM_EXIT_DOOR" && pos == IntVector3D( size.x()-2, size.y()-1, 0 ) );
		CHECK( angles == IntVector3D( -90, 90, 0 ) );
		return &item;
	case 4:
		CHECK( subItems == 2 && type == "ITEM_OBSERVATION_ROOM" && angles == IntVector3D( -90, 0, 0 ) );
		CHECK( pos == IntVector3D( size.x()-1, size.y()/2-1, size.z()-1 ) );
		return &item;
	default: abort(); return nullptr;
	}
}

void CQP2EditorViewport::VertexShading( const IntVector3D &pos, Orientation_t side, int &a, int &b, int &c, int &d )
{
	++shadingCalls;
	a = pos.x() % 4;
	b = pos.y() % 4;
	c = pos.z() % 4;
	d = side % 4;
}
static int stage;
void CVoxelTestChamber::GenerateSurfaces() { CHECK( ++stage == 1 ); m_bDoneGeneratingAntLineMap = true; }
void CVoxelTestChamber::NeighboringSurfaces() { CHECK( ++stage == 3 ); m_bDoneNeighboringSurfaces = true; }
void CVoxelTestChamber::UpdateCachedExportLimit() { ++stage; }

static void Collisions( CVoxelTestChamber &c )
{
	CEditorItemFactory::OccupiedVoxel voxel;
	const IntVector3D low( -35, 0, 59 ), high( 59, -35, 1 );
	c.AddCollisionEntry( low, { &item, &voxel } );
	c.AddCollisionEntry( high, { &item, nullptr } );
	c.AddCollisionEntry( low, { nullptr, &voxel } );
	CHECK( c.markedVoxels.Count() == 3 && c.markedVoxels[0] == IntVector3D( 0, 35, 94 ) &&
		c.markedVoxels[1] == IntVector3D( 94, 0, 36 ) && c.markedVoxels[2] == c.markedVoxels[0] );
	const auto *entries = c.GetVoxelExtraData( low ).entries;
	CHECK( entries && entries == c.CollisionEntries( low ) && entries->Count() == 2 );
	CHECK( entries->Head().m_pItem == &item && !entries->Tail().m_pItem && entries->Tail().m_pVox == &voxel );
	CHECK( c.GetVoxelExtraData( 59, -35, 1 ).entries->Count() == 1 );
	c.ClearAllCollisioEntries();
	c.ClearAllCollisioEntries();
	CHECK( !c.CollisionEntries( low ) && !c.CollisionEntries( high ) && !c.markedVoxels.NumAllocated() );
	c.AddCollisionEntry( low, { &item, &voxel } );
	c.InitializeEmpty();
	CHECK( !c.CollisionEntries( low ) && !c.markedVoxels.Count() );
}

static void Defaults( CVoxelTestChamber &c )
{
	auto *sentinel = reinterpret_cast<VoxelSurface_t *>( &item );
	for ( auto &plane : c.voxels )
	for ( auto &row : plane )
	for ( auto &cell : row )
	{
		cell.m_bSolid = true;
		cell.m_gooState = GOO_TOP;
		for ( auto &surface : cell.surfaces ) surface = sentinel;
		for ( bool &face : cell.portalable ) face = false;
		cell.drawDecorators = 37;
		cell.material[2] = 9;
	}
	c.InitializeEmpty();
	CHECK( c.m_ivChamberSize == IntVector3D( 8, 6, 4 ) );
	for ( int x = 0; x < c.ChamberSize; ++x )
	for ( int y = 0; y < c.ChamberSize; ++y )
	for ( int z = 0; z < c.ChamberSize; ++z )
	{
		const auto &cell = c.voxels[x][y][z];
		const bool border = x == 25 || y == 25 || z == 25;
		CHECK( cell.m_bSolid == border && cell.m_gooState == ( border ? GOO_TOP : GOO_NONE ) );
		for ( auto *surface : cell.surfaces ) CHECK( surface == ( border ? sentinel : nullptr ) );
		CHECK( cell.drawDecorators == 37 && cell.material[2] == 9 && !cell.portalable[2] );
	}

	for ( int pass = 0; pass < 2; ++pass )
	{
		phase = subItems = 0;
		viewport.m_voxelDataDirty = false;
		g_ItemManager.m_bItemsNeedUpdating = g_ItemManager.m_bConnectionsNeedUpdating = false;
		g_ItemManager.m_bDisableItemsNeedUpdating = pass == 0;
		c.m_chamberDirty = c.m_previewDirty = c.m_hasPreviewed = true;
		c.SetChamberSize( IntVector3D( 10, 9, 7 ) );
		c.voxels[7][5][3].m_bSolid = c.voxels[8][5][3].m_bSolid = true;
		if ( pass == 0 ) c.InitializeDefaultChamber();
		else c.NewChamber();
		CHECK( phase == 5 && subItems == 3 && !c.m_chamberDirty && !c.m_previewDirty && !c.m_hasPreviewed );
		CHECK( g_ItemManager.m_bItemsNeedUpdating == ( pass == 1 ) );
		CHECK( !c.voxels[7][5][3].m_bSolid && c.voxels[8][5][3].m_bSolid == ( pass == 0 ) );
		if ( pass == 1 )
		{
			CHECK( c.GetLastCompileTimeMS() == 15000 && c.m_ivChamberSize == IntVector3D( 8, 6, 4 ) );
			CHECK( g_ItemManager.m_bConnectionsNeedUpdating && c.m_bAntLineNeedsUpdate );
		}
		int blocked[3] = {};
		for ( int x = 0; x < c.ChamberSize; ++x )
		for ( int y = 0; y < c.ChamberSize; ++y )
		for ( int z = 0; z < c.ChamberSize; ++z )
		for ( int axis = 0; axis < 3; ++axis )
		{
			const bool blockedFace = !c.voxels[x][y][z].portalable[axis];
			if ( x == 25 || y == 25 || z == 25 ) { CHECK( blockedFace ); continue; }
			if ( !blockedFace ) continue;
			++blocked[axis];
			CHECK( ( x <= 2 && y <= 2 && z <= 2 ) || ( x >= 5 && x <= 8 && y >= 5 && y <= 6 && z <= 1 ) ||
				( axis == 2 && x < 8 && y < 6 && z == 4 ) );
		}
		CHECK( blocked[0] == 43 && blocked[1] == 43 && blocked[2] == 91 );
	}
}

static void Layouts( CVoxelTestChamber &c )
{
	c.SetChamberSize( IntVector3D( 4, 3, 7 ) );
	c.InitializeAxes();
	CHECK( c.voxelMap() == "\n **\n*  \n*  \n*  \n" );
	CHECK( c.voxels[0][2][6].m_bSolid && !c.voxels[0][2][5].m_bSolid && !c.voxels[0][0][3].m_bSolid );
	c.InitializeBox();
	CHECK( c.voxelMap() == "\n***\n***\n***\n***\n" );
	CHECK( c.voxels[0][0][2].m_bSolid && !c.voxels[1][0][2].m_bSolid && c.voxels[21][3][6].m_bSolid );
	c.SetChamberSize( IntVector3D( 25, 25, 25 ) );
	c.InitializeBox();
	CHECK( c.voxels[2][7][4].m_bSolid && !c.voxels[3][7][4].m_bSolid && !c.voxels[1][7][5].m_bSolid );
	CHECK( c.voxels[9][11][5].m_bSolid && !c.voxels[10][11][5].m_bSolid && !c.voxels[9][12][5].m_bSolid );
	c.InitializeRandom();
	int solid = 0;
	for ( int x = 0; x < 25; ++x )
	for ( int y = 0; y < 25; ++y )
	for ( int z = 0; z < 25; ++z )
		if ( c.voxels[x][y][z].m_bSolid ) ++solid;
	CHECK( solid > 1000 && solid < 2100 );
}

static void Cache( CVoxelTestChamber &c )
{
	c.InitializeEmpty();
	c.SetChamberSize( IntVector3D( 5, 4, 3 ) );
	c.voxels[2][1][1].m_bSolid = true;
	c.voxels[5][0][0].drawDecorators = 123;
	for ( int pass = 0; pass < 2; ++pass )
	{
		shadingCalls = 0;
		c.UpdateVoxelCachedData();
		int expectedCalls = 0;
		for ( int x = 0; x < 5; ++x )
		for ( int y = 0; y < 4; ++y )
		for ( int z = 0; z < 3; ++z )
		{
			const IntVector3D pos( x, y, z );
			const bool walls[] = { x == 0, y == 0, z == 0, x == 4, y == 3, z == 2 };
			const bool around[] = { x == 3 && y == 1 && z == 1, x == 2 && y == 2 && z == 1,
				x == 2 && y == 1 && z == 2, x == 1 && y == 1 && z == 1,
				x == 2 && y == 0 && z == 1, x == 2 && y == 1 && z == 0 };
			for ( int i = 0; i < 6; ++i )
			{
				const bool corner = ( i == 0 && x == 1 && y == 0 && z == 0 ) ||
					( i == 1 && x == 0 && y == 1 && z == 0 ) || ( i == 2 && x == 0 && y == 0 && z == 1 );
				const bool visible = !c.GetVoxel( pos ).m_bSolid && ( walls[i] || ( pass ? corner : around[i] ) );
				CHECK( c.HasSurface( pos, Orientation_t( i ) ) == visible );
				int a, b, d, e;
				c.GetCachedVertexShading( pos, Orientation_t( i ), a, b, d, e );
				if ( visible )
				{
					++expectedCalls;
					CHECK( a == x % 4 && b == y && d == z && e == i % 4 );
				}
				else CHECK( !( a | b | d | e ) );
			}
		}
		CHECK( shadingCalls == expectedCalls && c.voxels[5][0][0].drawDecorators == 123 );
		c.voxels[2][1][1].m_bSolid = false;
		c.voxels[0][0][0].m_bSolid = true;
	}

	c.m_bDoneGeneratingAntLineMap = c.m_bDoneNeighboringSurfaces = true;
	CHECK( c.IsAntLineMapReady() );
	c.m_surfaceX = c.m_surfaceY = c.m_surfaceZ = c.m_surfaceCount = c.m_antLineFrames = 7;
	c.m_antLineTime = 1.5;
	c.m_nMaxCost = 9;
	c.m_bAntLineNeedsUpdate = g_ItemManager.m_bConnectionsNeedUpdating = false;
	GetAntLineTextureManager()->GetIndicatorSignageType();
	c.AntLineNeedsUpdate();
	CHECK( !c.IsAntLineMapReady() && c.m_bAntLineNeedsUpdate && g_ItemManager.m_bConnectionsNeedUpdating );
	CHECK( !c.m_surfaceX && !c.m_surfaceY && !c.m_surfaceZ && !c.m_surfaceCount && !c.m_antLineFrames );
	CHECK( !c.m_antLineTime && c.m_nMaxCost == 9 );
	CHECK( GetAntLineTextureManager()->GetIndicatorSignageType() == INDICATOR_SIGNAGE_BOX );
	c.FrameUpdate();
	CHECK( stage == 2 && !c.IsAntLineMapReady() && c.m_antLineFrames == 1 );
	c.FrameUpdate();
	CHECK( stage == 4 && c.IsAntLineMapReady() && c.m_antLineFrames == 2 );
	c.FrameUpdate();
	CHECK( stage == 5 && c.IsAntLineMapReady() && c.m_antLineFrames == 3 );
}

int main()
{
	Collisions( g_TestChamber );
	Defaults( g_TestChamber );
	Layouts( g_TestChamber );
	Cache( g_TestChamber );
	printf( "Chamber initialization checks %d, failures %d\n", checks, failures );
	return failures != 0;
}

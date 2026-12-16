#include "../itemVMFExport.h"
#include "chamber_fixture.h"
#include "viewport_fixture.h"
#include <stdio.h>

static CQP2EditorMainWindow window;
static CQP2EditorViewport viewport;
static bool haveWindow = true, haveViewport = true;
static int modifications, checks, failures;
CQP2EditorMainWindow *GetMainWindow() { return haveWindow ? &window : nullptr; }
CQP2EditorViewport *GetViewport() { return haveViewport ? &viewport : nullptr; }
void CQP2EditorMainWindow::closeEvent( QEvent * ) { abort(); }
void CQP2EditorMainWindow::ChamberModified() { ++modifications; }
void CQP2EditorViewport::MarkVoxelDataDirty() { m_voxelDataDirty = true; }
Orientation_t GetOppositeSide( Orientation_t side ) { return Orientation_t( ( side + 3 ) % 6 ); }

static void Check( bool ok, int line )
{
	++checks;
	if ( !ok && ++failures <= 8 ) printf( "Chamber mismatch at line %d\n", line );
}
#define CHECK( value ) Check( ( value ), __LINE__ )

struct ChamberProbe
{
	static void State( CVoxelTestChamber &c )
	{
		c.MarkChamberDirty( true );
		c.MarkPreviewDirty( false );
		c.SetHasPreviewed( true );
		CHECK( c.GetChamberDirty() && !c.GetPreviewDirty() && c.GetHasPreviewed() );
		c.MarkChamberDirty( false );
		c.MarkAllDirty();
		CHECK( c.GetChamberDirty() && c.GetPreviewDirty() && c.GetHasPreviewed() && modifications == 1 );
		viewport.m_voxelDataDirty = false;
		haveWindow = false;
		c.ResetDirty();
		CHECK( !c.GetChamberDirty() && !c.GetPreviewDirty() && !c.GetHasPreviewed() && !viewport.m_voxelDataDirty );
		haveWindow = true;
		haveViewport = false;
		c.ResetDirty();
		CHECK( !viewport.m_voxelDataDirty );
		haveViewport = true;
		c.ResetDirty();
		CHECK( viewport.m_voxelDataDirty && modifications == 1 );
		c.SetLastCompileTime( 2.1239f );
		CHECK( c.GetLastCompileTimeMS() == 2123 );
		c.ResetExportID();
		CHECK( c.GetNextExportID() == 59054 && c.GetNextExportID() == 59055 );
		CHECK( !c.GetExportIDForVoxelSurface( 0, 0, 0, INVALID_ORIENTATION ) );
		for ( int i = 0; i < 6; ++i )
		{
			const int x = 1 + ( i == 0 ), y = 2 + ( i == 1 ), z = 3 + ( i == 2 );
			CHECK( c.GetExportIDForVoxelSurface( 1, 2, 3, Orientation_t( i ) ) ==
				4u + i % 3 + 3 * ( x * 729 + y * 27 + z ) );
		}
	}
};

static void Grid( CVoxelTestChamber &c )
{
	c.SetChamberSize( IntVector3D( -4, 0, 27 ) );
	CHECK( c.m_ivChamberSize == IntVector3D( 1, 1, 25 ) );
	c.SetChamberSize( IntVector3D( 25, 25, 25 ) );
	const IntVector3D edge( 24, 24, 24 ), outside( 24, 24, 25 ), origin( 0, 0, 0 );
	CHECK( c.IsBoxInBound( origin, edge ) && !c.IsBoxInBound( origin, outside ) );
	CHECK( c.IsBoxInBound( edge, origin ) && !c.IsPositionInBound( IntVector3D( -1, 0, 0 ) ) );
	viewport.m_voxelDataDirty = false;
	c.SetSolid( outside, true );
	CHECK( !viewport.m_voxelDataDirty && !c.GetVoxel( outside ).m_bSolid && c.IsSolid( outside ) );
	c.SetSolid( edge, true );
	CHECK( c.IsSolid( edge ) && viewport.m_voxelDataDirty );
	viewport.m_voxelDataDirty = false;
	c.SetSolid( edge, true );
	CHECK( viewport.m_voxelDataDirty );
	c.GetVoxel( edge ).m_gooState = GOO_TOP;
	c.GetVoxel( origin ).m_gooState = c.GetVoxel( outside ).m_gooState = GOO_FILLED;
	CHECK( c.IsGoo( edge ) && c.IsGoo( origin ) && !c.IsGoo( outside ) );
	c.ClearAllGoo();
	CHECK( !c.IsGoo( edge ) && !c.IsGoo( origin ) && c.GetVoxel( outside ).m_gooState == GOO_FILLED && c.IsSolid( edge ) );

	VoxelData_t &cell = c.GetVoxel( 24, 24, 24 );
	CHECK( &cell == &c.GetVoxel( edge ) );
	c.SetPortalable( edge, ORIENTATION_COUNT, true );
	for ( int i = 0; i < 6; ++i )
	{
		const auto side = Orientation_t( i );
		CHECK( c.IsPortalableSide( edge, side ) );
		cell.surfaces[i] = reinterpret_cast<VoxelSurface_t *>( &cell.vertexShading[i] );
		for ( int packed = 0; packed < 256; ++packed )
		{
			cell.drawDecorators = packed & 63;
			CHECK( c.HasSurface( edge, side ) == ( ( packed & ( 1 << i ) ) != 0 ) );
			cell.vertexShading[i] = static_cast<unsigned char>( packed );
			int a, b, d, e;
			c.GetCachedVertexShading( edge, side, a, b, d, e );
			CHECK( a == packed % 4 && b == packed / 4 % 4 && d == packed / 16 % 4 && e == packed / 64 );
		}
		CHECK( c.GetSurface( edge, side ) == cell.surfaces[i] );
	}
	CHECK( c.IsPortalableSide( outside, ORIENTATION_Z_POS ) && !c.IsPortalableSide( outside, ORIENTATION_Z_NEG ) );
	c.SetPortalable( outside, ORIENTATION_COUNT, false );
	CHECK( c.IsPortalableSide( edge, ORIENTATION_Z_NEG ) );
	unsigned index;
	bool dark;
	c.GetMaterial( outside, ORIENTATION_Z_POS, index, dark );
	CHECK( index == 0 && dark );
}

static void Selection( CVoxelTestChamber &c )
{
	const IntVector3D low( 0, 0, 0 ), high( 2, 1, 3 ), size( 3, 2, 4 );
	c.SetChamberSize( size );
	c.m_carat.SetStartCarat( { low, ORIENTATION_X_POS } );
	c.m_carat.SetCurrentCarat( { high, ORIENTATION_X_NEG } );
	CHECK( c.IsSelectingEverything() && c.IsAtCurrentCarat( high ) && !c.IsAtCurrentCarat( low ) );
	CHECK( c.IsInSelection( high ) && !c.IsInSelection( size ) && !c.IsSelectionAllSolid() );
	for ( int i = 0; i < 6; ++i )
	{
		const auto side = Orientation_t( i );
		CHECK( c.IsInSelectionBoundary( low, side ) == ( i < 3 ) );
		CHECK( c.IsInSelectionBoundary( high, side ) == ( i >= 3 ) );
		CHECK( !c.IsInSelectionBoundary( IntVector3D( 0, 2, 3 ), side ) );
	}
	for ( int x = 0; x < 3; ++x )
	for ( int y = 0; y < 2; ++y )
	for ( int z = 0; z < 4; ++z )
		c.SetSolid( IntVector3D( x, y, z ), true );
	CHECK( c.IsSelectionAllSolid() && c.SelectionSolidity() == 1 );
	c.SetSolid( low, false );
	CHECK( !c.IsSelectionAllSolid() && c.SelectionSolidity() == 23.0f / 24 );

	// One interior face counts twice in a volume and once on either side.
	const IntVector3D middle( 1, 1, 1 );
	c.SetPortalable( middle, ORIENTATION_X_POS, true );
	CHECK( c.IsPortalableSide( IntVector3D( 0, 1, 1 ), ORIENTATION_X_NEG ) );
	CHECK( c.SelectionPortalabilityFactor( true ) == 2.0f / 144 );
	CHECK( c.SelectionPortalabilityFactor( false ) == 1.0f / 24 );
	c.SetPortalable( middle, ORIENTATION_X_POS, false );
	for ( int i = 0; i < 6; ++i )
	{
		const auto side = Orientation_t( i );
		c.m_carat.SetStartCarat( { middle, i } );
		c.m_carat.SetCurrentCarat( { middle, i } );
		CHECK( !c.IsSelectingEverything() && c.SelectionPortalabilityFactor( false ) == 0 );
		c.SetPortalable( middle, side, true );
		CHECK( c.SelectionPortalabilityFactor( false ) == 1 && c.SelectionPortalabilityFactor( true ) == 1.0f / 6 );
		CHECK( c.PortalabilityFactor( low, high, true ) == ( i == 4 ? 1.0f : 2.0f ) / 144 );
		auto &slot = c.GetVoxel( 1 + ( i == 3 ), 1 + ( i == 4 ), 1 + ( i == 5 ) );
		slot.dark[i % 3] = i >= 3;
		slot.material[i % 3] = 255;
		unsigned index;
		bool dark;
		c.GetMaterial( middle, side, index, dark );
		CHECK( dark == ( i >= 3 ) && index == ( i % 3 == 2 ? 3u : ~0u ) );
		c.SetPortalable( middle, side, false );
	}
}

int main()
{
	ChamberProbe::State( g_TestChamber );
	Grid( g_TestChamber );
	Selection( g_TestChamber );
	printf( "Chamber checks %d, failures %d\n", checks, failures );
	return failures != 0;
}

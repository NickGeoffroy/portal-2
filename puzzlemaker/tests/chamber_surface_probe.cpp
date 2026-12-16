#include "../chambersurface.h"
#include "../antline_routing.h"
#include "chamber_fixture.h"
#include <stdio.h>
#include <stdlib.h>

double g_flCurTime, g_flDeltaTime = 60.0;
extern double g_antLineLastUpdateTime, g_antLineStartUpdateTime;
static int checks, failures;
static void Check( bool ok, int line )
{
	++checks;
	if ( !ok && ++failures <= 8 ) printf( "Chamber surface mismatch at line %d\n", line );
}
#define CHECK( value ) Check( ( value ), __LINE__ )

struct ChamberProbe
{
	static void Step( CVoxelTestChamber &c ) { c.UpdateAntLineSurfaceTopology(); }
};

// The standalone grid has no window, render pass or editor items.
CEditorItemFactory g_ItemManager;
CQP2EditorViewport *GetViewport() { abort(); return nullptr; }
void CQP2EditorViewport::MarkVoxelDataDirty() { abort(); }
void CQP2EditorViewport::VertexShading( const IntVector3D &, Orientation_t, int &, int &, int &, int & ) { abort(); }
CAntLineTextureManager *GetAntLineTextureManager() { abort(); return nullptr; }
void CVoxelTestChamber::UpdateCachedExportLimit() { abort(); }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const IntVector3D &CEditorItemBase::GetUp() const { return m_ivUp; }
const QVector<CEditorItemConnection *> &CEditorItemBase::GetInputs() const { return m_Inputs; }
const QVector<CEditorItemConnection *> &CEditorItemBase::GetOutputs() const { return m_Outputs; }
bool CEditorItemBase::CanTakeInputs( bool ) { abort(); return false; }
bool CEditorItemBase::CanGiveOutputs( bool ) { abort(); return false; }
CEditorItemConnection *CEditorItemFactory::ConnectionExists( CEditorItemBase *, CEditorItemBase * ) { abort(); return nullptr; }

static void Rebuild( CVoxelTestChamber &c )
{
	c.m_bDoneGeneratingAntLineMap = c.m_bDoneNeighboringSurfaces = false;
	c.m_surfaceX = c.m_surfaceY = c.m_surfaceZ = c.m_surfaceCount = c.m_antLineFrames = 0;
	// Expire the current frame before each pass. A new frame must reset the budget.
	for ( int pass = 0; pass < 2; ++pass )
	{
		g_antLineLastUpdateTime = g_flCurTime;
		g_antLineStartUpdateTime = Plat_FloatTime() - 100;
		ChamberProbe::Step( c );
		CHECK( c.m_bDoneGeneratingAntLineMap == ( pass == 1 ) && !c.m_bDoneNeighboringSurfaces );
		CHECK( !c.m_surfaceX && !c.m_surfaceY && !c.m_surfaceZ );
		++g_flCurTime;
		ChamberProbe::Step( c );
		CHECK( c.m_bDoneGeneratingAntLineMap && c.m_bDoneNeighboringSurfaces == ( pass == 1 ) );
	}
	CHECK( c.m_antLineFrames == 4 && !c.m_surfaceX && !c.m_surfaceY && !c.m_surfaceZ );
}

static void CheckGraph( CVoxelTestChamber &c, bool requireAllEdges )
{
	int count = 0, flat = 0, inside = 0, outside = 0, gaps = 0;
	const IntVector3D size = c.m_ivChamberSize;
	for ( int x = 0; x < size.x(); ++x )
	for ( int y = 0; y < size.y(); ++y )
	for ( int z = 0; z < size.z(); ++z )
	for ( int i = 0; i < 6; ++i )
	{
		const IntVector3D pos( x, y, z );
		const auto side = Orientation_t( i );
		auto *surface = c.GetSurface( pos, side );
		CHECK( !!surface == ( !c.IsSolid( pos ) && c.IsSolid( pos - AntLineRouting::Normal( side ) ) ) );
		if ( !surface ) continue;
		++count;
		CHECK( surface->m_side == side && surface->voxel == &c.GetVoxel( pos ) );
		for ( auto *neighbor : surface->neighbors ) CHECK( neighbor != nullptr );
		CHECK( surface->nodes.Count() == ( c.IsGoo( pos ) ? 0 : 8 ) );
		if ( c.IsGoo( pos ) ) continue;
		for ( int u = 0; u < 8; ++u )
		for ( int v = 0; v < 8; ++v )
		{
			auto &node = surface->nodes[u][v];
			CHECK( node.m_pParentSurface == surface && c.GetAntLineNode( pos, side, node.m_vPos ) == &node );
			CHECK( c.IsValidAntLineNode( &node ) && !node.m_bAntLineX && !node.m_bAntLineY );
			CHECK( !node.m_bProcessed && !node.m_pFrom && node.m_nCost == INT_MAX && node.m_fromDir == INVALID_ORIENTATION );
			const int coord[] = { x, y, z };
			const int tangents[][2] = { { 1, 2 }, { 0, 2 }, { 0, 1 } };
			CHECK( node.m_vPos.v[i%3] == coord[i%3] + ( i >= 3 ) );
			CHECK( node.m_vPos.v[tangents[i%3][0]] == coord[tangents[i%3][0]] + ( 2*u + 1 ) / 16.0f );
			CHECK( node.m_vPos.v[tangents[i%3][1]] == coord[tangents[i%3][1]] + ( 2*v + 1 ) / 16.0f );
			const bool edge[] = { u == 7, v == 7, u == 0, v == 0 };
			for ( int j = 0; j < 4; ++j )
			{
				auto *other = edge[j] ? surface->neighbors[j] : surface;
				auto *link = node.m_neighborNodes[j];
				CHECK( !!link == other->HasAntLineNodes() );
				if ( !link ) { ++gaps; continue; }
				CHECK( link->m_pParentSurface == other );
				bool back = false;
				for ( auto *candidate : link->m_neighborNodes ) back |= candidate == &node;
				CHECK( back );
				const QVector3D delta = link->m_vPos - node.m_vPos;
				CHECK( delta.lengthSquared() == ( side == other->m_side ? 1.0f/64 : 1.0f/128 ) );
				if ( !edge[j] ) continue;
				if ( other->m_side == side ) ++flat;
				else if ( other->voxel == surface->voxel ) ++inside;
				else ++outside;
			}
		}
	}
	CHECK( count == c.m_surfaceCount );
	if ( requireAllEdges ) CHECK( flat && inside && outside && gaps );
}

static void Route( CVoxelTestChamber &c )
{
	auto &start = c.voxels[0][0][0].surfaces[ORIENTATION_Z_POS]->nodes[7][0];
	auto &straight = c.voxels[1][0][0].surfaces[ORIENTATION_Z_POS]->nodes[1][0];
	auto &turn = c.voxels[0][0][0].surfaces[ORIENTATION_Y_POS]->nodes[7][0];
	QVector<QVector<AntLineNode_t *>> buckets;
	buckets.AddToTail();
	buckets[0].AddToTail( &start );
	start.m_fromDir = ORIENTATION_X_POS;
	start.m_nCost = 0;
	int current = 0, iterations = 0;
	bool done = false;
	while ( !done && !turn.m_bProcessed && iterations < 1000 )
		AntLineRouting::FloodMap( buckets, current, iterations, done );
	CHECK( straight.m_bProcessed && straight.m_nCost == 2 && straight.m_pFrom && straight.m_pFrom->m_pFrom == &start );
	CHECK( turn.m_bProcessed && turn.m_nCost == 10 && turn.m_pFrom == &start );
	c.ResetAntLineTempData();
	CHECK( !turn.m_bProcessed && !straight.m_bProcessed && start.m_nCost == INT_MAX );
}

static void Obstacles( CVoxelTestChamber &c )
{
	const IntVector3D pos( 2, 1, 1 );
	CEditorItemFactory::OccupiedVoxel patch;
	patch.m_bOccupiesEntireVoxel = false;
	patch.m_fCollisionFlags = 4;
	c.AddCollisionEntry( pos, { nullptr, &patch } );
	auto *surface = c.GetSurface( pos, ORIENTATION_X_POS );
	patch.m_occupiedSurfaces.AddToTail( { IntVector3D( 1, 0, 0 ), IntVector3D( 0, 2, 1 ) } );
	Rebuild( c );
	CHECK( surface == c.GetSurface( pos, ORIENTATION_X_POS ) );
	for ( int u = 0; u < 8; ++u )
	for ( int v = 0; v < 8; ++v )
	{
		const bool blocked = u / 2 == 2 && v / 2 == 1;
		auto &node = surface->nodes[u][v];
		CHECK( node.m_bAntLineX == blocked && node.m_bAntLineY == blocked && c.IsValidAntLineNode( &node ) != blocked );
	}

	auto &target = surface->nodes[4][3];
	auto *neighbor = target.m_neighborNodes[1];
	target.m_bProcessed = true;
	target.m_nCost = 9;
	target.m_pFrom = neighbor;
	target.m_fromDir = ORIENTATION_Z_NEG;
	c.ResetAntLineTempData();
	CHECK( !target.m_bProcessed && target.m_nCost == INT_MAX && !target.m_pFrom && target.m_fromDir == INVALID_ORIENTATION );
	CHECK( target.m_bAntLineX && target.m_bAntLineY && neighbor && target.m_neighborNodes[1] == neighbor );
	patch.m_bOccupiesEntireVoxel = true;
	CHECK( !c.IsValidAntLineNode( &surface->nodes[0][0] ) );
	patch.m_fCollisionFlags = 2;
	CHECK( c.IsValidAntLineNode( &target ) );
	c.ClearAllCollisioEntries();

	const IntVector3D opposite( 0, 1, 1 );
	patch.m_bOccupiesEntireVoxel = false;
	patch.m_fCollisionFlags = 4;
	patch.m_occupiedSurfaces.AddToTail( { IntVector3D( -1, 0, 0 ), IntVector3D( 3, 0, 3 ) } );
	c.AddCollisionEntry( opposite, { nullptr, &patch } );
	auto *back = c.GetSurface( opposite, ORIENTATION_X_NEG );
	CHECK( !c.IsValidAntLineNode( &back->nodes[1][7] ) && c.IsValidAntLineNode( &back->nodes[2][7] ) );
	c.ClearAllCollisioEntries();
}

static void LocalGeometry( CVoxelTestChamber &c )
{
	// Exercise every solid/empty arrangement around a shared corner.
	c.SetChamberSize( IntVector3D( 2, 2, 2 ) );
	for ( int mask = 0; mask < 256; ++mask )
	{
		for ( int i = 0; i < 8; ++i )
			c.voxels[i/4][( i/2 )%2][i%2].m_bSolid = ( mask & ( 1 << i ) ) != 0;
		Rebuild( c );
		CheckGraph( c, false );
	}
}

int main()
{
	CHECK( g_antLineLastUpdateTime == -1.0 && g_antLineStartUpdateTime == 0.0 );
	auto &c = g_TestChamber;
	LocalGeometry( c );
	c.SetChamberSize( IntVector3D( 4, 3, 3 ) );
	for ( int i = 0; i < 8; ++i ) c.voxels[i/4][( i/2 )%2][i%2].m_bSolid = false;
	c.voxels[1][1][1].m_bSolid = true;
	c.voxels[3][2][0].m_gooState = GOO_TOP;
	Rebuild( c );
	CHECK( !c.IsValidAntLineNode( nullptr ) );
	CheckGraph( c, true );
	Route( c );
	Obstacles( c );
	c.voxels[1][1][1].m_bSolid = false;
	c.voxels[2][1][1].m_bSolid = true;
	c.voxels[3][2][0].m_gooState = GOO_NONE;
	c.voxels[0][2][0].m_gooState = GOO_FILLED;
	Rebuild( c );
	CheckGraph( c, true );
	for ( auto &plane : c.voxels )
	for ( auto &row : plane )
	for ( auto &cell : row ) cell.m_bSolid = true;
	Rebuild( c );
	CHECK( !c.m_surfaceCount );
	for ( auto &plane : c.voxels )
	for ( auto &row : plane )
	for ( auto &cell : row )
	for ( auto *surface : cell.surfaces ) CHECK( !surface );
	printf( "Chamber surface checks %d, failures %d\n", checks, failures );
	return failures != 0;
}

#include "../itemrailplatform.h"
#include "action_stubs.h"
#include <stdio.h>

CItemRailPlatformExtent *TestRailHandle( int );
void SetBlockedHeight( int );
void SetBlockedX( int );
void SetTestGoo( bool );
void SetTestCollision( int );
void CompareExport( CEditorItemBase & );
bool CEditorItemBase::IsMarkedAsDeleted() const { return selection[0] != 0; }

#include "carat_helpers.h"

static void Print( const IntVector3D &v ) { printf( " %d %d %d", v.x(), v.y(), v.z() ); }
static void Print( const QVector3D &v ) { printf( " %g %g %g", v.v[0], v.v[1], v.v[2] ); }
void CEditorItemBase::SetTransformedConnectionPoints(
	const QVector<CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t> &points, int index )
{
	printf( "points %d %d\n", points.Count(), index );
	for ( int i = 0; i < points.Count(); ++i )
	{
		auto &p = points[i];
		printf( "point %d %d", p.m_nGroupID, p.m_pConnectedItem != nullptr );
		Print( p.m_start.m_vPos );
		Print( p.m_start.m_ivDir );
		Print( p.m_start.m_vSignageOffset );
		Print( p.m_start.m_ivVoxelPos );
		printf( " %d", p.m_start.m_planeSide );
		Print( p.m_offset.m_vPos );
		Print( p.m_offset.m_ivDir );
		Print( p.m_offset.m_ivVoxelPos );
		printf( " %d\n", p.m_offset.m_planeSide );
	}
}

class RailProbe : public CItemRailPlatform
{
public:
	using CItemRailPlatform::RecomputeCollisionVoxels;
	using CItemRailPlatform::RecomputeConnectionPoints;
	using CItemRailPlatform::ShouldHighlight;
	using CItemRailPlatform::SetConfig;
};

static void PrintHandles()
{
	for ( int i = 0; i < 4; ++i ) Print( TestRailHandle( i )->GetVoxelPos() );
	puts( "" );
}

void TestRail( CEditorItemFactory::ItemData &data, QString *values )
{
	RailProbe p;
	p.m_ID = 901;
	p.m_pItemData = &data;
	const IntVector3D base( 3, 3, 3 );
	p.m_ivVoxelPos = base;
	p.m_vecLocalPos = {{ .125f, -.25f, .375f }};
	p.m_selectState = SELECT_STATE_SOLE_SELECTION;
	data.m_instances.RemoveAll();
	data.m_strTargetName = QString( "track" );
	for ( int i = 0; i < 7; ++i )
	{
		auto &instance = data.m_instances[data.m_instances.AddToTail()];
		instance.m_strName.Format( "rail%d.vmf", i );
		instance.m_exportLimit = ExportLimitData_t{ i + 1, i, 2, 1 };
	}
	SetTestCollision( 0 );
	SetBlockedHeight( 2 );
	printf( "rail formed %d %d\n", p.IsFullyFormed(), p.ShouldHighlight() );
	p.RecomputeConnectionPoints();
	p.CreateSubItems();
	printf( "rail formed %d %d\n", p.IsFullyFormed(), p.ShouldHighlight() );
	PrintHandles();
	auto &first = *TestRailHandle( 0 );
	first.m_pItemData = &data;
	first.OnMoveStart();
	SetBlockedX( 5 );
	first.SetValidPos( { 7, 3, 3 }, {} );
	PrintHandles();
	first.SetValidPos( { 2, 3, 3 }, {} );
	PrintHandles();
	first.SetValidPos( { 4, 4, 3 }, {} );
	PrintHandles();
	first.OnMoved( {}, {}, {}, {}, {}, {} );
	first.OnMoveEnd();
	first.Validate();
	first.OnWorldChanged();
	p.RecomputeConnectionPoints();
	SetBlockedX( -100 );
	SetBlockedHeight( -100 );
	p.RecomputeConnectionPoints();
	first.SetValidPos( { 7, 3, 3 }, {} );
	PrintHandles();
	SetBlockedHeight( 2 );
	for ( int dir = 0; dir < 4; ++dir )
	for ( int length = 0; length < 4; ++length )
	{
		printf( "track %d %d\n", dir, length );
		for ( int i = 0; i < 4; ++i )
		{
			auto &h = *TestRailHandle( i );
			auto delta = h.GetForward();
			delta *= i == dir ? length : ( i == (dir + 2) % 4 && length >= 2 ? 2 : 0 );
			h.SetValidPos( base + delta, {} );
			h.m_selectState = SELECT_STATE_UNSELECTED;
		}
		PrintHandles();
		Print( p.GetExtendedAxis() );
		puts( "" );
		values[ITEM_PROPERTY_RAIL_OSCILLATE] = QString( length % 2 ? "0" : "1" );
		values[ITEM_PROPERTY_RAIL_START_ACTIVE] = QString( dir % 2 ? "0" : "1" );
		SetTestGoo( dir == 1 );
		p.Validate();
		CompareExport( p );
		p.RecomputeCollisionVoxels();
		p.RecomputeConnectionPoints();
		GetViewport()->m_iEnabledGeometryTypes = 32;
		p.RenderOpaque();
		for ( int i = 0; i < 4; ++i ) TestRailHandle( i )->RenderOpaque();
		GetViewport()->m_iEnabledGeometryTypes = 16;
		p.RenderOpaque();
		first.m_selectState = SELECT_STATE_SOLE_SELECTION;
		g_nOpState = VWPT_PRESS_PIECE;
		first.RenderPickingHelpers();
	}
	SetTestGoo( false );
	// Export a non-centered lift in an enclosed track.
	for ( int i = 0; i < 4; ++i ) TestRailHandle( i )->SetValidPos( base, {} );
	first.SetValidPos( { 5, 3, 3 }, {} );
	TestRailHandle( 2 )->SetValidPos( { 2, 3, 3 }, {} );
	SetTestCollision( 2 );
	CompareExport( p );
	SetTestCollision( 0 );
	// Reorient the same track onto a wall and then the ceiling.
	const IntVector3D normals[] = { {0,1,0}, {0,0,-1}, {0,0,1} };
	for ( const auto &normal : normals )
	{
		p.m_ivUp = normal;
		auto forward = p.m_ivForward;
		for ( int i = 0; i < 4; ++i )
		{
			TestRailHandle( i )->m_ivUp = normal;
			TestRailHandle( i )->m_ivForward = forward;
			forward = IntVector3D::crossProduct( normal, forward );
		}
		p.RecomputeConnectionPoints();
		p.RecomputeCollisionVoxels();
		p.RenderPickingHelpers();
		first.RenderPickingHelpers();
		CompareExport( p );
	}
	g_ItemManager.SetSelectedItem( &first );
	data.m_bCanAnchorOnBarriers = true;
	p.m_ivUp.Init( 1, 0, 0 );
	p.m_ivForward.Init( 0, 0, -1 );
	p.RenderPickingHelpers();
	for ( int mask = 0; mask <= 3; ++mask )
	{
		float distance = -1;
		bool hit = p.ItemSurfaceBetweenVoxels( {}, base, distance, mask );
		printf( "surface %d %g\n", hit, distance );
	}
	p.m_ivUp.Init( 0, 0, 1 );
	p.m_ivForward.Init( 1, 0, 0 );
	p.m_selectState = SELECT_STATE_UNSELECTED;
	for ( int flag = 0; flag < 2; ++flag )
	{
		first.selection[0] = flag;
		printf( "selection %d %d %d\n", p.IsFullyFormed(), p.AnyPartOfPlatformSelected(), p.ShouldHighlight() );
		CompareExport( p );
	}
	first.selection[0] = 0;
	p.OnMoveStart();
	p.SetVoxelPos( {4,4,3} );
	p.OnMoved( base, {}, {}, p.GetVoxelPos(), {}, {} );
	p.OnMoveEnd();
	PrintHandles();
	p.SetVoxelPos( base );
	p.OnMoved( {4,4,3}, {}, {}, base, {}, {} );
	PrintHandles();
	const int configs[] = { 1, 9, 18, 27, 0 };
	for ( int config : configs )
	{
		p.SetConfig( config );
		PrintHandles();
	}
	CItemRailPlatformExtent *original[4];
	for ( int i = 0; i < 4; ++i ) original[i] = TestRailHandle( i );
	RailProbe copy;
	copy.m_ID = 906;
	copy.m_ivVoxelPos = base;
	copy.CreateSubItems();
	copy.CopyItemData( &p );
	PrintHandles();
	copy.OnPropertyChanged( ITEM_PROPERTY_RAIL_OSCILLATE, QString( "1" ), QString( "0" ) );
	PrintHandles();
	p.OnDeleted();
	g_ItemManager.SetSelectedItem( nullptr );
	for ( auto *handle : original ) delete handle;
	for ( int i = 0; i < 4; ++i ) delete TestRailHandle( i );
	SetBlockedHeight( -100 );
}

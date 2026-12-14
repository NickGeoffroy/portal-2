#include "../itempistonplatform.h"
#include "action_stubs.h"
#include "tier1/KeyValues.h"
#include <stdio.h>
#include <stdlib.h>

CItemPistonPlatformExtent *TestPistonHandle( int );
void SetBlockedHeight( int );
void SetTestGoo( bool );
void SetTestCollision( int );
extern int g_glLineWidth;
void glDepthFunc( int mode ) { printf( "depth func %x\n", mode ); }
int GetRenderAlphaForItem( const CEditorItemBase *item ) { return 100 + ( item->GetID() % 100 ); }
void AngleVectors( const IntVector3D &angles, IntVector3D *, IntVector3D *, IntVector3D *up )
{
	*up = angles;
}
void CVoxelTestChamber::MoveCarat( const IntVector3D &a, Orientation_t n, const IntVector3D &b, Orientation_t m )
{
	printf( "carat %d %d %d %d %d %d %d %d\n", a.x(), a.y(), a.z(), n, b.x(), b.y(), b.z(), m );
}
void CEditorItemFactory::OccupiedVoxel::MarkEntireSurface( const IntVector3D &normal )
{
	printf( "mark surface %d %d %d\n", normal.x(), normal.y(), normal.z() );
	m_bOccupiesEntireVoxel = false;
	m_occupiedSurfaces.AddToTail( { normal, {} } );
}

class PistonProbe : public CItemPistonPlatform
{
public:
	using CItemPistonPlatform::RecomputeCollisionVoxels;
	using CItemPistonPlatform::ShouldHighlight;
};

static void PrintPosition( const CEditorItemBase &item )
{
	const auto &p = item.GetVoxelPos();
	printf( "piston %u %d %d %d\n", item.GetID(), p.x(), p.y(), p.z() );
}

static void TestHandle( CItemPistonPlatformExtent &handle )
{
	for ( int i = -1; i < 2; ++i )
	{
		auto *data = new KeyValues( "extent" );
		auto *key = reinterpret_cast<CKeyValues *>( data );
		if ( i >= 0 ) data->SetInt( "EndHandle", i );
		CItemPistonPlatformExtent copy;
		copy.LoadExtraData( key );
		printf( "read end %d\n", copy.IsEnd() );
		handle.SaveExtraData( key );
		copy.LoadExtraData( key );
		printf( "saved end %d %d\n", data->GetInt( "EndHandle", -1 ), copy.IsEnd() );
		data->deleteThis();
	}
	handle.OnMoveStart();
	for ( int blocked = 2; blocked <= 10; ++blocked )
	for ( int height = 3; height <= 8; ++height )
	{
		SetBlockedHeight( blocked );
		handle.SetValidPos( IntVector3D( 1, 2, height ), {} );
		PrintPosition( handle );
	}
	SetBlockedHeight( -100 );
	handle.SetValidPos( IntVector3D( 2, 2, 5 ), {} );
	PrintPosition( handle );
	handle.OnMoved( {}, {}, {}, {}, {}, {} );
	handle.OnMoveEnd();
	handle.Validate();
	handle.OnWorldChanged();
}

void TestPiston( CEditorItemFactory::ItemData &data )
{
	PistonProbe p;
	p.m_ID = 801;
	p.m_pItemData = &data;
	p.m_ivVoxelPos.Init( 1, 2, 3 );
	p.m_vecLocalPos = {};
	p.m_selectState = SELECT_STATE_UNSELECTED;
	SetTestCollision( 0 );
	printf( "piston formed %d\n", p.IsFullyFormed() );
	p.CreateSubItems();
	auto &start = *TestPistonHandle( 0 ), &end = *TestPistonHandle( 1 );
	printf( "piston formed %d %d %d\n", p.IsFullyFormed(), start.IsFullyFormed(), end.IsFullyFormed() );
	PrintPosition( start );
	PrintPosition( end );
	TestHandle( start );
	TestHandle( end );
	auto *view = GetViewport();
	view->m_camera.cameraX = .5f;
	view->m_camera.cameraY = -.25f;
	view->m_camera.cameraVertical = .75f;
	g_nOpState = VWPT_PRESS_PIECE;
	for ( int s = 0; s <= 4; ++s )
	for ( int e = 0; e <= 3; ++e )
	{
		printf( "range %d %d\n", s, e );
		start.SetValidPos( IntVector3D( 1, 2, 3+s ), {} );
		end.SetValidPos( IntVector3D( 1, 2, 3+e ), {} );
		p.OnPreExport();
		p.RecomputeCollisionVoxels();
		view->m_iEnabledGeometryTypes = 8;
		g_glLineWidth = 1;
		p.RenderOpaque();
		start.m_selectState = end.m_selectState = SELECT_STATE_SOLE_SELECTION;
		p.RenderTranslucent();
		start.RenderTranslucent();
		end.RenderTranslucent();
		view->m_iEnabledGeometryTypes = 12;
		p.RenderGhost();
		view->m_iEnabledGeometryTypes = 16;
		p.RenderOpaque();
		if ( ( s == 0 && e == 2 ) || ( s == 3 && e == 1 ) )
		{
			puts( "pick base" );
			data.m_bCanAnchorOnBarriers = true;
			start.m_pItemData = &data;
			g_ItemManager.SetSelectedItem( &start );
			p.RenderPickingHelpers();
			puts( "pick start" );
			start.RenderPickingHelpers();
			puts( "pick end" );
			end.RenderPickingHelpers();
		}
	}
	const IntVector3D normals[] = { {0,0,1}, {0,0,-1}, {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0} };
	for ( const auto &normal : normals )
	{
		puts( "oriented piston" );
		p.m_ivUp = start.m_ivUp = end.m_ivUp = normal;
		p.m_ivForward = start.m_ivForward = end.m_ivForward = normal.x() ? IntVector3D( 0, 1, 0 ) : IntVector3D( 1, 0, 0 );
		p.m_vecLocalPos = {{ .125f, -.125f, .25f }};
		start.m_vecLocalPos = end.m_vecLocalPos = {{ .25f, -.25f, -.125f }};
		start.SetValidPos( p.GetVoxelPos() + normal, {} );
		end.SetValidPos( p.GetVoxelPos() + normal + normal, {} );
		start.m_selectState = end.m_selectState = SELECT_STATE_UNSELECTED;
		p.OnPreExport();
		for ( int i = 0; i < 4; ++i )
		{
			view->m_iEnabledGeometryTypes = i == 0 ? 8 : i == 1 ? 12 : i == 2 ? 16 : 32;
			p.m_selectState = i < 2 ? SELECT_STATE_UNSELECTED : SELECT_STATE_SOLE_SELECTION;
			printf( "highlight %d\n", p.ShouldHighlight() );
			p.RenderOpaque();
			p.RenderTranslucent();
			p.RenderGhost();
			start.RenderOpaque();
			end.RenderGhost();
		}
		g_nOpState = VWPT_PRESS_PIECE_LOCK;
		start.m_selectState = SELECT_STATE_SOLE_SELECTION;
		start.RenderPickingHelpers();
		p.RenderPickingHelpers();
		for ( int mask = 0; mask < 2; ++mask )
		{
			float offset = -10;
			auto below = start.GetVoxelPos() - IntVector3D( 0, 0, 1 );
			bool hit = p.ItemSurfaceBetweenVoxels( {}, below, offset, mask );
			printf( "platform surface %d %g\n", hit, offset );
		}
		auto original = p.GetVoxelPos();
		p.OnMoveStart();
		p.SetVoxelPos( original + IntVector3D( 1, 1, 1 ) );
		p.OnMoved( original, {}, normal, p.GetVoxelPos(), {}, normal );
		p.OnMoveEnd();
		if ( start.GetVoxelPos() != p.GetVoxelPos() + normal ||
			end.GetVoxelPos() != p.GetVoxelPos() + normal + normal ) abort();
		auto shifted = p.GetVoxelPos();
		p.SetVoxelPos( original );
		p.OnMoved( shifted, {}, normal, original, {}, normal );
		if ( start.GetVoxelPos() != original + normal || end.GetVoxelPos() != original + normal + normal ) abort();
		CActionFactory::Get()->m_bIgnoreNewActions = true;
		p.OnMoved( p.GetVoxelPos(), {}, normal, {}, {}, {} );
		end.OnWorldChanged();
		CActionFactory::Get()->m_bIgnoreNewActions = false;
		PrintPosition( start );
		PrintPosition( end );
	}
	for ( int flags = 0; flags < 8; ++flags )
	{
		SetTestCollision( flags );
		SetTestGoo( (flags & 1) != 0 );
		p.SetInvalidFlag( INVALID_POSITION, false );
		p.Validate();
	}
	SetTestCollision( 0 );
	SetTestGoo( false );
	p.m_ivUp = start.m_ivUp = end.m_ivUp = IntVector3D( 0, 0, 1 );
	start.SetValidPos( IntVector3D( 1, 2, 6 ), {} );
	end.SetValidPos( IntVector3D( 1, 2, 4 ), {} );
	PistonProbe copy;
	copy.m_ID = 804;
	copy.m_ivUp = p.m_ivUp;
	copy.m_ivForward = p.m_ivForward;
	copy.CreateSubItems();
	copy.CopyItemData( &p );
	if ( TestPistonHandle( 0 )->GetVoxelPos() != start.GetVoxelPos() ||
		TestPistonHandle( 1 )->GetVoxelPos() != end.GetVoxelPos() ) abort();
	PrintPosition( *TestPistonHandle( 0 ) );
	PrintPosition( *TestPistonHandle( 1 ) );
	delete TestPistonHandle( 0 );
	delete TestPistonHandle( 1 );
	p.OnDeleted();
	g_ItemManager.SetSelectedItem( nullptr );
	delete &start;
	delete &end;
}

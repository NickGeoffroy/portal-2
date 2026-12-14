#include "../itemlightbridge.h"
#include "../itemstairs.h"
#include <stdio.h>

void SetTestBridgeLength( int );
extern int g_glLineWidth;
static bool goo, validNormal;
void SetTestGoo( bool value ) { goo = value; }
bool CVoxelTestChamber::IsGoo( const IntVector3D & ) { return goo; }
int CEditorItemBase::GetInputCount() const { return m_Inputs.Count(); }
bool CEditorItemBase::IsValidNormal( const IntVector3D &normal )
{
	printf( "valid normal %d %d %d\n", normal.x(), normal.y(), normal.z() );
	return validNormal;
}
void glDepthMask( bool value ) { printf( "depth %d\n", value ); }
void glPushName( unsigned value ) { printf( "pick %u\n", value ); }
void glPopName() { puts( "pop" ); }
void qglColor( const QColor &color ) { printf( "color %x\n", color.rgba ); }
void glVertex3f( float x, float y, float z ) { printf( "vertex %g %g %g\n", x, y, z ); }
void CEditorItemFactory::OccupiedVoxel::MarkSlice( const IntVector3D &p, const IntVector3D &n )
{
	printf( "mark %d %d %d normal %d %d %d\n", p.x(), p.y(), p.z(), n.x(), n.y(), n.z() );
	m_bOccupiesEntireVoxel = false;
	m_occupiedSurfaces.AddToTail( { n, p } );
}
void CEditorItemFactory::OccupiedVoxel::MarkPartialSlice( const IntVector3D &p, const IntVector3D &n,
	const IntVector3D &up, int size )
{
	printf( "partial %d %d %d size %d\n", up.x(), up.y(), up.z(), size );
	MarkSlice( p, n );
}

void TestInputs( CEditorItemBase &item )
{
	CEditorItemConnection connection;
	connection.SetType( CONNECTION_STANDARD );
	for ( int i = 0; i <= 2; ++i )
	{
		if ( i ) item.m_Inputs.AddToTail( &connection );
		item.AddInput( &connection, false );
		item.AddInput( &connection, true );
		item.RemoveInput( &connection );
	}
	item.m_Inputs.RemoveAll();
}

class BridgeProbe : public CItemLightBridge
{
public:
	using CItemLightBridge::RecomputeCollisionVoxels;
	using CItemLightBridge::GetSurfaceOffset;
};

static void TestSurface( BridgeProbe &bridge )
{
	auto right = bridge.GetRight();
	auto origin = bridge.GetVoxelPos();
	printf( "offset %g\n", bridge.GetSurfaceOffset() );
	for ( int distance = -1; distance <= 4; ++distance )
	for ( int side = 0; side <= 1; ++side )
	for ( int height = -1; height <= 1; ++height )
	for ( int reverse = 0; reverse < 2; ++reverse )
	for ( int mask = 0; mask <= 16; mask += 16 )
	{
		auto delta = bridge.GetUp();
		delta *= distance;
		auto a = origin + delta;
		auto b = a + IntVector3D( 0, 0, height );
		if ( side ) a += right;
		float offset = -10;
		bool hit = bridge.ItemSurfaceBetweenVoxels( reverse ? b : a, reverse ? a : b, offset, mask );
		printf( "surface %d %g\n", hit, offset );
	}
}

void TestBridgeAndStairs( CEditorItemFactory::ItemData &data, QString *values )
{
	CItemStairs stairs;
	stairs.m_ID = 601;
	stairs.m_ivAng.Init( 0, 90, 0 );
	stairs.m_vecLocalPos = {{ 3, 4, .5f }};
	TestInputs( stairs );
	for ( int state = 0; state < 3; ++state )
	{
		values[ITEM_PROPERTY_START_DEPLOYED].Format( "%d", state );
		stairs.RenderOpaque();
		stairs.RecomputeCollisionVoxels();
	}

	BridgeProbe bridge;
	bridge.m_ID = 602;
	bridge.m_ivVoxelPos.Init( 2, 4, 3 );
	bridge.m_selectState = SELECT_STATE_UNSELECTED;
	TestInputs( bridge );
	SetTestBridgeLength( 3 );
	for ( int i = 0; i < 2; ++i )
	{
		g_ItemManager.m_bWorldChanged = false;
		if ( i ) bridge.OnUnDeleted();
		else bridge.OnDeleted();
		printf( "world changed %d\n", g_ItemManager.m_bWorldChanged );
		bridge.m_bCollisionVoxelsNeedTransform = false;
		if ( i ) bridge.OnWorldChanged();
		else bridge.OnUpdate();
		printf( "update %d\n", bridge.m_bCollisionVoxelsNeedTransform );
		goo = i != 0;
		bridge.Validate();
	}
	g_ItemManager.m_bWorldChanged = false;
	bridge.OnMoved( {}, {}, {}, {}, {}, {} );
	printf( "moved %d\n", g_ItemManager.m_bWorldChanged );

	const IntVector3D axes[] = { {1,0,0}, {0,1,0}, {-1,0,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
	auto *view = GetViewport();
	view->m_iEnabledGeometryTypes = 8;
	g_ItemManager.SetSelectedItem( nullptr );
	for ( const auto &up : axes )
	for ( const auto &forward : axes )
	{
		if ( IntVector3D::dotProduct( up, forward ) ) continue;
		bridge.m_ivUp = up;
		bridge.m_ivForward = forward;
		for ( int row = -3; row <= 3; ++row )
		{
			float d = row * .125f;
			bridge.SetLocalPos( {{ d * forward.x(), d * forward.y(), d * forward.z() }} );
			SetTestBridgeLength( row == 0 ? 0 : 3 );
			bridge.RecomputeCollisionVoxels();
			TestSurface( bridge );
		}
		SetTestBridgeLength( 1 );
		for ( int mode = 0; mode < 4; ++mode )
		{
			view->m_camera.cameraX = view->m_camera.cameraY = view->m_camera.cameraVertical = mode & 1 ? 1.f : -1.f;
			values[ITEM_PROPERTY_START_ENABLED] = QString( mode & 2 ? "1" : "0" );
			bridge.m_selectState = mode & 1 ? SELECT_STATE_HOVER : SELECT_STATE_UNSELECTED;
			g_glLineWidth = 1;
			bridge.RenderTranslucent();
		}
	}
	stairs.m_pItemData = &data;
	g_ItemManager.SetSelectedItem( &stairs );
	bridge.m_ivUp.Init( 1, 0, 0 );
	bridge.m_ivForward.Init( 0, 0, 1 );
	bridge.SetLocalPos( {{ 0, 0, -.125f }} );
	bridge.m_selectState = SELECT_STATE_UNSELECTED;
	view->m_iEnabledGeometryTypes = 32;
	for ( int state = 8; state <= 10; ++state )
	for ( int flags = 0; flags < 8; ++flags )
	{
		g_nOpState = ViewportOperationState_t( state );
		validNormal = ( flags & 1 ) != 0;
		data.m_bCanAnchorOnBarriers = ( flags & 2 ) != 0;
		values[ITEM_PROPERTY_START_ENABLED] = QString( flags & 4 ? "1" : "0" );
		bridge.RenderPickingHelpers();
	}
	g_ItemManager.SetSelectedItem( nullptr );
	SetTestBridgeLength( -1 );
}

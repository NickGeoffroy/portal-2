#include "../itemcube.h"
#include <stdio.h>

static bool intersects, solid;
static QVector<CEditorItemFactory::OccupiedVoxel> voxels;
void SetTestCollision( int flags )
{
	voxels.SetCount( 1 );
	intersects = ( flags & 1 ) != 0;
	solid = ( flags & 2 ) != 0;
	voxels[0].m_bIsEmbedded = ( flags & 4 ) != 0;
}
int g_glLineWidth;
void glBegin( int mode, int count ) { printf( "begin %x %d %d\n", mode, count, g_glLineWidth ); }
void glEnd() { puts( "end" ); }
void DrawLine( const QVector3D &a, const QVector3D &b, const QColor &c, const QColor &d, bool flag )
{
	printf( "line %g %g %g %g %g %g %x %x %d\n", a.v[0], a.v[1], a.v[2], b.v[0], b.v[1], b.v[2], c.rgba, d.rgba, flag );
}
void DrawDottedLine( const QVector3D &a, const QVector3D &b, const QColor &c, const QColor &d, int x, int y )
{
	printf( "dots %d %d\n", x, y );
	DrawLine( a, b, c, d, false );
}
void CQP2EditorViewport::DrawDisplayListModel( ModelHandle_t m, const QColor &color, const QVector3D &v,
	const IntVector3D &a, unsigned flags, unsigned id, int sequence, float cycle )
{
	printf( "draw %u %x %g %g %g %d %d %d %u %u %d %g\n", m.nRenderModel, color.rgba,
		v.v[0], v.v[1], v.v[2], a.x(), a.y(), a.z(), flags, id, sequence, cycle );
}
ModelHandle_t CEditorItemBase::GetModel( int i ) const { return ModelHandle_t{ unsigned( i + 10 ), 11, 12 }; }
AnimationSequence_t CEditorItemBase::GetAnimation() const { return AnimationSequence_t( m_animation.current.sequence ); }
IntVector3D CEditorItemBase::GetRight() const { return IntVector3D::crossProduct( m_ivForward, m_ivUp ); }
bool GetRoutingTestAxes( Orientation_t dir, IntVector3D &x, IntVector3D &y );
void GetXYonPlane( Orientation_t dir, IntVector3D &x, IntVector3D &y )
{
	if ( GetRoutingTestAxes( dir, x, y ) ) return;
	printf( "axes %d\n", dir );
	x.Init( 1, 0, 0 );
	y.Init( 0, -1, 0 );
}
void CEditorItemFactory::OccupiedVoxel::MarkEntirePosition( const IntVector3D &pos )
{
	printf( "slice %d %d %d\n", pos.x(), pos.y(), pos.z() );
	m_bOccupiesEntireVoxel = false;
	m_occupiedSurfaces.AddToTail( OccupiedSubSurface{ IntVector3D( 0, 0, 1 ), pos } );
}
bool CEditorItemFactory::DoesItemIntersectWithOtherItems( CEditorItemBase * ) const { return intersects; }
static int blockedHeight = -100;
void SetBlockedHeight( int height ) { blockedHeight = height; }
static int blockedX = -100;
void SetBlockedX( int x ) { blockedX = x; }
static int fieldHeight;
void SetFieldHeight( int height ) { fieldHeight = height; }
bool CVoxelTestChamber::IsSolid( const IntVector3D &pos )
{
	if ( fieldHeight && ( pos.x() < 0 || pos.y() < 0 || pos.z() < 0 ||
		pos.x() >= fieldHeight || pos.y() >= fieldHeight || pos.z() >= fieldHeight ) ) return true;
	return solid || pos.z() == blockedHeight || pos.x() == blockedX;
}
const QVector<CEditorItemFactory::OccupiedVoxel> *CEditorItemBase::GetTransformedCollisionVoxels() { return &voxels; }
void CEditorItemBase::TransformCollisionVoxelStandard( QVector<CEditorItemFactory::OccupiedVoxel> &v )
{
	v.SetCount( 2 );
	v[0].m_fCollisionFlags = 7;
	v[1].m_fCollisionFlags = 4;
}

void TestCube( CEditorItemFactory::ItemData &data, QString *values )
{
	CItemCube cube;
	cube.m_ID = 401;
	cube.m_pItemData = &data;
	data.m_handleType = HANDLE_4_DIRECTIONS;
	cube.m_ivVoxelPos.Init( 1, 2, 0 );
	cube.m_vecLocalPos = cube.GetVoxelPos().ToQVector3D();
	cube.m_ivAng.Init( 0, 90, 0 );
	cube.m_vFacingOffset = QVector3D{{ 0, 30, 0 }};
	cube.m_animation.current.sequence = 2;
	cube.m_animation.cycle = .375f;
	cube.m_selectState = SELECT_STATE_SOLE_SELECTION;
	g_TestChamber.m_ivChamberSize.Init( 8, 6, 4 );
	g_ItemManager.SetSelectedItem( &cube );
	cube.m_Properties.SetLessFunc( DefLessFunc( ItemPropertyType_t ) );
	const ItemPropertyType_t props[] = { ITEM_PROPERTY_AUTO_DROP_CUBE, ITEM_PROPERTY_AUTO_RESPAWN_CUBE, ITEM_PROPERTY_DROPPER_ENABLED };
	for ( auto p : props )
	{
		values[p] = QString( "0" );
		cube.m_Properties.Insert( p, values[p] );
	}
	values[ITEM_PROPERTY_CUBE_TYPE] = QString( "1" );
	cube.CreateSubItems();
	auto *dropper = static_cast<CItemCubeDropper *>( cube.GetPartner() );
	dropper->m_ivVoxelPos.Init( 1, 2, 3 );
	dropper->m_selectState = SELECT_STATE_UNSELECTED;
	CEditorItemConnection c;
	c.SetReceiver( dropper );
	c.SetType( CONNECTION_BOX_DROPPER );
	cube.AddOutput( &c );
	printf( "formed %d\n", cube.IsFullyFormed() );
	for ( int i = 0; i < ITEM_PROPERTY_COUNT; ++i )
		cube.OnPropertyChanged( ItemPropertyType_t( i ), QString(), QString( "3" ) );
	for ( int enabled = 0; enabled < 2; ++enabled )
	{
		values[ITEM_PROPERTY_DROPPER_ENABLED] = QString( enabled ? "1" : "0" );
		cube.LoadExtraData( nullptr );
		cube.RecomputeCollisionVoxels();
		for ( int type = 0; type < 5; ++type )
		{
			values[ITEM_PROPERTY_CUBE_TYPE].Format( "%d", type );
			printf( "handle %d\n", cube.GetHandleType() );
			ExportLimitData_t limits = {};
			QString output;
			cube.Export( limits, nullptr );
			cube.Export( limits, &output );
			printf( "cube %d %d %d %s\n", enabled, type, limits.m_nEntityCount, output.Get() );
			for ( int mode = 0; mode < 4; ++mode )
			{
				GetViewport()->m_iEnabledGeometryTypes = mode * 8 + ( mode > 1 ? 32 : 0 );
				cube.RenderOpaque();
				cube.RenderTranslucent();
			}
		}
		for ( int a = 0; a < 18; ++a )
		{
			cube.SetAnimation( AnimationSequence_t( a ) );
			cube.QueueAnimation( AnimationSequence_t( a ) );
		}
	}
	for ( int a = 0; a < 18; ++a )
	for ( int enabled = 0; enabled <= 1; ++enabled )
	{
		cube.m_animation.current.sequence = a;
		cube.m_animation.queue.AddToTail( ItemAnimation::Event{} );
		cube.OnPropertyChanged( ITEM_PROPERTY_DROPPER_ENABLED, QString(), QString( enabled ? "1" : "0" ) );
		printf( "queue size %d\n", cube.m_animation.queue.Count() );
	}
	cube.OnMoved( {}, {}, {}, {}, {}, {} );
	cube.OnWorldChanged();
	for ( int flags = 0; flags < 8; ++flags )
	{
		SetTestCollision( flags );
		cube.Validate();
	}
	CEditorItemBase obstacle;
	CEditorItemFactory::OccupiedVoxel voxel;
	voxel.m_ivPos.Init( 1, 2, 2 );
	voxel.m_fCollisionTypeFlags = 2;
	QVector<CollisionEntry_t> list;
	list.AddToTail( CollisionEntry_t{ &cube, &voxel } );
	list.AddToTail( CollisionEntry_t{ dropper, &voxel } );
	const int k = CVoxelTestChamber::GridOrigin;
	auto &slot = g_TestChamber.m_extraVoxelData[k+1][k+2][k+2].entries;
	slot = &list;
	GetViewport()->m_iEnabledGeometryTypes = 8;
	for ( int i = -1; i < 5; ++i )
	{
		if ( i == 0 ) list.AddToTail( CollisionEntry_t{ &obstacle, &voxel } );
		voxel.m_occupiedSurfaces.RemoveAll();
		voxel.MarkEntirePosition( IntVector3D( 1, 2, i ) );
		cube.OnUpdate();
		cube.RenderTranslucent();
	}
	slot = nullptr;
	cube.OnDeleted();
	cube.OnUnDeleted();
	delete dropper;
	g_ItemManager.SetSelectedItem( nullptr );
}

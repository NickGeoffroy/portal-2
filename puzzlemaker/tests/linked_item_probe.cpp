#include "../itembasedropper.h"
#include "../itemcubedropper.h"
#include "../itempaintdropper.h"
#include "../itempistonplatform.h"
#include "../itemrailplatform.h"
#include "../itembarrier.h"
#include "../itembarrierhazard.h"
#include "../itemcatapulttarget.h"
#include "action_stubs.h"
#include <stdio.h>
#include <stdlib.h>

// Compare calls into the undo manager without bringing up the editor UI.
ViewportOperationState_t g_nOpState;
static bool invalid[INVALID_STATE_COUNT], opposite;
void SetOpposite( bool value ) { opposite = value; }
static CEditorItemConnection copiedConnection;
static CItemCatapult *created;
static CEditorItemBase testCube;
static CItemPistonPlatformExtent *pistonHandles[2];
static CItemRailPlatformExtent *railHandles[4];
static CItemBarrierExtent *barrierHandles[3];
static CItemBarrierHazardExtent *fieldHandles[2];
CItemBarrierHazardExtent *TestFieldHandle( int index ) { return fieldHandles[index]; }
CItemBarrierExtent *TestBarrierHandle( int index ) { return barrierHandles[index]; }
CItemRailPlatformExtent *TestRailHandle( int index ) { return railHandles[index]; }
CItemPistonPlatformExtent *TestPistonHandle( int index ) { return pistonHandles[index]; }

CActionFactory *CActionFactory::Get() { static CActionFactory factory; return &factory; }
void CActionFactory::AddAction( IEditorAction *action )
{
	printf( "action %u\n", action->m_action[0] );
	::operator delete( action );
}
CAddObject::CAddObject( bool add, CEditorItemBase *item )
{
	m_action[0] = 1;
	printf( "object %d %u\n", add, item->GetID() );
}
CPlaceConnection::CPlaceConnection( CEditorItemConnection *c, bool add )
{
	m_action[0] = 2;
	printf( "place %d %d\n", c == &copiedConnection, add );
}
CAdjustCatapultHeight::CAdjustCatapultHeight( CItemCatapult *item, float previous, float height )
{
	m_action[0] = 3;
	printf( "height %u %g %g\n", item->GetID(), previous, height );
}
CSetItemProperty::CSetItemProperty( CEditorItemBase *item, ItemPropertyType_t property, QString value )
{
	m_action[0] = 4;
	printf( "property %u %d %s\n", item->GetID(), property, value.Get() );
}

CEditorItemBase *testOtherDoor;
CEditorItemBase *CEditorItemFactory::CreateItem( const QString &type, const IntVector3D &v, const IntVector3D &a )
{
	printf( "create %s %d %d %d %d %d %d\n", type.Get(), v.x(), v.y(), v.z(), a.x(), a.y(), a.z() );
	if ( testOtherDoor ) return testOtherDoor;
	if ( type == "ITEM_INDICATOR_PANEL" || type == "ITEM_INDICATOR_PANEL_TIMER" )
	{
		static CEditorItemBase panel;
		panel.m_ID = 1410;
		return &panel;
	}
	if ( type == "ITEM_BARRIER_HAZARD_EXTENT" )
	{
		static int next;
		auto *handle = new CItemBarrierHazardExtent;
		handle->m_ID = 1102 + next;
		handle->m_ivVoxelPos = v;
		handle->m_ivAng = a;
		handle->m_ivUp.Init( 1, 0, 0 );
		handle->m_ivForward.Init( 0, next ? 1 : -1, 0 );
		handle->m_vecLocalPos = {};
		handle->m_selectState = SELECT_STATE_UNSELECTED;
		fieldHandles[next] = handle;
		next ^= 1;
		return handle;
	}
	if ( type == "ITEM_BARRIER_EXTENT" )
	{
		static int next;
		auto *handle = new CItemBarrierExtent;
		handle->m_ID = 1002 + next;
		handle->m_ivVoxelPos = v;
		handle->m_ivAng = a;
		handle->m_vecLocalPos = {};
		handle->m_selectState = SELECT_STATE_UNSELECTED;
		handle->selection[0] = 0;
		barrierHandles[next] = handle;
		next = ( next + 1 ) % 3;
		return handle;
	}
	if ( type == "ITEM_RAIL_PLATFORM_EXTENT" )
	{
		static int next;
		auto *handle = new CItemRailPlatformExtent;
		handle->m_ID = 902 + next;
		handle->m_ivVoxelPos = v;
		handle->m_ivAng = a;
		handle->m_vecLocalPos = {};
		handle->m_selectState = SELECT_STATE_UNSELECTED;
		handle->selection[0] = 0;
		railHandles[next] = handle;
		next = ( next + 1 ) % 4;
		return handle;
	}
	if ( type == "ITEM_PISTON_PLATFORM_EXTENT" )
	{
		static int next;
		auto *handle = new CItemPistonPlatformExtent;
		handle->m_ID = 802 + next;
		handle->m_ivVoxelPos = v;
		handle->m_ivAng = a;
		handle->m_vecLocalPos = {};
		handle->m_selectState = SELECT_STATE_UNSELECTED;
		pistonHandles[next] = handle;
		next ^= 1;
		return handle;
	}
	if ( type == "ITEM_CUBE" )
	{
		testCube.m_ID = 202;
		return &testCube;
	}
	if ( type == "ITEM_DROPPER_CUBE" )
	{
		auto *dropper = new CItemCubeDropper;
		dropper->m_ID = 402;
		dropper->m_ivVoxelPos = v;
		dropper->m_selectState = SELECT_STATE_UNSELECTED;
		return dropper;
	}
	if ( type == "ITEM_DROPPER_PAINT" )
	{
		auto *dropper = new CItemPaintDropper;
		dropper->m_ID = 504;
		dropper->m_ivVoxelPos = v;
		dropper->m_ivAng = a;
		dropper->m_ivUp.Init( 0, 0, -1 );
		dropper->m_selectState = SELECT_STATE_UNSELECTED;
		return dropper;
	}
	if ( type == "ITEM_PAINT_SPLAT" )
	{
		auto *splat = new CItemPaintSplat;
		splat->m_ID = 502;
		splat->m_ivVoxelPos = v;
		splat->m_ivAng = a;
		splat->m_selectState = SELECT_STATE_UNSELECTED;
		return splat;
	}
	if ( type == "ITEM_PLACEMENT_HELPER" )
	{
		auto *helper = new CEditorItemBase;
		helper->m_ID = 503;
		return helper;
	}
	if ( type == "ITEM_CATAPULT_TARGET" )
	{
		auto *target = new CItemCatapultTarget;
		target->m_ID = 302;
		target->m_ivVoxelPos = v;
		target->m_ivUp.Init( 0, 0, 1 );
		return target;
	}
	created = new CItemCatapult;
	created->m_ID = 102;
	return created;
}
CEditorItemConnection *CEditorItemFactory::CreateConnection( CEditorItemBase *start, CEditorItemBase *end,
	ConnectionType_t type, bool a, bool b )
{
	printf( "connect %u %u %d %d %d\n", start->GetID(), end->GetID(), type, a, b );
	if ( type == CONNECTION_BOX_DROPPER || type == CONNECTION_PAINT_DROPPER || type == CONNECTION_BARRIER_ANCHOR_TO_EXTENT )
	{
		copiedConnection.SetType( type );
		copiedConnection.SetSender( start );
		copiedConnection.SetReceiver( end );
		if ( type != CONNECTION_BOX_DROPPER ) start->AddOutput( &copiedConnection );
		end->AddInput( &copiedConnection, b );
	}
	return &copiedConnection;
}
static CEditorItemBase *selectedItem;
void CEditorItemFactory::SetSelectedItem( CEditorItemBase *item )
{
	selectedItem = item;
	printf( "selected %u\n", item ? item->GetID() : 0 );
}
CEditorItemBase *CEditorItemFactory::GetSelectedItem() { return selectedItem; }
const IntVector3D &CEditorItemBase::GetUp() const { return m_ivUp; }
void CEditorItemBase::SetVoxelPos( const IntVector3D &v ) { m_ivVoxelPos = v; }
void CEditorItemBase::SetAngles( const IntVector3D &a ) { m_ivAng = a; }
bool CEditorItemBase::GetInvalidFlag( InvalidItemState_t state ) const { return invalid[state]; }
void CEditorItemBase::SetInvalidFlag( InvalidItemState_t state, bool value )
{
	printf( "invalid %d %d\n", state, value );
	invalid[state] = value;
}
void CEditorItemBase::DeleteAllConnectionsOfType( const ConnectionType_t &type ) { printf( "disconnect %d\n", type ); }
void CEditorItemBase::SetTransformedCollisionVoxels( const QVector<CEditorItemFactory::OccupiedVoxel> &v )
{
	printf( "replace collision %d\n", v.Count() );
	for ( int i = 0; i < v.Count(); ++i )
	{
		const auto &cell = v[i];
		const auto &pos = cell.m_ivPos;
		printf( "cell %d %d %d flags %u %u %d %d %d\n", pos.x(), pos.y(), pos.z(),
			cell.m_fCollisionFlags, cell.m_fCollisionTypeFlags, cell.m_bOccupiesEntireVoxel,
			cell.m_bIsAnchor, cell.m_bIsEmbedded );
		for ( int j = 0; j < cell.m_occupiedSurfaces.Count(); ++j )
		{
			const auto &face = cell.m_occupiedSurfaces[j];
			const auto &n = face.m_ivNormal, &p = face.m_ivPos;
			printf( "surface %d %d %d at %d %d %d\n", n.x(), n.y(), n.z(), p.x(), p.y(), p.z() );
		}
	}
}
bool IsSurfaceOppositeToItem( const IntVector3D &v, const IntVector3D &n, CEditorItemBase *item )
{
	printf( "opposite %d %d %u\n", v.z(), n.z(), item->GetID() );
	return opposite;
}
QVector3D GetCenterOnPlane( const IntVector3D &v, const IntVector3D &n )
{
	return QVector3D{{ v.x() + .5f - n.x() * .5f, v.y() + .5f - n.y() * .5f, v.z() + .5f - n.z() * .5f }};
}

class TestDropper : public CItemBaseDropper
{
public:
	void Check()
	{
		printf( "enabled %d\n", m_bEnabled );
		RecomputeConnectionPoints();
		RecomputeCollisionVoxels();
		MarkAsDeleted( false );
		MarkAsDeleted( true );
		m_bEnabled = !m_bEnabled;
	}
};

void TestLinkedItems( QString *values )
{
	TestDropper dropper;
	dropper.m_ID = 100;
	dropper.Check();
	dropper.Check();

	CItemCatapult plate;
	plate.m_ID = 101;
	CItemCatapultTarget target, copy;
	target.m_ID = 103;
	copy.m_ID = 104;
	target.m_ivAng.Init( 0, 90, 180 );
	target.m_ivVoxelPos.Init( 2, 1, 3 );
	CEditorItemConnection connection;
	connection.SetSender( &plate );
	connection.SetType( CONNECTION_STANDARD );
	target.AddInput( &connection, false );
	printf( "unlinked %d %d\n", target.IsFullyFormed(), target.GetPartner() == nullptr );
	target.OnDeleted();
	copy.CopyItemData( &target );
	printf( "initial height %g\n", created->m_flCatapultHeight );
	connection.SetType( CONNECTION_CATAPULT_TARGET );
	connection.SetReceiver( &target );
	plate.AddOutput( &connection );
	target.AddInput( &connection, true );
	printf( "linked %d %d\n", target.IsFullyFormed(), target.GetPartner() == &plate );
	target.OnPropertyChanged( ITEM_PROPERTY_TIMER_DELAY, QString( "0" ), QString( "1" ) );
	target.OnPropertyChanged( ITEM_PROPERTY_VERTICAL_ALIGNMENT, QString( "0" ), QString( "1" ) );
	target.OnPropertyChanged( ITEM_PROPERTY_VERTICAL_ALIGNMENT, QString( "1" ), QString( "0" ) );

	const IntVector3D axes[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
	for ( const auto &normal : axes )
	for ( const auto &up : axes )
	for ( int flags = 0; flags < 8; ++flags )
	{
		target.m_ivUp = normal;
		plate.m_ivUp = up;
		plate.m_ivVoxelPos.Init( 2, 1, flags & 1 ? 3 : 0 );
		opposite = ( flags & 2 ) != 0;
		invalid[INVALID_POSITION] = ( flags & 4 ) != 0;
		target.Validate();
		target.OnMoveStart();
		target.OnMoved( normal, {}, up, normal, {}, up );
		target.OnMoveEnd();
	}
	ExportLimitData_t limits = {};
	QString out;
	plate.m_ivUp.Init( 0, 0, 1 );
	plate.m_ivVoxelPos.Init( 2, 1, 0 );
	opposite = true;
	for ( const auto &normal : axes )
	for ( int aligned = 0; aligned < 2; ++aligned )
	for ( int delta = -1; delta <= 1; ++delta )
	{
		target.m_ivUp = normal;
		values[ITEM_PROPERTY_VERTICAL_ALIGNMENT] = QString( aligned ? "1" : "0" );
		plate.m_flCatapultHeight = GetCenterOnPlane( target.GetVoxelPos(), normal ).v[2] + delta;
		printf( "export %d %d %d\n", normal.z(), aligned, delta );
		target.Export( limits, nullptr );
		target.Export( limits, &out );
	}
	copy.CopyItemData( &target );
	printf( "copy result %d %d %d %d %g %d\n", copy.GetPartner() == created, created->GetVoxelPos() == target.GetVoxelPos(),
		created->GetAngles() == target.GetAngles(), created->m_bCollisionVoxelsNeedTransform, created->m_flCatapultHeight, g_nOpState );
	target.OnDeleted();
	delete created;
}

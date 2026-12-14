#include "../itemgoo.h"
#include "../itemexitdoor.h"
#include "../itembuttons.h"
#include "tier1/KeyValues.h"
#include "vstdlib/random.h"
#include <stdio.h>

void CompareExport( CEditorItemBase & );
void SetTestPortalable( bool );
void SetTestSources( CEditorItemBase *, CEditorItemBase * );
void SetTestValidity( bool );
void TestInputs( CEditorItemBase & );
extern CEditorItemBase *testOtherDoor;
bool g_bIsDevPreview;
class TestDoorLine : public CEditorItemConnectionAntLine
{
public:
	void SetReady( bool ready ) { m_bDoneFloodMap = ready; }
};
void CVoxelTestChamber::ClearAllGoo() { puts( "clear goo" ); }
void CVoxelTestChamber::FloodFillGoo( const IntVector3D &v ) { printf( "fill %d %d %d\n", v.x(), v.y(), v.z() ); }
void CVoxelTestChamber::AntLineNeedsUpdate() { puts( "antline update" ); }
bool CVoxelTestChamber::IsValidAntLinePosition( const IntVector3D &v, Orientation_t side, const QVector3D &p )
{
	printf( "antline %d %d %d side %d at %g %g %g\n", v.x(), v.y(), v.z(), side, p.v[0], p.v[1], p.v[2] );
	return v.z() >= 0;
}
using Points = QVector<CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t>;
static QVector<Points> priorities;
void SetSignTestPoint()
{
	priorities.Purge();
	auto &points = priorities[priorities.AddToTail()];
	auto &point = points[points.AddToTail()];
	point.m_start.m_ivVoxelPos.Init( 3, 3, 1 );
	point.m_start.m_ivDir.Init( 1, 0, 0 );
	point.m_start.m_vPos = {{ 3.5f, 3.5f, 1.f }};
	point.m_start.m_vSignageOffset = {{ 3.75f, 3.5f, 1.f }};
	point.m_start.m_planeSide = ORIENTATION_Z_POS;
	point.m_nGroupID = 0;
	point.m_pConnectedItem = nullptr;
}
const QVector<Points> *ConnectionGridPoints( CEditorItemBase * );
const QVector<Points> &CEditorItemBase::GetTransformedConnectionPriorities()
{
	puts( "priorities" );
	auto *grid = ConnectionGridPoints( this );
	return grid ? *grid : priorities;
}
bool CEditorItemBase::IsConnectionPointAvailable( int p, int i ) { printf( "available %d %d\n", p, i ); return i != 4; }
void glEnable( int mode ) { printf( "enable %x\n", mode ); }
void glDisable( int mode ) { printf( "disable %x\n", mode ); }
void glBindTexture( int type, int id ) { printf( "bind %x %d\n", type, id ); }
void glTexCoord2f( float u, float v ) { printf( "uv %g %g\n", u, v ); }
void glColor4ub( unsigned char r, unsigned char g, unsigned char b, unsigned char a ) { printf( "rgba %d %d %d %d\n", r,g,b,a ); }

static void TestGoo()
{
	CItemGoo a, b;
	a.m_ID = 1301;
	a.m_ivVoxelPos.Init( 3, 5, 1 );
	b.m_ivVoxelPos.Init( 2, 4, 0 );
	a.m_vecLocalPos = a.m_ivVoxelPos.ToQVector3D();
	SetTestSources( &a, &b );
	for ( int i = 0; i < 4; ++i )
	{
		g_ItemManager.m_bDisableItemsNeedUpdating = ( i & 2 ) != 0;
		g_ItemManager.m_bItemsNeedUpdating = false;
		SetTestValidity( ( i & 1 ) != 0 );
		a.OnCreated();
		a.Validate();
		a.OnMoved( {}, {}, {}, {}, {}, {} );
		a.OnWorldChanged();
		a.OnDeleted();
		a.OnUnDeleted();
		printf( "goo changed %d\n", g_ItemManager.m_bItemsNeedUpdating );
	}
	g_ItemManager.m_bDisableItemsNeedUpdating = false;
	SetTestSources( nullptr, nullptr );
	a.RenderOpaque();
	GetViewport()->m_iEnabledGeometryTypes = 32;
	a.RenderTranslucent();
	GetViewport()->m_iEnabledGeometryTypes = 8;
	a.RenderTranslucent();
}

template<class T> class DoorProbe : public T
{
public:
	void Check()
	{
		printf( "door %u instance %d count %d dirty %d enabled %d formed %d\n", this->GetID(), this->GetInstanceID(),
			this->m_pItemData->m_instances.Count(), int( this->m_bCollisionVoxelsNeedTransform ), this->IsEnabled(), this->IsFullyFormed() );
		this->Validate();
		this->RecomputeConnectionPoints();
		this->RecomputeCollisionVoxels();
	}
};

static void MakePoints()
{
	priorities.SetCount( 2 );
	for ( int i = 0; i < 9; ++i )
	{
		auto &list = priorities[i / 5];
		auto &pt = list[list.AddToTail()];
		pt.m_start.m_ivVoxelPos.Init( 3, i, i == 6 ? -1 : 2 );
		pt.m_start.m_vPos = {{ 3.f, float( i ) + .25f, 2.f }};
		pt.m_start.m_vSignageOffset = {{ 3.f, float( i ) + .5f, 2.25f }};
		pt.m_start.m_planeSide = i == 1 ? ORIENTATION_Z_POS : ORIENTATION_X_POS;
		pt.m_start.m_ivDir.Init( 0, 0, 1 );
		pt.m_nGroupID = i < 3 ? 2 : 1;
		pt.m_pConnectedItem = i == 3 ? testOtherDoor : nullptr;
	}
}

void TestDoorsAndGoo( CEditorItemFactory::ItemData &data, QString *values )
{
	puts( "door and goo" );
	TestGoo();
	RandomSeed( 2112 );
	DoorProbe<CItemEntranceDoor> entry;
	DoorProbe<CItemCoopEntranceDoor> coopEntry;
	DoorProbe<CItemExitDoor> exitDoor;
	DoorProbe<CItemCoopExitDoor> coopExit;
	CItemBaseDoor *doors[] = { &entry, &coopEntry, &exitDoor, &coopExit };
	data.m_instances.SetCount( 8 );
	data.m_strTargetName = QString( "testdoor" );
	for ( int i = 0; i < 8; ++i )
	{
		auto &instance = data.m_instances[i];
		instance.m_strName.Format( "door%d.vmf", i );
		instance.m_exportLimit = ExportLimitData_t{ i + 1, i, 2, 1 };
	}
	for ( int i = 0; i < 4; ++i )
	{
		auto *door = doors[i];
		door->m_bCollisionVoxelsNeedTransform = false;
		door->m_pItemData = &data;
		door->m_ID = 1310 + i;
		door->m_ivVoxelPos.Init( 2, 3, 1 );
		door->m_vecLocalPos = {{ 2, 3, 1 }};
		door->m_ivAng.Init( 0, 90, 0 );
		door->m_ivUp.Init( 1, 0, 0 );
		door->m_ivForward.Init( 0, 0, 1 );
		door->m_vFacingOffset = {{ 1, 2, 3 }};
		door->m_animation.current.sequence = 4;
		door->m_animation.cycle = .25f;
		door->OnCreated();
		auto *kv = new KeyValues( "door" );
		auto *key = reinterpret_cast<CKeyValues *>( kv );
		door->SaveExtraData( key );
		printf( "saved %d %d\n", kv->GetInt( "DoorInstanceID" ), kv->GetInt( "Enabled" ) );
		kv->SetInt( "DoorInstanceID", 0 );
		door->LoadExtraData( key );
		kv->deleteThis();
	}
	testOtherDoor = &coopExit;
	MakePoints();
	testOtherDoor = nullptr;
	for ( int i = 0; i < 4; ++i )
	{
		auto *door = doors[i];
		auto *item = static_cast<CEditorItemBase *>( door );
		TestInputs( *item );
		for ( int mode = 0; mode < 4; ++mode )
		{
			printf( "door case %d %d\n", i, mode );
			values[ITEM_PROPERTY_START_OPEN] = QString( i == 2 ? ( mode & 1 ? "1" : "0" ) : "" );
			values[ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED] = QString( i == 3 ? ( mode & 1 ? "1" : "0" ) : "" );
			g_bIsDevPreview = ( mode & 2 ) != 0;
			SetTestPortalable( ( mode & 1 ) != 0 );
			GetViewport()->m_iEnabledGeometryTypes = mode == 0 ? 32 : 8;
			item->OnWorldChanged();
			door->RenderOpaque();
			CompareExport( *item );
		}
	}
	// A pending antline delays sign placement until its connection point is known.
	TestDoorLine in, out;
	in.SetType( CONNECTION_STANDARD );
	in.SetReceiver( &exitDoor );
	out.SetType( CONNECTION_STANDARD );
	out.SetSender( &exitDoor );
	exitDoor.m_Inputs.AddToTail( &in );
	in.SetReady( false );
	doors[2]->ConnectItemToConnectionPoint( &entry, 0, 0 );
	doors[2]->RenderOpaque();
	in.SetReady( true );
	doors[2]->RenderOpaque();
	priorities[1].RemoveAll();
	priorities[0].SetCount( 1 );
	doors[2]->OnWorldChanged();
	CompareExport( exitDoor );
	exitDoor.m_Outputs.AddToTail( &out );
	values[ITEM_PROPERTY_START_OPEN] = QString( "1" );
	values[ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED] = QString();
	for ( int i = 0; i < 4; i += 2 )
	{
		testOtherDoor = doors[i+1];
		doors[i]->CreateSubItems();
		doors[i]->CreateSubItems();
		testOtherDoor = nullptr;
		printf( "pair %d %d\n", doors[i]->IsFullyFormed(), doors[i+1]->IsFullyFormed() );
		doors[i]->OnPropertyChanged( ITEM_PROPERTY_START_OPEN, QString(), QString( "1" ) );
		doors[i+1]->OnPropertyChanged( ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED, QString(), QString( "1" ) );
		doors[i]->OnPropertyChanged( ITEM_PROPERTY_DOOR_IS_COOP, QString( "0" ), QString( "1" ) );
		printf( "mode switched %d %d %d\n", g_ItemManager.m_bItemsNeedUpdating, g_ItemManager.m_bConnectionsNeedUpdating,
			doors[i]->m_bConnectionPointsNeedTransform );
		CompareExport( *doors[i] );
	}
	printf( "transferred %u %u\n", in.GetReceiver()->GetID(), out.GetSender()->GetID() );
	exitDoor.m_Inputs.RemoveAll();
	exitDoor.m_Outputs.RemoveAll();
	for ( int i = 0; i < 4; ++i )
	{
		coopExit.m_ivUp = IntVector3D( i % 2 ? 0 : ( i ? -1 : 1 ), i % 2 ? ( i == 1 ? 1 : -1 ) : 0, 0 );
		doors[3]->RenderOpaque();
	}
	entry.Check();
	coopEntry.Check();
	exitDoor.Check();
	coopExit.Check();
}

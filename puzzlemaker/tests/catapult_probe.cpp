#include "../itemcatapulttarget.h"
#include "tier1/KeyValues.h"
#include <stdio.h>
#include <stdlib.h>

void SetOpposite( bool );
class ICvar;
ICvar *g_pCVar = nullptr;
const IntVector3D &CEditorItemBase::GetForward() const { return m_ivForward; }
SelectState_t CEditorItemBase::GetSelectState() const { return m_selectState; }
void CEditorItemBase::Rotate( int angle )
{
	printf( "rotate %d\n", angle );
	if ( m_ID >= 902 && m_ID <= 905 )
	{
		const IntVector3D directions[] = { {1,0,0}, {0,1,0}, {-1,0,0}, {0,-1,0} };
		m_ivForward = directions[( angle / 90 + 4 ) % 4];
	}
}
void DrawConnectionLine( CEditorItemBase *a, CEditorItemBase *b, const QColor &c )
{
	printf( "line %u %u %08x\n", a->GetID(), b->GetID(), c.rgba );
}
void DrawConnectionLine( CEditorItemBase *a, const QVector3D &v )
{
	printf( "handle %u %g %g %g\n", a->GetID(), v.v[0], v.v[1], v.v[2] );
}
void DrawDottedArc( int n, const QVector3D &p, const QVector3D &v, float t, const QColor &c )
{
	printf( "arc %d %g %g %g %g %g %g %g %08x\n", n, p.v[0], p.v[1], p.v[2], v.v[0], v.v[1], v.v[2], t, c.rgba );
}
void GenerateInvisibleTriggerSolid( const IntVector3D &origin, const IntVector3D &up, const IntVector3D &forward,
	const IntVector3D &size, CExportSolid &solid )
{
	printf( "brush %d %d %d %d %d %d %d %d %d %d %d %d\n", origin.x(), origin.y(), origin.z(),
		up.x(), up.y(), up.z(), forward.x(), forward.y(), forward.z(), size.x(), size.y(), size.z() );
	solid.GenerateRectangularSolid( origin.ToQVector3D(), up.ToQVector3D(), forward.ToQVector3D(), size.ToQVector3D(), false );
}

static void CompareExport( CItemCatapult &plate )
{
	ExportLimitData_t estimate = {}, written = {};
	QString out;
	plate.Export( estimate, nullptr );
	plate.Export( written, &out );
	if ( memcmp( &estimate, &written, sizeof( written ) ) ) abort();
	printf( "plate limits %d %d %d %d\n%s", written.m_nEntityCount, written.m_nBrushCount,
		written.m_nBrushSideCount, written.m_nOverlayCount, out.Get() );
}

void TestCatapult( CEditorItemFactory::ItemData &data, QString *values )
{
	data.m_strTargetName = QString( "catapult" );
	data.m_instances[0].m_strName = QString( "faithplate.vmf" );
	CItemCatapult plate;
	plate.m_ID = 301;
	plate.m_pItemData = &data;
	plate.m_ivVoxelPos.Init( -1, 2, 1 );
	plate.m_ivAng.Init( 0, 90, 0 );
	plate.m_vecLocalPos = plate.GetVoxelPos().ToQVector3D();
	plate.m_vFacingOffset = {};
	plate.m_ivUp.Init( 0, 0, 1 );
	plate.m_selectState = SELECT_STATE_UNSELECTED;
	printf( "plate %d %g %g\n", plate.IsFullyFormed(), plate.m_flCatapultHeight, plate.m_flPreviousCatapultHeight );
	plate.OnMoveStart();
	plate.OnMoveEnd();
	auto *target = plate.m_pTarget;
	target->m_selectState = SELECT_STATE_UNSELECTED;
	CEditorItemConnection connection;
	connection.SetReceiver( target );
	connection.SetSender( &plate );
	connection.SetType( CONNECTION_CATAPULT_TARGET );
	plate.AddOutput( &connection );
	target->AddInput( &connection, true );

	const IntVector3D axes[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
	const float heights[] = { -.25f, 0.f, .43f, .4375f, .5f, 2.25f, 5.f };
	for ( int dir = 0; dir < 6; ++dir )
	for ( int aligned = 0; aligned <= 1; ++aligned )
	for ( int dz = -1; dz <= 1; ++dz )
	{
		plate.m_ivUp = axes[dir];
		plate.m_ivForward = axes[(dir+1)%3];
		target->m_ivUp = aligned ? -plate.GetUp() : axes[(dir+2)%3];
		target->m_ivVoxelPos.Init( 2, 4, 1 + dz );
		SetOpposite( aligned != 0 );
		values[ITEM_PROPERTY_VERTICAL_ALIGNMENT] = QString( aligned ? "1" : "0" );
		plate.OnPropertyChanged( ITEM_PROPERTY_VERTICAL_ALIGNMENT, QString(), values[ITEM_PROPERTY_VERTICAL_ALIGNMENT] );
		plate.Validate();
		plate.OnUpdate();
		plate.OnWorldChanged();
		plate.OnMoveStart();
		plate.OnMoved( {}, {}, {}, {}, {}, {} );
		for ( float height : heights )
		{
			plate.AdjustCatapultWithHeight( &height );
			auto p = plate.GetCatapultHandlePosition();
			float apex = plate.ComputeCatapultApexHeightFromHandle( p );
			printf( "path %d %d %d %g %g %g %g %g %g\n", dir, aligned, dz, height,
				plate.m_flCatapultHeight, p.v[0], p.v[1], p.v[2], apex );
			if ( dz == 0 || height == 5.f ) CompareExport( plate );
		}
		for ( int mode = 0; mode < 4; ++mode )
		{
			GetViewport()->m_iEnabledGeometryTypes = mode & 1 ? 12 : 8;
			plate.m_selectState = mode & 2 ? SELECT_STATE_SOLE_SELECTION : SELECT_STATE_UNSELECTED;
			plate.RenderTranslucent();
			plate.RenderGhost();
		}
		plate.OnMoveEnd();
	}
	// Exercise rotations around the 45-degree boundary and straight launches
	// with the target on the opposite surface of the same column.
	plate.m_ivUp.Init( 0, 0, 1 );
	plate.m_ivForward.Init( 1, 0, 0 );
	SetOpposite( false );
	for ( int x = -4; x <= 4; ++x )
	for ( int y = -4; y <= 4; ++y )
	{
		target->m_ivVoxelPos = plate.GetVoxelPos() + IntVector3D( x, y, 2 );
		printf( "rotation %d %d\n", x, y );
		plate.OnUpdate();
	}
	SetOpposite( true );
	values[ITEM_PROPERTY_VERTICAL_ALIGNMENT] = QString( "1" );
	for ( int sign = -1; sign <= 1; sign += 2 )
	{
		plate.m_ivUp.Init( 0, 0, sign );
		target->m_ivUp = -plate.m_ivUp;
		target->m_ivVoxelPos = plate.GetVoxelPos() + IntVector3D( 0, 0, 2 * sign );
		for ( float height : heights )
		{
			plate.AdjustCatapultWithHeight( &height );
			CompareExport( plate );
		}
	}
	KeyValues *dataKey = new KeyValues( "item" );
	auto *key = reinterpret_cast<CKeyValues *>( dataKey );
	plate.LoadExtraData( key );
	printf( "default height %g\n", plate.m_flCatapultHeight );
	plate.m_flCatapultHeight = 7.25f;
	plate.SaveExtraData( key );
	plate.m_flCatapultHeight = 0;
	plate.LoadExtraData( key );
	printf( "restored height %g\n", plate.m_flCatapultHeight );
	dataKey->deleteThis();
	plate.OnDeleted();
	delete target;
}

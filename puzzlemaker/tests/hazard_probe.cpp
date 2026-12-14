#include "../itembarrierhazard.h"
#include "action_stubs.h"
#include <stdio.h>

CItemBarrierHazardExtent *TestFieldHandle( int );
extern bool distinguishAngleAxes;
void SetFieldHeight( int );
void SetTestCollision( int );
void SetBlockedHeight( int );
void CompareExport( CEditorItemBase & );
void GeneratePedestalSolid( const IntVector3D &, const IntVector3D &, const IntVector3D &,
	const IntVector3D &, CExportSolid & );

void CEditorItemBase::SetPos( const IntVector3D &pos, const QVector3D &local )
{
	m_ivVoxelPos = pos;
	m_vecLocalPos = local;
	printf( "set pos %u %d %d %d\n", GetID(), pos.x(), pos.y(), pos.z() );
}

QVector3D AddCenterVoxelOffset( const QVector3D &p )
{
	return {{ p.v[0] + .5f, p.v[1] + .5f, p.v[2] + .5f }};
}

static int blockedRow = -1;
bool GetPosInAdjacentLine( const IntVector3D &pos, const IntVector3D &step, const IntVector3D &axis, IntVector3D &next )
{
	auto candidate = pos + step;
	if ( candidate.y() == blockedRow || g_TestChamber.IsSolid( candidate ) ) return false;
	next = candidate;
	return true;
}

void GenerateFizzlerSolid( const IntVector3D &a, const IntVector3D &b, const IntVector3D &c,
	const IntVector3D &d, const QString &material, CExportSolid &solid )
{
	printf( "fizzler %s\n", material.Get() );
	GeneratePedestalSolid( a, b, c, d, solid );
}
void GenerateLaserFieldSolid( const IntVector3D &a, const IntVector3D &b, const IntVector3D &c,
	const IntVector3D &d, const QString &material, CExportSolid &solid, bool trigger )
{
	printf( "laser %s %d\n", material.Get(), trigger );
	GeneratePedestalSolid( a, b, c, d, solid );
}

class HazardProbe : public CItemBarrierHazard
{
public:
	using CItemBarrierHazard::RecomputeCollisionVoxels;
	using CItemBarrierHazard::SetConfig;
	using CItemBarrierHazard::ShouldHighlight;
};

static void PrintHandle( CItemBarrierHazardExtent &h )
{
	auto v = h.GetVoxelPos();
	auto r = h.GetRenderPos();
	printf( "handle %u %d %d %d render %g %g %g\n", h.GetID(), v.x(), v.y(), v.z(), r.v[0], r.v[1], r.v[2] );
}

void TestHazard( CEditorItemFactory::ItemData &data, QString *values )
{
	distinguishAngleAxes = true;
	HazardProbe p;
	p.m_pItemData = &data;
	p.m_ID = 1101;
	p.m_animation.current.sequence = 3;
	p.m_animation.cycle = .375f;
	p.m_selectState = SELECT_STATE_SOLE_SELECTION;
	p.m_ivVoxelPos.Init( 2, 2, 0 );
	p.m_vecLocalPos = {{ .125f, -.25f, .375f }};
	p.m_vFacingOffset = {};
	p.m_Properties.SetLessFunc( DefLessFunc( ItemPropertyType_t ) );
	p.m_Properties.Insert( ITEM_PROPERTY_BARRIER_HAZARD_TYPE, QString( "0" ) );
	data.m_strTargetName = QString( "testfield" );
	data.m_inputStrings.SetCount( CONNECTION_TYPE_COUNT );
	for ( int i = CONNECTION_HAZARD_MODEL; i <= CONNECTION_HAZARD_BRUSH; ++i )
	{
		data.m_inputStrings[i].m_strActivate.Format( "enable%d", i );
		data.m_inputStrings[i].m_strDeactivate.Format( "disable%d", i );
	}
	data.m_instances.RemoveAll();
	for ( int i = 0; i < 2; ++i )
	{
		auto &inst = data.m_instances[data.m_instances.AddToTail()];
		inst.m_strName.Format( "field%d.vmf", i );
		inst.m_exportLimit = ExportLimitData_t{ i + 1, i, 2, 1 };
	}
	SetTestCollision( 0 );
	SetFieldHeight( 5 );
	const auto base = p.GetVoxelPos();
	g_TestChamber.m_carat.SetCurrentCarat( {base, 2} );
	p.OnCreated();
	printf( "field %d %d %d\n", p.IsFullyFormed(), p.ShouldHighlight(), p.ShouldRenderHandles() );
	p.CreateSubItems();
	printf( "field %d %d %d\n", p.IsFullyFormed(), p.ShouldHighlight(), p.ShouldRenderHandles() );
	auto &a = *TestFieldHandle( 0 ), &b = *TestFieldHandle( 1 );
	for ( int i = 0; i < 2; ++i )
	{
		auto &h = *TestFieldHandle( i );
		h.OnMoveStart();
		h.m_selectState = SELECT_STATE_SOLE_SELECTION;
		g_nOpState = VWPT_PRESS_PIECE;
		h.SetValidPos( base + h.GetForward(), {} );
		h.OnMoved( {}, {}, {}, {}, {}, {} );
		h.OnUpdate();
		PrintHandle( h );
		h.SetValidPos( base - h.GetForward(), {} );
		PrintHandle( h );
		h.OnWorldChanged();
		GetViewport()->m_iEnabledGeometryTypes = 32;
		h.RenderOpaque();
		h.RenderPickingHelpers();
		h.OnMoveEnd();
		h.m_selectState = SELECT_STATE_UNSELECTED;
	}
	p.SetValidPos( base, p.GetUp() );
	p.SetConfig( 0 );
	p.OnMoveStart();
	p.OnMoved( base, {}, {}, base, {}, {} );
	p.OnMoveEnd();
	CEditorItemConnection input;
	input.SetType( CONNECTION_STANDARD );
	p.RemoveInput( &input );
	for ( int type = 0; type < 2; ++type )
	{
		QString value( type ? "1" : "0" );
		p.OnPropertyChanged( ITEM_PROPERTY_BARRIER_HAZARD_TYPE, QString( "0" ), value );
		values[ITEM_PROPERTY_BARRIER_HAZARD_TYPE] = value;
		for ( int width = 0; width < 2; ++width )
		{
			a.SetValidPos( width ? base + a.GetForward() : base, {} );
			b.SetValidPos( width ? base + b.GetForward() : base, {} );
			a.OnUpdate();
			b.OnUpdate();
			printf( "field case %d %d\n", type, width );
			p.Validate();
			p.RecomputeCollisionVoxels();
			for ( int mode = 0; mode < 4; ++mode )
			{
				bool enabled = ( mode & 1 ) != 0;
				values[ITEM_PROPERTY_START_ENABLED] = QString( enabled ? "1" : "0" );
				GetViewport()->m_iEnabledGeometryTypes = 8;
				p.m_selectState = mode >= 2 ? SELECT_STATE_SOLE_SELECTION : SELECT_STATE_UNSELECTED;
				p.RenderGhost();
				p.RenderTranslucent();
			}
			CompareExport( p );
		}
	}
	blockedRow = 0;
	a.SetValidPos( base + a.GetForward() + a.GetForward(), {} );
	PrintHandle( a );
	blockedRow = -1;
	p.m_vecLocalPos = {};
	p.OnPropertyChanged( ITEM_PROPERTY_BARRIER_HAZARD_TYPE, QString( "1" ), QString( "0" ) );
	values[ITEM_PROPERTY_BARRIER_HAZARD_TYPE] = QString( "0" );
	values[ITEM_PROPERTY_START_ENABLED] = QString( "0" );
	for ( int height = 1; height <= 4; ++height )
	{
		SetBlockedHeight( height );
		a.OnUpdate();
		b.OnUpdate();
		if ( height == 4 )
		{
			a.m_selectState = SELECT_STATE_SOLE_SELECTION;
			g_nOpState = VWPT_PRESS_PIECE_LOCK;
			a.RenderPickingHelpers();
			a.m_selectState = SELECT_STATE_UNSELECTED;
		}
		p.RecomputeCollisionVoxels();
		p.RenderTranslucent();
		IntVector3D lo, hi;
		p.GetExtentsInLine( a.GetVoxelPos(), lo, hi );
		auto up = p.GetUp(), down = -up;
		printf( "ends %d %d %d %d\n", height, p.IsPosOnExtents( lo, up ),
			p.IsPosOnExtents( hi, down ), p.IsPosOnExtents( hi, up ) );
		if ( height == 1 || height == 4 ) CompareExport( p );
	}
	SetBlockedHeight( -100 );
	a.SetValidPos( base, {} );
	b.SetValidPos( base, {} );
	const IntVector3D directions[] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,-1} };
	for ( const auto &axis : directions )
	{
		p.m_ivUp = axis;
		p.m_ivForward = axis.x() ? IntVector3D( 0, 0, -1 ) : IntVector3D( -1, 0, 0 );
		p.m_ivVoxelPos = IntVector3D( 2, 2, 2 );
		p.m_vecLocalPos = {{ .125f, .125f, .125f }};
		p.RecomputeCollisionVoxels();
		CompareExport( p );
	}
	p.OnDeleted();
	g_ItemManager.SetSelectedItem( nullptr );
	delete &a;
	delete &b;
	SetFieldHeight( 0 );
	distinguishAngleAxes = false;
}

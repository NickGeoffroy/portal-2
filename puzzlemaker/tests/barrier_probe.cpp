#include "../itembarrier.h"
#include "action_stubs.h"
#include "../batchgeometry.h"
#include <stdio.h>

CItemBarrierExtent *TestBarrierHandle( int );
void SetTestCollision( int );
void SetBlockedX( int );
void CompareExport( CEditorItemBase & );
void CMoveObject::SetStartData() { puts( "start data" ); }
CBatchGeometry::CBatchGeometry() = default;
CBatchGeometryQuadPrivate::CBatchGeometryQuadPrivate() { lists.SetCount( 1 ); vertsPerItem = 6; }
CBatchGeometrySurfaceTexturePrivate::CBatchGeometrySurfaceTexturePrivate() { lists.SetCount( 256 ); vertsPerItem = 12; }
static void PrintBatch( const char *type, int texture, int count, const QVector3D *v, const QColor *colors )
{
	printf( "%s %d %d", type, texture, count );
	for ( int i = 0; i < 4; ++i ) printf( " %g %g %g", v[i].v[0], v[i].v[1], v[i].v[2] );
	for ( int i = 0; i < 5; ++i ) printf( " %x", colors[i].rgba );
	puts( "" );
}
void CBatchGeometryQuadPrivate::Submit( int i )
{
	for ( int j = 0; j < lists[i].Count(); ++j )
		PrintBatch( "quad", i, lists[i].Count(), lists[i][j].positions, lists[i][j].colors );
}
void CBatchGeometrySurfaceTexturePrivate::Submit( int i )
{
	for ( int j = 0; j < lists[i].Count(); ++j )
		PrintBatch( "surface", i, lists[i].Count(), lists[i][j].positions, lists[i][j].colors );
}

static int subtype;
int CEditorItemBase::GetSubType() const { return subtype; }
static CEditorItemBase *barrier, *neighbor;
void SetTestSources( CEditorItemBase *a, CEditorItemBase *b ) { barrier = a; neighbor = b; }
void CEditorItemFactory::GetItemsOfDataType( const QString &type, QVector<CEditorItemBase *> &items )
{
	printf( "items %s\n", type.Get() );
	if ( barrier ) items.AddToTail( barrier );
	if ( neighbor ) items.AddToTail( neighbor );
}
void ClampIntVector3D( const IntVector3D &lo, IntVector3D &v, const IntVector3D &hi )
{
	v.Init( MAX( lo.x(), MIN( v.x(), hi.x() ) ), MAX( lo.y(), MIN( v.y(), hi.y() ) ), MAX( lo.z(), MIN( v.z(), hi.z() ) ) );
}

void GenerateBarrierSolid( const IntVector3D &origin, const IntVector3D &normal, const IntVector3D &axis,
	const QVector3D &size, const QString &material, CExportSolid &solid, PlaneTextureAlignment_t alignment )
{
	printf( "barrier solid %d %d %d normal %d %d %d axis %d %d %d size %g %g %g material %s %d\n",
		origin.x(), origin.y(), origin.z(), normal.x(), normal.y(), normal.z(),
		axis.x(), axis.y(), axis.z(), size.v[0], size.v[1], size.v[2], material.Get(), alignment );
	solid.GenerateRectangularSolid( origin.ToQVector3D(), normal.ToQVector3D(), axis.ToQVector3D(), size, false );
}

class BarrierProbe : public CItemBarrierAnchor
{
public:
	using CItemBarrierAnchor::SetConfig;
	void Cells() { RecomputeCollisionVoxels(); }
};

static void Print( const IntVector3D &v ) { printf( " %d %d %d", v.x(), v.y(), v.z() ); }
void TestBarrier( CEditorItemFactory::ItemData &data )
{
	BarrierProbe p;
	barrier = &p;
	p.m_ID = 1001;
	CEditorItemBase selected;
	selected.m_ID = 1010;
	selected.m_pItemData = &data;
	data.m_bCanAnchorOnBarriers = true;
	GetViewport()->gratingTexture = 2;
	p.m_vFacingOffset = {};
	p.m_pItemData = &data;
	p.m_selectState = SELECT_STATE_SOLE_SELECTION;
	p.m_vecLocalPos = {{ .125f, -.25f, .375f }};
	const IntVector3D base( 3, 3, 3 );
	p.m_ivVoxelPos = base;
	g_TestChamber.m_ivChamberSize.Init( 8, 8, 8 );
	SetTestCollision( 0 );
	data.m_instances.RemoveAll();
	data.m_strTargetName = QString( "testbarrier" );
	for ( int i = 0; i < 10; ++i )
	{
		auto &inst = data.m_instances[data.m_instances.AddToTail()];
		inst.m_strName.Format( "frame%d.vmf", i );
		inst.m_exportLimit = ExportLimitData_t{ i + 1, i, 2, 1 };
	}
	printf( "barrier %d\n", p.IsFullyFormed() );
	p.Cells();
	p.CreateSubItems();
	printf( "barrier %d\n", p.IsFullyFormed() );
	const IntVector3D normals[] = { {1,0,0}, {0,0,-1}, {0,1,0}, {-1,0,0}, {0,-1,0}, {0,0,1} };
	for ( auto normal : normals )
	{
		p.m_ivForward = normal;
		p.m_ivUp = normal.z() ? IntVector3D( 1, 0, 0 ) : IntVector3D( 0, 0, 1 );
		auto right = p.GetRight();
		const IntVector3D axes[] = { right, p.GetUp(), -right };
		for ( int i = 0; i < 3; ++i )
		{
			auto &h = *TestBarrierHandle( i );
			h.m_ivForward = axes[i];
			h.m_ivUp = normal;
			h.m_selectState = SELECT_STATE_SOLE_SELECTION;
			h.OnMoveStart();
			h.SetValidPos( base + axes[i], {} );
			Print( h.GetVoxelPos() );
			h.SetValidPos( base - axes[i], {} );
			Print( h.GetVoxelPos() );
			h.SetValidPos( base + normal, {} );
			Print( h.GetVoxelPos() );
			puts( "" );
			h.OnMoved( {}, {}, {}, {}, {}, {} );
			h.OnUpdate();
			h.OnMoveEnd();
			GetViewport()->m_iEnabledGeometryTypes = 32;
			h.RenderOpaque();
			h.RenderTranslucent();
			g_nOpState = VWPT_PRESS_PIECE;
			h.RenderPickingHelpers();
			h.m_selectState = SELECT_STATE_UNSELECTED;
		}
		for ( subtype = 0; subtype <= 1; ++subtype )
		{
			p.Cells();
			p.Validate();
			for ( int n = -2; n <= 2; ++n )
			{
				auto delta = right;
				delta *= n;
				auto pos = base + delta;
				printf( "inside %d\n", p.VoxelWithinExtents( pos ) );
				for ( int mask = 32; mask <= 64; mask += 32 )
				{
					float offset = -1;
					bool a = p.ItemSurfaceBetweenVoxels( pos, pos - normal, offset, mask );
					bool b = p.ItemSurfaceBetweenVoxels( pos - normal, pos, offset, mask );
					printf( "hit %d %d %g\n", a, b, offset );
				}
			}
			GetViewport()->m_iEnabledGeometryTypes = 8;
			p.RenderGhost();
			g_ItemManager.SetSelectedItem( nullptr );
			p.RenderOpaque();
			p.RenderTranslucent();
			GetViewport()->m_iEnabledGeometryTypes = 32;
			p.RenderOpaque();
			g_ItemManager.SetSelectedItem( &selected );
			p.RenderPickingHelpers();
			g_ItemManager.SetSelectedItem( nullptr );
			if ( normal.x() == 1 )
			{
				CompareExport( p );
				QString out;
				CItemBarrierAnchor::ExportAllFrames( &out );
				puts( out.Get() );
			}
		}
	}
	subtype = 0;
	p.m_selectState = SELECT_STATE_UNSELECTED;
	p.OnWorldChanged();
	GetViewport()->m_iEnabledGeometryTypes = 8;
	p.RenderTranslucent();
	p.SetConfig( 0 );
	p.OnMoved( base, {}, {}, base, {}, {} );
	CActionFactory::Get()->m_bIgnoreNewActions = true;
	p.OnMoved( base, {}, {}, base, {}, {} );
	CActionFactory::Get()->m_bIgnoreNewActions = false;
	CItemBarrierExtent *handles[3];
	for ( int i = 0; i < 3; ++i ) handles[i] = TestBarrierHandle( i );
	BarrierProbe other;
	other.m_ID = 1005;
	other.m_pItemData = &data;
	other.m_ivVoxelPos = base;
	other.m_vecLocalPos = other.m_vFacingOffset = {};
	other.m_selectState = SELECT_STATE_UNSELECTED;
	other.m_ivForward = p.GetForward();
	other.m_ivUp = p.GetUp();
	other.CreateSubItems();
	other.CopyItemData( &p );
	neighbor = &other;
	// Compare overlapping panels, an adjoining panel and two right-angle joints.
	const IntVector3D positions[] = { base, {5,3,3}, base, {4,3,3} };
	for ( int i = 0; i < 4; ++i )
	{
		other.m_ivVoxelPos = positions[i];
		if ( i >= 2 )
		{
			other.m_ivForward.Init( 1, 0, 0 );
			other.m_ivUp.Init( 0, 0, 1 );
		}
		auto r = other.GetRight();
		for ( int j = 0; j < 3; ++j )
		{
			auto &h = *TestBarrierHandle( j );
			h.m_ivForward = j == 0 ? r : j == 1 ? other.GetUp() : -r;
			h.m_ivUp = other.GetForward();
			h.SetValidPos( positions[i] + h.GetForward(), {} );
		}
		puts( "joint" );
		other.Cells();
		other.RenderOpaque();
		CompareExport( other );
		QString out;
		CItemBarrierAnchor::ExportAllFrames( &out );
		puts( out.Get() );
	}
	neighbor = nullptr;
	SetBlockedX( 4 );
	p.Cells();
	CompareExport( p );
	SetBlockedX( -100 );
	p.OnDeleted();
	for ( auto *handle : handles ) delete handle;
	for ( int i = 0; i < 3; ++i ) delete TestBarrierHandle( i );
	barrier = nullptr;
}

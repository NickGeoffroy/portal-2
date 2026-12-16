#include "../chambersurface.h"
#include "../batchgeometry.h"
#include "drawing_trace.h"
#include "item_base_probe.h"

ConnectionType_t CEditorItemConnection::GetType() const { abort(); return ConnectionType_t( 0 ); }
unsigned CEditorItemBase::GetID() const { return m_ID; }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const IntVector3D &CEditorItemBase::GetAngles() const { return m_ivAng; }
IntVector3D GetQuadStartPosition( const IntVector3D &x, const IntVector3D &y, const IntVector3D &p, Orientation_t side )
{
	Word( 23 ); Cell( x ); Cell( y ); Cell( p ); Word( side );
	return IntVector3D( 7, 9, 11 );
}
void InitQuad( const IntVector3D &x, const IntVector3D &y, float a, float b, float c, float d, float z, QVector3D *p )
{
	Word( 24 ); Cell( x ); Cell( y ); Number( a ); Number( b ); Number( c ); Number( d ); Number( z );
	for ( int i = 0; i < 4; ++i ) p[i] = QVector3D( a, b, z + i );
}
void DrawQuad( QVector3D *p, const QColor &color )
{
	Word( 25 ); Word( color.rgba );
	for ( int i = 0; i < 4; ++i ) Point( p[i] );
}

void GetXYonPlane( Orientation_t side, IntVector3D &x, IntVector3D &y )
{
	const IntVector3D normals[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
	y = side == 2 ? normals[1] : side == 5 ? normals[4] : normals[2];
	x = IntVector3D::crossProduct( y, normals[side] );
}

Camera_t::Camera_t( int, int ) {}
static CQP2EditorViewport view;
static CEditorItemBase item;
static CEditorItemFactory::ItemData data;
CEditorItemFactory g_ItemManager;
CQP2EditorViewport *GetViewport() { return &view; }
CEditorItemBase *CEditorItemFactory::GetSelectedItem() { return &item; }
bool CQP2EditorViewport::IsSurfaceVisible( const IntVector3D &pos, Orientation_t side, float * )
{
	return pos.x() == 0 || side % 2 == 0;
}
bool CVoxelTestChamber::IsAntLineMapReady() const
{
	return m_bDoneGeneratingAntLineMap && m_bDoneNeighboringSurfaces;
}
bool VoxelSurface_t::HasAntLineNodes() const { return nodes.Count() > 0; }

CBatchGeometry::CBatchGeometry() { lists.AddToTail(); }
CBatchGeometryQuadPrivate::CBatchGeometryQuadPrivate() { vertsPerItem = 4; }
CBatchGeometryTrianglePrivate::CBatchGeometryTrianglePrivate() { vertsPerItem = 3; }
void CBatchGeometryQuadPrivate::Submit( int texture )
{
	auto &list = lists[texture];
	Word( 4 ); Word( list.Count() );
	for ( int i = 0; i < list.Count(); ++i )
	{
		for ( const auto &p : list[i].positions ) Point( p );
		for ( const auto &c : list[i].colors ) Word( c.rgba );
	}
	list.RemoveAll();
}
void CBatchGeometryTrianglePrivate::Submit( int texture )
{
	auto &list = lists[texture];
	Word( 3 ); Word( list.Count() );
	for ( int i = 0; i < list.Count(); ++i )
	{
		for ( int j = 0; j < 3; ++j ) Point( list[i].positions[j] );
		Word( list[i].colors[0].rgba );
	}
	list.RemoveAll();
}

// Expected command traces come from the supplied Win32 chamber routines.
int main()
{
	auto &c = g_TestChamber;
	c.m_ivChamberSize.Init( 2, 2, 3 );
	for ( int x = 0; x < 2; ++x )
		for ( int y = 0; y < 2; ++y )
			for ( int z = 0; z < 2; ++z )
			{
				auto &cell = c.voxels[x][y][z];
				cell.m_gooState = z ? GOO_TOP : GOO_FILLED;
				cell.drawDecorators = !y;
			}
	view.m_iEnabledGeometryTypes = 8;
	c.RenderGooSurfaces();
	Check( "goo", 0xc24b3b4cu );
	view.m_iEnabledGeometryTypes = 32;
	g_nOpState = VWPT_PRESS_PIECE;
	item.m_pItemData = &data;
	c.RenderGooSurfaces();
	Check( "blocked", 2166136261u );
	data.m_canAnchorOnGoo = true;
	c.RenderGooSurfaces();
	Check( "pick", 0x471dbfdau );

	VoxelSurface_t surfaces[6];
	for ( int side = 0; side < 6; ++side )
	{
		auto &s = surfaces[side];
		c.voxels[0][1][2].surfaces[side] = &s;
		s.m_side = Orientation_t( side );
		s.nodes.SetCount( 8 );
		for ( int i = 0; i < 8; ++i )
		{
			s.nodes[i].SetCount( 8 );
			for ( int j = 0; j < 8; ++j )
			{
				auto &n = s.nodes[i][j];
				n.m_bProcessed = i + j != 3;
				n.m_vPos = QVector3D( i*0.125f, j*0.125f, float( side ) );
				n.m_bAntLineX = i % 2 != 0;
				n.m_bAntLineY = j % 2 != 0;
				n.m_nCost = i * 8 + j;
				n.m_fromDir = Orientation_t( ( side + 1 + j % 2 + 3 * ( i % 2 ) ) % 6 );
			}
		}
	}
	c.m_nMaxCost = 48;
	view.m_iEnabledGeometryTypes = 8;
	c.RenderAntLineMap();
	Check( "pending", 2166136261u );
	c.m_bDoneGeneratingAntLineMap = c.m_bDoneNeighboringSurfaces = true;
	c.RenderAntLineMap();
	Check( "antlines", 0x91050bcdu );
	return valid ? 0 : 1;
}

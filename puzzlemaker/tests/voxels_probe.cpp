#include "drawing_trace.h"
#include "../batchgeometry.h"
#include <new>
#include <string.h>

CCarat::CCarat() = default;
static CQP2EditorViewport *viewport;
CQP2EditorViewport *GetViewport() { return viewport; }
static const IntVector3D normals[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
static unsigned material, shading;
static bool light, portalable, goo;

void GetXYonPlane( Orientation_t side, IntVector3D &x, IntVector3D &y )
{
	y = side == ORIENTATION_Z_POS ? normals[1] : side == ORIENTATION_Z_NEG ? normals[4] : normals[2];
	x = IntVector3D::crossProduct( y, normals[side] );
}
QVector3D AddCenterVoxelOffset( const QVector3D &v ) { return v + QVector3D( 0.5f, 0.5f, 0.5f ); }
IntVector3D GetQuadStartPosition( const IntVector3D &x, const IntVector3D &y, const IntVector3D &p, Orientation_t side )
{
	Cell( p ); Word( side );
	return IntVector3D( IntVector3D::dotProduct( x, p ), IntVector3D::dotProduct( y, p ),
		IntVector3D::dotProduct( normals[side], p ) );
}
void InitQuad( const IntVector3D &x, const IntVector3D &y, float left, float bottom,
	float right, float top, float depth, QVector3D *points )
{
	const auto offset = IntVector3D::crossProduct( x, y ).ToQVector3D() * depth;
	for ( int i = 0; i < 4; ++i )
		points[i] = x.ToQVector3D() * ( i < 2 ? left : right ) + y.ToQVector3D() * ( i == 1 || i == 2 ? top : bottom ) + offset;
}
void DrawAABB( const QVector3D &a, const QVector3D &b, const QColor &c, int flags )
{
	Word( 19 ); Point( a ); Point( b ); Word( c.rgba ); Word( flags );
}
bool CVoxelTestChamber::IsPortalableSide( const IntVector3D &p, Orientation_t side )
{
	Cell( p ); Word( side );
	return portalable;
}
void CVoxelTestChamber::GetMaterial( const IntVector3D &p, Orientation_t side, unsigned &index, bool &bright )
{
	Cell( p ); Word( side );
	index = material;
	bright = light;
}
bool CVoxelTestChamber::IsGoo( const IntVector3D &p ) { Cell( p ); return goo; }
void CVoxelTestChamber::GetCachedVertexShading( const IntVector3D &p, Orientation_t side,
	int &a, int &b, int &c, int &d )
{
	Cell( p ); Word( side );
	a = shading & 3; b = ( shading >> 2 ) & 3; c = ( shading >> 4 ) & 3; d = ( shading >> 6 ) & 3;
}
QColor CQP2EditorViewport::SetSurfaceColor( const IntVector3D &p, Orientation_t side,
	const QColor &selection, const QColor &base, bool flag )
{
	Cell( p ); Word( side ); Word( selection.rgba ); Word( base.rgba ); Word( flag );
	return base;
}
QColor QColor::lighter( int factor ) const
{
	Word( factor );
	// Vary all four channels so the center trace includes alpha rounding.
	return QColor( rgba ^ ( 0x01030709u * factor ) );
}
void CQP2EditorViewport::DrawOutline( const IntVector3D &p, Orientation_t side, float fade,
	CBatchGeometrySubmitter<CBatchGeometryQuadPrivate> &batch )
{
	Cell( p ); Word( side ); Number( fade );
	const QVector3D points[] = { p.ToQVector3D(), normals[side].ToQVector3D(), { 2, 1, 0 }, { 1, 0, 3 } };
	batch->AddQuad( points, QColor( 0xff443322 ), QColor( 0xffccbbaa ) );
}
bool CQP2EditorViewport::IsSurfaceVisible( const IntVector3D &p, Orientation_t side, float *fade )
{
	Cell( p ); Word( side );
	*fade = ( p.z() + side ) * 0.125f;
	return ( p.x() + p.y() + side ) % 3 != 1;
}
void CQP2EditorViewport::DrawBackfaceSelection( const IntVector3D &p, Orientation_t side )
{
	Word( 20 ); Cell( p ); Word( side );
}

struct EditorServiceProbe
{
	static void Run()
	{
		CQP2EditorViewport view{};
		viewport = &view;
		using Map = CQP2EditorViewport::ResourceMap;
		auto *textures = new ( view.textureStorage ) Map(
			[]( const QString &a, const QString &b ) { return strcmp( a.Get(), b.Get() ) < 0; } );
		for ( int i = 0; i < 9; ++i )
		{
			char key[] = { char( 'a' + i ), 0 };
			textures->Insert( QString( key ), i );
		}
		using Grid = QVector<unsigned>;
		auto *first = new ( view.gridStorage[0] ) Grid;
		auto *second = new ( view.gridStorage[1] ) Grid;
		for ( unsigned i = 0; i < 4; ++i )
		{
			first->AddToTail( i );
			second->AddToTail( i + 4 );
		}
		view.m_gooTexture = 8;
		const IntVector3D cell( 2, 4, 6 );
		auto draw = [&]() {
			CBatchGeometrySubmitter<CBatchGeometrySurfaceTexturePrivate> surfaces;
			CBatchGeometrySubmitter<CBatchGeometryQuadPrivate> outlines;
			for ( int side = 0; side < 6; ++side )
				view.DrawTexturedSquareXYShaded( Orientation_t( side ), cell, side * 0.125f, surfaces, outlines );
		};
		view.m_iEnabledGeometryTypes = 15;
		for ( int flags = 0; flags < 8; ++flags )
		for ( material = 0; material < 4; ++material )
		{
			light = ( flags & 1 ) != 0;
			portalable = ( flags & 2 ) != 0;
			goo = ( flags & 4 ) != 0;
			shading = 0xe4;
			draw();
		}
		Check( "materials", 0x9c71ed6du );
		goo = false;
		for ( shading = 0; shading < 256; ++shading )
		{
			material = shading % 4;
			draw();
		}
		Check( "corners", 0x68c914adu );
		view.m_iEnabledGeometryTypes = 33;
		draw();
		Check( "picking", 0x6b40df77u );
		view.m_iEnabledGeometryTypes = 65;
		draw();
		Check( "shadows", 0x9acdc742u );

		g_TestChamber.m_ivChamberSize = IntVector3D( 3, 4, 2 );
		g_TestChamber.voxels[0][2][0].drawDecorators = true;
		g_TestChamber.voxels[1][1][1].drawDecorators = true;
		g_TestChamber.voxels[2][3][0].drawDecorators = true;
		shading = 0x87;
		for ( unsigned pass = 0; pass < 128; ++pass )
		for ( int op = 0; op < 19; ++op )
		{
			g_nOpState = ViewportOperationState_t( op );
			view.m_iEnabledGeometryTypes = pass;
			light = ( op & 1 ) != 0;
			portalable = ( op & 2 ) != 0;
			goo = ( op & 4 ) != 0;
			material = op % 4;
			view.DrawOpaqueVoxels();
		}
		Check( "opaque", 0xaab254ddu );
		second->~Grid();
		first->~Grid();
		textures->~Map();
		viewport = nullptr;
	}
};

int main()
{
	EditorServiceProbe::Run();
	return valid ? 0 : 1;
}

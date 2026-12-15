#include "render_utils.h"
#include "utils.h"
#include "batchgeometry.h"

void glLoadName( unsigned );
void glPushMatrix();
void glPopMatrix();
void glEnable( int );
void glDisable( int );
void glPushName( unsigned );
void glPopName();
void glVertex3f( float, float, float );
void glEnd();

static_assert( offsetof( CQP2EditorViewport, m_gooTexture ) == 0x298 &&
	offsetof( CQP2EditorViewport, gridStorage ) == 0x29c, "Win32 voxel textures" );

namespace
{
	const auto pickPass = GeometryTypeFlag_t( 32 );
	const auto shadowPass = GeometryTypeFlag_t( 64 );

	// Packed Win32 colors in +X, +Y, +Z, -X, -Y, -Z order.
	const unsigned walls[2][6] = {
		{ 0xffa8a9a9, 0xffc8cac9, 0xffedefee, 0xffa8a9a9, 0xffc8cac9, 0xff8e9291 },
		{ 0xffb2b4b3, 0xffcdcfce, 0xfff1f3f2, 0xffb2b4b3, 0xffcdcfce, 0xff969997 }
	};
	const unsigned selected[2][6] = {
		{ 0xff9bb4bd, 0xff9bb4bd, 0xffa0b3be, 0xff9bb4bd, 0xff9bb4bd, 0xff9bb4bd },
		{ 0xffa1bbc3, 0xffa2b5c2, 0xfff1f3f2, 0xffa1bbc3, 0xffa2b5c2, 0xffa1bbc3 }
	};

	QColor CenterColor( const QColor ( &colors )[5] )
	{
		unsigned rgba = 0;
		for ( int shift = 0; shift < 32; shift += 8 )
		{
			unsigned sum = 0;
			for ( int i = 0; i < 4; ++i ) sum += ( colors[i].rgba >> shift ) & 255;
			rgba |= ( sum / 4 ) << shift;
		}
		return QColor( rgba );
	}
}

void CQP2EditorViewport::DrawTexturedSquareXYShaded( Orientation_t side, const IntVector3D &cell, float fade,
	CBatchGeometrySubmitter<CBatchGeometrySurfaceTexturePrivate> &surfaces,
	CBatchGeometrySubmitter<CBatchGeometryQuadPrivate> &outlines )
{
	IntVector3D x, y;
	GetXYonPlane( side, x, y );
	if ( IsGeometryEnabled( shadowPass ) )
	{
		const auto normal = FaceNormal( side ).ToQVector3D();
		const auto center = AddCenterVoxelOffset( cell.ToQVector3D() ) - normal * 0.5f;
		const auto u = x.ToQVector3D() * 0.5f, v = y.ToQVector3D() * 0.5f;
		DrawAABB( center - u - v, center + u + v - normal * 0.15f, QColor( 32, side * 32, 32, 255 ), 63 );
		return;
	}

	QVector3D points[4];
	auto initFace = [&]() {
		const auto p = GetQuadStartPosition( x, y, cell, side ).ToQVector3D();
		InitQuad( x, y, p.x(), p.y() + 1, p.x() + 1, p.y(), p.z(), points );
	};
	if ( IsGeometryEnabled( pickPass ) )
	{
		initFace();
		glPushName( side );
		glPushName( cell.x() );
		glPushName( cell.y() );
		glPushName( cell.z() );
		glBegin( 0x44415551, 1 );
		for ( const auto &p : points ) glVertex3f( p.x(), p.y(), p.z() );
		glEnd();
		for ( int i = 0; i < 4; ++i ) glPopName();
		return;
	}

	const bool portalable = g_TestChamber.IsPortalableSide( cell, side );
	unsigned material;
	bool light;
	g_TestChamber.GetMaterial( cell, side, material, light );
	int texture;
	if ( g_TestChamber.IsGoo( cell ) ) texture = m_gooTexture;
	else
	{
		const auto &grid = *reinterpret_cast<const QVector<unsigned> *>( gridStorage[portalable ? 0 : 1] );
		if ( material >= unsigned( grid.Count() ) ) return;
		texture = grid[material];
	}

	const auto color = SetSurfaceColor( cell, side, QColor( selected[light][side] ), QColor( walls[light][side] ), portalable );
	const QColor shades[] = { color, color.lighter( 95 ), color.lighter( 88 ), color.lighter( 72 ) };
	initFace();
	// Cached corners start at bottom left. The texture starts at top left.
	int bottomLeft, bottomRight, topRight, topLeft;
	g_TestChamber.GetCachedVertexShading( cell, side, bottomLeft, bottomRight, topRight, topLeft );
	QColor colors[5] = { shades[topLeft], shades[bottomLeft], shades[bottomRight], shades[topRight] };
	colors[4] = CenterColor( colors );
	const float uv[4][2] = { {0,0}, {0,1}, {1,1}, {1,0} };
	surfaces->AddQuad( points, colors, uv, texture );
	DrawOutline( cell, side, fade, outlines );
}

void CQP2EditorViewport::DrawOpaqueVoxels()
{
	if ( !IsGeometryEnabled( GeometryTypeFlag_t( 1 ) ) || IsGeometryEnabled( GeometryTypeFlag_t( 16 ) ) ) return;
	if ( IsGeometryEnabled( pickPass ) && ( g_nOpState == VWPT_DRAG_ITEM_HANDLE || g_nOpState == VWPT_DRAG_EXTRUDE ) )
		return;

	const auto size = g_TestChamber.m_ivChamberSize;
	// Destruction submits the outlines first and then the textured faces.
	CBatchGeometrySubmitter<CBatchGeometrySurfaceTexturePrivate> surfaces;
	CBatchGeometrySubmitter<CBatchGeometryQuadPrivate> outlines;
	const int blend = 0x444e4c42;
	glLoadName( RENDER_NAME_SURFACE );
	glPushMatrix();
	glEnable( blend );
	for ( int x = 0; x < size.x(); ++x )
	for ( int y = 0; y < size.y(); ++y )
	for ( int z = 0; z < size.z(); ++z )
	{
		if ( !g_TestChamber.voxels[x][y][z].drawDecorators ) continue;
		const IntVector3D cell( x, y, z );
		for ( int i = 0; i < ORIENTATION_COUNT; ++i )
		{
			const auto side = Orientation_t( i );
			float fade = 1;
			if ( IsSurfaceVisible( cell, side, &fade ) )
				DrawTexturedSquareXYShaded( side, cell, fade, surfaces, outlines );
			else
				DrawBackfaceSelection( cell, side );
		}
	}
	glDisable( blend );
	glPopMatrix();
}

#include "render_utils.h"
#include "utils.h"
#include "batchgeometry.h"

static_assert( offsetof( CQP2EditorViewport, m_ambientFloor ) == 0x3a3 &&
	offsetof( CQP2EditorViewport, m_ambientWalls ) == 0x3a4, "Win32 ambient shading settings" );

void CQP2EditorViewport::VertexShading( const IntVector3D &cell, Orientation_t side,
	int &bottomLeft, int &bottomRight, int &topRight, int &topLeft )
{
	bottomLeft = bottomRight = topRight = topLeft = 0;
	const bool floor = side == ORIENTATION_Z_POS;
	if ( side < 0 || side >= ORIENTATION_Z_NEG ) return;
	if ( floor ? !m_ambientFloor : !m_ambientWalls ) return;

	IntVector3D x, y;
	GetXYonPlane( side, x, y );
	const int height = g_TestChamber.m_ivChamberSize.z();
	if ( floor )
	{
		// Floor corners accumulate occlusion from this layer and, away
		// from the ceiling, the layer immediately above.
		const int layers = cell.z() < height - 2 ? 2 : 1;
		for ( int layer = 0; layer < layers; ++layer )
		{
			const auto p = cell + IntVector3D( 0, 0, layer );
			if ( layer && g_TestChamber.IsSolid( p ) )
			{
				++bottomLeft; ++bottomRight; ++topRight; ++topLeft;
			}
			if ( g_TestChamber.IsSolid( p - x ) ) { ++bottomLeft; ++topLeft; }
			if ( g_TestChamber.IsSolid( p - y ) ) { ++bottomLeft; ++bottomRight; }
			if ( g_TestChamber.IsSolid( p + x ) ) { ++bottomRight; ++topRight; }
			if ( g_TestChamber.IsSolid( p + y ) ) { ++topLeft; ++topRight; }
			if ( g_TestChamber.IsSolid( p - x - y ) ) ++bottomLeft;
			if ( g_TestChamber.IsSolid( p + x - y ) ) ++bottomRight;
			if ( g_TestChamber.IsSolid( p + x + y ) ) ++topRight;
			if ( g_TestChamber.IsSolid( p - x + y ) ) ++topLeft;
		}
	}
	else
	{
		// On a wall the cell directly above counts twice. The cell
		// directly below contributes nothing.
		if ( g_TestChamber.IsSolid( cell - x ) ) { ++bottomLeft; ++topLeft; }
		if ( g_TestChamber.IsSolid( cell + x ) ) { ++bottomRight; ++topRight; }
		if ( g_TestChamber.IsSolid( cell + y ) ) { topLeft += 2; topRight += 2; }
		if ( g_TestChamber.IsSolid( cell - x - y ) ) ++bottomLeft;
		if ( g_TestChamber.IsSolid( cell + x - y ) ) ++bottomRight;
		if ( g_TestChamber.IsSolid( cell - x + y ) ) ++topLeft;
		if ( g_TestChamber.IsSolid( cell + x + y ) ) ++topRight;
		if ( cell.z() == height - 1 ) topLeft = topRight = 0;
	}

	if ( bottomLeft > 3 ) bottomLeft = 3;
	if ( bottomRight > 3 ) bottomRight = 3;
	if ( topRight > 3 ) topRight = 3;
	if ( topLeft > 3 ) topLeft = 3;
}

void CQP2EditorViewport::DrawOutline( const IntVector3D &cell, Orientation_t side, float fade,
	CBatchGeometrySubmitter<CBatchGeometryQuadPrivate> &batch )
{
	if ( IsGeometryEnabled( GeometryTypeFlag_t( 32 ) ) || IsGeometryEnabled( GeometryTypeFlag_t( 64 ) ) ||
		g_TestChamber.IsSolid( cell ) ) return;

	IntVector3D x, y;
	GetXYonPlane( side, x, y );
	const auto normal = FaceNormal( side );
	const IntVector3D edges[] = { -x, -y, x, y };
	const auto p = GetQuadStartPosition( x, y, cell, side ).ToQVector3D();
	QVector3D corners[4];
	InitQuad( x, y, p.x(), p.y() + 1, p.x() + 1, p.y(), p.z(), corners );

	const auto light = QVector3D( 1, 2, 3 ).normalized();
	const float width = 0.15f, bevel = width * 0.8f;
	for ( int i = 0; i < 4; ++i )
	{
		const auto &edge = edges[i];
		const auto adjacent = cell + edge;
		if ( !g_TestChamber.IsSolid( adjacent ) || !g_TestChamber.IsSolid( adjacent - normal ) ) continue;

		// At an open joint, shorten the strip by reversing its tangent offset.
		// Only the trailing end checks the neighboring cell in the face plane.
		const auto tangent = IntVector3D::crossProduct( edge, normal );
		const auto base = edge - normal;
		const auto &a = corners[i], &b = corners[( i + 1 ) % 4];
		auto end = [&]( const QVector3D &corner, const IntVector3D &along, bool trailing,
			QVector3D &inner, QVector3D &outer ) {
			const auto offset = ( base + along ).ToQVector3D();
			inner = corner + offset * bevel;
			outer = corner + offset * width;
			if ( !g_TestChamber.IsSolid( cell + along - normal ) ||
				!g_TestChamber.IsSolid( adjacent - normal + along ) ||
				( trailing && !g_TestChamber.IsSolid( cell + along ) ) )
			{
				inner = inner - along.ToQVector3D() * ( bevel * 2 );
				outer = outer - along.ToQVector3D() * ( width * 2 );
			}
		};
		QVector3D innerA, innerB, outerA, outerB;
		end( a, tangent, false, innerA, outerA );
		end( b, -tangent, true, innerB, outerB );

		// The unfaded bevel area scales the lighting. Keep the cross product unnormalized.
		const auto face = QVector3D::crossProduct( innerB - innerA, a - innerA );
		const float intensity = QVector3D::dotProduct( face, light );
		const auto shade = QColor( 0xff808381 ).lighter( int( 100 - ( 1 - intensity ) * 0.5f * 35 ) );
		innerA = outerA - ( outerA - innerA ) * fade;
		innerB = outerB - ( outerB - innerB ) * fade;
		const QVector3D lip[] = { innerA - ( innerA - a ) * fade, innerA, innerB, innerB - ( innerB - b ) * fade };
		const QVector3D rim[] = { innerA, outerA, outerB, innerB };
		const QColor dark( 0xff414240 );
		batch->AddQuad( lip, shade, shade );
		batch->AddQuad( rim, dark, dark );
	}
}

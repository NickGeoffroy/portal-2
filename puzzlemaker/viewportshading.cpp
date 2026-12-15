#include "render_utils.h"
#include "utils.h"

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

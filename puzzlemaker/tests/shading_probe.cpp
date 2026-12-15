#include "drawing_trace.h"
#include "../batchgeometry.h"

CCarat::CCarat() = default;
CQP2EditorViewport *GetViewport() { return nullptr; }
static const IntVector3D normals[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
static const IntVector3D cell( 2, 4, 6 );
static IntVector3D axisX, axisY, normal;
static unsigned mask;
static bool outline;

void GetXYonPlane( Orientation_t side, IntVector3D &x, IntVector3D &y )
{
	y = side == ORIENTATION_Z_POS ? normals[1] : side == ORIENTATION_Z_NEG ? normals[4] : normals[2];
	x = IntVector3D::crossProduct( y, normals[side] );
}

bool CVoxelTestChamber::IsSolid( const IntVector3D &p )
{
	const auto delta = p - cell;
	const int u = IntVector3D::dotProduct( axisX, delta ), v = IntVector3D::dotProduct( axisY, delta );
	const int layer = IntVector3D::dotProduct( normal, delta );
	const int index = 4 + u + v * 3;
	int bit;
	if ( outline )
	{
		// Four adjacent cells plus the center and the eight cells around the back face.
		if ( layer == 0 ) bit = !u && !v ? 0 : u ? 2 + u : 3 + v;
		else bit = 5 + index - ( index > 4 );
		valid &= layer == 0 ? abs( u ) + abs( v ) <= 1 : layer == -1 && index != 4;
	}
	else
	{
		// Eight neighbors in the face plane and nine possible cells above a floor.
		bit = layer == 0 ? index - ( index > 4 ) : 8 + index;
		valid &= layer == 0 ? index != 4 : layer == 1 && normal.z() == 1;
	}
	valid &= abs( u ) <= 1 && abs( v ) <= 1 && bit >= 0 && bit < 17;
	return ( mask & ( 1u << bit ) ) != 0;
}

IntVector3D GetQuadStartPosition( const IntVector3D &x, const IntVector3D &y, const IntVector3D &p, Orientation_t side )
{
	valid &= x == axisX && y == axisY && p == cell && normals[side] == normal;
	return IntVector3D( 2, 4, 6 );
}
void InitQuad( const IntVector3D &x, const IntVector3D &y, float left, float bottom,
	float right, float top, float depth, QVector3D *points )
{
	for ( int i = 0; i < 4; ++i )
		points[i] = x.ToQVector3D() * ( i < 2 ? left : right ) + y.ToQVector3D() * ( i == 1 || i == 2 ? top : bottom )
			+ normal.ToQVector3D() * depth;
}
QColor QColor::lighter( int factor ) const
{
	Word( rgba ); Word( factor );
	return QColor( rgba ^ unsigned( factor ) );
}

class BatchGeometryProbe
{
public:
	static void Record( CBatchGeometrySubmitter<CBatchGeometryQuadPrivate> &batch )
	{
		auto &list = batch->lists[0];
		Word( list.Count() );
		valid &= list.Count() <= 8 && list.Count() % 2 == 0;
		for ( int i = 0; i < list.Count(); ++i )
		{
			for ( const auto &p : list[i].positions )
				for ( float f : p.v )
				{
					unsigned bits;
					memcpy( &bits, &f, sizeof( bits ) );
					Word( bits );
				}
			for ( const auto &color : list[i].colors ) Word( color.rgba );
		}
		list.RemoveAll();
	}
};

struct EditorServiceProbe
{
	static void Run()
	{
		// Win32 traces in orientation order, +X, +Y, +Z, -X, -Y, -Z.
		const unsigned shading[] = { 0xd59a27c5, 0xd59a27c5, 0x7fbd2e85, 0xd59a27c5, 0xd59a27c5, 0x52965dc5 };
		const unsigned outlines[] = { 0xbd958525, 0x1e55e495, 0xbc020b3d, 0x9a8fb21d, 0x72027f9d, 0x301b7ca5 };
		CQP2EditorViewport view{};
		for ( int i = 0; i < 6; ++i )
		{
			const auto side = Orientation_t( i );
			normal = normals[i];
			GetXYonPlane( side, axisX, axisY );
			outline = false;
			for ( int height = 7; height <= 9; ++height )
			{
				g_TestChamber.m_ivChamberSize = IntVector3D( 8, 8, height );
				for ( int flags = 0; flags < 4; ++flags )
				{
					view.m_ambientFloor = ( flags & 1 ) != 0;
					view.m_ambientWalls = ( flags & 2 ) != 0;
					const unsigned limit = side == ORIENTATION_Z_POS && height == 9 ? 1u << 17 : 1u << 8;
					for ( mask = 0; mask < limit; ++mask )
					{
						int a = -1, b = -1, c = -1, d = -1;
						view.VertexShading( cell, side, a, b, c, d );
						Word( a ); Word( b ); Word( c ); Word( d );
					}
				}
			}
			Check( "shading", shading[i] );

			outline = true;
			CBatchGeometrySubmitter<CBatchGeometryQuadPrivate> batch;
			for ( int pass = 0; pass < 3; ++pass )
			{
				view.m_iEnabledGeometryTypes = pass == 0 ? 8 : pass == 1 ? 32 : 64;
				const float fades[] = { 0, 0.375f, 1 };
				for ( float fade : fades )
				for ( mask = 0; mask < 8192; ++mask )
				{
					view.DrawOutline( cell, side, fade, batch );
					BatchGeometryProbe::Record( batch );
				}
			}
			Check( "outline", outlines[i] );
		}
	}
};

int main()
{
	EditorServiceProbe::Run();
	return valid ? 0 : 1;
}

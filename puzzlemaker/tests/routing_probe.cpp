#include "../antline_routing.h"
#include <stdio.h>

// Call the supplied connection implementation alongside the new helpers.
int GetAntLineDirectionIndexToNeighborFromDir( AntLineNode_t *, Orientation_t );
bool CanCrossNode( const IntVector3D &, AntLineNode_t *, AntLineNode_t * );

static bool routing;
bool GetRoutingTestAxes( Orientation_t side, IntVector3D &x, IntVector3D &y )
{
	if ( !routing ) return false;
	const IntVector3D normals[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
	x = normals[( side + 1 ) % 6];
	y = normals[( side + 5 ) % 6];
	return true;
}

static void CheckRoute( bool ok, int line )
{
	if ( ok ) return;
	fprintf( stderr, "Antline reference mismatch on line %d\n", line );
	abort();
}
#define CHECK_ROUTE( expr ) CheckRoute( (expr), __LINE__ )

class AntLineRoutingProbe
{
	enum { Width = 5, Size = Width * Width };
	CEditorItemConnectionAntLine line;
	AntLineNode_t nodes[Size] = {};
	AntLineSurface_t surfaces[2];

	int Index( const AntLineNode_t *node ) const { return node ? int( node - nodes ) : -1; }

public:
	AntLineRoutingProbe( Orientation_t side, int fold, int blocked )
	{
		IntVector3D x, y;
		GetXYonPlane( side, x, y );
		surfaces[0].m_side = side;
		surfaces[1].m_side = !fold ? side : NormalSurface( fold > 0 ? x : -x );
		for ( int i = 0; i < Size; ++i )
		{
			auto &node = nodes[i];
			int col = i % Width, row = i / Width;
			node.m_pParentSurface = &surfaces[col > 2];
			node.m_nCost = INT_MAX;
			node.m_fromDir = INVALID_ORIENTATION;
			node.m_bAntLineX = col == 2 && ( blocked & 1 );
			node.m_bAntLineY = row == 2 && ( blocked & 2 );
			// Match each edge to the local axes on the folded half.
			IntVector3D u, v;
			GetXYonPlane( node.m_pParentSurface->m_side, u, v );
			const IntVector3D dirs[] = { u, v, -u, -v };
			const auto right = col <= 2 || !fold ? x :
				( fold > 0 ? -AntLineRouting::Normal( side ) : AntLineRouting::Normal( side ) );
			for ( int d = 0; d < 4; ++d )
			{
				if ( dirs[d] == right && col + 1 < Width ) node.m_neighborNodes[d] = &nodes[i+1];
				if ( dirs[d] == -right && col ) node.m_neighborNodes[d] = &nodes[i-1];
				if ( dirs[d] == y && row + 1 < Width ) node.m_neighborNodes[d] = &nodes[i+Width];
				if ( dirs[d] == -y && row ) node.m_neighborNodes[d] = &nodes[i-Width];
			}
		}
		nodes[0].m_nCost = 0;
		nodes[0].m_fromDir = NormalSurface( x );
		line.m_nCurrentQueueIndex = line.m_nIteration = 0;
		line.m_queueVector.AddToTail();
		line.m_queueVector[0].AddToTail( nodes );
	}

	bool Step( AntLineRoutingProbe &candidate )
	{
		line.FloodMap();
		auto &other = candidate.line;
		AntLineRouting::FloodMap( other.m_queueVector, other.m_nCurrentQueueIndex, other.m_nIteration, other.m_bDoneFloodMap );
		CHECK_ROUTE( line.IsReady() == other.IsReady() );
		CHECK_ROUTE( line.m_nIteration == other.m_nIteration && line.m_nIteration <= Size * 4 );
		CHECK_ROUTE( line.m_nCurrentQueueIndex == other.m_nCurrentQueueIndex );
		CHECK_ROUTE( line.m_queueVector.Count() == other.m_queueVector.Count() );
		for ( int i = 0; i < line.m_queueVector.Count(); ++i )
		{
			auto &a = line.m_queueVector[i], &b = other.m_queueVector[i];
			CHECK_ROUTE( a.Count() == b.Count() );
			for ( int j = 0; j < a.Count(); ++j ) CHECK_ROUTE( Index( a[j] ) == candidate.Index( b[j] ) );
		}
		for ( int i = 0; i < Size; ++i )
		{
			const auto &a = nodes[i], &b = candidate.nodes[i];
			CHECK_ROUTE( a.m_bProcessed == b.m_bProcessed && a.m_nCost == b.m_nCost && a.m_fromDir == b.m_fromDir );
			CHECK_ROUTE( Index( a.m_pFrom ) == candidate.Index( b.m_pFrom ) );
		}
		if ( line.IsReady() ) printf( "route %d steps, far cost %d\n", line.m_nIteration, nodes[Size-1].m_nCost );
		return !line.IsReady();
	}
};

void TestAntLineRouting()
{
	routing = true;
	int crossings = 0;
	for ( int s = 0; s < ORIENTATION_COUNT; ++s )
	{
		AntLineSurface_t surface = { Orientation_t( s ) };
		AntLineNode_t a = {}, b = {};
		a.m_pParentSurface = &surface;
		for ( int d = 0; d < ORIENTATION_COUNT; ++d )
		{
			const auto dir = Orientation_t( d );
			CHECK_ROUTE( AntLineRouting::NeighborIndex( a, dir ) == GetAntLineDirectionIndexToNeighborFromDir( &a, dir ) );
			for ( int t = 0; t < ORIENTATION_COUNT; ++t )
			{
				AntLineSurface_t adjacent = { Orientation_t( t ) };
				b.m_pParentSurface = &adjacent;
				for ( int mask = 0; mask < 16; ++mask )
				{
					a.m_bAntLineX = (mask & 1) != 0;
					a.m_bAntLineY = (mask & 2) != 0;
					b.m_bAntLineX = (mask & 4) != 0;
					b.m_bAntLineY = (mask & 8) != 0;
					auto v = AntLineRouting::Normal( dir );
					CHECK_ROUTE( AntLineRouting::CanCross( v, a, b ) == CanCrossNode( v, &a, &b ) );
					++crossings;
				}
			}
		}
		for ( int fold = -1; fold <= 1; ++fold )
			for ( int mask = 0; mask < 4; ++mask )
			{
				AntLineRoutingProbe original( surface.m_side, fold, mask ), candidate( surface.m_side, fold, mask );
				while ( original.Step( candidate ) ) {}
			}
	}
	printf( "compared %d crossings\n", crossings );
	routing = false;
}

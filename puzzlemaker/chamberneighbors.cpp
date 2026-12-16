#include "chambersurface.h"

void CVoxelTestChamber::NeighboringSurfaces()
{
	RunSurfacePass( &CVoxelTestChamber::LinkCellSurfaces, m_bDoneNeighboringSurfaces );
}

void CVoxelTestChamber::LinkCellSurfaces( const IntVector3D &pos )
{
	const auto &cell = GetVoxel( pos );
	if ( cell.m_bSolid ) return;
	for ( auto *surface : cell.surfaces )
	{
		if ( !surface ) continue;
		const auto side = surface->m_side;
		const IntVector3D normal = SurfaceNormal( side );
		const AntLineGrid grid( side );
		const IntVector3D directions[] = { grid.u, grid.v, -grid.u, -grid.v };
		IntVector3D adjacent[4];

		for ( int edge = 0; edge < 4; ++edge )
		{
			const IntVector3D &dir = directions[edge];
			const IntVector3D across = pos + dir;
			Orientation_t nextSide = side;
			if ( IsSolid( across ) )
			{
				// An inside corner turns onto a second face in the same cell.
				adjacent[edge] = pos;
				nextSide = NormalSurface( -dir );
			}
			else if ( !IsSolid( across - normal ) )
			{
				// Wrap around the exposed edge of the supporting solid.
				adjacent[edge] = across - normal;
				nextSide = NormalSurface( dir );
			}
			else adjacent[edge] = across;
			surface->neighbors[edge] = GetSurface( adjacent[edge], nextSide );
		}

		if ( !surface->HasAntLineNodes() ) continue;
		const int size = AntLineGrid::Size;
		for ( int u = 0; u < size; ++u )
		for ( int v = 0; v < size; ++v )
		{
			auto &node = surface->nodes[u][v];
			const int x[] = { u + 1, u, u - 1, u };
			const int y[] = { v, v + 1, v, v - 1 };
			for ( int edge = 0; edge < 4; ++edge )
			{
				auto *&link = node.m_neighborNodes[edge];
				if ( unsigned( x[edge] ) < size && unsigned( y[edge] ) < size )
				{
					link = &surface->nodes[x[edge]][y[edge]];
					continue;
				}

				auto *next = surface->neighbors[edge];
				link = nullptr;
				if ( !next || !next->HasAntLineNodes() ) continue;
				if ( next->m_side == side )
				{
					link = &next->nodes[( x[edge] + size ) % size][( y[edge] + size ) % size];
					continue;
				}

				// Move half a grid step on each face to find the node across the fold.
				const IntVector3D turn = SurfaceNormal( next->m_side );
				const IntVector3D delta = turn == -directions[edge] ? normal - turn : turn - normal;
				const QVector3D point = node.m_vPos + delta.ToQVector3D() * ( 0.5f / size );
				link = GetAntLineNode( adjacent[edge], next->m_side, point );
			}
		}
	}
}

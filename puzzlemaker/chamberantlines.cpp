#include "chambersurface.h"
#include "batchgeometry.h"

void glEnable( int );
void glDisable( int );

namespace
{
	QColor NodeColor( const AntLineNode_t &node, int maxCost )
	{
		if ( node.m_bAntLineX || node.m_bAntLineY ) return QColor( 0x40ff0000u );
		if ( !maxCost ) return QColor( 0, 0, 0, 64 );
		float cost = clamp( float( node.m_nCost ) / maxCost, 0.f, 1.f );
		return QColor( int( cost * 255 ), int( ( 1 - cost ) * 255 ), 0, 64 );
	}
}

void CVoxelTestChamber::RenderAntLineMap()
{
	if ( !( GetViewport()->m_iEnabledGeometryTypes & 8 ) || !IsAntLineMapReady() ) return;
	glEnable( 0x444e4c42 );
	{
		CBatchGeometrySubmitter<CBatchGeometryQuadPrivate> quads;
		CBatchGeometrySubmitter<CBatchGeometryTrianglePrivate> triangles;
		const float radius = 0.05625f;
		for ( int x = 0; x < m_ivChamberSize.x(); ++x )
			for ( int y = 0; y < m_ivChamberSize.y(); ++y )
				for ( int z = 0; z < m_ivChamberSize.z(); ++z )
				{
					const auto &cell = voxels[x][y][z];
					if ( cell.m_bSolid ) continue;
					for ( auto *surface : cell.surfaces )
					{
						if ( !surface || !surface->HasAntLineNodes() ) continue;
						const auto normal = SurfaceNormal( surface->m_side );
						IntVector3D u, v;
						GetXYonPlane( surface->m_side, u, v );
						const auto dx = u.ToQVector3D() * radius;
						const auto dy = v.ToQVector3D() * radius;
						for ( int i = 0; i < AntLineGrid::Size; ++i )
							for ( int j = 0; j < AntLineGrid::Size; ++j )
							{
								const auto &node = surface->nodes[i][j];
								if ( !node.m_bProcessed ) continue;
								const auto center = node.m_vPos + normal.ToQVector3D() * 0.01f;
								if ( node.m_bAntLineX && node.m_bAntLineY )
								{
									QVector3D points[4] = { center+dy-dx, center-dy-dx, center-dy+dx, center+dy+dx };
									const QColor yellow( 0xff00ffffu );
									quads->AddQuad( points, yellow, yellow );
									continue;
								}
								if ( unsigned( node.m_fromDir ) >= ORIENTATION_COUNT ) continue;
								const auto dir = SurfaceNormal( node.m_fromDir );
								const auto forward = dir.ToQVector3D() * radius;
								const auto width = IntVector3D::crossProduct( dir, normal ).ToQVector3D() * radius;
								triangles->AddTriangle( center+forward, center-forward-width, center-forward+width,
									NodeColor( node, m_nMaxCost ) );
							}
					}
				}
	}
	glDisable( 0x444e4c42 );
}

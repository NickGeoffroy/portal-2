#include "chambersurface.h"

void VoxelSurface_t::Initialize( Orientation_t side, VoxelData_t *owner )
{
	m_side = side;
	voxel = owner;
	for ( auto &neighbor : neighbors ) neighbor = nullptr;
}

void CVoxelTestChamber::RunSurfacePass( void ( CVoxelTestChamber::*visit )( const IntVector3D & ), bool &done )
{
	// Yield only between complete cells. The next frame resumes at this cursor.
	while ( m_surfaceX < m_ivChamberSize.x() && CanUpdateAntLine() )
	{
		( this->*visit )( IntVector3D( m_surfaceX, m_surfaceY, m_surfaceZ ) );
		if ( ++m_surfaceZ < m_ivChamberSize.z() ) continue;
		m_surfaceZ = 0;
		if ( ++m_surfaceY < m_ivChamberSize.y() ) continue;
		m_surfaceY = 0;
		++m_surfaceX;
	}
	if ( m_surfaceX == m_ivChamberSize.x() )
	{
		m_surfaceX = 0;
		done = true;
	}
}

void CVoxelTestChamber::GenerateSurfaces()
{
	RunSurfacePass( &CVoxelTestChamber::GenerateCellSurfaces, m_bDoneGeneratingAntLineMap );
}

static void CreateNodeGrid( VoxelSurface_t &surface, const IntVector3D &corner )
{
	const AntLineGrid grid( surface.m_side );
	const float step = 1.0f / grid.Size;
	surface.nodes.SetCount( grid.Size );
	for ( int i = 0; i < grid.Size; ++i )
	{
		auto &row = surface.nodes[i];
		row.SetCount( grid.Size );
		for ( int j = 0; j < grid.Size; ++j )
		{
			row[j].m_pParentSurface = &surface;
			row[j].m_vPos = corner.ToQVector3D() + grid.u.ToQVector3D() * ( ( i + 0.5f ) * step ) +
				grid.v.ToQVector3D() * ( ( j + 0.5f ) * step );
		}
	}
}

void CVoxelTestChamber::GenerateCellSurfaces( const IntVector3D &pos )
{
	VoxelData_t &cell = GetVoxel( pos );
	for ( int i = 0; i < ORIENTATION_COUNT; ++i )
	{
		const auto side = Orientation_t( i );
		const IntVector3D normal = SurfaceNormal( side );
		auto *&surface = cell.surfaces[i];
		if ( cell.m_bSolid || !IsSolid( pos - normal ) )
		{
			delete surface;
			surface = nullptr;
			continue;
		}

		++m_surfaceCount;
		if ( !surface ) surface = new VoxelSurface_t;
		surface->Initialize( side, &cell );
		if ( cell.m_gooState != GOO_NONE )
		{
			surface->nodes.Purge();
			continue;
		}

		// Coordinates survive a rebuild. Occupancy and links depend on the current items.
		if ( !surface->HasAntLineNodes() )
			CreateNodeGrid( *surface, IsPositiveNormal( normal ) ? pos : pos - normal );
		surface->ResetAntLineTempData();
		for ( int u = 0; u < AntLineGrid::Size; ++u )
		for ( int v = 0; v < AntLineGrid::Size; ++v )
		{
			auto &node = surface->nodes[u][v];
			for ( auto &neighbor : node.m_neighborNodes ) neighbor = nullptr;
			node.m_bAntLineX = node.m_bAntLineY = !IsValidAntLinePosition( pos, side, node.m_vPos );
		}
	}
}

#include "itemVMFExport.h"
#include "antline_texture_manager.h"

static_assert( offsetof( CVoxelTestChamber, m_bAntLineNeedsUpdate ) == 0x413498 &&
	offsetof( CVoxelTestChamber, m_surfaceX ) == 0x41349c &&
	offsetof( CVoxelTestChamber, m_antLineTime ) == 0x4134b0 &&
	offsetof( CVoxelTestChamber, m_antLineFrames ) == 0x4134bc, "Win32 surface generation state" );

void CVoxelTestChamber::UpdateVoxelCachedData()
{
	CQP2EditorViewport *view = GetViewport();
	for ( int x = 0; x < m_ivChamberSize.x(); ++x )
	for ( int y = 0; y < m_ivChamberSize.y(); ++y )
	for ( int z = 0; z < m_ivChamberSize.z(); ++z )
	{
		VoxelData_t &cell = voxels[x][y][z];
		cell.drawDecorators = 0;
		memset( cell.vertexShading, 0, sizeof( cell.vertexShading ) );
		if ( cell.m_bSolid ) continue;

		const IntVector3D pos( x, y, z );
		for ( int i = 0; i < ORIENTATION_COUNT; ++i )
		{
			const Orientation_t side = Orientation_t( i );
			if ( !IsSolid( pos - SurfaceNormal( side ) ) ) continue;
			cell.drawDecorators |= 1 << i;

			int a, b, c, d;
			view->VertexShading( pos, side, a, b, c, d );
			cell.vertexShading[i] = static_cast<unsigned char>( a | ( b << 2 ) | ( c << 4 ) | ( d << 6 ) );
		}
	}
}

void CVoxelTestChamber::AntLineNeedsUpdate()
{
	m_bAntLineNeedsUpdate = true;
	m_bDoneGeneratingAntLineMap = m_bDoneNeighboringSurfaces = false;
	m_surfaceX = m_surfaceY = m_surfaceZ = 0;
	m_antLineTime = 0;
	m_surfaceCount = m_antLineFrames = 0;
	GetAntLineTextureManager()->ResetIndicatorSignage();
	g_ItemManager.m_bConnectionsNeedUpdating = true;
}

bool CVoxelTestChamber::IsAntLineMapReady() const
{
	return m_bDoneGeneratingAntLineMap && m_bDoneNeighboringSurfaces;
}

void CVoxelTestChamber::UpdateAntLineSurfaceTopology()
{
	++m_antLineFrames;
	if ( !m_bDoneGeneratingAntLineMap )
		GenerateSurfaces();
	else if ( !m_bDoneNeighboringSurfaces )
		NeighboringSurfaces();
}

void CVoxelTestChamber::FrameUpdate()
{
	UpdateAntLineSurfaceTopology();
	UpdateCachedExportLimit();
}

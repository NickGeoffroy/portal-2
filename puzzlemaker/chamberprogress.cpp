#include "chambersurface.h"
#include "tier0/platform.h"

extern double g_flCurTime, g_flDeltaTime;
double g_antLineLastUpdateTime = -1.0;
double g_antLineStartUpdateTime = 0.0;

bool CVoxelTestChamber::CanUpdateAntLine()
{
	// Generation, linking and path searches share one budget per editor frame.
	if ( g_antLineLastUpdateTime != g_flCurTime )
	{
		g_antLineLastUpdateTime = g_flCurTime;
		g_antLineStartUpdateTime = Plat_FloatTime();
	}
	const double share = g_flDeltaTime * 0.3f;
	return Plat_FloatTime() - g_antLineStartUpdateTime < ( share > 0.01 ? share : 0.01 );
}

void VoxelSurface_t::ResetAntLineTempData()
{
	for ( int i = 0; i < nodes.Count(); ++i )
	for ( int j = 0; j < nodes[i].Count(); ++j )
	{
		auto &node = nodes[i][j];
		node.m_nCost = INT_MAX;
		node.m_bProcessed = false;
		node.m_fromDir = INVALID_ORIENTATION;
		node.m_pFrom = nullptr;
	}
}

void CVoxelTestChamber::ResetAntLineTempData()
{
	for ( int x = 0; x < m_ivChamberSize.x(); ++x )
	for ( int y = 0; y < m_ivChamberSize.y(); ++y )
	for ( int z = 0; z < m_ivChamberSize.z(); ++z )
	{
		auto &cell = voxels[x][y][z];
		if ( cell.m_bSolid ) continue;
		for ( auto *surface : cell.surfaces )
			if ( surface ) surface->ResetAntLineTempData();
	}
}

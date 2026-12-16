#include "exportplane.h"

bool CVoxelTestChamber::IsInSelection( const IntVector3D &pos )
{
	return pos >= m_carat.GetMins() && pos <= m_carat.GetMaxs();
}

bool CVoxelTestChamber::IsInSelectionBoundary( const IntVector3D &pos, Orientation_t side )
{
	if ( !IsInSelection( pos ) ) return false;
	switch ( side )
	{
	case ORIENTATION_X_POS: return pos.x() == m_carat.GetMins().x();
	case ORIENTATION_Y_POS: return pos.y() == m_carat.GetMins().y();
	case ORIENTATION_Z_POS: return pos.z() == m_carat.GetMins().z();
	case ORIENTATION_X_NEG: return pos.x() == m_carat.GetMaxs().x();
	case ORIENTATION_Y_NEG: return pos.y() == m_carat.GetMaxs().y();
	case ORIENTATION_Z_NEG: return pos.z() == m_carat.GetMaxs().z();
	default: return false;
	}
}

bool CVoxelTestChamber::IsAtCurrentCarat( const IntVector3D &pos )
{
	return pos == m_carat.GetCurrentCarat().m_ivVoxelPos;
}

bool CVoxelTestChamber::IsSelectingEverything()
{
	return m_carat.GetMins() == IntVector3D( 0, 0, 0 ) &&
		m_carat.GetMaxs() == m_ivChamberSize - IntVector3D( 1, 1, 1 ) && !m_carat.IsSurfaceSelection();
}

bool CVoxelTestChamber::IsSelectionAllSolid()
{
	const IntVector3D &low = m_carat.GetMins(), &high = m_carat.GetMaxs();
	for ( int x = low.x(); x <= high.x(); ++x )
	for ( int y = low.y(); y <= high.y(); ++y )
	for ( int z = low.z(); z <= high.z(); ++z )
		if ( !IsSolid( IntVector3D( x, y, z ) ) ) return false;
	return true;
}

float CVoxelTestChamber::SelectionSolidity()
{
	const IntVector3D &low = m_carat.GetMins(), &high = m_carat.GetMaxs();
	int solid = 0, total = 0;
	for ( int x = low.x(); x <= high.x(); ++x )
	for ( int y = low.y(); y <= high.y(); ++y )
	for ( int z = low.z(); z <= high.z(); ++z )
	{
		if ( voxels[x][y][z].m_bSolid ) ++solid;
		++total;
	}
	return float( solid ) / total;
}

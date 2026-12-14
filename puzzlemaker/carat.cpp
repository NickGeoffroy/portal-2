#include "carat.h"
#include <limits.h>

CCarat::CCarat() : m_start(), m_current(), m_bSurfaceSelection( true ), m_bNeedsRecomputeBounds( false ) {}

void CCarat::SetCurrentCarat( const CaratData_t &current )
{
	m_current = current;
	m_bNeedsRecomputeBounds = true;
}

void CCarat::SetStartCarat( const CaratData_t &start )
{
	m_start = start;
	m_bNeedsRecomputeBounds = true;
}

const CaratData_t &CCarat::GetCurrentCarat() { RecomputeCaratBounds(); return m_current; }
const CaratData_t &CCarat::GetStartCarat() { RecomputeCaratBounds(); return m_start; }
const IntVector3D &CCarat::GetMins() { RecomputeCaratBounds(); return m_ivMins; }
const IntVector3D &CCarat::GetMaxs() { RecomputeCaratBounds(); return m_ivMaxs; }
bool CCarat::IsSurfaceSelection() { RecomputeCaratBounds(); return m_bSurfaceSelection; }

bool CCarat::IsValid()
{
	RecomputeCaratBounds();
	const IntVector3D invalid( -INT_MAX, -INT_MAX, -INT_MAX );
	return m_ivMins != invalid || m_ivMaxs != invalid;
}

void CCarat::RecomputeCaratBounds()
{
	if ( !m_bNeedsRecomputeBounds )
		return;

	const IntVector3D &a = m_start.m_ivVoxelPos, &b = m_current.m_ivVoxelPos;
	const int start[] = { a.x(), a.y(), a.z() };
	const int end[] = { b.x(), b.y(), b.z() };
	int low[3], high[3];
	m_bSurfaceSelection = false;
	for ( int axis = 0; axis < 3; ++axis )
	{
		const bool forward = start[axis] < end[axis];
		low[axis] = forward ? start[axis] : end[axis];
		high[axis] = forward ? end[axis] : start[axis];
		if ( low[axis] == high[axis] )
		{
			// A drag on one face stays on that surface until it crosses a cell.
			if ( m_start.m_planeSide == m_current.m_planeSide && m_start.m_planeSide % 3 == axis )
				m_bSurfaceSelection = true;
			continue;
		}

		// Exclude an endpoint voxel if its selected face lies outside the span.
		if ( ( forward ? m_start : m_current ).m_planeSide == axis + 3 )
			++low[axis];
		if ( ( forward ? m_current : m_start ).m_planeSide == axis )
			--high[axis];
	}
	m_ivMins.Init( low[0], low[1], low[2] );
	m_ivMaxs.Init( high[0], high[1], high[2] );
	m_bNeedsRecomputeBounds = false;
}

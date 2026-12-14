#pragma once
#include "intvector.h"

struct CaratData_t
{
	IntVector3D m_ivVoxelPos;
	int m_planeSide; // +X, +Y, +Z, -X, -Y, -Z
};

class CCarat
{
public:
	CCarat();
	void SetCurrentCarat( const CaratData_t &current );
	void SetStartCarat( const CaratData_t &start );
	const CaratData_t &GetCurrentCarat();
	const CaratData_t &GetStartCarat();
	const IntVector3D &GetMins();
	const IntVector3D &GetMaxs();
	bool IsSurfaceSelection();
	bool IsValid();
	void RecomputeCaratBounds();

private:
	CaratData_t m_start, m_current;
	IntVector3D m_ivMins, m_ivMaxs;
	bool m_bSurfaceSelection, m_bNeedsRecomputeBounds;
};

static_assert( sizeof( CaratData_t ) == 16 && sizeof( CCarat ) == 60, "Unexpected selection layout" );

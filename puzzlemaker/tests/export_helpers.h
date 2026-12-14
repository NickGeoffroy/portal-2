#pragma once
#include "../exportsolid.h"
#include "carat_helpers.h"
#include <stdio.h>

// Stand-ins for chamber services so the test runs without a map or game.
CVoxelTestChamber g_TestChamber;
unsigned CVoxelTestChamber::GetNextExportID() { static unsigned id = 0; return ++id; }
#ifndef TEST_VBSP_SIDE_COUNTS
int GetBrushSideCountFromSolid( CExportSolid *solid ) { return solid->m_bBeveled ? 12 : 6; }
#endif
Orientation_t NormalSurface( const IntVector3D &v )
{
	int a[] = { v.x(), v.y(), v.z() };
	for ( int i = 0; i < 3; ++i )
		if ( a[i] ) return Orientation_t( i + ( a[i] < 0 ? 3 : 0 ) );
	return INVALID_ORIENTATION;
}

QVector3D GetMins( const QVector3D &a, const QVector3D &b )
{
	QVector3D r;
	for ( int i = 0; i < 3; ++i ) r.v[i] = MIN( a.v[i], b.v[i] );
	return r;
}

QVector3D GetMaxs( const QVector3D &a, const QVector3D &b )
{
	QVector3D r;
	for ( int i = 0; i < 3; ++i ) r.v[i] = MAX( a.v[i], b.v[i] );
	return r;
}

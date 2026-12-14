#pragma once
#include "itemVMFExport.h"
#include <xmmintrin.h>

void glBegin( int, int );
void glEnd();
extern int g_glLineWidth;
void DrawLine( const QVector3D &, const QVector3D &, const QColor &, const QColor &, bool );
QVector3D AddCenterVoxelOffset( const QVector3D & );

inline void BeginBeamLines( int width, int count )
{
	g_glLineWidth = width;
	glBegin( width > 1 ? 0x44415551 : 0x454e494c, count );
}

inline float BeamDistance( const QVector3D &a, const QVector3D &b )
{
	float x = b.v[0] - a.v[0], y = b.v[1] - a.v[1], z = b.v[2] - a.v[2];
	return _mm_cvtss_f32( _mm_sqrt_ss( _mm_set_ss( x*x + y*y + z*z ) ) );
}

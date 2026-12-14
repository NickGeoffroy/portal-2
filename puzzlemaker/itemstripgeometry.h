#pragma once
#include "intvector.h"
#include <math.h>

// Light panels and bridges share the same four rows of sub-voxel geometry.
inline IntVector3D PositiveAxis( const IntVector3D &axis )
{
	return IntVector3D::dotProduct( axis, IntVector3D( 1, 1, 1 ) ) < 0 ? -axis : axis;
}

inline float StripCenter( const QVector3D &pos, const IntVector3D &axis )
{
	return ( pos.v[0] + .5f ) * axis.x() + ( pos.v[1] + .5f ) * axis.y() + ( pos.v[2] + .5f ) * axis.z();
}

inline bool StripCoversRow( float center, int row )
{
	return fabsf( center - ( row * .25f + .125f ) ) <= .15f;
}

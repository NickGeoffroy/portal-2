#pragma once
#include "../intvector.h"

// The original carat object uses these three helpers from the monolithic
// editor utilities object. Supply only those dependencies in the test host.
IntVector3D GetMins( const IntVector3D &a, const IntVector3D &b )
{
	return IntVector3D( MIN( a.x(), b.x() ), MIN( a.y(), b.y() ), MIN( a.z(), b.z() ) );
}

IntVector3D GetMaxs( const IntVector3D &a, const IntVector3D &b )
{
	return IntVector3D( MAX( a.x(), b.x() ), MAX( a.y(), b.y() ), MAX( a.z(), b.z() ) );
}

bool IsPositiveNormal( const IntVector3D &v )
{
	return v.x() + v.y() + v.z() > 0;
}

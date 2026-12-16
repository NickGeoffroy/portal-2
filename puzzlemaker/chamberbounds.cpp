#include "utils.h"
#include <stdlib.h>

const IntVector3D &CVoxelTestChamber::GetChamberSize() { return m_ivChamberSize; }

void CVoxelTestChamber::GetVolumePlanes( const IntVector3D &low, const IntVector3D &high,
	const IntVector3D &direction, IntVector3D *frontLow, IntVector3D *frontHigh,
	IntVector3D *backLow, IntVector3D *backHigh )
{
	IntVector3D span = direction;
	span *= IntVector3D::dotProduct( high - low, direction );
	const bool forward = IsPositiveNormal( direction );
	if ( frontLow ) *frontLow = forward ? low + span : low;
	if ( frontHigh ) *frontHigh = forward ? high : high - span;
	if ( backLow ) *backLow = forward ? low : low + span;
	if ( backHigh ) *backHigh = forward ? high - span : high;
}

int CVoxelTestChamber::GetExtrudeOffset( const IntVector3D &pos, const IntVector3D &normal )
{
	const int projection = IntVector3D::dotProduct( pos, normal );
	if ( IsPositiveNormal( normal ) ) return projection;
	return abs( IntVector3D::dotProduct( m_ivChamberSize, normal ) - projection ) - 1;
}

int CVoxelTestChamber::GetCurrentMaxSizeOnAxis( const IntVector3D &normal )
{
	return abs( IntVector3D::dotProduct( m_ivChamberSize, normal ) );
}

bool CVoxelTestChamber::CanExpandWorld( const IntVector3D &pos, const IntVector3D &normal )
{
	// A move inside a full-size chamber can still use the remaining cells.
	return GetCurrentMaxSizeOnAxis( normal ) - GetExtrudeOffset( pos, normal ) != ChamberSize - 1;
}

bool CVoxelTestChamber::CanExtrudeVoid( const IntVector3D &low, const IntVector3D &, const IntVector3D &normal )
{
	return m_carat.IsValid() && CanExpandWorld( low, normal );
}

#include "utils.h"

static_assert( offsetof( VoxelData_t, portalable ) == 8 && offsetof( VoxelData_t, dark ) == 11 &&
	offsetof( VoxelData_t, material ) == 14, "Win32 shared face layout" );

// Each axis stores one face. The opposite face shares the next cell's slot.
static VoxelData_t &FaceCell( CVoxelTestChamber &chamber, const IntVector3D &pos, int side )
{
	return chamber.voxels[pos.x() + ( side == ORIENTATION_X_NEG )]
		[pos.y() + ( side == ORIENTATION_Y_NEG )][pos.z() + ( side == ORIENTATION_Z_NEG )];
}

void CVoxelTestChamber::SetPortalable( const IntVector3D &pos, Orientation_t side, bool value )
{
	if ( !IsPositionInBound( pos ) ) return;
	if ( side == ORIENTATION_COUNT )
	{
		for ( int i = 0; i < ORIENTATION_COUNT; ++i )
			FaceCell( *this, pos, i ).portalable[i % 3] = value;
	}
	else if ( unsigned( side ) < ORIENTATION_COUNT )
		FaceCell( *this, pos, side ).portalable[side % 3] = value;
}

bool CVoxelTestChamber::IsPortalableSide( const IntVector3D &pos, Orientation_t side )
{
	if ( unsigned( side ) >= ORIENTATION_COUNT ) return false;
	if ( IsPositionInBound( pos ) ) return FaceCell( *this, pos, side ).portalable[side % 3];

	// An exterior query can still refer to the inside of a boundary face.
	const int axis = side % 3, sign = side < ORIENTATION_X_NEG ? 1 : -1;
	const IntVector3D normal( axis == 0 ? sign : 0, axis == 1 ? sign : 0, axis == 2 ? sign : 0 );
	const IntVector3D neighbor = pos - normal;
	return IsPositionInBound( neighbor ) && FaceCell( *this, neighbor, GetOppositeSide( side ) ).portalable[axis];
}

void CVoxelTestChamber::GetMaterial( const IntVector3D &pos, Orientation_t side, unsigned &index, bool &dark )
{
	index = 0;
	dark = true;
	if ( unsigned( side ) >= ORIENTATION_COUNT || !IsPositionInBound( pos ) ) return;
	const VoxelData_t &cell = FaceCell( *this, pos, side );
	const int axis = side % 3;
	index = axis == 2 ? 3 : static_cast<signed char>( cell.material[axis] );
	dark = cell.dark[axis];
}

float CVoxelTestChamber::PortalabilityFactor( const IntVector3D &low, const IntVector3D &high, bool volume )
{
	const int first = volume ? 0 : m_carat.GetCurrentCarat().m_planeSide;
	if ( unsigned( first ) >= ORIENTATION_COUNT ) return 0;
	const int sides = volume ? ORIENTATION_COUNT : 1;
	const int cells = ( high.x() - low.x() + 1 ) * ( high.y() - low.y() + 1 ) * ( high.z() - low.z() + 1 );
	int count = 0;
	// A shared interior face contributes once for each selected cell.
	for ( int x = low.x(); x <= high.x(); ++x )
	for ( int y = low.y(); y <= high.y(); ++y )
	for ( int z = low.z(); z <= high.z(); ++z )
	{
		const IntVector3D pos( x, y, z );
		for ( int side = first; side < first + sides; ++side )
			if ( FaceCell( *this, pos, side ).portalable[side % 3] ) ++count;
	}
	return float( count ) / ( cells * sides );
}

float CVoxelTestChamber::SelectionPortalabilityFactor( bool volume )
{
	return PortalabilityFactor( m_carat.GetMins(), m_carat.GetMaxs(), volume );
}

#include "editoractions.h"

void CVoxelTestChamber::SetPortalableAction( const IntVector3D &pos, Orientation_t side, bool value )
{
	CActionFactory::Get()->AddAction( new CSetPortalable( value, pos, side ) );
}

void CVoxelTestChamber::EditSelectedFaces( bool volume, bool invert, bool value )
{
	const IntVector3D &low = m_carat.GetMins(), &high = m_carat.GetMaxs();
	const int first = volume ? 0 : m_carat.GetCurrentCarat().m_planeSide;
	const int end = volume ? ORIENTATION_COUNT : first + 1;
	for ( int x = low.x(); x <= high.x(); ++x )
	for ( int y = low.y(); y <= high.y(); ++y )
	for ( int z = low.z(); z <= high.z(); ++z )
	{
		const IntVector3D pos( x, y, z );
		for ( int i = first; i < end; ++i )
		{
			// A preceding action may already have changed this shared face.
			const Orientation_t side = Orientation_t( i );
			const bool before = IsPortalableSide( pos, side );
			if ( invert || before != value )
				SetPortalableAction( pos, side, invert ? !before : value );
		}
	}
}

void CVoxelTestChamber::SetSelectionSurfacePortalable( bool value ) { EditSelectedFaces( false, false, value ); }
void CVoxelTestChamber::SetSelectionVolumePortalable( bool value ) { EditSelectedFaces( true, false, value ); }
void CVoxelTestChamber::SetSelectionSurfacePortalableInvert() { EditSelectedFaces( false, true, false ); }
void CVoxelTestChamber::SetSelectionVolumePortalableInvert() { EditSelectedFaces( true, true, false ); }

void CVoxelTestChamber::PreservePortalability( const IntVector3D &from, const IntVector3D &to, Orientation_t side )
{
	if ( unsigned( side ) >= ORIENTATION_COUNT ) return;
	const IntVector3D normal = SurfaceNormal( side );
	const bool forward = to - from == normal;
	const bool value = IsPortalableSide( from, side );
	SetPortalableAction( to, side, value );

	// Visit the two perpendicular axes in order, positive face first.
	const IntVector3D offset = forward ? normal : IntVector3D( 0, 0, 0 );
	const IntVector3D source = from - offset, target = to - offset;
	for ( int axis = 0; axis < 3; ++axis )
	{
		if ( axis == side % 3 ) continue;
		for ( int i = axis; i < ORIENTATION_COUNT; i += 3 )
		{
			const Orientation_t edge = Orientation_t( i );
			const IntVector3D adjacent = SurfaceNormal( edge );
			if ( forward )
			{
				if ( !IsSolid( target - adjacent ) ) SetPortalableAction( target, edge, value );
			}
			else if ( IsSolid( target - adjacent ) )
			{
				const bool wall = IsSolid( source - adjacent );
				SetPortalableAction( target, edge, wall ? IsPortalableSide( source, edge ) :
					IsPortalableSide( source - adjacent, side ) );
			}
		}
	}
}

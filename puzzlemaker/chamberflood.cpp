#include "utils.h"

bool CVoxelTestChamber::ValidFloodPos( const IntVector3D &pos, const IntVector3D &start )
{
	if ( IsSolid( pos ) || pos.z() > start.z() ) return false;
	// Raising the level can submerge an existing layer of surface goo.
	return !IsGoo( pos ) || ( pos.z() < start.z() && GetVoxel( pos ).m_gooState == GOO_TOP );
}

void CVoxelTestChamber::FloodFillGoo( const IntVector3D &start )
{
	CUtlVector<IntVector3D> pending;
	pending.AddToTail( start );
	while ( pending.Count() )
	{
		const IntVector3D pos = pending.Tail();
		pending.RemoveMultipleFromTail( 1 );
		if ( !ValidFloodPos( pos, start ) ) continue;
		GetVoxel( pos ).m_gooState = pos.z() == start.z() ? GOO_TOP : GOO_FILLED;
		for ( int i = 0; i < ORIENTATION_COUNT; ++i )
		{
			const IntVector3D next = pos + SurfaceNormal( Orientation_t( i ) );
			if ( ValidFloodPos( next, start ) ) pending.AddToTail( next );
		}
	}
	g_ItemManager.ItemsNeedUpdating();
}

void CVoxelTestChamber::FloodFillSurfaceSelection()
{
	const CaratData_t &current = m_carat.GetCurrentCarat();
	const Orientation_t side = Orientation_t( current.m_planeSide );
	if ( unsigned( side ) >= ORIENTATION_COUNT ) return;
	const IntVector3D normal = SurfaceNormal( side );
	IntVector3D u, v;
	GetXYonPlane( side, u, v );

	// Only traverse exposed cells on the selected plane. The carat stores
	// the bounding rectangle of the connected patch, including any holes.
	CUtlVector<IntVector3D> pending, visited;
	pending.AddToTail( current.m_ivVoxelPos );
	IntVector3D low( ChamberSize, ChamberSize, ChamberSize ), high( -1, -1, -1 );
	while ( pending.Count() )
	{
		const IntVector3D pos = pending.Tail();
		pending.RemoveMultipleFromTail( 1 );
		if ( visited.HasElement( pos ) ) continue;
		visited.AddToTail( pos );
		if ( IsSolid( pos ) || !IsSolid( pos - normal ) ) continue;
		low = GetMins( low, pos );
		high = GetMaxs( high, pos );
		pending.AddToTail( pos + u );
		pending.AddToTail( pos - u );
		pending.AddToTail( pos + v );
		pending.AddToTail( pos - v );
	}
	if ( low <= high ) g_TestChamber.MoveCarat( low, side, high, side );
}

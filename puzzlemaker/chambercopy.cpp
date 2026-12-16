#include "editoractions.h"
#include "utils.h"

bool CVoxelTestChamber::IsSideAllSolid( Orientation_t side )
{
	if ( unsigned( side ) >= ORIENTATION_COUNT ) return true;
	int low[] = { 0, 0, 0 };
	int high[] = { m_ivChamberSize.x(), m_ivChamberSize.y(), m_ivChamberSize.z() };
	const int axis = side % 3;
	if ( high[axis] <= 0 ) return true;
	low[axis] = side < ORIENTATION_X_NEG ? 0 : high[axis] - 1;
	high[axis] = low[axis] + 1;
	for ( int x = low[0]; x < high[0]; ++x )
	for ( int y = low[1]; y < high[1]; ++y )
	for ( int z = low[2]; z < high[2]; ++z )
		if ( !voxels[x][y][z].m_bSolid ) return false;
	return true;
}

bool CVoxelTestChamber::IsValidSolid( const IntVector3D &pos )
{
	if ( !IsSolid( pos ) ) return false;
	for ( int i = 0; i < ORIENTATION_COUNT; ++i )
		if ( !IsSolid( pos - SurfaceNormal( Orientation_t( i ) ) ) ) return true;
	return false;
}

bool CVoxelTestChamber::ShouldCopyVoxel( const IntVector3D &pos )
{
	if ( IsValidSolid( pos ) ) return true;
	for ( int i = 0; i < ORIENTATION_COUNT; ++i )
		if ( IsSolid( pos - SurfaceNormal( Orientation_t( i ) ) ) ) return true;
	return false;
}

bool CVoxelTestChamber::ShouldExportVoxel( int x, int y, int z )
{
	return IsValidSolid( IntVector3D( x, y, z ) ) && !g_ItemManager.CheckIfItemEmbeds( x, y, z );
}

void CVoxelTestChamber::SetVoxelTo( const IntVector3D &pos, bool solid, bool removeItems )
{
	if ( removeItems )
	{
		QVector<CEditorItemBase *> items;
		g_ItemManager.GetItemsAt( pos, &items );
		for ( int i = 0; i < items.Count(); ++i )
		{
			CEditorItemBase *item = items[i];
			if ( !item ) continue;
			if ( m_carat.IsSurfaceSelection() &&
				item->GetUp() != SurfaceNormal( Orientation_t( m_carat.GetCurrentCarat().m_planeSide ) ) ) continue;
			if ( !item->IsDeletable() ) continue;
			CActionFactory::Get()->AddAction( new CAddObject( false, item ) );
			item->DeleteAllConnectionsOfType( CONNECTION_TYPE_ANY );
		}
	}
	if ( IsSolid( pos ) != solid )
		CActionFactory::Get()->AddAction( new CSetSolid( solid, pos ) );
}

void CVoxelTestChamber::SetSelectionTo( const IntVector3D &low, const IntVector3D &high,
	bool solid, bool removeItems, bool keepSolid )
{
	for ( int x = low.x(); x <= high.x(); ++x )
	for ( int y = low.y(); y <= high.y(); ++y )
	for ( int z = low.z(); z <= high.z(); ++z )
	{
		const IntVector3D pos( x, y, z );
		SetVoxelTo( pos, keepSolid ? IsSolid( pos ) : solid, removeItems );
	}
}

void CVoxelTestChamber::CopyVoxel( const IntVector3D &from, const IntVector3D &to )
{
	const bool solid = IsSolid( from );
	for ( int i = 0; i < ORIENTATION_COUNT; ++i )
	{
		const Orientation_t side = Orientation_t( i );
		const IntVector3D normal = SurfaceNormal( side );
		if ( solid )
		{
			// A solid cell exposes a face on the adjacent empty cell.
			const IntVector3D neighbor = to - normal;
			if ( IsSolid( neighbor ) ) continue;
			const Orientation_t opposite = GetOppositeSide( side );
			const bool value = IsSolid( from - normal ) ? IsPortalableSide( to, NormalSurface( to - from ) ) :
				IsPortalableSide( from - normal, opposite );
			SetPortalableAction( neighbor, opposite, value );
		}
		else if ( IsSolid( from - normal ) && IsSolid( to - normal ) )
			SetPortalableAction( to, side, IsPortalableSide( from, side ) );
	}
	SetVoxelTo( to, solid, false );
}

void CVoxelTestChamber::CopyVolume( const IntVector3D &low, const IntVector3D &high, const IntVector3D &delta )
{
	const Orientation_t side = NormalSurface( delta );
	if ( unsigned( side ) >= ORIENTATION_COUNT ) return;
	const int axis = side % 3;
	const int u = axis == 0 ? 1 : 0, v = axis == 2 ? 1 : 2;
	const int first[] = { low.x(), low.y(), low.z() };
	const int last[] = { high.x(), high.y(), high.z() };
	const bool forward = IsPositiveNormal( delta );
	// Copy the leading slice first so overlapping moves never overwrite a pending source.
	int pos[3];
	for ( int slice = 0; slice <= last[axis] - first[axis]; ++slice )
	{
		pos[axis] = forward ? last[axis] - slice : first[axis] + slice;
		for ( pos[u] = first[u]; pos[u] <= last[u]; ++pos[u] )
		for ( pos[v] = first[v]; pos[v] <= last[v]; ++pos[v] )
		{
			const IntVector3D source( pos[0], pos[1], pos[2] );
			CopyVoxel( source, source + delta );
		}
	}
}

#include "editoractions.h"
#include "utils.h"
#include <stdlib.h>

static_assert( offsetof( CEditorItemFactory::ItemData, m_locked ) == 0x54 &&
	offsetof( CEditorItemFactory::OccupiedVoxel, m_bIsAnchor ) == 13, "Win32 extrusion item layout" );

// Anchors immediately outside a volume can belong to its outer walls.
void CVoxelTestChamber::AdjacentPlane( const IntVector3D &low, const IntVector3D &high, const IntVector3D &normal,
	IntVector3D &planeLow, IntVector3D &planeHigh )
{
	IntVector3D offset = normal;
	offset *= abs( IntVector3D::dotProduct( high - low, normal ) ) + 1;
	const bool positive = IsPositiveNormal( normal );
	planeLow = low + ( positive ? offset : normal );
	planeHigh = high + ( positive ? normal : offset );
}

bool CVoxelTestChamber::CanExtrudeSolid()
{
	const IntVector3D &low = m_carat.GetMins(), &high = m_carat.GetMaxs();
	if ( !IsBoxInBound( low, high ) ) return false;
	if ( low == IntVector3D( 0, 0, 0 ) && high + IntVector3D( 1, 1, 1 ) == m_ivChamberSize ) return false;

	const IntVector3D normal = SurfaceNormal( Orientation_t( m_carat.GetCurrentCarat().m_planeSide ) );
	QVector<CEditorItemBase *> items;
	g_ItemManager.GetAnchoredItemsInBound( low, high, &items );
	for ( int i = 0; i < items.Count(); ++i )
	{
		const auto &voxels = *items[i]->GetTransformedCollisionVoxels();
		for ( int j = 0; j < voxels.Count(); ++j )
			if ( voxels[j].m_bIsAnchor && IsSolid( voxels[j].m_ivPos + normal ) ) return false;
	}
	return true;
}

bool CVoxelTestChamber::CanMoveAnchoredItems( const IntVector3D &low, const IntVector3D &high,
	const IntVector3D &normal, const IntVector3D &delta )
{
	QVector<CEditorItemBase *> items;
	g_ItemManager.GetAnchoredItemsInBound( low, high, &items );
	for ( int i = 0; i < items.Count(); ++i )
	{
		const bool aligned = items[i]->GetUp() == normal;
		if ( normal == delta )
		{
			if ( !aligned ) return false;
			continue;
		}
		if ( !aligned ) continue;
		const auto &voxels = *items[i]->GetTransformedCollisionVoxels();
		for ( int j = 0; j < voxels.Count(); ++j )
		{
			const auto &voxel = voxels[j];
			if ( voxel.m_bIsAnchor && voxel.m_ivPos >= low && voxel.m_ivPos <= high &&
				IsSolid( voxel.m_ivPos + delta ) ) return false;
		}
	}
	return true;
}

bool CVoxelTestChamber::CanExtrudeVolume( const IntVector3D &low, const IntVector3D &high, const IntVector3D &delta )
{
	if ( IsSelectingEverything() ) return false;
	IntVector3D front;
	GetVolumePlanes( low, high, delta, &front, nullptr, nullptr, nullptr );
	if ( !CanExpandWorld( front, -delta ) ) return false;
	for ( int i = 0; i < ORIENTATION_COUNT; ++i )
	{
		const IntVector3D normal = SurfaceNormal( Orientation_t( i ) );
		if ( normal == -delta ) continue;
		IntVector3D planeLow, planeHigh;
		AdjacentPlane( low, high, normal, planeLow, planeHigh );
		if ( !CanMoveAnchoredItems( planeLow, planeHigh, normal, delta ) ) return false;
	}
	return true;
}

void CVoxelTestChamber::MoveItems( const IntVector3D &low, const IntVector3D &high,
	const IntVector3D &delta, bool wholeWorld, IntVector3D *requiredUp )
{
	const int count = g_ItemManager.ItemCount();
	for ( int i = 0; i < count; ++i )
	{
		CEditorItemBase *item = g_ItemManager.GetItemAtIndex( i );
		if ( !item || ( !wholeWorld && item->m_pItemData->m_locked ) ) continue;
		if ( requiredUp && *requiredUp != item->GetUp() ) continue;
		bool move = wholeWorld || item->IsBoundIntersectingWithAnchorPoint( low, high );
		if ( !move && !m_carat.IsSurfaceSelection() )
		{
			for ( int j = 0; j < ORIENTATION_COUNT && !move; ++j )
			{
				const IntVector3D normal = SurfaceNormal( Orientation_t( j ) );
				IntVector3D planeLow, planeHigh;
				AdjacentPlane( low, high, normal, planeLow, planeHigh );
				move = item->IsBoundIntersectingWithAnchorPoint( planeLow, planeHigh ) && item->GetUp() == normal;
			}
		}
		if ( !move ) continue;
		auto *action = new CMoveObject( item, !wholeWorld );
		action->SetEndData( item->GetVoxelPos() + delta, item->GetLocalPos(), item->GetAngles() );
		CActionFactory::Get()->AddAction( action );
	}
}

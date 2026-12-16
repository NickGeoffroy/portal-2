#include "itembarrierhazard.h"

bool CVoxelTestChamber::ItemEmbedsAtVoxel( const IntVector3D &pos, const CEditorItemBase *item ) const
{
	const auto *entries = CollisionEntries( pos );
	if ( !entries ) return false;
	for ( int i = 0; i < entries->Count(); ++i )
	{
		const auto &entry = (*entries)[i];
		if ( entry.m_pItem == item && entry.m_pVox && entry.m_pVox->m_bIsEmbedded ) return true;
	}
	return false;
}

bool CVoxelTestChamber::HasSmallGridItem( const IntVector3D &pos, Orientation_t side )
{
	if ( unsigned( side ) >= ORIENTATION_COUNT ) return false;
	IntVector3D normal = SurfaceNormal( side );
	const IntVector3D adjacent = pos + normal;
	for ( int i = 0; i < chamberItems.Count(); ++i )
	{
		CEditorItemBase *item = chamberItems[i];
		if ( item->m_pItemData->m_strType == "ITEM_BARRIER_HAZARD" )
		{
			if ( static_cast<CItemBarrierHazard *>( item )->IsPosOnExtents( adjacent, normal ) ) return true;
		}
		else if ( item->GetVoxelPos() == adjacent && item->GetUp() == normal )
			return true;
	}
	return false;
}

void CVoxelTestChamber::PieceAcrossFrom( const CEditorItemBase *item, IntVector3D *out, int mask, bool stopAtGoo )
{
	PieceAcrossFrom( item, item->GetVoxelPos(), item->GetUp(), out, mask, stopAtGoo );
}

void CVoxelTestChamber::PieceAcrossFrom( const CEditorItemBase *item, const IntVector3D &start,
	const IntVector3D &direction, IntVector3D *out, int mask, bool stopAtGoo )
{
	QVector<CEditorItemBase *> surfaces;
	g_ItemManager.GetItemsOfDataType( QString( "ITEM_BARRIER" ), surfaces );
	g_ItemManager.GetItemsOfDataType( QString( "ITEM_LIGHT_BRIDGE" ), surfaces );

	// Return the last open cell before a wall, intervening surface or goo.
	IntVector3D pos = start;
	while ( !direction.isNull() )
	{
		const IntVector3D next = pos + direction;
		if ( IsSolid( next ) ) break;
		bool blocked = false;
		if ( mask )
		{
			for ( int i = 0; i < surfaces.Count() && !blocked; ++i )
			{
				if ( surfaces[i] == item ) continue;
				float distance = 0;
				blocked = surfaces[i]->ItemSurfaceBetweenVoxels( pos, next, distance, mask );
			}
		}
		if ( blocked || ( stopAtGoo && IsGoo( next ) ) ) break;
		pos = next;
	}
	if ( out ) *out = pos;
}

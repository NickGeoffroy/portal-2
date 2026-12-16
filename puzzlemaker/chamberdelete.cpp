#include "editoractions.h"

int CVoxelTestChamber::SelectionItemCount()
{
	QVector<CEditorItemBase *> items;
	g_ItemManager.GetAnchoredItemsInBound( m_carat.GetMins(), m_carat.GetMaxs(), &items );
	return items.Count();
}

void CVoxelTestChamber::OnDoubleClicked()
{
	FloodFillSurfaceSelection();
}

void CVoxelTestChamber::DeleteSelection( bool keepSolid )
{
	const IntVector3D &low = m_carat.GetMins(), &high = m_carat.GetMaxs();
	if ( !m_carat.IsSurfaceSelection() )
	{
		// Deleting an item can change the factory list. Collect the IDs of
		// items mounted on the outside of the selection before editing it.
		CUtlVector<unsigned> ids;
		const int count = g_ItemManager.ItemCount();
		for ( int i = 0; i < count; ++i )
		{
			CEditorItemBase *item = g_ItemManager.GetItemAtIndex( i );
			if ( !item || !item->IsDeletable() ) continue;
			for ( int j = 0; j < ORIENTATION_COUNT; ++j )
			{
				const IntVector3D normal = SurfaceNormal( Orientation_t( j ) );
				IntVector3D planeLow, planeHigh;
				AdjacentPlane( low, high, normal, planeLow, planeHigh );
				if ( item->IsBoundIntersectingWithAnchorPoint( planeLow, planeHigh ) && item->GetUp() == normal )
				{
					ids.AddToTail( item->GetID() );
					break;
				}
			}
		}
		for ( int i = 0; i < ids.Count(); ++i )
		{
			CEditorItemBase *item = g_ItemManager.GetItemByID( ids[i] );
			if ( !item ) continue;
			CActionFactory::Get()->AddAction( new CAddObject( false, item ) );
			item->DeleteAllConnectionsOfType( CONNECTION_TYPE_ANY );
		}
	}
	SetSelectionTo( low, high, false, true, keepSolid );
	g_ItemManager.ItemsNeedUpdating();
}

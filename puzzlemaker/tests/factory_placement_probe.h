#pragma once
#include "../editoractions.h"

// Run at the end of the temporary chamber test. Keep earlier items out of
// the selection, sorting and validation cases without destroying their state.
namespace FactoryPlacementProbe
{
	inline void Check()
	{
		auto &f = g_ItemManager;
		auto *history = CActionFactory::Get();
		history->MarkUndoPointNow();
		const auto savedStart = g_TestChamber.m_carat.GetStartCarat();
		const auto savedCurrent = g_TestChamber.m_carat.GetCurrentCarat();
		const auto savedOp = g_nOpState;
		auto *selected = f.m_pSelectedItem;
		QVector<CEditorItemBase *> savedItems;
		QVector<CEditorItemConnection *> savedLinks;
		savedItems.Swap( f.m_items );
		savedLinks.Swap( f.m_connections );
		f.m_pSelectedItem = nullptr;
		g_nOpState = OPRT_READY;
		const IntVector3D p( 2, 2, 1 ), q( 3, 2, 1 ), zero( 0, 0, 0 );
		auto *a = f.CreateItem( QString( "ITEM_BUTTON_PEDESTAL" ), p, zero );
		auto *b = f.CreateItem( QString( "ITEM_BUTTON_FLOOR" ), q, zero );
		auto &carat = g_TestChamber.m_carat;
		a->SetDroppedIn( true );
		b->SetDroppedIn( true );
		a->m_fInvalidFlags = b->m_fInvalidFlags = 0;
		a->m_ivUp = b->m_ivUp = IntVector3D( 0, 0, 1 );
		a->m_collisionVoxels.SetCount( 1 );
		b->m_collisionVoxels.SetCount( 1 );
		a->m_bCollisionVoxelsNeedTransform = b->m_bCollisionVoxelsNeedTransform = false;
		auto &left = a->m_collisionVoxels[0];
		auto &right = b->m_collisionVoxels[0];
		left.m_ivPos = right.m_ivPos = p;
		left.m_bIsAnchor = right.m_bIsAnchor = true;
		left.m_fCollisionFlags = right.m_fCollisionTypeFlags = 1;
		const int origin = CVoxelTestChamber::GridOrigin;
		auto &slot = g_TestChamber.m_extraVoxelData[origin+2][origin+2][origin+1].entries;
		auto *prior = slot;
		QVector<CollisionEntry_t> entries;
		slot = &entries;
		entries.AddToTail( CollisionEntry_t{ a, &left } );
		const bool self = f.DoesItemIntersectWithOtherItems( a );
		entries.AddToTail( CollisionEntry_t{ b, &right } );
		const bool hit = f.DoesItemIntersectWithOtherItems( a );
		right.m_fCollisionTypeFlags = 2;
		const bool mask = f.DoesItemIntersectWithOtherItems( a );
		right.m_bIsEmbedded = true;
		const bool embedded = f.DoesItemIntersectWithOtherItems( a );
		right.m_bIsEmbedded = false;
		right.m_fCollisionTypeFlags = 1;
		left.m_bOccupiesEntireVoxel = right.m_bOccupiesEntireVoxel = false;
		left.m_occupiedSurfaces.AddToTail( CEditorItemFactory::OccupiedSubSurface{ a->m_ivUp, p } );
		right.m_occupiedSurfaces.AddToTail( CEditorItemFactory::OccupiedSubSurface{ a->m_ivUp, q } );
		const bool separate = f.DoesItemIntersectWithOtherItems( a );
		right.m_occupiedSurfaces[0].m_ivPos = p;
		const bool overlap = f.DoesItemIntersectWithOtherItems( a );
		Msg( "LINKED_PLACEMENT collision self=%d hit=%d mask=%d embedded=%d separate=%d overlap=%d\n",
			self, hit, mask, embedded, separate, overlap );

		QVector<CEditorItemBase *> found;
		found.AddToTail( a );
		right.m_bIsAnchor = false;
		f.GetAnchoredItemsInBound( p, p, &found );
		const int filtered = found.Count();
		right.m_bIsAnchor = true;
		f.GetAnchoredItemsInBound( p, p, &found );
		f.GetAnchoredItemsInBound( p, p, &found );
		Msg( "LINKED_PLACEMENT anchors filtered=%d total=%d order=%d,%d\n", filtered, found.Count(), found.Find( a ), found.Find( b ) );
		slot = prior;
		right.m_ivPos = q;
		auto select = [&]( const char *name, IntVector3D lo, IntVector3D hi, int side )
		{
			carat.SetStartCarat( CaratData_t{ lo, side } );
			carat.SetCurrentCarat( CaratData_t{ hi, side } );
			f.SelectItemsInCarat();
			Msg( "LINKED_PLACEMENT %s states=%d,%d selected=%d,%d\n", name, a->GetSelectState(), b->GetSelectState(),
				f.GetSelectedItem() == a, f.GetSelectedItem() == b );
		};
		select( "single", p, p, ORIENTATION_Z_POS );
		g_nOpState = VWPT_PRESS_PIECE;
		select( "drag", q, q, ORIENTATION_Z_POS );
		g_nOpState = VWPT_PRESS_PIECE_LOCK;
		select( "locked-drag", q, q, ORIENTATION_Z_POS );
		g_nOpState = OPRT_READY;
		select( "group", p, q, ORIENTATION_Z_POS );
		select( "back", p, q, ORIENTATION_Z_NEG );
		const bool locked = a->m_pItemData->m_locked;
		a->m_pItemData->m_locked = true;
		select( "locked-item", p, q, ORIENTATION_Z_POS );
		a->m_pItemData->m_locked = locked;
		select( "clear", p, q, ORIENTATION_Z_NEG );
		history->MarkUndoPointNow();

		auto &camera = GetViewport()->m_camera.position;
		const auto savedCamera = camera;
		camera = QVector3D{};
		found.AddToTail( b );
		f.GetBackToFrontSortedItems( found );
		Msg( "LINKED_PLACEMENT sorted count=%d indices=%d,%d\n", found.Count(), found.Find( a ), found.Find( b ) );
		camera = savedCamera;
		const bool valid = f.AllItemsValid();
		a->SetInvalidFlag( INVALID_POSITION, true );
		const bool invalid = f.AllItemsValid();
		a->SetInvalidFlag( INVALID_POSITION, false );
		f.m_pSelectedItem = a;
		a->SetDroppedIn( false );
		const bool creating = f.AllItemsValid();
		a->SetDroppedIn( true );
		f.m_pSelectedItem = nullptr;
		auto *orphan = f.CreateItem( QString( "ITEM_BARRIER_EXTENT" ), p, zero );
		const unsigned orphanID = orphan->GetID();
#ifdef PUZZLEMAKER_TEST_REJECT_COPY
		// The supplied library may return a released pointer for an incomplete copy.
		f.m_pSelectedItem = orphan;
		const bool rejected = !f.CopyItem( orphan );
		GetViewport()->ReviseItemCopyInProgressToStampCopy();
		Msg( "LINKED_REJECT_COPY rejected=%d selected=%d items=%d pending=%d\n",
			rejected, f.GetSelectedItem() == orphan, f.ItemCount(), history->AbortPending() );
		f.m_pSelectedItem = nullptr;
#endif
		const bool repaired = f.AllItemsValid();
		Msg( "LINKED_PLACEMENT validation valid=%d invalid=%d creating=%d repaired=%d removed=%d\n",
			valid, invalid, creating, repaired, !f.GetItemByID( orphanID ) );

		a->SetPropertyValue( ITEM_PROPERTY_TIMER_DELAY, QString( "6" ), true );
		history->MarkUndoPointNow();
		auto *copy = f.CopyItem( a );
		if ( copy )
		{
			const unsigned copyID = copy->GetID();
			Msg( "LINKED_PLACEMENT copy unique=%d pos=%d angles=%d timer=%s dropped=%d\n", copyID != a->GetID(),
				copy->GetVoxelPos() == a->GetVoxelPos(), copy->GetAngles() == a->GetAngles(),
				copy->GetPropertyValue( ITEM_PROPERTY_TIMER_DELAY ).Get(), copy->m_droppedIn );
			history->MarkUndoPointNow();
			history->UndoActions();
			bool gone = !f.GetItemByID( copyID );
			history->RedoActions();
			Msg( "LINKED_PLACEMENT replay gone=%d restored=%d\n", gone, f.GetItemByID( copyID ) == copy );
		}
		auto *cube = f.CreateItem( QString( "ITEM_CUBE" ), p, zero );
		cube->CreateSubItemsBase();
		auto *cloned = f.CopyItem( cube );
		if ( cloned )
			Msg( "LINKED_PLACEMENT pair complete=%d own=%d linked=%d\n", cloned->IsFullyFormed(),
				cloned->GetPartner() != cube->GetPartner(), f.ConnectionExists( cloned, cloned->GetPartner() ) != nullptr );
		const bool before = f.HasPaintItems();
		f.CreateItem( QString( "ITEM_PAINT_SPLAT" ), p, zero );
		Msg( "LINKED_PLACEMENT paint before=%d after=%d\n", before, f.HasPaintItems() );

		f.m_items.Swap( savedItems );
		f.m_items.AddVectorToTail( savedItems );
		f.m_connections.Swap( savedLinks );
		f.m_connections.AddVectorToTail( savedLinks );
		f.m_pSelectedItem = selected;
		carat.SetStartCarat( savedStart );
		carat.SetCurrentCarat( savedCurrent );
		g_nOpState = savedOp;
	}
}

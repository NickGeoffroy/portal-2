#pragma once
#include "../itemVMFExport.h"
#include "tier1/KeyValues.h"
#include "tier1/utlbuffer.h"

// Run at the end of the isolated editor session. Keep objects referenced by
// the earlier undo tests alive while loading a different set of active items.
namespace FactoryFileProbe
{
	inline unsigned Hash( const void *data, int length )
	{
		auto *p = static_cast<const unsigned char *>( data );
		unsigned hash = 2166136261u;
		for ( int i = 0; i < length; ++i ) hash = ( hash ^ p[i] ) * 16777619u;
		return hash;
	}

	inline KeyValues *Save( const char *label )
	{
		auto &f = g_ItemManager;
		auto *root = new KeyValues( "Chamber" );
		f.WriteDataToKeyValues( reinterpret_cast<CKeyValues *>( root ) );
		CUtlBuffer buffer( 0, 0, CUtlBuffer::TEXT_BUFFER );
		root->RecursiveSaveToFile( buffer, 0 );
		Msg( "LINKED_FILE %s items=%d links=%d bytes=%d hash=%08x\n", label, f.ItemCount(), f.ConnectionCount(),
			buffer.TellPut(), Hash( buffer.Base(), buffer.TellPut() ) );
		return root;
	}

	inline int Count( const char *text, const char *pattern )
	{
		int n = 0;
		for ( auto *p = text; ( p = strstr( p, pattern ) ) != nullptr; p += strlen( pattern ) ) ++n;
		return n;
	}

	inline void Check()
	{
		auto &f = g_ItemManager;
		auto *selected = f.m_pSelectedItem;
		const unsigned next = f.m_nextItemID;
		const bool update = f.m_bItemsNeedUpdating, connections = f.m_bConnectionsNeedUpdating;
		QVector<CEditorItemBase *> items, deleted;
		QVector<CEditorItemConnection *> links, detached;
		items.Swap( f.m_items );
		deleted.Swap( f.m_deletedItems );
		links.Swap( f.m_connections );
		detached.Swap( f.m_deletedConnections );
		f.m_pSelectedItem = nullptr;
		f.m_nextItemID = 0;
		Save( "empty" )->deleteThis();

		const IntVector3D zero( 0, 0, 0 );
		auto *a = f.CreateItem( QString( "ITEM_BUTTON_PEDESTAL" ), IntVector3D( 2, 2, 0 ), IntVector3D( 0, 90, 0 ) );
		auto *b = f.CreateItem( QString( "ITEM_LASER_EMITTER_CENTER" ), IntVector3D( 2, 4, 0 ), zero );
		auto *c = f.CreateItem( QString( "ITEM_TBEAM" ), IntVector3D( 4, 2, 0 ), zero );
		a->SetPropertyValue( ITEM_PROPERTY_TIMER_DELAY, QString( "6" ), false );
		a->SetLocalPos( QVector3D{ .25f, -.125f, 0.f } );
		f.CreateConnection( a, b, CONNECTION_STANDARD, false, false );
		f.CreateConnection( a, c, CONNECTION_TBEAM_POLARITY, false, false );
		auto *root = Save( "before" );
		auto *list = root->FindKey( "Items" ), *wires = root->FindKey( "Connections" );
		const int ids[] = { 71, 3, 900 };
		for ( auto *key = list->GetFirstSubKey(); key; key = key->GetNextKey() )
			key->SetInt( "Index", ids[key->GetInt( "Index" )] );
		for ( auto *key = wires->GetFirstSubKey(); key; key = key->GetNextKey() )
		{
			key->SetInt( "Sender", ids[key->GetInt( "Sender" )] );
			key->SetInt( "Receiver", ids[key->GetInt( "Receiver" )] );
		}
		auto *unknown = new KeyValues( "Item" );
		unknown->SetString( "Type", "TEST_UNKNOWN_ITEM" );
		list->AddSubKey( unknown );
		auto *missing = wires->GetFirstSubKey()->MakeCopy();
		missing->SetInt( "Sender", 800 );
		wires->AddSubKey( missing );
		f.ReadDataFromKeyValues( reinterpret_cast<CKeyValues *>( root ) );
		root->deleteThis();
		Save( "after" )->deleteThis();
		auto *button = f.GetItemAtIndex( 0 );
		auto *first = f.GetConnectionAtIndex( 0 ), *second = f.GetConnectionAtIndex( 1 );
		if ( button && first && second )
		{
			const auto &v = button->GetLocalPos();
			Msg( "LINKED_FILE restored timer=%s pos=%g,%g,%g yaw=%d standard=%d polarity=%d\n",
				button->GetPropertyValue( ITEM_PROPERTY_TIMER_DELAY ).Get(), v.v[0], v.v[1], v.v[2], button->GetAngles().y(),
				first->GetType() == CONNECTION_STANDARD && first->GetSender() == button && first->GetReceiver() == f.GetItemAtIndex( 1 ),
				second->GetType() == CONNECTION_TBEAM_POLARITY && second->GetSender() == button && second->GetReceiver() == f.GetItemAtIndex( 2 ) );
		}
		f.ClearData();

		auto &chamber = g_TestChamber;
		const auto size = chamber.m_ivChamberSize;
		const int n = CVoxelTestChamber::ChamberSize;
		static VoxelGooState_t saved[n][n][n];
		for ( int x = 0; x < n; ++x )
			for ( int y = 0; y < n; ++y )
				for ( int z = 0; z < n; ++z ) saved[x][y][z] = chamber.voxels[x][y][z].m_gooState;
		f.CreateItem( QString( "ITEM_GOO" ), IntVector3D( 2, 1, 0 ), zero );
		chamber.ClearAllGoo();
		// One contiguous pair, one single cell and one run ending at the row boundary.
		for ( int y = 0; y < size.y(); ++y )
			if ( y == 0 || y == 1 || y == 3 || y == size.y() - 1 ) chamber.voxels[2][y][0].m_gooState = GOO_TOP;
		chamber.voxels[2][2][0].m_gooState = GOO_FILLED;
		auto &limits = g_ExportLimitDetailedData;
		for ( int pass = 0; pass < 2; ++pass )
		{
			QString out;
			limits.Reset();
			f.ExportItemsToVMF( pass ? &out : nullptr );
			const auto &goo = limits.GetItemExportLimit( QString( "ITEM_GOO" ) );
			Msg( "LINKED_FILE goo pass=%d items=%d links=%d budget=%d,%d,%d hurt=%d dissolve=%d bytes=%d hash=%08x\n",
				pass, f.ItemCount(), f.ConnectionCount(), goo.m_nEntityCount, goo.m_nBrushCount, goo.m_nBrushSideCount,
				Count( out.Get(), "\"trigger_hurt\"" ), Count( out.Get(), "SilentDissolve" ),
				out.Length(), Hash( out.Get(), out.Length() ) );
		}
		for ( int x = 0; x < n; ++x )
			for ( int y = 0; y < n; ++y )
				for ( int z = 0; z < n; ++z ) chamber.voxels[x][y][z].m_gooState = saved[x][y][z];
		f.ClearData();
		items.Swap( f.m_items );
		deleted.Swap( f.m_deletedItems );
		links.Swap( f.m_connections );
		detached.Swap( f.m_deletedConnections );
		f.m_pSelectedItem = selected;
		f.m_nextItemID = next;
		f.m_bItemsNeedUpdating = update;
		f.m_bConnectionsNeedUpdating = connections;
	}
}

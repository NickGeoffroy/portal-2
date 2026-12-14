#pragma once
#include "../editoractions.h"
#include "../editoritemconnectionantline.h"

// The production connection exposes its geometry to the routing test fixture.
class AntLineRoutingProbe
{
public:
	static QVector3D &PanelPoint( CEditorItemConnectionAntLine *line )
	{
		return line->m_senderPanel.m_panelQuad[0];
	}
};

// Run only in the temporary chamber, after its VMF export and palette check.
namespace FactoryHistoryProbe
{
	inline void Check()
	{
		auto &f = g_ItemManager;
		const IntVector3D zero( 0, 0, 0 ), cell( 2, 3, 0 );
		auto create = [&]( const char *name ) { return f.CreateItem( QString( name ), cell, zero ); };
		auto *button = create( "ITEM_BUTTON_PEDESTAL" );
		auto *laser = create( "ITEM_LASER_EMITTER_CENTER" );
		if ( !button || !laser ) return;
		auto *link = f.CreateConnection( button, laser, CONNECTION_STANDARD, false, true );
		if ( !link ) return;
		const unsigned id = button->GetID();
		const int items = f.ItemCount(), links = f.ConnectionCount();
		const int deleted = f.m_deletedItems.Count(), detached = f.m_deletedConnections.Count();
		auto record = [&]( const char *step )
		{
			Msg( "LINKED_LIFECYCLE %s items=%d,%d links=%d,%d flags=%d,%d present=%d,%d endpoints=%d,%d\n",
				step, f.ItemCount()-items, f.m_deletedItems.Count()-deleted,
				f.ConnectionCount()-links, f.m_deletedConnections.Count()-detached,
				button->IsMarkedAsDeleted(), link->IsMarkedAsDeleted(), f.GetItemByID( id ) == button,
				f.ConnectionExists( button, laser ) == link, button->m_Outputs.Count(), laser->m_Inputs.Count() );
		};
		record( "initial" );
		auto *history = CActionFactory::Get();
		history->MarkUndoPointNow();
		history->AddAction( new CPlaceConnection( link, false ) );
		history->AddAction( new CAddObject( false, button ) );
		history->MarkUndoPointNow();
		record( "delete" );
		history->UndoActions();
		record( "undo" );
		history->RedoActions();
		record( "redo" );
		history->UndoActions();
		record( "restore" );
		const bool remove = f.MarkConnectionDeleted( link );
		const bool twice = f.MarkConnectionDeleted( link );
		const bool restore = f.MarkConnectionNotDeleted( link );
		const bool again = f.MarkConnectionNotDeleted( link );
		Msg( "LINKED_LIFECYCLE repeat=%d,%d,%d,%d tail=%d,%d\n", remove, twice, restore, again,
			f.GetItemAtIndex( f.ItemCount()-1 ) == button, f.GetConnectionAtIndex( f.ConnectionCount()-1 ) == link );

		// Expiring an undo entry must permanently free its detached data.
		auto *beam = create( "ITEM_TBEAM" );
		if ( !beam ) return;
		auto *polarity = f.CreateConnection( button, beam, CONNECTION_TBEAM_POLARITY, false, true );
		if ( !polarity ) return;
		IEditorAction *releaseLine = new CPlaceConnection( polarity, false );
		auto *standardLine = dynamic_cast<CEditorItemConnectionAntLine *>( link );
		auto *polarityLine = dynamic_cast<CEditorItemConnectionAntLine *>( polarity );
		if ( !standardLine || !polarityLine ) return;
		auto &first = AntLineRoutingProbe::PanelPoint( standardLine );
		auto &second = AntLineRoutingProbe::PanelPoint( polarityLine );
		const QVector3D originalFirst = first, originalSecond = second;
		first = second = QVector3D{};
		history->MarkUndoPointNow();
		f.OnWorldMoved( IntVector3D( 1, -2, 3 ) );
		auto moved = []( const QVector3D &v ) { return v.v[0] == 1 && v.v[1] == -2 && v.v[2] == 3; };
		auto reset = []( const QVector3D &v ) { return !v.v[0] && !v.v[1] && !v.v[2]; };
		const bool standardMoved = moved( first ), polarityMoved = moved( second );
		history->AbortPending();
		Msg( "LINKED_LIFECYCLE move lines=%d,%d cancel=%d,%d\n",
			standardMoved, polarityMoved, reset( first ), reset( second ) );
		first = originalFirst;
		second = originalSecond;
		releaseLine->Do();
		releaseLine->DeleteDeletedData();
		delete releaseLine;
		Msg( "LINKED_LIFECYCLE expired-line counts=%d,%d endpoints=%d,%d\n",
			f.ConnectionCount()-links, f.m_deletedConnections.Count()-detached,
			button->m_Outputs.Count(), beam->m_Inputs.Count() );
		const unsigned beamID = beam->GetID();
		IEditorAction *releaseItem = new CAddObject( false, beam );
		releaseItem->Do();
		releaseItem->DeleteDeletedData();
		delete releaseItem;
		Msg( "LINKED_LIFECYCLE expired-item counts=%d,%d gone=%d\n", f.ItemCount()-items,
			f.m_deletedItems.Count()-deleted, f.GetItemByID( beamID ) == nullptr );

		auto *cube = create( "ITEM_CUBE" );
		auto *dropper = create( "ITEM_DROPPER_CUBE" );
		if ( !cube || !dropper ) return;
		auto *pair = f.CreateConnection( cube, dropper, CONNECTION_BOX_DROPPER, false, false );
		if ( !pair ) return;
		Msg( "LINKED_LIFECYCLE pair plain=%d connected=%d\n",
			dynamic_cast<CEditorItemConnectionAntLine *>( pair ) == nullptr, dropper->GetPartner() == cube );
		dropper->SetPropertyValue( ITEM_PROPERTY_DROPPER_ENABLED, QString( "1" ), true );
		history->MarkUndoPointNow();
		f.MarkItemDeleted( dropper );
		history->MarkUndoPointNow();
		auto state = [&]( const char *step )
		{
			Msg( "LINKED_LIFECYCLE %s enabled=%s marked=%d active=%d linked=%d\n", step,
				dropper->GetPropertyValue( ITEM_PROPERTY_DROPPER_ENABLED ).Get(), dropper->IsMarkedAsDeleted(),
				f.GetItemByID( dropper->GetID() ) == dropper, f.ConnectionExists( cube, dropper ) == pair );
		};
		state( "disable" );
		history->UndoActions();
		state( "enable" );
		history->RedoActions();
		state( "disable-again" );
		history->UndoActions();
		f.DeleteConnection( pair );
		Msg( "LINKED_LIFECYCLE active-delete counts=%d,%d endpoints=%d,%d\n",
			f.ConnectionCount()-links, f.m_deletedConnections.Count()-detached,
			cube->m_Outputs.Count(), dropper->m_Inputs.Count() );

		// Pick a free cell so the position-based delete cannot target an existing item.
		for ( int x = 1; x <= 4; ++x )
			for ( int y = 1; y <= 4; ++y )
			{
				IntVector3D pos( x, y, 0 );
				if ( f.GetFirstItemAt( pos, zero ) ) continue;
				auto *extra = f.CreateItem( QString( "ITEM_BUTTON_PEDESTAL" ), pos, zero );
				if ( !extra || f.GetFirstItemAt( pos, zero ) != extra ) return;
				const unsigned extraID = extra->GetID();
				const bool removed = f.DeleteItemAt( pos );
				Msg( "LINKED_LIFECYCLE by-cell removed=%d gone=%d\n", removed, f.GetItemByID( extraID ) == nullptr );
				return;
			}
	}
}

#include "editoruicallbacks.h"
#include "editoruimainmenu.h"
#include "editoruisubmenu.h"
#include "editoruitimeritem.h"
#include "editoractions.h"
#include "editoritemconnectionantline.h"
#include "tier1/strtools.h"

CQP2EditorMainWindow *GetMainWindow();

void GameViewButtonCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_GAME_VIEW ); }
void PreviewButtonCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_PREVIEW ); }
void UndoButtonCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_UNDO ); }
void RedoButtonCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_REDO ); }
void ExitButtonCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_QUIT ); }
void SelectAllMenuItemCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_SELECT_ALL ); }
void PortalableMenuItemCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_PORTALABLE_TOGGLE ); }
void CarveMenuItemCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_MAKE_VOID ); }
void ExtrudeMenuItemCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_MAKE_SOLID ); }
void ConnectToMenuItemCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_CONNECT_SELECTED_TO ); }
void DeleteMenuItemCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_DELETE_SELECTED_ITEMS ); }
void MainMenuButtonClickedCallback( CEditorUIPanel * ) { g_pUIManager->ShowTopMenu( TOP_MENU_FILE ); }
void EditMenuButtonClickedCallback( CEditorUIPanel * ) { g_pUIManager->ShowTopMenu( TOP_MENU_EDIT ); }
void HelpMenuButtonClickedCallback( CEditorUIPanel * ) { g_pUIManager->ShowTopMenu( TOP_MENU_HELP ); }
void NewChamberMenuItemCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_FILE_NEW ); }
void OpenChamberMenuItemCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_FILE_OPEN ); }
void SaveMenuItemCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_FILE_SAVE ); }
void SaveAsMenuItemCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_FILE_SAVE_AS ); }
void PreviewMenuItemCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_PREVIEW ); }
void PublishMenuItemCallback( CEditorUIPanel * ) { GetViewport()->FilePublish(); }
void ExportMenuItemCallback( CEditorUIPanel * ) { GetViewport()->ExecuteKeyAction( KEYACTION_EXPORT_AGAIN ); }
void HintMenuItemCallback( CEditorUIPanel * ) { g_PuzzleMaker.ClientCmd( "puzzlemaker_show_overlay_web_page hints" ); }
void KeysMenuItemCallback( CEditorUIPanel * ) { g_PuzzleMaker.ClientCmd( "puzzlemaker_show_overlay_web_page keys" ); }
void WikiMenuItemCallback( CEditorUIPanel * ) { g_PuzzleMaker.ClientCmd( "puzzlemaker_show_overlay_web_page wiki" ); }
void PuzzlemakerHomeItemCallback( CEditorUIPanel * ) { g_PuzzleMaker.ClientCmd( "puzzlemaker_show_overlay_web_page home" ); }

namespace
{
	CEditorUISubMenuItem *Row( CEditorUIPanel *panel )
	{
		return static_cast<CEditorUISubMenuItem *>( panel );
	}

	void CheckRow( CEditorUIPanel *panel )
	{
		auto *row = Row( panel );
		row->GetParentSubMenu()->SetCheckedItemIndex( row->GetMenuItemIndex() );
	}

	// Input connections take precedence. Only visible connection types consume a menu index.
	template <typename Visitor>
	void VisitConnections( CEditorItemBase *item, int index, Visitor visit )
	{
		const bool inputs = item->GetInputCountForType( CONNECTION_STANDARD ) ||
			item->GetInputCountForType( CONNECTION_TBEAM_POLARITY );
		const auto &links = inputs ? item->GetInputs() : item->GetOutputs();
		int row = 0;
		for ( int i = 0; i < links.Count(); ++i )
		{
			auto *link = links[i];
			if ( !link || ( link->GetType() != CONNECTION_STANDARD && link->GetType() != CONNECTION_TBEAM_POLARITY ) ) continue;
			if ( index != -1 && row++ != index ) continue;
			auto *other = link->GetSender() == item ? link->GetReceiver() : link->GetSender();
			if ( other ) visit( static_cast<CEditorItemConnectionAntLine *>( link ), other );
			// A click can remove the connection from the collection.
			if ( index != -1 ) return;
		}
	}
}

void TBeamActivateMenuItemCallback( CEditorUIPanel *panel )
{
	g_pUIManager->SetTBeamConnectionType( CONNECTION_STANDARD );
	CheckRow( panel );
}
void TBeamPolarityMenuItemCallback( CEditorUIPanel *panel )
{
	g_pUIManager->SetTBeamConnectionType( CONNECTION_TBEAM_POLARITY );
	CheckRow( panel );
}
void TBeamConnectionMenuItemClickedCallback( CEditorUIPanel * ) { g_pUIManager->CommitTBeamConnection(); }

void ItemSubMenuDisabled( CEditorUIPanel *panel )
{
	auto *item = static_cast<CEditorUISubMenu *>( panel )->GetItem();
	if ( !item ) return;
	item->QueueAnimation( ANIM_EDITING_DEACTIVATE );
	item->EmitSound( ITEM_SOUND_EDITING_DEACTIVATE );
}
void FlyoutMenuRevertToDefaultIndex( CEditorUIPanel *panel )
{
	static_cast<CEditorUISubMenu *>( panel )->RevertToDefaultItemIndex();
}
void ConnectionVisibilityFlyOutItemMouseEnter( CEditorUIPanel *panel ) { CheckRow( panel ); }
void ConnectionVisibilityFlyOutItemClicked( CEditorUIPanel *panel )
{
	auto *item = g_ItemManager.GetSelectedItem();
	if ( !item ) return;
	const auto visibility = ConnectionVisibility_t( Row( panel )->GetMenuItemIndex() );
	CActionFactory::Get()->AddAction( new CSetConnectionVisibility( item, visibility ) );
	g_ItemManager.EmitSound( SOUND_MENU_FOCUS );
	CheckRow( panel );
}
void ConnectionsMenuVisibleCallback( CEditorUIPanel * )
{
	auto *item = g_ItemManager.GetSelectedItem();
	if ( !item ) return;
	VisitConnections( item, -1, []( CEditorItemConnectionAntLine *, CEditorItemBase *other )
	{
		other->SetHeartAnimation( ANIM_ICON_SHOW, false );
		other->QueueHeartAnimation( ANIM_ICON_IDLE, false );
	} );
}
void ConnectionsMenuNotVisibleCallback( CEditorUIPanel * )
{
	auto *item = g_ItemManager.GetSelectedItem();
	if ( !item ) return;
	VisitConnections( item, -1, []( CEditorItemConnectionAntLine *link, CEditorItemBase *other )
	{
		link->Highlight( false );
		other->QueueHeartAnimation( ANIM_ICON_HIDE, true );
	} );
}

static void HoverConnection( CEditorUIPanel *panel, bool hover )
{
	auto *item = g_ItemManager.GetSelectedItem();
	if ( !item || Row( panel )->GetMenuItemIndex() < 0 ) return;
	VisitConnections( item, Row( panel )->GetMenuItemIndex(), [hover]( CEditorItemConnectionAntLine *link, CEditorItemBase *other )
	{
		link->Highlight( hover );
		other->QueueHeartAnimation( hover ? ANIM_ICON_HEART_HAPPY_IDLE : ANIM_ICON_IDLE, false );
	} );
}
void ConnectionsMenuItemEnterCallback( CEditorUIPanel *panel ) { HoverConnection( panel, true ); }
void ConnectionsMenuItemLeaveCallback( CEditorUIPanel *panel ) { HoverConnection( panel, false ); }
void ConnectionsMenuItemClickedCallback( CEditorUIPanel *panel )
{
	auto *item = g_ItemManager.GetSelectedItem();
	if ( !item ) return;
	const int index = Row( panel )->GetMenuItemIndex();
	if ( index >= 0 )
	{
		VisitConnections( item, index, []( CEditorItemConnectionAntLine *link, CEditorItemBase *other )
		{
			other->QueueHeartAnimation( ANIM_ICON_HEART_BREAK, false );
			link->Highlight( false );
			CActionFactory::Get()->AddAction( new CPlaceConnection( link, false ) );
			g_ItemManager.EmitSound( SOUND_REMOVE_CONNECTION );
		} );
	}
	Row( panel )->GetParentSubMenu()->ItemClicked();
}

void SelectedItemPropertyToggle( CEditorUIPanel *panel, bool flipped )
{
	auto *item = g_ItemManager.GetSelectedItem();
	if ( !item ) return;
	const auto property = Row( panel )->GetItemProperty();
	const auto value = item->GetPropertyValue( property );
	const bool enable = flipped ? value == "0" : !( value == "1" );
	g_ItemManager.SetItemProperty( item, property, QString( enable ? "1" : "0" ) );
}
void ItemPropertyToggleCallback( CEditorUIPanel *panel ) { SelectedItemPropertyToggle( panel, false ); }
void ItemPropertyToggleFlippedCallback( CEditorUIPanel *panel ) { SelectedItemPropertyToggle( panel, true ); }
void DisableOthersMenuItemCallback( CEditorUIPanel *panel )
{
	SelectedItemPropertyToggle( panel, false );
	auto *item = g_ItemManager.GetSelectedItem();
	if ( !item ) return;
	auto *row = Row( panel );
	const bool disable = item->GetPropertyValue( row->GetItemProperty() ) == "0";
	const auto &rows = row->GetParentSubMenu()->GetItems();
	bool found = false;
	for ( int i = 0; i < rows.Count() - 1; ++i )
	{
		if ( found ) rows[i]->SetGreyedOut( disable );
		if ( rows[i] == row ) found = true;
	}
}
void FlyoutMenuItemCallback( CEditorUIPanel *panel )
{
	auto *item = g_ItemManager.GetSelectedItem();
	if ( !item ) return;
	const auto property = Row( panel )->GetItemProperty();
	const int index = Row( panel )->GetMenuItemIndex();
	if ( property == ITEM_PROPERTY_ANGLED_PANEL_TYPE )
	{
		const int old = V_atoi( item->GetPropertyValue( property ).Get() );
		if ( old != index ) g_ItemManager.EmitSound( old < index ? SOUND_PANEL_RAISE : SOUND_PANEL_LOWER );
	}
	else g_ItemManager.EmitSound( SOUND_MENU_FOCUS );
	QString value;
	value.Format( "%d", index );
	g_ItemManager.SetSelectedItemProperty( property, value );
	CheckRow( panel );
}
void TimerMenuItemCallback( CEditorUIPanel *panel )
{
	if ( !g_ItemManager.GetSelectedItem() ) return;
	QString value;
	value.Format( "%d", static_cast<CEditorUITimerItem *>( panel )->GetTime() );
	g_ItemManager.SetSelectedItemProperty( ITEM_PROPERTY_TIMER_DELAY, value );
}

void SetItemCoopProperty( const char *type, bool coop )
{
	QVector<CEditorItemBase *> items;
	g_ItemManager.GetItemsOfDataType( QString( type ), items );
	if ( items.Count() && items.Tail() )
		items.Tail()->SetPropertyValue( ITEM_PROPERTY_DOOR_IS_COOP, QString( coop ? "1" : "0" ), true );
}
void CoopMenuItemCallback( CEditorUIPanel *panel )
{
	// The menu schedules the undoable action. The action re-enters with a null panel.
	if ( panel )
	{
		CActionFactory::Get()->AddAction( new CToggleUIItem( CoopMenuItemCallback ) );
		return;
	}
	const bool coop = GetMainWindow()->m_puzzle.m_bIsCoop;
	SetItemCoopProperty( coop ? "ITEM_COOP_ENTRY_DOOR" : "ITEM_ENTRY_DOOR", !coop );
	SetItemCoopProperty( coop ? "ITEM_COOP_EXIT_DOOR" : "ITEM_EXIT_DOOR", !coop );
	GetMainWindow()->m_puzzle.m_bIsCoop = !coop;
}

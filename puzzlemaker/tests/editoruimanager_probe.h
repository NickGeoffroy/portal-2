#pragma once
#include "../editoruimanager.h"
#include "../editoruimenu.h"
#include "../editoruisubmenuitem.h"

// Run on the editor thread after the seeded chamber's controls have loaded.
// Read the menu structure without triggering any file, help or publish action.
struct UIManagerProbe
{
	static unsigned Hash( unsigned hash, unsigned value ) { return ( hash ^ value ) * 16777619u; }

	static unsigned Text( unsigned hash, const CEditorUILabel *label )
	{
		const auto *text = label ? label->m_pwcsLocalizedText : nullptr;
		if ( text ) while ( *text ) hash = Hash( hash,*text++ );
		return Hash( hash,0 );
	}

	static unsigned Rows( unsigned hash, CEditorUISubMenu *menu, int &total )
	{
		const auto &rows = menu->GetItems();
		hash = Text( hash,menu->GetTitleLabel() );
		hash = Hash( hash,rows.Count() );
		total += rows.Count();
		for ( int i = 0; i < rows.Count(); ++i )
		{
			auto *row = rows[i];
			hash = Text( hash,row->GetLabel() );
			hash = Hash( hash,row->GetGreyedOut() );
			hash = Hash( hash,row->GetItemProperty() );
			hash = Hash( hash,row->GetIconControl() != nullptr );
			if ( auto *child = row->GetFlyoutMenu() ) hash = Rows( hash,child,total );
		}
		return hash;
	}

	static void Check()
	{
		auto &ui = *g_pUIManager;
		auto *prior = ui.GetFocusPanel();
		int x,y;
		ui.GetMousePos( x,y );
		unsigned hash = 2166136261u;
		int options = 0, props = 0;
		for ( int i = 0; i < ITEM_PROPERTY_COUNT; ++i )
		{
			if ( ui.m_callbacks[i] ) ++props;
			for ( const char *p = ui.m_properties[i].Get(); *p; ++p ) hash = Hash( hash,*p );
			if ( auto *list = ui.m_choices[i] )
			{
				options += list->Count();
				for ( int j = 0; j < list->Count(); ++j )
					for ( const char *p = (*list)[j].Get(); *p; ++p ) hash = Hash( hash,*p );
			}
		}
		Msg( "LINKED_MANAGER panels=%d labels=%d menus=%d props=%d options=%d hash=%08x\n",
			ui.m_panels.Count(), ui.m_labels.Count(), ui.m_menus.Count(), props, options, hash );
		for ( int i = 0; i < TOP_MENU_COUNT; ++i )
		{
			ui.ShowTopMenu( UITopMenus_t(i) );
			auto *menu = ui.m_top[i];
			int total = 0;
			hash = Rows( 2166136261u,menu->m_pSubMenus[0],total );
			Msg( "LINKED_MANAGER tab=%d rows=%d size=%dx%d hash=%08x\n",
				i,total,menu->GetWidth(),menu->GetHeight(),hash );
		}
		ui.HideTopMenus();
		ui.UpdateMousePos( 320,240 );
		ui.ShowContextMenu( nullptr,true );
		int count = 0;
		hash = Rows( 2166136261u,ui.m_context->m_pSubMenus[0],count );
		Msg( "LINKED_MANAGER background=%d hash=%08x\n",count,hash );
		ui.DisableContextMenu();

		for ( int i = 0; i < g_ItemManager.ItemCount(); ++i )
		{
			auto *item = g_ItemManager.GetItemAtIndex(i);
			if ( !item || item->GetID() < 5 || item->GetID() > 9 ) continue;
			auto *menu = ui.CreateItemSubMenu( 1,item );
			int total = 0;
			hash = Rows( 2166136261u,menu,total );
			Msg( "LINKED_MANAGER item=%u rows=%d hash=%08x\n",item->GetID(),total,hash );
			delete menu;
		}
		auto *surface = ui.CreateSurfaceSubMenu();
		count = 0;
		hash = Rows( 2166136261u,surface,count );
		Msg( "LINKED_MANAGER surface=%d hash=%08x\n",count,hash );
		delete surface;

		// Isolate a single panel for a press, drag outside and release.
		QVector<CEditorUIPanel *> saved;
		saved.Swap( ui.m_panels );
		auto old = ui.m_previous;
		bool moved = ui.m_moved;
		CEditorUIPanel panel;
		panel.SetPos( 310,230 );
		panel.SetSize( 20,20 );
		ui.m_panels.AddToTail( &panel );
		ui.SetFocusPanel( nullptr );
		UI_MouseState_t mouse = {320,240,{}};
		bool hover = ui.MouseMoveEvent( mouse );
		mouse.m_Buttons[UI_MOUSE_LEFT] = true;
		bool pressed = ui.MousePressEvent( mouse );
		mouse.m_nX = 380;
		bool drag = ui.MouseMoveEvent( mouse );
		mouse.m_Buttons[UI_MOUSE_LEFT] = false;
		ui.MouseReleaseEvent( mouse );
		Msg( "LINKED_MANAGER focus=%d%d%d%d\n",hover,pressed,drag,ui.GetFocusPanel()!=nullptr );
		ui.SetFocusPanel( prior );
		ui.m_panels.Swap( saved );
		ui.m_previous = old;
		ui.m_moved = moved;
		ui.UpdateMousePos( x,y );
	}
};

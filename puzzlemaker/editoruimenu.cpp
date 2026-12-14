#include "editoruimenu.h"

CEditorUIMenu::CEditorUIMenu() :
	m_nMaxItemWidth( 0 ), m_nMaxShortcutWidth( 0 ), m_bMarkForClose( false )
{
	m_eCurrentColor = UI_BACKGROUND_COLOR;
}

CEditorUIMenu::~CEditorUIMenu() { Clear(); }

void CEditorUIMenu::AddSubMenu( CEditorUISubMenu *menu )
{
	if ( !menu ) return;
	m_pSubMenus.AddToTail( menu );
	menu->SetParentMenu( this );
}

void CEditorUIMenu::Clear()
{
	for ( int i = 0; i < m_pSubMenus.Count(); ++i )
	{
		m_pSubMenus[i]->HideMenu();
		delete m_pSubMenus[i];
	}
	m_pSubMenus.Purge();
	m_bVisible = false;
}

void CEditorUIMenu::Disable() { SetVisible( false ); }
void CEditorUIMenu::MarkForClose() { if ( m_bVisible ) m_bMarkForClose = true; }

void CEditorUIMenu::SetVisible( bool visible )
{
	for ( int i = 0; i < m_pSubMenus.Count(); ++i )
		m_pSubMenus[i]->SetVisible( visible );
	CEditorUIPanel::SetVisible( visible );
}

void CEditorUIMenu::ComputeMenuSize()
{
	m_nWidth = m_nHeight = m_nMaxItemWidth = m_nMaxShortcutWidth = 0;
	for ( int i = 0; i < m_pSubMenus.Count(); ++i )
	{
		int width, height, item, shortcut;
		m_pSubMenus[i]->GetSubMenuSize( width, height, item, shortcut );
		if ( item > m_nMaxItemWidth ) m_nMaxItemWidth = item;
		if ( shortcut > m_nMaxShortcutWidth ) m_nMaxShortcutWidth = shortcut;
		if ( width > m_nWidth ) m_nWidth = width;
		m_nHeight += height;
	}
}

void CEditorUIMenu::ShowMenu( int x, int y, int growX, int growY )
{
	for ( int i = 0; i < m_pSubMenus.Count(); ++i )
	{
		auto *menu = m_pSubMenus[i];
		menu->SetMaxSizes( m_nMaxItemWidth, m_nMaxShortcutWidth );
		menu->SetPos( x, y );
		menu->ShowMenu( x, y, growX, growY );
		y += menu->GetHeight() + 8;
	}
	m_bVisible = true;
}

static int PlaceMenuAxis( int cursor, int size, int screen, int &direction )
{
	direction = 1;
	if ( size <= screen - cursor ) return cursor + 1;
	if ( cursor < size ) return screen / 2 - size / 2;
	direction = -1;
	return cursor - size - 1;
}

void CEditorUIMenu::Enable( int x, int y, int screenWidth, int screenHeight )
{
	ComputeMenuSize();
	int growX, growY;
	x = PlaceMenuAxis( x, m_nWidth, screenWidth, growX );
	y = PlaceMenuAxis( y, m_nHeight, screenHeight, growY );
	ShowMenu( x, y, growX, growY );
	m_nX = x;
	m_nY = y;
}

void CEditorUIMenu::Render()
{
	if ( !m_bEnabled || !m_bVisible ) return;
	for ( int i = 0; i < m_pSubMenus.Count(); ++i )
		m_pSubMenus[i]->Render();
	for ( int i = 0; i < m_pSubMenus.Count(); ++i )
		m_pSubMenus[i]->RenderFlyOuts();
}

void CEditorUIMenu::UpdateMouse( const UI_MouseState_t &mouse )
{
	CEditorUIPanel::UpdateMouse( mouse );
	for ( int i = 0; i < m_pSubMenus.Count(); ++i )
		m_pSubMenus[i]->UpdateMouse( mouse );
}

void CEditorUIMenu::UpdateSize( int width, int height )
{
	for ( int i = 0; i < m_pSubMenus.Count(); ++i )
		m_pSubMenus[i]->UpdateSize( width, height );
}

bool CEditorUIMenu::IsMouseInPanel( int x, int y )
{
	for ( int i = 0; i < m_pSubMenus.Count(); ++i )
		if ( m_pSubMenus[i]->IsMouseInPanel( x, y ) ) return true;
	return false;
}

void CEditorUIMenu::FrameUpdate()
{
	for ( int i = 0; i < m_pSubMenus.Count(); ++i )
		if ( m_pSubMenus[i]->GetVisible() ) m_pSubMenus[i]->FrameUpdate();
	if ( m_bMarkForClose )
	{
		Clear();
		m_bMarkForClose = false;
	}
}

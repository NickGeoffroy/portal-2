#include "editoruisubmenuitem.h"
#include "editoruimenu.h"

extern double g_flCurTime;

namespace
{
	const QColor EnabledText = { 0xff000000 }, DisabledText = { 0xff808080 };
	const float FlyoutDelay = 0.3f;
}

CEditorUISubMenuItem::CEditorUISubMenuItem( const QString &text, CEditorUISubMenu *parent ) :
	m_pTextLabel( nullptr ), m_nItemWidth( 0 ), m_nShortcutWidth( 0 ), m_bMousePressedOnItem( false ),
	m_pParentSubMenu( parent ), m_pShortcutLabel( nullptr ), m_pIconControl( nullptr ),
	m_pCheckBox( nullptr ), m_pButton( nullptr ), m_pFlyoutMenu( nullptr ),
	m_flFlyOutShowTime( -1 ), m_flFlyOutHideTime( -1 ), m_ePropertyType( INVALID_ITEM_PROPERTY ),
	m_nMenuItemIndex( -1 ), m_bChecked( false ), m_bIsMouseOver( false ), m_bIsFlyOutMenuItem( false )
{
	SetText( text );
	m_Colors[UI_BACKGROUND_COLOR].rgba = 0;
	m_Colors[UI_MOUSE_HOVER_COLOR].rgba = 0x80f8ff9e;
	m_Colors[UI_MOUSE_DOWN_COLOR].rgba = 0x80dfe58e;
	m_eCurrentColor = UI_BACKGROUND_COLOR;
	auto *view = GetViewport();
	m_uiCheckMarkTexture = view->LoadOpenGLTexture( QString( "palette/menu_item_checkmark.png" ) );
	m_uiUnselectedRadioButtonTexture = view->LoadOpenGLTexture( QString( "palette/menu_item_radiobutton_unselected.png" ) );
	m_uiFlyoutTexture = view->LoadOpenGLTexture( QString( "palette/flyout_menu_icon.png" ) );
}

CEditorUISubMenuItem::~CEditorUISubMenuItem()
{
	// CEditorUIPanel has no virtual destructor. Destroy the owned icon through
	// the concrete type so a push button also releases its text label.
	if ( m_pCheckBox ) delete m_pCheckBox;
	else delete m_pButton;
	if ( m_pFlyoutMenu ) m_pFlyoutMenu->HideMenu();
	delete m_pFlyoutMenu;
	delete m_pTextLabel;
	delete m_pShortcutLabel;
}

void CEditorUISubMenuItem::SetText( const QString &text )
{
	if ( !m_pTextLabel )
	{
		m_pTextLabel = new CEditorUILabel;
		m_pTextLabel->SetTextFont( UI_FIXED_MEDIUM_FONT );
		m_pTextLabel->SetText( text, true );
		m_pTextLabel->SetVisible( m_bVisible );
		m_pTextLabel->SetTextColor( EnabledText );
	}
	else m_pTextLabel->SetText( text, true );
	ResizeSubMenuItem();
}

void CEditorUISubMenuItem::SetShortcut( KeyAction_t action, const char *text )
{
	const QString shortcut = action == KEYACTION_NONE ? QString( text ) : KeyBinding_GetShortcutStringForKeyAction( action );
	if ( !m_pShortcutLabel )
	{
		m_pShortcutLabel = new CEditorUILabel;
		m_pShortcutLabel->SetText( shortcut, true );
		m_pShortcutLabel->SetTextFont( UI_FIXED_SMALL_FONT_ITALIC );
		m_pShortcutLabel->SetTextColor( QColor( 0xff8c8c8c ) );
		m_pShortcutLabel->SetVisible( m_bVisible );
	}
	else m_pShortcutLabel->SetText( shortcut, true );
	ResizeSubMenuItem();
}

CEditorUILabel *CEditorUISubMenuItem::GetLabel() const { return m_pTextLabel; }
CEditorUISubMenu *CEditorUISubMenuItem::GetParentSubMenu() const { return m_pParentSubMenu; }
CEditorUISubMenu *CEditorUISubMenuItem::GetFlyoutMenu() const { return m_pFlyoutMenu; }
void CEditorUISubMenuItem::SetIsFlyOutMenuItem( bool value ) { m_bIsFlyOutMenuItem = value; }
void CEditorUISubMenuItem::SetMenuItemIndex( int index ) { m_nMenuItemIndex = index; }
int CEditorUISubMenuItem::GetMenuItemIndex() const { return m_nMenuItemIndex; }
void CEditorUISubMenuItem::SetItemProperty( ItemPropertyType_t property ) { m_ePropertyType = property; }
ItemPropertyType_t CEditorUISubMenuItem::GetItemProperty() const { return m_ePropertyType; }
void CEditorUISubMenuItem::SetChecked( bool checked ) { m_bChecked = checked; }
void CEditorUISubMenuItem::Check() { EmitCallback( UI_MOUSE_ENTER ); }
CEditorUIPanel *CEditorUISubMenuItem::GetIconControl() const { return m_pIconControl; }
void CEditorUISubMenuItem::SetButton( CEditorUIPushButton *button )
{
	m_pCheckBox = nullptr;
	m_pButton = button;
	m_pIconControl = button;
}

void CEditorUISubMenuItem::SetCheckBox( CEditorUICheckBox *box )
{
	if ( box ) box->SetParentMenuItem( this );
	m_pButton = nullptr;
	m_pCheckBox = box;
	m_pIconControl = box;
}

void CEditorUISubMenuItem::CheckBoxClicked( UI_CheckBoxState_t )
{
	EmitCallback( UI_MOUSE_CLICKED );
	g_ItemManager.EmitSound( SOUND_MENU_SELECT );
}

void CEditorUISubMenuItem::ButtonClicked( CEditorUIPushButton * )
{
	EmitCallback( UI_MOUSE_CLICKED );
	g_ItemManager.EmitSound( SOUND_MENU_SELECT );
}

void CEditorUISubMenuItem::SetFlyoutMenu( CEditorUISubMenu *menu )
{
	m_pFlyoutMenu = menu;
	if ( !menu ) return;
	menu->SetParentMenuItem( this );
	menu->SetVisible( false );
	menu->SetEnabled( false );
}

void CEditorUISubMenuItem::SetVisible( bool visible )
{
	CEditorUIPanel::SetVisible( visible );
	m_pTextLabel->SetVisible( visible );
	if ( m_pShortcutLabel ) m_pShortcutLabel->SetVisible( visible );
	if ( m_pIconControl ) m_pIconControl->SetVisible( visible );
	if ( !visible )
	{
		m_bMousePressedOnItem = false;
		if ( m_pFlyoutMenu ) m_pFlyoutMenu->SetVisible( false );
	}
}

void CEditorUISubMenuItem::SetGreyedOut( bool greyed )
{
	CEditorUIPanel::SetGreyedOut( greyed );
	if ( m_pIconControl ) m_pIconControl->SetGreyedOut( greyed );
	m_pTextLabel->SetTextColor( greyed ? DisabledText : EnabledText );
}

void CEditorUISubMenuItem::SetEnabled( bool enabled )
{
	CEditorUIPanel::SetEnabled( enabled );
	if ( m_pIconControl ) m_pIconControl->SetEnabled( enabled );
	if ( m_pFlyoutMenu ) m_pFlyoutMenu->SetEnabled( enabled );
}

void CEditorUISubMenuItem::ResizeSubMenuItem()
{
	int width, height, shortcutWidth = 0, shortcutHeight = 0;
	m_pTextLabel->GetTextSize( width, height );
	if ( m_pShortcutLabel ) m_pShortcutLabel->GetTextSize( shortcutWidth, shortcutHeight );
	m_nItemWidth = width + 71;
	m_nShortcutWidth = shortcutWidth + 16;
	m_nWidth = m_nItemWidth + m_nShortcutWidth;
	m_nHeight = 10 + ( height > shortcutHeight ? height : shortcutHeight );
	if ( m_nHeight < 28 ) m_nHeight = 28;
}

void CEditorUISubMenuItem::UpdateSize( int width, int height )
{
	m_pTextLabel->UpdateSize();
	if ( m_pShortcutLabel ) m_pShortcutLabel->UpdateSize();
	ResizeSubMenuItem();
	if ( m_pIconControl ) m_pIconControl->UpdateSize( width, height );
	if ( m_pFlyoutMenu ) m_pFlyoutMenu->UpdateSize( width, height );
}

void CEditorUISubMenuItem::GetItemSize( int &item, int &height, int &shortcut )
{
	item = m_nItemWidth;
	height = m_nHeight;
	shortcut = m_nShortcutWidth;
}

void CEditorUISubMenuItem::SetItemPos( int x, int y, int itemWidth, int shortcutWidth )
{
	SetPos( x, y );
	int w, h;
	const int center = m_nY + m_nHeight / 2;
	m_pTextLabel->GetTextSize( w, h );
	m_pTextLabel->SetPos( m_nX + 47, center - h / 2 );
	if ( m_pIconControl )
	{
		m_pIconControl->SetSize( 24, 24 );
		m_pIconControl->SetPos( m_nX + 3, center - 12 );
	}
	SetWidth( itemWidth + shortcutWidth );
	if ( m_pShortcutLabel )
	{
		m_pShortcutLabel->GetTextSize( w, h );
		m_pShortcutLabel->SetPos( m_nX + itemWidth, center - h / 2 );
	}
}

void CEditorUISubMenuItem::UpdateMouse( const UI_MouseState_t &mouse )
{
	CEditorUIPanel::UpdateMouse( mouse );
	if ( m_pIconControl ) m_pIconControl->UpdateMouse( mouse );
	if ( m_pFlyoutMenu ) m_pFlyoutMenu->UpdateMouse( mouse );
}

void CEditorUISubMenuItem::OnMouseEnter( const UI_MouseState_t &mouse )
{
	m_bIsMouseOver = true;
	if ( m_pFlyoutMenu && !m_pFlyoutMenu->GetVisible() )
		m_flFlyOutShowTime = float( g_flCurTime + FlyoutDelay );
	if ( m_pParentSubMenu && !m_pParentSubMenu->IsFlyOut() )
		g_ItemManager.EmitSound( SOUND_MENU_FOCUS );
	CEditorUIPanel::OnMouseEnter( mouse );
}

void CEditorUISubMenuItem::OnMouseLeave( const UI_MouseState_t &mouse )
{
	m_eCurrentColor = UI_BACKGROUND_COLOR;
	m_bIsMouseOver = false;
	if ( !m_pFlyoutMenu || !m_pFlyoutMenu->GetVisible() ) m_flFlyOutShowTime = -1;
	CEditorUIPanel::OnMouseLeave( mouse );
}

bool CEditorUISubMenuItem::ShouldHighlight()
{
	int x, y;
	g_pUIManager->GetMousePos( x, y );
	bool highlight = IsMouseInPanel( x, y );
	if ( m_pFlyoutMenu )
	{
		const bool visible = m_pFlyoutMenu->GetVisible();
		const bool inFlyout = visible && m_pFlyoutMenu->IsMouseInPanel( x, y );
		auto *menu = m_pParentSubMenu->GetParentMenu();
		const bool inMenu = menu && menu->IsMouseInPanel( x, y );
		highlight = highlight || inFlyout || ( visible && !inMenu );
	}
	if ( highlight ) m_eCurrentColor = UI_MOUSE_HOVER_COLOR;
	return highlight;
}

void CEditorUISubMenuItem::OnMouseHover( const UI_MouseState_t &mouse )
{
	if ( ShouldHighlight() && mouse.m_Buttons[UI_MOUSE_LEFT] )
	{
		if ( !m_pIconControl || !m_pIconControl->IsMouseInPanel( mouse.m_nX, mouse.m_nY ) )
			m_eCurrentColor = UI_MOUSE_DOWN_COLOR;
	}
	else if ( !g_pUIManager->GetFocusPanel() ) m_eCurrentColor = UI_MOUSE_HOVER_COLOR;
	CEditorUIPanel::OnMouseHover( mouse );
}

void CEditorUISubMenuItem::OnMousePressed( int x, int y, UI_MouseButtons button )
{
	if ( button == UI_MOUSE_LEFT && !( m_pIconControl && m_pIconControl->IsMouseInPanel( x, y ) ) )
	{
		m_eCurrentColor = UI_MOUSE_DOWN_COLOR;
		m_bMousePressedOnItem = true;
		m_flFlyOutShowTime = float( g_flCurTime );
	}
	CEditorUIPanel::OnMousePressed( x, y, button );
}

void CEditorUISubMenuItem::OnMouseReleased( int x, int y, UI_MouseButtons button )
{
	CEditorUIPanel::OnMouseReleased( x, y, button );
	if ( button != UI_MOUSE_LEFT ) return;
	const bool clicked = IsMouseInPanel( x, y ) && !( m_pIconControl && m_pIconControl->IsMouseInPanel( x, y ) )
		&& m_bMousePressedOnItem;
	m_bMousePressedOnItem = false;
	if ( !clicked ) return;
	m_eCurrentColor = UI_MOUSE_HOVER_COLOR;
	EmitCallback( UI_MOUSE_CLICKED );
	g_ItemManager.EmitSound( SOUND_MENU_SELECT );
	if ( !m_pFlyoutMenu && m_pParentSubMenu ) m_pParentSubMenu->ItemClicked();
}

void CEditorUISubMenuItem::ShowFlyOutMenu()
{
	int width, height, item, shortcut, screenWidth, screenHeight;
	m_pFlyoutMenu->GetSubMenuSize( width, height, item, shortcut );
	g_pUIManager->GetViewportSize( screenWidth, screenHeight );
	const bool left = width > screenWidth - ( m_nX + m_nWidth );
	const int x = left ? m_nX - width : m_nX + m_nWidth;
	const int y = height > screenHeight - m_nY ? m_nY - height : m_nY;
	m_pFlyoutMenu->SetMaxSizes( item, shortcut );
	m_pFlyoutMenu->SetPos( x, y );
	m_pFlyoutMenu->ShowMenu( x, y, left ? -1 : 1, 0 );
	m_pFlyoutMenu->SetEnabled( true );
}

void CEditorUISubMenuItem::HideFlyOutMenu()
{
	m_pFlyoutMenu->HideMenu();
	m_pFlyoutMenu->SetEnabled( false );
	m_pFlyoutMenu->SetVisible( false );
}

bool CEditorUISubMenuItem::ShouldHideFlyOutMenu()
{
	if ( m_bIsMouseOver ) return false;
	int x, y;
	g_pUIManager->GetMousePos( x, y );
	const bool inFlyout = m_pFlyoutMenu->IsMouseInPanel( x, y );
	auto *menu = m_pParentSubMenu->GetParentMenu();
	return menu && menu->IsMouseInPanel( x, y ) && !inFlyout;
}

void CEditorUISubMenuItem::FrameUpdate()
{
	if ( m_pFlyoutMenu && m_pFlyoutMenu->GetVisible() )
	{
		if ( !ShouldHideFlyOutMenu() ) m_flFlyOutHideTime = -1;
		else if ( m_flFlyOutHideTime == -1 ) m_flFlyOutHideTime = float( g_flCurTime + FlyoutDelay );
		if ( m_flFlyOutHideTime != -1 && m_flFlyOutHideTime <= g_flCurTime )
		{
			HideFlyOutMenu();
			m_flFlyOutHideTime = -1;
		}
	}
	else if ( m_pFlyoutMenu && m_flFlyOutShowTime != -1 && m_flFlyOutShowTime <= g_flCurTime )
	{
		ShowFlyOutMenu();
		m_flFlyOutShowTime = -1;
	}
	if ( m_pIconControl && m_pIconControl->GetVisible() ) m_pIconControl->FrameUpdate();
	if ( m_pFlyoutMenu && m_pFlyoutMenu->GetVisible() ) m_pFlyoutMenu->FrameUpdate();
}

void CEditorUISubMenuItem::Render()
{
	if ( !m_bEnabled || !m_bVisible ) return;
	auto *view = GetViewport();
	if ( ShouldHighlight() && !m_bGreyedOut )
	{
		view->Draw2DQuadFilled( m_nX, m_nY, m_nWidth, m_nHeight, m_Colors[m_eCurrentColor] );
		view->Draw2DBoxOutline( m_nX, m_nY, m_nWidth, m_nHeight, EnabledText );
	}
	if ( m_bIsFlyOutMenuItem )
		view->Draw2DTexturedQuad( m_nX + 3, m_nY + m_nHeight / 2 - 12, 24, 24,
			m_bChecked ? m_uiCheckMarkTexture : m_uiUnselectedRadioButtonTexture, QColor() );
	if ( m_pFlyoutMenu )
		view->Draw2DTexturedQuad( m_nX + m_nWidth - 25, m_nY + m_nHeight / 2 - 7, 15, 15,
			m_uiFlyoutTexture, m_bGreyedOut ? QColor( 0x80808080 ) : EnabledText );
	m_pTextLabel->Render();
	if ( m_pShortcutLabel ) m_pShortcutLabel->Render();
	if ( m_pIconControl ) m_pIconControl->Render();
}

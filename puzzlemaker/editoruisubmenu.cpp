#include "editoruimenu.h"
#include "editoruitimeritem.h"

extern double g_flCurTime, g_flDeltaTime;
bool g_bAnimateMenus = true;

namespace
{
	const float MenuGrowTime = 0.15f;
	const QColor Outline( 0xc4000000 ), Shadow( 0x80000000 );
}

CEditorUISubMenu::CEditorUISubMenu( const QString &title ) :
	m_bShouldUpdateSize( true ), m_nMaxItemWidth( 0 ), m_nMaxShortcutWidth( 0 ),
	m_pTitleLabel( new CEditorUILabel ), m_pParentMenu( nullptr ), m_pParentMenuItem( nullptr ),
	m_bIsFlyOut( false ), m_flGrowTimer( 0 ), m_flGrowRateX( 0 ), m_flGrowRateY( 0 ),
	m_flCurWidth( 0 ), m_flCurHeight( 0 ), m_nGrowX( 0 ), m_nGrowY( 0 ),
	m_bFullyVisible( false ), m_bIsConnectionsFlyout( false ), m_nInitialCheckedIndex( 0 ),
	m_pItem( nullptr ), m_uiErrorTexture( 0 )
{
	m_pTitleLabel->SetText( title, true );
	m_pTitleLabel->SetTextFont( UI_FIXED_SMALL_FONT );
	m_pTitleLabel->SetTextColor( QColor( 0xffe4e4e4 ) );
	m_pTitleLabel->SetVisible( false );
	int w, h;
	m_pTitleLabel->GetTextSize( w, h );
	m_nTitleBarHeight = h + 6;
	UpdateSubMenuSize();
}

CEditorUISubMenu::~CEditorUISubMenu()
{
	delete m_pTitleLabel;
	// The Win32 item table has no virtual destructor. Timer rows own two extra buttons.
	for ( int i = 0; i < m_pSubMenuItems.Count(); ++i )
	{
		auto *item = m_pSubMenuItems[i];
		if ( auto *timer = dynamic_cast<CEditorUITimerItem *>( item ) ) delete timer;
		else delete item;
	}
	m_vErrorLabels.PurgeAndDeleteElements();
}

CEditorUILabel *CEditorUISubMenu::GetTitleLabel() const { return m_pTitleLabel; }
void CEditorUISubMenu::SetParentMenu( CEditorUIMenu *menu ) { m_pParentMenu = menu; }
CEditorUIMenu *CEditorUISubMenu::GetParentMenu() const { return m_pParentMenu; }
void CEditorUISubMenu::SetIsConnectionsFlyout() { m_bIsConnectionsFlyout = true; }
bool CEditorUISubMenu::IsFlyOut() const { return m_bIsFlyOut; }
const QVector<CEditorUISubMenuItem *> &CEditorUISubMenu::GetItems() const { return m_pSubMenuItems; }

void CEditorUISubMenu::SetParentMenuItem( CEditorUISubMenuItem *item )
{
	m_pParentMenuItem = item;
	if ( item ) m_bIsFlyOut = true;
}

void CEditorUISubMenu::AddItem( CEditorUISubMenuItem *item )
{
	if ( !item ) return;
	item->SetMenuItemIndex( m_pSubMenuItems.Count() );
	item->SetVisible( false );
	m_pSubMenuItems.AddToTail( item );
	m_bShouldUpdateSize = true;
}

void CEditorUISubMenu::AddSeparator()
{
	if ( m_pSubMenuItems.Count() > 0 ) m_SeparatorIndices.AddToTail( m_pSubMenuItems.Count() );
	m_bShouldUpdateSize = true;
}

void CEditorUISubMenu::SetItem( CEditorItemBase *item )
{
	m_pItem = item;
	m_uiErrorTexture = GetViewport()->LoadOpenGLTexture( QString( "palette/item_error_icon.png" ) );
}

void CEditorUISubMenu::ItemClicked()
{
	CEditorUISubMenu *root = this;
	while ( root && root->m_pParentMenuItem )
		root = root->m_pParentMenuItem->GetParentSubMenu();
	if ( root && root->m_pParentMenu ) root->m_pParentMenu->MarkForClose();
}

void CEditorUISubMenu::SetCheckedItemIndex( int index )
{
	for ( int i = 0; i < m_pSubMenuItems.Count(); ++i )
		m_pSubMenuItems[i]->SetChecked( i == index );
}

void CEditorUISubMenu::SetDefaultCheckedItemIndex( int index )
{
	m_nInitialCheckedIndex = index;
	SetCheckedItemIndex( index );
}

void CEditorUISubMenu::RevertToDefaultItemIndex()
{
	if ( m_pSubMenuItems.IsValidIndex( m_nInitialCheckedIndex ) )
		m_pSubMenuItems[m_nInitialCheckedIndex]->Check();
}

void CEditorUISubMenu::SetMaxSizes( int itemWidth, int shortcutWidth )
{
	m_nMaxItemWidth = itemWidth;
	m_nMaxShortcutWidth = shortcutWidth;
	m_nWidth = itemWidth + shortcutWidth + 10;
}

void CEditorUISubMenu::UpdateSubMenuSize()
{
	if ( !m_bShouldUpdateSize ) return;
	if ( m_bIsFlyOut ) m_nTitleBarHeight = 0;
	m_nHeight = m_nTitleBarHeight + 10 * ( m_SeparatorIndices.Count() + 1 );
	int maxItem = 0, maxShortcut = 0;
	for ( int i = 0; i < m_pSubMenuItems.Count(); ++i )
	{
		int item, height, shortcut;
		m_pSubMenuItems[i]->GetItemSize( item, height, shortcut );
		if ( item > maxItem ) maxItem = item;
		if ( shortcut > maxShortcut ) maxShortcut = shortcut;
		m_nHeight += height;
	}
	SetMaxSizes( maxItem, maxShortcut );
	m_bShouldUpdateSize = false;
}

void CEditorUISubMenu::GetSubMenuSize( int &width, int &height, int &itemWidth, int &shortcutWidth )
{
	UpdateSubMenuSize();
	itemWidth = m_nMaxItemWidth;
	shortcutWidth = m_nMaxShortcutWidth;
	width = m_nWidth;
	height = m_nHeight;
}

void CEditorUISubMenu::SetPos( int x, int y )
{
	CEditorUIPanel::SetPos( x, y );
	int w, h;
	m_pTitleLabel->GetTextSize( w, h );
	m_pTitleLabel->SetPos( x + m_nWidth - w - 3, y + m_nTitleBarHeight / 2 - h / 2 );
}

void CEditorUISubMenu::SetVisible( bool visible )
{
	CEditorUIPanel::SetVisible( visible );
	m_pTitleLabel->SetVisible( visible && !m_bIsFlyOut );
	for ( int i = 0; i < m_pSubMenuItems.Count(); ++i )
		m_pSubMenuItems[i]->SetVisible( visible );
}

void CEditorUISubMenu::SetEnabled( bool enabled )
{
	CEditorUIPanel::SetEnabled( enabled );
	for ( int i = 0; i < m_pSubMenuItems.Count(); ++i )
		m_pSubMenuItems[i]->SetEnabled( enabled );
}

void CEditorUISubMenu::UpdateSize( int width, int height )
{
	m_pTitleLabel->UpdateSize();
	for ( int i = 0; i < m_pSubMenuItems.Count(); ++i )
		m_pSubMenuItems[i]->UpdateSize( width, height );
}

void CEditorUISubMenu::UpdateMouse( const UI_MouseState_t &mouse )
{
	CEditorUIPanel::UpdateMouse( mouse );
	for ( int i = 0; i < m_pSubMenuItems.Count(); ++i )
		m_pSubMenuItems[i]->UpdateMouse( mouse );
}

bool CEditorUISubMenu::IsMouseInPanel( int x, int y )
{
	if ( CEditorUIPanel::IsMouseInPanel( x, y ) ) return true;
	for ( int i = 0; i < m_pSubMenuItems.Count(); ++i )
	{
		auto *flyout = m_pSubMenuItems[i]->GetFlyoutMenu();
		if ( flyout && flyout->GetVisible() && flyout->IsMouseInPanel( x, y ) ) return true;
	}
	return false;
}

int CEditorUISubMenu::GetHeightAtIndex( int index )
{
	int height = 0;
	for ( int i = 0; i < index; ++i )
	{
		height += m_pSubMenuItems[i]->GetHeight();
		if ( m_SeparatorIndices.Find( i + 1 ) != -1 ) height += 10;
	}
	return height;
}

void CEditorUISubMenu::FinishOpening()
{
	m_bFullyVisible = true;
	if ( !m_bIsFlyOut ) m_pTitleLabel->SetVisible( true );
	for ( int i = 0; i < m_pSubMenuItems.Count(); ++i )
		m_pSubMenuItems[i]->SetVisible( true );
}

void CEditorUISubMenu::ShowMenu( int x, int y, int growX, int growY )
{
	int top = y + m_nTitleBarHeight + 5;
	for ( int i = 0; i < m_pSubMenuItems.Count(); ++i )
	{
		auto *item = m_pSubMenuItems[i];
		item->SetItemPos( x + 5, top, m_nMaxItemWidth, m_nMaxShortcutWidth );
		top += item->GetHeight();
		if ( m_SeparatorIndices.Find( i + 1 ) != -1 ) top += 10;
	}
	m_bVisible = true;
	EmitCallback( UI_SUB_MENU_SHOW );
	if ( !g_bAnimateMenus )
	{
		FinishOpening();
		return;
	}
	m_bFullyVisible = false;
	m_flGrowTimer = float( g_flCurTime + MenuGrowTime );
	m_flGrowRateX = m_nWidth * ( 1.0f / MenuGrowTime );
	m_flGrowRateY = m_nHeight * ( 1.0f / MenuGrowTime );
	m_nGrowX = growX;
	m_nGrowY = growY;
	m_flCurWidth = growX ? 0.0f : float( m_nWidth );
	m_flCurHeight = growY ? 0.0f : float( m_nHeight );
}

void CEditorUISubMenu::HideMenu()
{
	if ( m_bEnabled ) EmitCallback( UI_SUB_MENU_HIDE );
}

void CEditorUISubMenu::FrameUpdate()
{
	for ( int i = 0; i < m_pSubMenuItems.Count(); ++i )
		if ( m_pSubMenuItems[i]->GetVisible() ) m_pSubMenuItems[i]->FrameUpdate();

	int x, y;
	g_pUIManager->GetMousePos( x, y );
	if ( m_bVisible && !m_bFullyVisible )
	{
		if ( m_nGrowX ) m_flCurWidth = float( m_flCurWidth + m_flGrowRateX * g_flDeltaTime );
		if ( m_nGrowY ) m_flCurHeight = float( m_flCurHeight + m_flGrowRateY * g_flDeltaTime );
		if ( IsMouseInPanel( x, y ) || g_flCurTime >= m_flGrowTimer ) FinishOpening();
	}
	if ( m_pParentMenuItem && m_bIsConnectionsFlyout )
	{
		for ( int i = 0; i < m_pSubMenuItems.Count(); ++i )
			if ( m_pSubMenuItems[i]->IsMouseInPanel( x, y ) ) break;
	}
	CheckItemForErrors();
}

void CEditorUISubMenu::CheckItemForErrors()
{
	m_vErrorLabels.PurgeAndDeleteElements();
	if ( !m_pItem ) return;
	for ( int i = 0; i < INVALID_STATE_COUNT; ++i )
	{
		const auto state = InvalidItemState_t( i );
		if ( !m_pItem->GetInvalidFlag( state ) ) continue;
		auto *label = new CEditorUILabel;
		label->SetText( g_pUIManager->GetItemErrorString( state ), true );
		label->SetTextFont( UI_FIXED_SMALL_FONT );
		label->SetTextColor( QColor( 0xff000000 ) );
		label->SetVisible( true );
		m_vErrorLabels.AddToTail( label );
	}
}

void CEditorUISubMenu::RenderErrors()
{
	if ( !m_vErrorLabels.Count() ) return;
	int height = -5;
	for ( int i = 0; i < m_vErrorLabels.Count(); ++i )
	{
		int w, h;
		m_vErrorLabels[i]->GetTextSize( w, h );
		height += h + 5;
	}
	height = ( height < 40 ? 40 : height ) + 10;
	int y = m_nY - height;
	auto *view = GetViewport();
	view->Draw2DQuadFilled( m_nX, y, m_nWidth, height, QColor( 0xb900d8ff ) );
	view->Draw2DBoxOutline( m_nX, y, m_nWidth, height, QColor( 0xff009ea5 ) );
	view->Draw2DTexturedQuad( m_nX + 5, y + height / 2 - 20, 40, 40, m_uiErrorTexture, QColor() );
	y += 5;
	for ( int i = 0; i < m_vErrorLabels.Count(); ++i )
	{
		auto *label = m_vErrorLabels[i];
		label->SetPos( m_nX + 50, y );
		label->Render();
		int w, h;
		label->GetTextSize( w, h );
		y += h + 5;
	}
}

void CEditorUISubMenu::RenderFlyOuts()
{
	for ( int i = 0; i < m_pSubMenuItems.Count(); ++i )
	{
		auto *menu = m_pSubMenuItems[i]->GetFlyoutMenu();
		if ( menu ) menu->Render();
	}
}

void CEditorUISubMenu::Render()
{
	if ( !m_bEnabled || !m_bVisible ) return;
	auto *view = GetViewport();
	if ( !m_bFullyVisible )
	{
		const int x = m_nGrowX == -1 ? int( m_nX + m_nWidth - m_flCurWidth ) : m_nX;
		const int y = m_nGrowY == -1 ? int( m_nY + m_nHeight - m_flCurHeight ) : m_nY;
		view->Draw2DBoxOutline( x, y, int( m_flCurWidth ), int( m_flCurHeight ), Outline );
		return;
	}

	if ( !m_bIsFlyOut )
	{
		view->Draw2DQuadFilled( m_nX, m_nY, m_nWidth, m_nTitleBarHeight, Outline );
		RenderErrors();
	}
	const int top = m_nY + m_nTitleBarHeight, height = m_nHeight - m_nTitleBarHeight;
	view->Draw2DQuadFilled( m_nX, top, 40, height, QColor( 0xf0c8c8c8 ) );
	view->Draw2DQuadFilled( m_nX + 40, top, m_nWidth - 40, height, QColor( 0xf0e4e4e4 ) );
	for ( int i = 0; i < m_SeparatorIndices.Count(); ++i )
	{
		const int y = top + GetHeightAtIndex( m_SeparatorIndices[i] );
		view->Draw2DLine( m_nX + 45, y, m_nX + m_nWidth - 5, y, Outline );
		view->Draw2DLine( m_nX + 45, y + 1, m_nX + m_nWidth - 5, y + 1, QColor() );
	}
	view->Draw2DBoxOutline( m_nX, top, m_nWidth - 1, height, Outline );
	view->Draw2DQuadFilled( m_nX - 4, m_nY + 3, 4, m_nHeight, Shadow );
	view->Draw2DQuadFilled( m_nX, m_nY + m_nHeight, m_nWidth - 4, 3, Shadow );
	m_pTitleLabel->Render();
	for ( int i = 0; i < m_pSubMenuItems.Count(); ++i )
		m_pSubMenuItems[i]->Render();
}

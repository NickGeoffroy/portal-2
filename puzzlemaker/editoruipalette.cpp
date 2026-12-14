#include "editoruipalette.h"
#include "editoruidraggablebutton.h"
#include "editoruiborderstyle.h"
#include "editoruisubmenu.h"

extern double g_flCurTime;
bool IsPointInQuad( int, int, int, int, int, int );

namespace
{
	const float SlideTime = 0.15f;
	bool Contains( int left, int top, int width, int height, int x, int y )
	{
		return x >= left && x <= left + width && y >= top && y <= top + height;
	}
}

CEditorUIPalette::CEditorUIPalette() :
	m_alpha( 1 ), m_pGrid( nullptr ), m_slide( 0 ), m_duration( 0 ), m_endTime( 0 ),
	m_currentWidth( 0 ), m_leaveTime( 0 ), m_drawFooter( false ), m_orderNumber( 0 ),
	m_pActive( nullptr ), m_open( false ), m_pTabLabel( nullptr ), m_tab( PALETTE_ITEMS )
{
	SetColor( UI_BORDER_COLOR, EditorBorder::BorderColor( EditorBorder::ActiveTextAlpha ) );
	SetColor( UI_BACKGROUND_COLOR, QColor( 0xc4ffffff ) );
	m_pTab = g_pUIManager->CreateUIPanel();
	m_pTab->SetVisible( false );
	InitTab( PALETTE_ITEMS, QString( "#PORTAL2_PuzzleEditor_Palette_tab_items" ) );
	InitFooter();
	SetCanHaveFocus( false );
}

void CEditorUIPalette::InitTab( UI_PaletteTabs_t, const QString &text )
{
	if ( m_pTabLabel ) { m_pTabLabel->SetText( text, true ); return; }
	m_pTabLabel = g_pUIManager->CreateLabel();
	m_pTabLabel->SetText( text, true );
	m_pTabLabel->SetTextFont( UI_FIXED_MEDIUM_FONT );
	m_pTabLabel->SetVisible( false );
}

void CEditorUIPalette::InitFooter()
{
	auto label = []( const char *text, UI_TextFont_t font )
	{
		auto *result = g_pUIManager->CreateLabel();
		result->SetText( QString( text ), true );
		result->SetTextFont( font );
		result->SetVisible( false );
		return result;
	};
	m_pName = label( "", UI_FIXED_SMALL_FONT );
	m_pCost = label( "AAAA-000", UI_FIXED_TINY_FONT );
	m_pOrder = label( "$100,200", UI_FIXED_TINY_FONT );
}

void CEditorUIPalette::LoadResources()
{
	auto *view = GetViewport();
	const unsigned blank = view->LoadOpenGLTexture( QString( "palette/_blank.png" ) );
	m_buttons.RemoveAll();
	for ( int i = 0; i < Columns * Rows; ++i )
	{
		auto *button = g_pUIManager->CreateUIDraggableButton();
		button->SetTexture( blank );
		button->SetEnabled( false );
		m_buttons.AddToTail( button );
	}
	const unsigned count = g_ItemManager.GetItemDataCount();
	for ( unsigned i = 0; i < count; ++i )
	{
		const auto &data = g_ItemManager.GetItemDataFromIndex( i );
		for ( int j = 0; j < data.subtypes.Count(); ++j )
		{
			const auto &type = data.subtypes[j];
			if ( !type.paletteIcon.Length() ) continue;
			const auto &pos = type.palettePos;
			const int slot = pos.x() + Columns * pos.y() + pos.z();
			if ( slot < 0 || slot >= Columns * Rows ) continue;
			auto *button = m_buttons[slot];
			button->SetTexture( view->LoadOpenGLTexture( type.paletteIcon ) );
			button->SetIndex( i, j );
			button->SetEnabled( false );
			// The first 32 entries define the grid. The tail references populated slots.
			m_buttons.AddToTail( button );
		}
	}
	m_pGrid = g_pUIManager->CreateUIPanel();
	m_pGrid->SetEnabled( false );
	m_pGrid->SetVisible( false );
	HidePalette( false );
}

void CEditorUIPalette::UpdateTabs()
{
	int w, h;
	m_pTabLabel->GetTextSize( w, h );
	const int padding = 8;
	const int width = clamp( w + 2 * padding, m_cell + 5, m_gridWidth );
	const int y = m_gridY - TabHeight;
	m_pTab->SetPos( m_gridX, y );
	m_pTab->SetSize( width, TabHeight );
	m_pTabLabel->SetPos( m_gridX + ( width - w ) / 2, y + ( TabHeight - h ) / 2 );
}

void CEditorUIPalette::UpdateSize( int, int height )
{
	m_cell = height / 12;
	m_sideWidth = height / 80;
	m_handleWidth = m_sideWidth > 10 ? m_sideWidth : 10;
	SetPos( 0, 0 );
	m_gridX = m_sideWidth + m_handleWidth;
	int w, h;
	m_pName->GetTextSize( w, h );
	const int footer = h + 5;
	m_gridHeight = Rows * m_cell + footer + 13;
	m_gridWidth = Columns * m_cell + 14;
	if ( m_open && !m_slide ) m_currentWidth = float( m_gridWidth );
	m_gridY = height / 2 - m_gridHeight / 2;
	for ( int i = 0; i < Columns * Rows; ++i )
	{
		m_buttons[i]->SetSize( m_cell, m_cell );
		m_buttons[i]->SetPos( m_gridX + 6 + ( i % Columns ) * ( m_cell + 1 ),
			m_gridY + 5 + ( i / Columns ) * ( m_cell + 1 ) );
	}
	const int bottom = m_gridY + m_gridHeight;
	m_pName->SetPos( m_gridX + 10, bottom - footer + 2 );
	m_pCost->GetTextSize( w, h );
	m_pCost->SetPos( m_gridX + 10, bottom - h - 5 );
	int orderHeight;
	m_pOrder->GetTextSize( w, orderHeight );
	m_pOrder->SetPos( m_gridX + 10, bottom - h - orderHeight - 9 );
	m_sideBevel = EditorBorder::Bevel( m_sideWidth );
	m_handleBevel = EditorBorder::Bevel( m_handleWidth );
	m_sideHeight = m_gridHeight + 2 * m_handleBevel;
	m_sideX = 0;
	m_sideY = m_gridY - m_handleBevel;
	m_handleX = m_sideWidth;
	m_handleY = m_gridY;
	m_handleHeight = m_gridHeight;
	m_pGrid->SetPos( 0, m_sideY );
	m_pGrid->SetSize( m_sideWidth + m_gridWidth, m_gridHeight );
	SetSize( m_gridX + m_gridWidth + 30, height );
	UpdateTabs();
}

int CEditorUIPalette::GetTopYPos() const { return m_sideY - m_sideBevel; }
int CEditorUIPalette::GetBottomYPos() const { return m_sideY + m_sideHeight + m_sideBevel; }
int CEditorUIPalette::GetPaletteXPos() { return m_gridX; }
int CEditorUIPalette::GetPaletteWidth() { return m_gridWidth; }
float CEditorUIPalette::GetCurrentPaletteWidth() { return m_currentWidth; }
bool CEditorUIPalette::IsPaletteVisible() { return m_open; }
bool CEditorUIPalette::IsSliding() { return m_currentWidth != m_gridWidth || m_currentWidth == 0; }
bool CEditorUIPalette::IsMouseOnSidebarButton( int x, int y )
{
	return Contains( m_handleX, m_handleY, m_handleWidth, m_handleHeight, x, y );
}
bool CEditorUIPalette::IsMouseOnPalette( int x, int y )
{
	return Contains( m_gridX, m_gridY, m_gridWidth, m_gridHeight, x, y ) || IsMouseOnTabButtons( x, y );
}
bool CEditorUIPalette::IsMouseOnTabButtons( int x, int y )
{
	return m_open && m_currentWidth == m_gridWidth && m_pTab->IsMouseInPanel( x, y );
}
bool CEditorUIPalette::IsMouseOnSidebar( int x, int y )
{
	return IsPointInQuad( m_sideX, GetTopYPos(), m_sideWidth + m_handleWidth, GetBottomYPos() - GetTopYPos(), x, y );
}
bool CEditorUIPalette::IsMouseInActivePalette( int x, int y )
{
	if ( !m_open ) return IsMouseOnSidebar( x, y );
	return IsPointInQuad( 0, m_handleY, m_nWidth, m_gridHeight, x, y ) || IsMouseOnTabButtons( x, y );
}

void CEditorUIPalette::UpdateOrderNumber( QString &text )
{
	text.Format( "order no: AAAA-%03u", ++m_orderNumber % 1000 );
}
int CEditorUIPalette::GetNewItemCost( int index ) { return ( index + 1 ) * 0x14981; }

void CEditorUIPalette::SetActiveItemButton( CEditorUIDraggableButton *button )
{
	m_pActive = button;
	if ( !button ) return;
	int index, subtype;
	button->GetIndex( index, subtype );
	QString name, cost;
	if ( index >= 0 && unsigned( index ) < g_ItemManager.GetItemDataCount() )
	{
		const auto &types = g_ItemManager.GetItemDataFromIndex( index ).subtypes;
		if ( types.IsValidIndex( subtype ) )
		{
			name = types[subtype].paletteName;
			cost.Format( "$%d", GetNewItemCost( index ) );
		}
	}
	m_pName->SetText( name, true );
	m_pCost->SetText( cost, true );
}

void CEditorUIPalette::UpdateFooter( int x, int y )
{
	const bool active = m_pActive && m_pActive->IsMouseInPanel( x, y ) && m_open;
	m_pName->SetVisible( active );
	m_pCost->SetVisible( false );
	if ( active ) m_drawFooter = false;
}

void CEditorUIPalette::OnMouseEnter( const UI_MouseState_t & ) { m_leaveTime = 0; }
void CEditorUIPalette::OnMouseLeave( const UI_MouseState_t & ) { m_leaveTime = float( g_flCurTime ); }
void CEditorUIPalette::OnMouseHover( const UI_MouseState_t &mouse )
{
	if ( g_nOpState == VWPT_PRESS_PIECE_LOCK || g_nOpState == VWPT_PALETTE_SUPPRESSED ) return;
	if ( IsMouseOnSidebar( mouse.m_nX, mouse.m_nY ) ) ShowPalette();
	else UpdateFooter( mouse.m_nX, mouse.m_nY );
}
void CEditorUIPalette::OnMousePressed( int x, int y, UI_MouseButtons )
{
	if ( !IsMouseOnSidebar( x, y ) && !IsMouseOnPalette( x, y ) )
		HidePalette( false );
}

void CEditorUIPalette::ShowPalette()
{
	if ( m_open ) return;
	for ( int i = 0; i < m_buttons.Count(); ++i ) m_buttons[i]->SetEnabled( true );
	m_pGrid->SetEnabled( true );
	m_pActive = nullptr;
	QString order;
	UpdateOrderNumber( order );
	m_pOrder->SetText( order, true );
	m_pOrder->SetVisible( false );
	if ( !g_bAnimateMenus )
	{
		m_slide = 1;
		FinishSlide();
	}
	else if ( !m_slide )
	{
		m_slide = 1;
		m_duration = SlideTime;
		m_endTime = float( g_flCurTime + SlideTime );
		m_currentWidth = 0;
	}
	g_ItemManager.EmitSound( SOUND_MENU_FOCUS );
	m_open = true;
}

void CEditorUIPalette::HidePalette( bool animate )
{
	if ( !m_open ) return;
	m_pGrid->SetEnabled( false );
	m_pActive = nullptr;
	m_pTabLabel->SetVisible( false );
	m_pTab->SetEnabled( false );
	m_pOrder->SetVisible( false );
	m_pName->SetVisible( false );
	m_pCost->SetVisible( false );
	if ( !animate || !g_bAnimateMenus )
	{
		m_slide = -1;
		FinishSlide();
	}
	else if ( !m_slide )
	{
		m_slide = -1;
		m_duration = SlideTime;
		m_endTime = float( g_flCurTime + SlideTime );
		m_currentWidth = float( m_gridWidth );
	}
}

void CEditorUIPalette::FinishSlide()
{
	if ( m_slide == 1 )
	{
		m_currentWidth = float( m_gridWidth );
		m_pTabLabel->SetVisible( true );
		m_pTab->SetEnabled( true );
	}
	else
	{
		m_currentWidth = 0;
		m_open = false;
		for ( int i = 0; i < m_buttons.Count(); ++i ) m_buttons[i]->SetEnabled( false );
	}
	m_slide = 0;
}

float EaseOutCubic( float elapsed, float start, float change, float duration )
{
	const double t = double( elapsed ) / duration - 1.0;
	return float( change * ( t * t * t + 1.0 ) + start );
}

void CEditorUIPalette::CalculateCurrentPaletteWidth()
{
	// The panel computes the normalized curve in single precision before pixel rounding.
	float t = float( 1.0 - ( m_endTime - g_flCurTime ) / m_duration );
	t = ( t < 0 ? 0 : t > 1 ? 1 : t ) - 1;
	const float offset = m_gridWidth * ( t * t * t + 1 );
	m_currentWidth = m_slide == 1 ? offset + 0.5f : m_gridWidth - offset - 0.5f;
	if ( m_currentWidth < 0 ) m_currentWidth = 0;
	if ( m_currentWidth > m_gridWidth ) m_currentWidth = float( m_gridWidth );
}

void CEditorUIPalette::FrameUpdate()
{
	if ( m_slide )
	{
		CalculateCurrentPaletteWidth();
		int x = 0, y = 0;
		if ( m_slide == 1 ) g_pUIManager->GetMousePos( x, y );
		if ( g_flCurTime >= m_endTime || ( m_slide == 1 && IsMouseOnPalette( x, y ) ) ) FinishSlide();
	}
	if ( m_leaveTime != 0 && g_flCurTime > m_leaveTime )
	{
		HidePalette( true );
		m_leaveTime = 0;
	}
}

void CEditorUIPalette::FadePalette( float scale )
{
	for ( int i = 0; i < m_buttons.Count(); ++i ) m_buttons[i]->SetAlphaScale( scale );
	auto fade = [scale]( CEditorUILabel *label )
	{
		const unsigned rgb = label->GetTextColor().rgba & 0x00ffffff;
		label->SetTextColor( EditorBorder::Fade( QColor( rgb | 0xff000000 ), scale ) );
	};
	fade( m_pTabLabel );
	fade( m_pOrder );
	m_alpha = scale;
}

void CEditorUIPalette::Render()
{
	if ( !m_bVisible ) return;
	auto *view = GetViewport();
	const QColor side = EditorBorder::BorderColor( m_open && m_slide != -1 ?
		EditorBorder::ActiveAlpha : EditorBorder::HoverAlpha );
	view->Draw2DQuadFilled( m_sideX, m_sideY, m_sideWidth, m_sideHeight, side );
	auto bevels = [view, side]( int x, int y, int w, int h, int bevel )
	{
		view->Draw2DTriangleFilled( x, y - bevel, x, y, x + w, y, side );
		view->Draw2DTriangleFilled( x, y + h, x, y + h + bevel, x + w, y + h, side );
	};
	bevels( m_sideX, m_sideY, m_sideWidth, m_sideHeight, m_sideBevel );
	bevels( m_handleX, m_handleY, m_handleWidth, m_handleHeight, m_handleBevel );
	const int grip = int( m_sideX + m_sideWidth + m_currentWidth ) + ( m_open ? m_handleWidth : 0 );
	view->Draw2DQuadFilled( grip, m_handleY, m_handleWidth, m_handleHeight, side );
	const int count = m_handleWidth / 3 - 1;
	const int gripY = m_handleY + m_handleHeight / 2 - 15;
	for ( int i = 0; i < count; ++i )
	{
		const int x = grip + m_handleWidth / 2 - count * 3 / 2 + i * 3;
		view->Draw2DLine( x, gripY, x, gripY + 30, QColor() );
	}
	if ( !m_open ) return;
	view->Draw2DQuadFilled( m_handleX, m_handleY, m_handleWidth, m_handleHeight, side );
	const int bottom = m_gridY + m_gridHeight, right = int( m_gridX + m_currentWidth );
	const bool full = m_currentWidth == m_gridWidth;
	const QColor border = EditorBorder::Fade( m_Colors[UI_BORDER_COLOR], m_alpha );
	const QColor grid = EditorBorder::BorderColor( int( 56 * m_alpha ) );
	view->Draw2DQuadFilled( m_gridX, m_gridY, int( m_currentWidth ), m_gridHeight,
		EditorBorder::Fade( m_Colors[UI_BACKGROUND_COLOR], m_alpha ) );
	view->Draw2DQuadFilled( m_gridX, bottom, int( m_currentWidth - 3 ), 4, EditorBorder::BorderColor( int( 81 * m_alpha ) ) );
	view->Draw2DLine( m_gridX, bottom, right, bottom, border );
	view->Draw2DLine( right, bottom, right, m_gridY, border );
	for ( int col = 1; col < Columns; ++col )
	{
		const int offset = m_gridWidth - 5 - col * ( m_cell + 1 );
		if ( m_currentWidth <= offset ) continue;
		const int x = int( m_gridX + m_currentWidth - offset );
		view->Draw2DLine( x, m_gridY + 5, x, m_gridY + 5 + Rows * ( m_cell + 1 ), grid );
	}
	if ( m_currentWidth > 5 )
	{
		const int x = m_gridX + ( full ? 5 : 0 );
		for ( int row = 1; row < Rows; ++row )
		{
			const int y = m_gridY + 5 + row * ( m_cell + 1 );
			view->Draw2DLine( x, y, x + int( m_currentWidth - 10 ), y, grid );
		}
	}
	if ( !full )
	{
		view->Draw2DLine( m_gridX, m_gridY, right, m_gridY, border );
		return;
	}
	const int tabY = m_pTab->GetYPos(), tabRight = m_gridX + m_pTab->GetWidth();
	const QColor tab = EditorBorder::Fade( QColor( m_tab == PALETTE_ITEMS ? 0xc4ffffff : 0xc4c4c4c4 ), m_alpha );
	view->Draw2DQuadFilled( m_gridX, tabY, 5, TabHeight, tab );
	view->Draw2DLine( m_gridX, tabY, m_gridX, bottom, border );
	view->Draw2DLine( m_gridX, tabY, m_gridX + 5, tabY, border );
	view->Draw2DQuadFilled( m_gridX + 5, tabY, m_pTab->GetWidth() - 5, TabHeight, tab );
	view->Draw2DLine( m_gridX + 4, tabY, tabRight, tabY, border );
	view->Draw2DLine( tabRight, tabY, tabRight, m_gridY, border );
	if ( m_tab != PALETTE_ITEMS ) view->Draw2DLine( m_gridX + 4, m_gridY, tabRight, m_gridY, border );
	view->Draw2DLine( tabRight, m_gridY, right, m_gridY, border );
	if ( m_drawFooter )
		view->Draw2DBoxOutline( m_gridX + 5, m_gridY + Rows * m_cell + 18, int( 2.5f * m_cell ), 26, grid );
}

#include "editoruitimeritem.h"

CEditorUITimerItem::CEditorUITimerItem( const QString &text, CEditorUISubMenu *parent ) :
	CEditorUISubMenuItem( text, parent ), m_pUp( nullptr ), m_pDown( nullptr ),
	m_nTime( 0 ), m_nTens( 0 ), m_nOnes( 0 ), m_nTimerX( 0 ), m_nTimerY( 0 )
{
	CreateTimerControls();
	LoadTimerTextures();
}

CEditorUITimerItem::~CEditorUITimerItem()
{
	delete m_pUp;
	delete m_pDown;
}

void CEditorUITimerItem::SetButtonColors( CEditorUIPushButton *button )
{
	button->SetColor( UI_BORDER_COLOR, QColor( 0x80000000 ) );
	button->SetColor( UI_NORMAL_COLOR, QColor( 0xffd2d2d2 ) );
	button->SetColor( UI_MOUSE_HOVER_COLOR, QColor( 0xffe6e6e6 ) );
	button->SetColor( UI_MOUSE_DOWN_COLOR, QColor() );
}

void CEditorUITimerItem::CreateTimerControls()
{
	auto *view = GetViewport();
	auto makeButton = [this, view]( const char *path )
	{
		auto *button = new CEditorUIPushButton;
		button->SetTexture( view->LoadOpenGLTexture( QString( path ) ) );
		button->SetSize( 24, 24 );
		SetButtonColors( button );
		button->SetParentMenuItem( this );
		return button;
	};
	m_pUp = makeButton( "palette/timer_button_up.png" );
	m_pDown = makeButton( "palette/timer_button_down.png" );
	ResizeSubMenuItem();
}

void CEditorUITimerItem::LoadTimerTextures()
{
	auto *view = GetViewport();
	m_start = view->LoadOpenGLTexture( QString( "palette/lcd_start.png" ) );
	m_noReset = view->LoadOpenGLTexture( QString( "palette/lcdnoreset.png" ) );
	m_timer = view->LoadOpenGLTexture( QString( "palette/lcdtimer.png" ) );
	m_blank = view->LoadOpenGLTexture( QString( "palette/lcd_null.png" ) );
	for ( int i = 0; i < 10; ++i )
	{
		QString path;
		path.Format( "palette/lcd000%d.png", i );
		m_digits[i] = view->LoadOpenGLTexture( path );
	}
}

void CEditorUITimerItem::SetTimeString()
{
	m_nTens = m_nTime / 10;
	m_nOnes = m_nTime % 10;
}

void CEditorUITimerItem::SetTime( int seconds )
{
	m_nTime = seconds;
	SetTimeString();
}

int CEditorUITimerItem::GetTime() const { return m_nTime; }

void CEditorUITimerItem::ButtonClicked( CEditorUIPushButton *button )
{
	// Zero means the timer never resets. The first timed setting is three seconds.
	if ( button == m_pUp )
	{
		g_ItemManager.EmitSound( SOUND_TIMER_UP );
		if ( !m_nTime ) m_nTime = 3;
		else if ( m_nTime < 30 ) ++m_nTime;
	}
	else if ( button == m_pDown )
	{
		g_ItemManager.EmitSound( SOUND_TIMER_DOWN );
		if ( m_nTime > 3 ) --m_nTime;
		else if ( m_nTime == 3 ) m_nTime = 0;
	}
	SetTimeString();
	EmitCallback( UI_MOUSE_CLICKED );
}

void CEditorUITimerItem::SetVisible( bool visible )
{
	CEditorUISubMenuItem::SetVisible( visible );
	m_pUp->SetVisible( visible );
	m_pDown->SetVisible( visible );
	m_pTextLabel->SetVisible( false );
}

void CEditorUITimerItem::SetEnabled( bool enabled )
{
	CEditorUISubMenuItem::SetEnabled( enabled );
	m_pUp->SetEnabled( enabled );
	m_pDown->SetEnabled( enabled );
}

void CEditorUITimerItem::ResizeSubMenuItem()
{
	int height;
	m_pTextLabel->GetTextSize( m_nItemWidth, height );
	m_nWidth = m_nItemWidth;
	m_nShortcutWidth = 0;
	m_nHeight = m_pUp->GetHeight() + m_pDown->GetHeight() + 6;
}

void CEditorUITimerItem::SetTimerPos()
{
	m_nTimerX = m_nX + 35;
	m_nTimerY = m_nY;
}

void CEditorUITimerItem::SetItemPos( int x, int y, int itemWidth, int shortcutWidth )
{
	SetPos( x, y );
	SetWidth( itemWidth + shortcutWidth );
	SetTimerPos();
	m_pUp->SetSize( 24, 24 );
	m_pUp->SetPos( m_nX + 3, m_nY + m_nHeight / 4 - 12 );
	m_pDown->SetSize( 24, 24 );
	m_pDown->SetPos( m_nX + 3, m_nY + m_nHeight - m_nHeight / 4 - 12 );
}

void CEditorUITimerItem::UpdateMouse( const UI_MouseState_t &mouse )
{
	CEditorUISubMenuItem::UpdateMouse( mouse );
	m_pUp->UpdateMouse( mouse );
	m_pDown->UpdateMouse( mouse );
}

bool CEditorUITimerItem::OverButton( int x, int y ) const
{
	return m_pUp->IsMouseInPanel( x, y ) || m_pDown->IsMouseInPanel( x, y );
}

void CEditorUITimerItem::OnMouseHover( const UI_MouseState_t &mouse )
{
	if ( ShouldHighlight() && mouse.m_Buttons[UI_MOUSE_LEFT] )
	{
		if ( !OverButton( mouse.m_nX, mouse.m_nY ) ) m_eCurrentColor = UI_MOUSE_DOWN_COLOR;
	}
	else if ( !g_pUIManager->GetFocusPanel() ) m_eCurrentColor = UI_MOUSE_HOVER_COLOR;
	CEditorUIPanel::OnMouseHover( mouse );
}

void CEditorUITimerItem::OnMousePressed( int x, int y, UI_MouseButtons button )
{
	if ( button == UI_MOUSE_LEFT && !OverButton( x, y ) )
	{
		m_eCurrentColor = UI_MOUSE_DOWN_COLOR;
		m_bMousePressedOnItem = true;
	}
	CEditorUIPanel::OnMousePressed( x, y, button );
}

void CEditorUITimerItem::OnMouseReleased( int x, int y, UI_MouseButtons button )
{
	CEditorUIPanel::OnMouseReleased( x, y, button );
	if ( button != UI_MOUSE_LEFT ) return;
	if ( IsMouseInPanel( x, y ) && !OverButton( x, y ) && m_bMousePressedOnItem )
		m_eCurrentColor = UI_MOUSE_HOVER_COLOR;
	m_bMousePressedOnItem = false;
}

void CEditorUITimerItem::Render()
{
	if ( !m_bEnabled || !m_bVisible ) return;
	CEditorUISubMenuItem::Render();
	auto *view = GetViewport();
	const int width = m_nHeight / 2;
	// Keep malformed input out of the texture array without changing the saved value.
	const bool timed = m_nTime > 0 && m_nTime < 100;
	const unsigned parts[] = { m_start, timed ? m_digits[m_nTens] : m_blank,
		timed ? m_digits[m_nOnes] : m_blank, timed ? m_timer : m_noReset };
	for ( int i = 0; i < 4; ++i )
		view->Draw2DTexturedQuad( m_nTimerX + width * i, m_nTimerY, width, m_nHeight, parts[i], QColor() );
	m_pUp->Render();
	m_pDown->Render();
}

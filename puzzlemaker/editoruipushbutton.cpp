#include "editoruipushbutton.h"
#include "editoruisubmenuitem.h"

CEditorUIPushButton::CEditorUIPushButton() :
	m_eButtonState( BUTTON_NONE ), m_bAutoSize( true ), m_nTextWidth( 0 ), m_nTextHeight( 0 ),
	m_pTextLabel( nullptr ), m_pParentMenuItem( nullptr ), m_bPlayClickSound( false ), m_bPlayHoverSound( false )
{
}

CEditorUIPushButton::~CEditorUIPushButton() { delete m_pTextLabel; }
CEditorUILabel *CEditorUIPushButton::GetLabel() const { return m_pTextLabel; }
void CEditorUIPushButton::SetParentMenuItem( CEditorUISubMenuItem *parent ) { m_pParentMenuItem = parent; }
CEditorUISubMenuItem *CEditorUIPushButton::GetParentMenuItem() { return m_pParentMenuItem; }
void CEditorUIPushButton::PlayClickSound( bool play ) { m_bPlayClickSound = play; }
void CEditorUIPushButton::PlayHoverSound( bool play ) { m_bPlayHoverSound = play; }

void CEditorUIPushButton::SetText( const QString &text, UI_TextFont_t font )
{
	if ( !m_pTextLabel ) m_pTextLabel = new CEditorUILabel;
	m_pTextLabel->SetText( text, true );
	m_pTextLabel->SetTextFont( font );
	SizeButtonUsingText();
}

void CEditorUIPushButton::SetTextFont( UI_TextFont_t font )
{
	if ( !m_pTextLabel ) return;
	m_pTextLabel->SetTextFont( font );
	SizeButtonUsingText();
}

void CEditorUIPushButton::SetTextPos()
{
	if ( m_pTextLabel )
		m_pTextLabel->SetPos( m_nX + m_nWidth / 2 - m_nTextWidth / 2,
			m_nY + m_nHeight / 2 - m_nTextHeight / 2 );
}

void CEditorUIPushButton::SizeButtonUsingText()
{
	if ( !m_bAutoSize || !m_pTextLabel ) return;
	m_pTextLabel->GetTextSize( m_nTextWidth, m_nTextHeight );
	m_nWidth = m_nTextWidth + 10;
	m_nHeight = m_nTextHeight + 10;
	SetTextPos();
}

void CEditorUIPushButton::SetPos( int x, int y )
{
	CEditorUIPanel::SetPos( x, y );
	SetTextPos();
}

void CEditorUIPushButton::UpdateSize( int, int )
{
	if ( m_pTextLabel ) m_pTextLabel->UpdateSize();
	SizeButtonUsingText();
}

void CEditorUIPushButton::SetVisible( bool visible )
{
	if ( m_bVisible != visible ) m_eButtonState = BUTTON_NONE;
	CEditorUIPanel::SetVisible( visible );
	if ( m_pTextLabel ) m_pTextLabel->SetVisible( visible );
}

void CEditorUIPushButton::Render()
{
	CEditorUIPanel::Render();
	if ( m_bEnabled && m_bVisible && m_pTextLabel ) m_pTextLabel->Render();
}

void CEditorUIPushButton::OnMouseEnter( const UI_MouseState_t &mouse )
{
	CEditorUIPanel::OnMouseEnter( mouse );
	if ( m_bPlayHoverSound ) g_ItemManager.EmitSound( SOUND_MENU_FOCUS );
}

void CEditorUIPushButton::OnMouseLeave( const UI_MouseState_t &mouse )
{
	m_eCurrentColor = UI_NORMAL_COLOR;
	CEditorUIPanel::OnMouseLeave( mouse );
}

void CEditorUIPushButton::OnMouseHover( const UI_MouseState_t &mouse )
{
	if ( m_bHasFocus )
	{
		if ( mouse.m_Buttons[UI_MOUSE_LEFT] ) m_eCurrentColor = UI_MOUSE_DOWN_COLOR;
	}
	else if ( !g_pUIManager->GetFocusPanel() )
		m_eCurrentColor = UI_MOUSE_HOVER_COLOR;
}

void CEditorUIPushButton::OnMousePressed( int x, int y, UI_MouseButtons button )
{
	if ( button == UI_MOUSE_LEFT )
	{
		m_eCurrentColor = UI_MOUSE_DOWN_COLOR;
		m_eButtonState = BUTTON_PRESSED;
	}
	CEditorUIPanel::OnMousePressed( x, y, button );
}

void CEditorUIPushButton::OnMouseReleased( int x, int y, UI_MouseButtons button )
{
	if ( button == UI_MOUSE_LEFT )
	{
		if ( IsMouseInPanel( x, y ) && m_eButtonState == BUTTON_PRESSED )
		{
			ButtonClicked();
			m_eCurrentColor = UI_MOUSE_HOVER_COLOR;
		}
		m_eButtonState = BUTTON_NONE;
	}
	CEditorUIPanel::OnMouseReleased( x, y, button );
}

void CEditorUIPushButton::ButtonClicked()
{
	if ( m_pParentMenuItem ) m_pParentMenuItem->ButtonClicked( this );
	if ( m_bPlayClickSound ) g_ItemManager.EmitSound( SOUND_MENU_SELECT );
	EmitCallback( UI_MOUSE_CLICKED );
}

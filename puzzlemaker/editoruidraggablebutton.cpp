#include "editoruidraggablebutton.h"

// These functions use the editor's renderer and its own texture and primitive IDs.
void glEnable( int );
void glDisable( int );
void glBindTexture( int, int );
void glColor4ub( unsigned char, unsigned char, unsigned char, unsigned char );
void glBegin( int, int );
void glTexCoord2f( float, float );
void glVertex3f( float, float, float );
void glEnd();

CEditorUIDraggableButton::CEditorUIDraggableButton( CEditorUIPalette *palette ) :
	m_nMousePressX( 0 ), m_nMousePressY( 0 ), m_bIsMouseOver( false ),
	m_flAlphaScale( 1.0f ), m_nItemDataIndex( -1 ), m_nItemSubType( -1 ), m_pPalette( palette )
{
}

CEditorUIDraggableButton::~CEditorUIDraggableButton() {}

void CEditorUIDraggableButton::SetIndex( int index, int subType )
{
	m_nItemDataIndex = index;
	m_nItemSubType = subType;
}

void CEditorUIDraggableButton::GetIndex( int &index, int &subType ) const
{
	index = m_nItemDataIndex;
	subType = m_nItemSubType;
}

void CEditorUIDraggableButton::SetAlphaScale( float scale ) { m_flAlphaScale = scale; }

void CEditorUIDraggableButton::SetVisible( bool visible )
{
	CEditorUIPushButton::SetVisible( visible );
	m_bIsMouseOver = false;
}

void CEditorUIDraggableButton::OnMouseEnter( const UI_MouseState_t & )
{
	if ( m_pPalette->IsSliding() ) return;
	m_pPalette->SetActiveItemButton( this );
	g_ItemManager.EmitSound( SOUND_MENU_FOCUS );
	m_bIsMouseOver = true;
}

void CEditorUIDraggableButton::OnMouseLeave( const UI_MouseState_t & )
{
	m_bIsMouseOver = false;
}

void CEditorUIDraggableButton::OnMousePressed( int x, int y, UI_MouseButtons button )
{
	if ( m_pPalette->IsSliding() ) return;
	if ( button == UI_MOUSE_LEFT )
	{
		m_nMousePressX = x;
		m_nMousePressY = y;
	}
	CEditorUIPushButton::OnMousePressed( x, y, button );
}

void CEditorUIDraggableButton::ButtonClicked()
{
	if ( m_pPalette->IsSliding() ) return;
	if ( m_nItemDataIndex != -1 )
	{
		GetViewport()->ClearSelection();
		GetViewport()->PlaceItemAtMouseCursor( m_nItemDataIndex, m_nItemSubType );
		g_ItemManager.EmitSound( SOUND_MENU_SELECT );
	}
	g_pUIManager->HidePalette();
}

void CEditorUIDraggableButton::OnMouseHover( const UI_MouseState_t &mouse )
{
	if ( m_pPalette->IsSliding() || m_eButtonState != BUTTON_PRESSED || !mouse.m_Buttons[UI_MOUSE_LEFT] )
		return;

	const float dx = float( mouse.m_nX ) - float( m_nMousePressX );
	const float dy = float( mouse.m_nY ) - float( m_nMousePressY );
	if ( dx * dx + dy * dy <= 64.0f ) return;

	// Consume the press so releasing after a drag cannot place another item.
	m_eButtonState = BUTTON_NONE;
	if ( m_nItemDataIndex != -1 )
	{
		GetViewport()->ClearSelection();
		GetViewport()->StartItemDragCreation( mouse.m_nX, mouse.m_nY, m_nItemDataIndex, m_nItemSubType );
		g_ItemManager.EmitSound( SOUND_MENU_SELECT );
	}
	g_pUIManager->HidePalette();
}

void CEditorUIDraggableButton::Render()
{
	if ( !m_bEnabled || !m_bVisible ) return;
	const int texture2D = 0x44325854, quads = 0x44415551;
	const int top = GetViewport()->m_nCurHeight - m_nY;
	const int bottom = top - m_nHeight;
	glEnable( texture2D );
	glBindTexture( texture2D, m_uiTextureID );
	const unsigned color = m_Colors[m_eCurrentColor].rgba;
	glColor4ub( color, color >> 16, color >> 8, int( ( color >> 24 ) * m_flAlphaScale ) );

	// Clip the icon against the leading edge as the palette slides into view.
	const float visible = m_pPalette->GetCurrentPaletteWidth();
	const int offset = m_pPalette->GetPaletteWidth() - m_nX;
	const int edge = m_pPalette->GetPaletteXPos();
	if ( visible > edge + offset - m_nWidth && m_nWidth > 0 )
	{
		const int left = visible < edge + offset ? edge : int( visible - offset );
		const int right = int( visible - ( offset - m_nWidth ) );
		const float u = m_bIsMouseOver ? 0.05f : 1.0f - float( right - left ) / m_nWidth;
		const float v = m_bIsMouseOver ? 0.05f : 0.0f;
		const float end = m_bIsMouseOver ? 0.95f : 1.0f;
		glBegin( quads, 1 );
		glTexCoord2f( u, v );
		glVertex3f( left, bottom, 0 );
		glTexCoord2f( end, v );
		glVertex3f( right, bottom, 0 );
		glTexCoord2f( end, end );
		glVertex3f( right, top, 0 );
		glTexCoord2f( u, end );
		glVertex3f( left, top, 0 );
		glEnd();
	}
	glDisable( texture2D );
}

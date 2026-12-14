#include "editoruipanel.h"

CEditorUIPanel::CEditorUIPanel() :
	m_pCallbackFuncs(), m_bEnabled( true ), m_bGreyedOut( false ),
	m_nX( 0 ), m_nY( 0 ), m_nWidth( 0 ), m_nHeight( 0 ),
	m_bVisible( true ), m_bDrawBorder( false ), m_uiTextureID( 0 ),
	m_eCurrentColor( UI_NORMAL_COLOR ), m_bPrevMouseButtons(),
	m_bPrevMouseInPanel( false ), m_bHasFocus( false ), m_bCanHaveFocus( true )
{
	for ( int i = 0; i < UI_COLOR_TYPE_COUNT; ++i )
		m_Colors[i].rgba = 0xffffffff;
}

void CEditorUIPanel::LoadResources() {}
void CEditorUIPanel::UpdateSize( int, int ) {}
void CEditorUIPanel::SetPos( int x, int y ) { m_nX = x; m_nY = y; }
void CEditorUIPanel::GetPos( int &x, int &y ) const { x = m_nX; y = m_nY; }
int CEditorUIPanel::GetXPos() const { return m_nX; }
int CEditorUIPanel::GetYPos() const { return m_nY; }
void CEditorUIPanel::SetSize( int width, int height ) { m_nWidth = width; m_nHeight = height; }
void CEditorUIPanel::GetSize( int &width, int &height ) const { width = m_nWidth; height = m_nHeight; }
void CEditorUIPanel::SetWidth( int width ) { m_nWidth = width; }
int CEditorUIPanel::GetWidth() const { return m_nWidth; }
void CEditorUIPanel::SetHeight( int height ) { m_nHeight = height; }
int CEditorUIPanel::GetHeight() const { return m_nHeight; }
void CEditorUIPanel::SetVisible( bool visible ) { m_bVisible = visible; }
bool CEditorUIPanel::GetVisible() const { return m_bVisible; }
void CEditorUIPanel::SetEnabled( bool enabled ) { m_bEnabled = enabled; }
bool CEditorUIPanel::GetEnabled() const { return m_bEnabled; }
void CEditorUIPanel::SetGreyedOut( bool greyed ) { m_bGreyedOut = greyed; }
bool CEditorUIPanel::GetGreyedOut() const { return m_bGreyedOut; }
void CEditorUIPanel::SetBorderVisible( bool visible ) { m_bDrawBorder = visible; }
bool CEditorUIPanel::GetBorderVisible() const { return m_bDrawBorder; }
void CEditorUIPanel::SetColor( UI_ColorTypes_t type, const QColor &color ) { m_Colors[type] = color; }
QColor CEditorUIPanel::GetColor( UI_ColorTypes_t type ) const { return m_Colors[type]; }
void CEditorUIPanel::SetCurrentColor( UI_ColorTypes_t type ) { m_eCurrentColor = type; }
UI_ColorTypes_t CEditorUIPanel::GetCurrentColor() const { return m_eCurrentColor; }
void CEditorUIPanel::SetTexture( unsigned texture ) { m_uiTextureID = texture; }
unsigned CEditorUIPanel::GetTexture() const { return m_uiTextureID; }
void CEditorUIPanel::SetCanHaveFocus( bool canFocus ) { m_bCanHaveFocus = canFocus; }
bool CEditorUIPanel::CanHaveFocus() const { return m_bCanHaveFocus; }
void CEditorUIPanel::SetFocus( bool focus ) { m_bHasFocus = focus; }
bool CEditorUIPanel::GetFocus() const { return m_bHasFocus; }

void CEditorUIPanel::Render()
{
	if ( !m_bEnabled || !m_bVisible ) return;
	auto *view = GetViewport();
	const QColor &color = m_Colors[m_eCurrentColor];
	if ( m_uiTextureID )
		view->Draw2DTexturedQuad( m_nX, m_nY, m_nWidth, m_nHeight, m_uiTextureID, color );
	else
		view->Draw2DQuadFilled( m_nX, m_nY, m_nWidth, m_nHeight, color );
	if ( m_bDrawBorder )
		view->Draw2DBoxOutline( m_nX, m_nY, m_nWidth, m_nHeight, m_Colors[UI_BORDER_COLOR] );
}

bool CEditorUIPanel::IsMouseInPanel( int x, int y )
{
	return x >= m_nX && x < m_nX + m_nWidth && y >= m_nY && y < m_nY + m_nHeight;
}

void CEditorUIPanel::UpdateMouse( const UI_MouseState_t &mouse )
{
	if ( !m_bEnabled || m_bGreyedOut ) return;

	const int x = mouse.m_nX, y = mouse.m_nY;
	const bool inside = IsMouseInPanel( x, y );
	if ( inside && !m_bPrevMouseInPanel ) OnMouseEnter( mouse );
	if ( !inside && m_bPrevMouseInPanel ) OnMouseLeave( mouse );
	m_bPrevMouseInPanel = inside;

	if ( inside ) OnMouseHover( mouse );
	// A focused panel also receives releases outside its bounds. Keep handling
	// the entire frame even when the first release clears focus.
	if ( inside || m_bHasFocus )
	{
		for ( int i = 0; i < UI_MOUSE_BUTTON_COUNT; ++i )
		{
			const auto button = UI_MouseButtons( i );
			if ( inside && mouse.m_Buttons[i] && !m_bPrevMouseButtons[i] )
			{
				if ( m_bCanHaveFocus && m_bEnabled ) g_pUIManager->SetFocusPanel( this );
				OnMousePressed( x, y, button );
			}
			else if ( !mouse.m_Buttons[i] && m_bPrevMouseButtons[i] )
			{
				OnMouseReleased( x, y, button );
				if ( m_bCanHaveFocus ) g_pUIManager->SetFocusPanel( nullptr );
			}
			if ( inside && mouse.m_Buttons[i] ) OnMouseDown( x, y, button );
		}
	}
	for ( int i = 0; i < UI_MOUSE_BUTTON_COUNT; ++i )
		m_bPrevMouseButtons[i] = mouse.m_Buttons[i];
}

void CEditorUIPanel::SetCallback( UI_CallbackTypes_t event, void (*callback)( CEditorUIPanel * ) )
{
	m_pCallbackFuncs[event] = callback;
}

void CEditorUIPanel::EmitCallback( UI_CallbackTypes_t event )
{
	if ( m_pCallbackFuncs[event] ) m_pCallbackFuncs[event]( this );
}

void CEditorUIPanel::OnMouseEnter( const UI_MouseState_t & ) { EmitCallback( UI_MOUSE_ENTER ); }
void CEditorUIPanel::OnMouseLeave( const UI_MouseState_t & ) { EmitCallback( UI_MOUSE_LEAVE ); }
void CEditorUIPanel::OnMouseHover( const UI_MouseState_t & ) { EmitCallback( UI_MOUSE_HOVER ); }
void CEditorUIPanel::OnMousePressed( int, int, UI_MouseButtons ) { EmitCallback( UI_MOUSE_PRESSED ); }
void CEditorUIPanel::OnMouseDown( int, int, UI_MouseButtons ) { EmitCallback( UI_MOUSE_DOWN ); }
void CEditorUIPanel::OnMouseReleased( int x, int y, UI_MouseButtons )
{
	if ( IsMouseInPanel( x, y ) ) EmitCallback( UI_MOUSE_RELEASED );
}

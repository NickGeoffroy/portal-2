#include "editoruimainmenu.h"
#include "editoruiborderstyle.h"

#include "editoruicallbacks.h"

bool IsPointInQuad( int x, int y, int width, int height, int mouseX, int mouseY );

CEditorUIMainMenu::CEditorUIMainMenu() :
	m_uiLogo( 0 ), m_nLogoX( 0 ), m_nLogoY( 0 ), m_nLogoWidth( 0 ), m_nLogoHeight( 0 ),
	m_reserved( 0 ), m_nBarHeight( 0 ), m_nBevel( 0 ), m_hover( TOP_MENU_COUNT ), m_labels(), m_buttons()
{
	SetCanHaveFocus( false );
	EditorBorder::SetPanelColors( *this );
}

CEditorUIMainMenu::~CEditorUIMainMenu()
{
	// The buttons belong to the UI manager. The menu draws its own labels.
	for ( auto *label : m_labels ) delete label;
}

void CEditorUIMainMenu::LoadResources()
{
	m_uiLogo = GetViewport()->LoadOpenGLTexture( QString( "palette/mainmenu.png" ) );
	SetPos( 0, 0 );
	const char *names[] = { "PORTAL2_PuzzleEditor_MainMenu_File",
		"PORTAL2_PuzzleEditor_MainMenu_Edit", "PORTAL2_PuzzleEditor_MainMenu_Help" };
	for ( int i = 0; i < TOP_MENU_COUNT; ++i )
	{
		if ( !m_labels[i] ) m_labels[i] = new CEditorUILabel;
		m_labels[i]->SetText( QString( names[i] ), true );
		m_labels[i]->SetTextFont( UI_FIXED_MENU_FONT_BOLD );
		m_labels[i]->SetVisible( true );
		auto *button = g_pUIManager->CreateUIPushButton();
		m_buttons[i] = button;
		button->SetColor( UI_NORMAL_COLOR, QColor( 0 ) );
		button->SetColor( UI_MOUSE_HOVER_COLOR, QColor( 0 ) );
		button->SetColor( UI_MOUSE_DOWN_COLOR, QColor( 0 ) );
		button->SetVisible( true );
		button->SetEnabled( true );
		button->PlayClickSound( true );
		button->PlayHoverSound( true );
	}
	m_buttons[TOP_MENU_FILE]->SetCallback( UI_MOUSE_CLICKED, MainMenuButtonClickedCallback );
	m_buttons[TOP_MENU_EDIT]->SetCallback( UI_MOUSE_CLICKED, EditMenuButtonClickedCallback );
	m_buttons[TOP_MENU_HELP]->SetCallback( UI_MOUSE_CLICKED, HelpMenuButtonClickedCallback );
}

void CEditorUIMainMenu::UpdateSize( int, int height )
{
	const float logoScale = height * ( 1.0f / 15 ) / 256;
	m_nLogoWidth = int( 1024 * logoScale );
	m_nLogoHeight = int( 256 * logoScale );
	int maxHeight = 0;
	for ( auto *label : m_labels )
	{
		int w, h;
		label->UpdateSize();
		label->GetTextSize( w, h );
		if ( h > maxHeight ) maxHeight = h;
	}
	m_nBarHeight = maxHeight + 10;
	m_nLogoX = 2 * ( height / 130 );
	m_nLogoY = m_nBarHeight + height / 130;
	int total = 0, labelX = m_nLogoX;
	for ( int i = 0; i < TOP_MENU_COUNT; ++i )
	{
		int w, h;
		m_labels[i]->GetTextSize( w, h );
		const int width = w + 20 + ( i == TOP_MENU_FILE ? m_nLogoX : 20 );
		m_buttons[i]->SetPos( m_nX + total, m_nY );
		m_buttons[i]->SetSize( width, m_nBarHeight );
		m_labels[i]->SetPos( labelX, m_nY + 5 );
		total += width;
		labelX += w + 40;
	}
	m_nBevel = EditorBorder::Bevel( m_nBarHeight );
	const int logoSpan = m_nLogoX + m_nLogoWidth - m_nBevel;
	SetSize( total > logoSpan ? total : logoSpan, m_nBarHeight + m_nLogoY + m_nLogoHeight );
}

int CEditorUIMainMenu::GetRightXPos() const { return m_nX + m_nWidth + m_nBevel; }
int CEditorUIMainMenu::GetBottomYPos() const { return m_nY + m_nBarHeight; }
int CEditorUIMainMenu::GetTopMenuYPos() const { return GetBottomYPos() - 4; }
int CEditorUIMainMenu::GetTopMenuXPos( UITopMenus_t menu ) { return m_buttons[menu]->GetXPos(); }

bool CEditorUIMainMenu::IsMouseInMenu( int x, int y )
{
	return IsPointInQuad( m_nX, m_nY, m_nWidth + m_nBevel, m_nHeight, x, y );
}

void CEditorUIMainMenu::OnMouseEnter( const UI_MouseState_t &mouse )
{
	CEditorUIPanel::OnMouseEnter( mouse );
	SetCurrentColor( UI_MOUSE_HOVER_COLOR );
}

void CEditorUIMainMenu::OnMouseLeave( const UI_MouseState_t &mouse )
{
	CEditorUIPanel::OnMouseLeave( mouse );
	SetCurrentColor( UI_NORMAL_COLOR );
}

void CEditorUIMainMenu::OnMousePressed( int x, int y, UI_MouseButtons button )
{
	CEditorUIPanel::OnMousePressed( x, y, button );
	SetCurrentColor( UI_MOUSE_DOWN_COLOR );
}

void CEditorUIMainMenu::OnMouseReleased( int x, int y, UI_MouseButtons button )
{
	CEditorUIPanel::OnMouseReleased( x, y, button );
	SetCurrentColor( UI_MOUSE_HOVER_COLOR );
}

void CEditorUIMainMenu::FrameUpdate()
{
	int x, y;
	g_pUIManager->GetMousePos( x, y );
	UITopMenus_t hover = TOP_MENU_COUNT;
	for ( int i = 0; i < TOP_MENU_COUNT; ++i )
		if ( m_buttons[i]->IsMouseInPanel( x, y ) ) hover = UITopMenus_t( i );
	if ( g_pUIManager->IsAnyTopMenuVisible() && hover != m_hover && hover != TOP_MENU_COUNT )
		g_pUIManager->ShowTopMenu( hover );
	m_hover = hover;
}

void CEditorUIMainMenu::Render()
{
	if ( !m_bEnabled || !m_bVisible ) return;
	auto *view = GetViewport();
	view->Draw2DTexturedQuad( m_nLogoX, m_nLogoY, m_nLogoWidth, m_nLogoHeight,
		m_uiLogo, EditorBorder::BorderColor( EditorBorder::HoverAlpha ) );
	const float scale = g_pUIManager->GetBorderAlphaScale();
	if ( scale == 0 ) return;
	int mx, my;
	g_pUIManager->GetMousePos( mx, my );
	const QColor background = EditorBorder::BorderColor( int( EditorBorder::NormalAlpha * scale ) );
	int end = m_nX;
	for ( int i = 0; i < TOP_MENU_COUNT; ++i )
	{
		const bool hover = m_buttons[i]->IsMouseInPanel( mx, my );
		int x, y, w, h;
		m_buttons[i]->GetPos( x, y );
		m_buttons[i]->GetSize( w, h );
		view->Draw2DQuadFilled( x, y, w, h, background );
		end += w;
		if ( hover )
		{
			view->Draw2DQuadFilled( x + 2, y + 2, w - 8, h - 8, QColor( 0x80f8ff9e ) );
			view->Draw2DBoxOutline( x + 2, y + 3, w - 8, h - 8, QColor( 0xff000000 ) );
		}
		const int alpha = hover ? EditorBorder::ActiveTextAlpha : EditorBorder::TextAlpha;
		m_labels[i]->SetTextColor( EditorBorder::BorderColor( int( alpha * scale ) ) );
		m_labels[i]->Render();
	}
	if ( end < m_nWidth ) view->Draw2DQuadFilled( end, m_nY, m_nWidth - end, m_nBarHeight, background );
	const int right = m_nX + m_nWidth;
	view->Draw2DTriangleFilled( right, m_nY, right, m_nBarHeight, right + m_nBevel, m_nY, background );
}

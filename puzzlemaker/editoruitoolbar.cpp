#include "editoruitoolbar.h"
#include "editoruiborderstyle.h"

#include "editoruicallbacks.h"

namespace
{
	void SetButtonColors( CEditorUIPushButton *button, float scale )
	{
		button->SetColor( UI_NORMAL_COLOR, EditorBorder::Fade( QColor( 0x96ffffff ), scale ) );
		button->SetColor( UI_MOUSE_HOVER_COLOR, EditorBorder::Fade( QColor( 0xc8ffffff ), scale ) );
		button->SetColor( UI_MOUSE_DOWN_COLOR, EditorBorder::Fade( QColor(), scale ) );
	}
}

CEditorUIToolbar::CEditorUIToolbar() :
	m_buttons(), m_pTooltip( nullptr ), m_nBarX( 0 ), m_nBarY( 0 ),
	m_nBarWidth( 0 ), m_nBarHeight( 0 ), m_nBevel( 0 )
{
	SetCanHaveFocus( false );
	EditorBorder::SetPanelColors( *this );
}

void CEditorUIToolbar::LoadResources()
{
	// The UI manager owns the buttons and tooltip and renders them separately.
	for ( auto &button : m_buttons )
	{
		button = g_pUIManager->CreateUIPushButton();
		button->SetVisible( false );
		SetButtonColors( button, 1.0f );
		button->PlayClickSound( true );
		button->PlayHoverSound( true );
	}
	auto *view = GetViewport();
	auto setup = [this, view]( Button id, const char *path, const char *text, void (*callback)( CEditorUIPanel * ) )
	{
		m_buttons[id]->SetTexture( view->LoadOpenGLTexture( QString( path ) ) );
		m_buttons[id]->SetCallback( UI_MOUSE_CLICKED, callback );
		m_tooltips[id] = QString( text );
	};
	setup( Play, "palette/toolbar_view.png", "#PORTAL2_PuzzleEditor_Toolbar_Play", GameViewButtonCallback );
	setup( Rebuild, "palette/toolbar_play.png", "#PORTAL2_PuzzleEditor_Toolbar_Rebuild", PreviewButtonCallback );
	setup( Undo, "palette/toolbar_undo.png", "#PORTAL2_PuzzleEditor_Toolbar_Undo", UndoButtonCallback );
	setup( Redo, "palette/toolbar_redo.png", "#PORTAL2_PuzzleEditor_Toolbar_Redo", RedoButtonCallback );
	m_pTooltip = g_pUIManager->CreateLabel();
	m_pTooltip->SetVisible( false );
	m_pTooltip->SetTextFont( UI_FIXED_MEDIUM_FONT );
	m_pTooltip->SetTextColor( QColor( 0xff000000 ) );
}

void CEditorUIToolbar::UpdateSize( int width, int height )
{
	const int gap = 13;
	const int size = height / 30 > 32 ? height / 30 : 32;
	m_nBarWidth = ButtonCount * size + ( ButtonCount - 1 ) * gap;
	m_nBarHeight = size;
	m_nBarX = width / 2 - m_nBarWidth / 2;
	m_nBarY = 0;
	for ( int i = 0; i < ButtonCount; ++i )
	{
		m_buttons[i]->SetSize( size, size );
		m_buttons[i]->SetPos( m_nBarX + i * ( size + gap ), m_nBarY );
	}
	m_nBevel = EditorBorder::Bevel( size );
	m_nX = m_nBarX - m_nBevel;
	m_nY = m_nBarY;
	SetSize( m_nBarWidth + 2 * m_nBevel, size );
}

void CEditorUIToolbar::OnMouseEnter( const UI_MouseState_t &mouse )
{
	CEditorUIPanel::OnMouseEnter( mouse );
	SetCurrentColor( UI_MOUSE_HOVER_COLOR );
}

void CEditorUIToolbar::OnMouseLeave( const UI_MouseState_t &mouse )
{
	CEditorUIPanel::OnMouseLeave( mouse );
	SetCurrentColor( UI_NORMAL_COLOR );
}

void CEditorUIToolbar::Render()
{
	if ( !m_bEnabled || !m_bVisible ) return;
	auto *view = GetViewport();
	const float scale = g_pUIManager->GetBorderAlphaScale();
	int x, y;
	g_pUIManager->GetMousePos( x, y );
	int hover = ButtonCount;
	for ( int i = 0; i < ButtonCount; ++i )
	{
		SetButtonColors( m_buttons[i], scale );
		m_buttons[i]->SetVisible( scale != 0 );
		if ( hover == ButtonCount && m_buttons[i]->IsMouseInPanel( x, y ) ) hover = i;
	}
	if ( scale != 0 )
	{
		const QColor color = EditorBorder::Fade( m_Colors[m_eCurrentColor], scale );
		const int right = m_nBarX + m_nBarWidth;
		view->Draw2DQuadFilled( m_nBarX, m_nBarY, m_nBarWidth, m_nBarHeight, color );
		view->Draw2DTriangleFilled( m_nX, m_nY, m_nBarX, m_nY + m_nHeight, m_nBarX, m_nY, color );
		view->Draw2DTriangleFilled( right, m_nY, right, m_nY + m_nHeight, m_nX + m_nWidth, m_nY, color );
	}
	if ( scale == 0 || hover == ButtonCount )
	{
		m_pTooltip->SetVisible( false );
		return;
	}

	int w, h;
	m_pTooltip->SetText( m_tooltips[hover], true );
	m_pTooltip->GetTextSize( w, h );
	x = m_nBarX + m_nBarWidth / 2 - w / 2;
	y = m_nBarY + m_nBarHeight + 9;
	m_pTooltip->SetPos( x, y );
	m_pTooltip->SetVisible( true );
	m_pTooltip->SetTextColor( EditorBorder::BorderColor( int( EditorBorder::ActiveTextAlpha * scale ) ) );
	view->Draw2DQuadFilled( x - 5, y - 5, w + 10, h + 10, QColor( 0x80ced0cd ) );
	m_buttons[hover]->GetPos( x, y );
	m_buttons[hover]->GetSize( w, h );
	view->Draw2DQuadFilled( x, y + 1, w, h - 1, QColor( 0x80f8ff9e ) );
	view->Draw2DBoxOutline( x, y + 1, w, h - 1, QColor( 0xff000000 ) );
}

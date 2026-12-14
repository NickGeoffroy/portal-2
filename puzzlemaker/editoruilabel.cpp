#include "editoruilabel.h"
#include "tier1/strtools.h"

CEditorUILabel::CEditorUILabel() :
	m_TextFont( UI_MEDIUM_FONT ), m_pwcsLocalizedText( nullptr ), m_nXPos( 0 ), m_nYPos( 0 ),
	m_nWidth( 0 ), m_nHeight( 0 ), m_bVisible( false ), m_bDrawBorder( false )
{
	m_TextColor.rgba = 0xff000000;
}

CEditorUILabel::~CEditorUILabel() { delete[] m_pwcsLocalizedText; }

void CEditorUILabel::SetText( const QString &text, bool localize )
{
	delete[] m_pwcsLocalizedText;
	m_pwcsLocalizedText = nullptr;
	g_pUIManager->GetLocalizedString( text, &m_pwcsLocalizedText, localize );
	SetTextSize();
}

void CEditorUILabel::AddText( const QString &text, bool localize )
{
	wchar_t *suffix = nullptr;
	g_pUIManager->GetLocalizedString( text, &suffix, localize );
	if ( !m_pwcsLocalizedText )
		m_pwcsLocalizedText = suffix;
	else if ( suffix )
	{
		const size_t length = wcslen( m_pwcsLocalizedText ) + wcslen( suffix ) + 1;
		wchar_t *combined = new wchar_t[length];
		V_wcsncpy( combined, m_pwcsLocalizedText, length * sizeof( wchar_t ) );
		V_wcsncat( combined, suffix, length * sizeof( wchar_t ) );
		delete[] suffix;
		delete[] m_pwcsLocalizedText;
		m_pwcsLocalizedText = combined;
	}
	SetTextSize();
}

void CEditorUILabel::SetTextSize()
{
	const unsigned long handle = m_pwcsLocalizedText ? g_pUIManager->GetFont( m_TextFont ).m_FontHandle : 0;
	if ( handle )
		g_PuzzleMaker.GetTextSize( handle, m_pwcsLocalizedText, m_nWidth, m_nHeight );
	else
		m_nWidth = m_nHeight = 0;
}

void CEditorUILabel::SetTextFont( UI_TextFont_t font )
{
	m_TextFont = font;
	SetTextSize();
}

void CEditorUILabel::UpdateSize() { SetTextSize(); }
void CEditorUILabel::GetTextSize( int &width, int &height ) { width = m_nWidth; height = m_nHeight; }
void CEditorUILabel::SetTextColor( const QColor &color ) { m_TextColor = color; }
QColor CEditorUILabel::GetTextColor() const { return m_TextColor; }
void CEditorUILabel::SetPos( int x, int y ) { m_nXPos = x; m_nYPos = y; }
void CEditorUILabel::GetPos( int &x, int &y ) { x = m_nXPos; y = m_nYPos; }
void CEditorUILabel::SetVisible( bool visible ) { m_bVisible = visible; }
bool CEditorUILabel::GetVisible() const { return m_bVisible; }
void CEditorUILabel::SetDrawBorder( bool border ) { m_bDrawBorder = border; }
bool CEditorUILabel::GetDrawBorder() const { return m_bDrawBorder; }

void CEditorUILabel::Render()
{
	if ( !m_bVisible ) return;
	g_pUIManager->AddText( m_pwcsLocalizedText, m_nXPos, m_nYPos, m_TextFont, m_TextColor );
	if ( m_bDrawBorder )
		GetViewport()->Draw2DBoxOutline( m_nXPos, m_nYPos, m_nWidth, m_nHeight, m_TextColor );
}

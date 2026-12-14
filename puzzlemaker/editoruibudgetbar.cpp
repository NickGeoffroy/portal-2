#include "editoruibudgetbar.h"
#include "editoruidraggablebutton.h"

CQP2EditorMainWindow *GetMainWindow();
float GetPulsingAlpha();
QColor QColorLerp( const QColor &, const QColor &, float );
void glBegin( int, int );
void glEnd();
void qglColor( const QColor & );
void glVertex3f( float, float, float );

namespace
{
	const float WarningThreshold = 0.7f;
	const QColor NormalColor = { 0x80000000 }, WarningColor = { 0x800000ff };
	enum Severity { BudgetError, BudgetWarning };

	CEditorUILabel *CreateBudgetLabel( const char *text, bool visible )
	{
		auto *label = g_pUIManager->CreateLabel();
		const QColor black = { 0xff000000 };
		label->SetTextFont( UI_FIXED_SMALL_FONT );
		label->SetTextColor( black );
		label->SetText( QString( text ), false );
		label->SetVisible( visible );
		return label;
	}

	void SetNumber( CEditorUILabel *label, const char *prefix, float value, bool visible )
	{
		QString text;
		text.Format( "%s%g", prefix, value == 0 ? 0.0f : value );
		label->SetText( text, false );
		label->SetVisible( visible );
	}
}

CEditorUIBudgetBar::CEditorUIBudgetBar() : m_flProgress( 0 ), m_pLimitPanel( nullptr ) {}
CEditorUIBudgetBar::~CEditorUIBudgetBar() {}

void CEditorUIBudgetBar::LoadResources()
{
	const QColor border = { 0xc8000000 };
	SetColor( UI_BORDER_COLOR, border );
	auto *view = GetViewport();
	m_uiLimitTexture[BudgetWarning] = view->LoadOpenGLTexture( QString( "palette/budget_warning.png" ) );
	m_uiLimitTexture[BudgetError] = view->LoadOpenGLTexture( QString( "palette/budget_error.png" ) );
	m_pLimitPanel = g_pUIManager->CreateUIPanel();
	m_pLimitPanel->SetVisible( false );
	m_pLimitPanel->SetEnabled( false );
	const char *names[] = { "Edicts", "Brushes", "Brushes", "Overlays" };
	for ( int i = 0; i < 4; ++i )
	{
		m_pLimitLabels[i] = CreateBudgetLabel( "Warning!", false );
		m_strLimitStrings[BudgetError][i].Format( "#PORTAL2_PuzzleEditor_Budget_Error_%s", names[i] );
		m_strLimitStrings[BudgetWarning][i].Format( "#PORTAL2_PuzzleEditor_Budget_Warning_%s", names[i] );
	}
	for ( int i = 0; i < 4; ++i )
		m_pBudgetLabels[i] = CreateBudgetLabel( "Budget: ", true );
	m_pAverageLabel = CreateBudgetLabel( "Average: ", true );
	m_pProgressLabel = CreateBudgetLabel( "Progress: ", true );
}

void CEditorUIBudgetBar::UpdateSize( int, int height )
{
	const int icon = height / 40;
	m_nX = height / 80;
	m_nBarHeight = height / 90;
	if ( m_nBarHeight < 2 ) m_nBarHeight = 2;
	m_nWidth = g_pUIManager->GetPallete()->GetPaletteWidth();
	m_nHeight = m_nBarHeight + 8;
	m_nY = height - icon - m_nHeight;
	m_nBarX = m_nX + 4;
	m_nBarY = m_nY + 4;
	m_nBarWidth = m_nWidth - 4;
	m_pLimitPanel->SetSize( icon, icon );
	m_pLimitPanel->SetPos( m_nX, m_nY - icon - 3 );

	int w, h, y = m_nY;
	for ( int i = 0; i < 4; ++i )
	{
		m_pLimitLabels[i]->GetTextSize( w, h );
		y -= h + 3;
		m_pLimitLabels[i]->SetPos( m_nX + icon + 3, y );
	}
	m_pProgressLabel->GetTextSize( w, h );
	y = m_nY - 6 * h;
	for ( int i = 0; i < 4; ++i )
		m_pBudgetLabels[i]->SetPos( m_nX + m_nWidth, y + i * h );
	m_pAverageLabel->SetPos( m_nX + m_nWidth, y + 4 * h );
	m_pProgressLabel->SetPos( m_nX + m_nWidth, y + 5 * h );
}

bool CEditorUIBudgetBar::IsOverLimits() const
{
	return m_flProgress > 1.0f && GetMainWindow()->IsBudgetBarEnabled();
}

void CEditorUIBudgetBar::UpdateWarnings( const float *usage, float peak )
{
	if ( !GetMainWindow()->IsBudgetBarEnabled() )
	{
		for ( int i = 0; i < 4; ++i ) m_pLimitLabels[i]->SetVisible( false );
		m_pLimitPanel->SetVisible( false );
		return;
	}

	// Errors come first. Brushes and brush sides share one localized message.
	bool used[4] = {};
	int count = 0;
	const float thresholds[] = { 1.0f, WarningThreshold };
	for ( int severity = BudgetError; severity <= BudgetWarning; ++severity )
	{
		for ( int i = 0; i < 4; ++i )
		{
			if ( used[i] || usage[i] <= thresholds[severity] ) continue;
			used[i] = true;
			if ( i == 1 || i == 2 ) used[1] = used[2] = true;
			m_pLimitLabels[count++]->SetText( m_strLimitStrings[severity][i], true );
		}
	}

	const unsigned texture = peak > 1.0f ? m_uiLimitTexture[BudgetError] :
		( peak > WarningThreshold ? m_uiLimitTexture[BudgetWarning] : 0 );
	int x, y;
	g_pUIManager->GetMousePos( x, y );
	if ( texture ) m_pLimitPanel->SetTexture( texture );
	m_pLimitPanel->SetVisible( texture != 0 );
	m_pLimitPanel->SetEnabled( texture != 0 );
	const bool hover = texture && m_pLimitPanel->IsMouseInPanel( x, y );
	for ( int i = 0; i < count; ++i ) m_pLimitLabels[i]->SetVisible( hover );
}

void CEditorUIBudgetBar::FrameUpdate()
{
	const auto &limits = g_TestChamber.m_exportLimit;
	const float usage[] = {
		limits.m_nEntityCount * ( 1.0f / 1750 ), limits.m_nBrushCount * ( 1.0f / 8192 ),
		limits.m_nBrushSideCount * ( 1.0f / 65536 ), limits.m_nOverlayCount * ( 1.0f / 512 )
	};
	const float average = ( usage[1] + usage[0] + usage[2] + usage[3] ) * 0.25f;
	float peak = 0;
	for ( int i = 0; i < 4; ++i )
		if ( usage[i] > peak ) peak = usage[i];
	const float weight = peak > 1.0f ? 1.0f : peak;
	m_flProgress = ( 1.0f - weight ) * average + weight * peak;
	UpdateWarnings( usage, peak );

	const bool visible = GetMainWindow()->ShouldShowBudgetNumbers();
	const char *names[] = { "Edict: ", "Brush: ", "BrushSide: ", "Overlay: " };
	for ( int i = 0; i < 4; ++i ) SetNumber( m_pBudgetLabels[i], names[i], usage[i], visible );
	SetNumber( m_pAverageLabel, "Average: ", average, visible );
	SetNumber( m_pProgressLabel, "Progress: ", m_flProgress, visible );
}

void CEditorUIBudgetBar::Render()
{
	if ( !m_bVisible || !GetMainWindow()->IsBudgetBarEnabled() ) return;
	auto *view = GetViewport();
	int width = int( m_flProgress * m_nBarWidth );
	if ( m_flProgress >= WarningThreshold )
	{
		width = int( m_nBarWidth * WarningThreshold );
		const float excess = m_flProgress - WarningThreshold;
		const int left = m_nBarX + width;
		int gradient = int( excess * m_nBarWidth );
		if ( gradient > m_nBarWidth - width ) gradient = m_nBarWidth - width;
		const int right = left + gradient;
		const int top = view->m_nCurHeight - m_nBarY, bottom = top - m_nBarHeight;
		const float blend = excess * ( 1.0f / 0.3f );
		const QColor end = QColorLerp( NormalColor, WarningColor, blend > 1 ? 1 : blend );
		glBegin( 0x44415551, 1 );
		qglColor( NormalColor );
		glVertex3f( left, bottom, 0 );
		qglColor( end );
		glVertex3f( right, bottom, 0 );
		qglColor( end );
		glVertex3f( right, top, 0 );
		qglColor( NormalColor );
		glVertex3f( left, top, 0 );
		glEnd();
	}
	if ( m_flProgress >= 1.0f )
	{
		const QColor error = { 0xffu | ( unsigned( int( GetPulsingAlpha() * 255 ) ) << 24 ) };
		view->Draw2DQuadFilled( m_nBarX + m_nBarWidth, m_nBarY,
			int( ( m_flProgress - 1 ) * m_nBarWidth ), m_nBarHeight, error );
	}
	view->Draw2DQuadFilled( m_nBarX, m_nBarY, width, m_nBarHeight, NormalColor );
	view->Draw2DBoxOutline( m_nX, m_nY, m_nWidth, m_nHeight, m_Colors[UI_BORDER_COLOR] );
	const QColor background = { 0x80ced0cd };
	for ( int i = 0; i < 4; ++i )
	{
		if ( !m_pLimitLabels[i]->GetVisible() ) continue;
		int x, y, w, h;
		m_pLimitLabels[i]->GetPos( x, y );
		m_pLimitLabels[i]->GetTextSize( w, h );
		view->Draw2DQuadFilled( x, y, w, h, background );
	}
}

#include "editoruibordercontrols.h"
#include "editoruiborderstyle.h"
#include "editoruidraggablebutton.h"

extern double g_flCurTime, g_flDeltaTime;
bool IsPointInQuad( int x, int y, int width, int height, int mouseX, int mouseY );

using namespace EditorBorder;

CEditorUIBorderControls::CEditorUIBorderControls() :
	m_eMousedOverControl( BORD_NONE ), m_uiRoundedEdge( 0 ), m_bDrawZoomBar( false ),
	m_flZoomEndTime( 0 ), m_nZoomBarAlpha( 0 )
{
	SetCanHaveFocus( false );
}

void CEditorUIBorderControls::LoadResources()
{
	m_uiRoundedEdge = GetViewport()->LoadOpenGLTexture( QString( "palette/menu_rounded_edge.png" ) );
}

void CEditorUIBorderControls::UpdateSize( int width, int height )
{
	const int thickness = height / 40;
	const int span = int( width * 0.2739726f );
	const int third = height / 3;
	const int zoomWidth = height / 55;
	m_panTop = { width - span, 0, span, thickness };
	m_panRight = { width - thickness, thickness, thickness, third - thickness };
	m_zoom = { width - zoomWidth, third, zoomWidth, third };
	m_nZoomBarX = width - 2 * thickness - zoomWidth;
	m_nZoomBarWidth = thickness;
	m_nZoomBarMaxHeight = int( height * 0.8f );
	m_orbitBottom = { width - span, height - thickness, span, thickness };
	m_orbitRight = { width - thickness, 2 * third, thickness, height - thickness - 2 * third };

	const CEditorUIToolbar *toolbar = g_pUIManager->GetToolbar();
	m_nThinBorderHeight = height / 130;
	m_nToolbarHeight = toolbar->GetHeight();
	m_nThinBorderTopLeftStartX = g_pUIManager->GetMainMenu()->GetRightXPos();
	m_nThinBorderTopLeftEndX = toolbar->GetXPos();
	m_nThinBorderTopRightStartX = toolbar->GetXPos() + toolbar->GetWidth();
	m_nThinBorderTopRightEndX = m_panTop.x;
	m_nThinBorderLeftTopStartY = g_pUIManager->GetMainMenu()->GetBottomYPos();
	m_nThinBorderLeftTopEndY = g_pUIManager->GetPallete()->GetTopYPos();
	m_nThinBorderLeftBottomStartY = g_pUIManager->GetPallete()->GetBottomYPos();
	m_nThinBorderLeftBottomEndY = height - m_nThinBorderHeight;
	m_nRoundedEdgeX = m_nThinBorderHeight;
	m_nRoundedEdgeY = m_nThinBorderLeftTopStartY;
	m_nRoundedEdgeSize = m_nThinBorderHeight * 2;
}

ViewportBorderControls_t CEditorUIBorderControls::GetActiveBorderControl( int x, int y )
{
	auto hit = [x, y]( const Area &area ) {
		return IsPointInQuad( area.x, area.y, area.width, area.height, x, y );
	};
	m_eMousedOverControl = BORD_NONE;
	if ( hit( m_panTop ) || hit( m_panRight ) )
		m_eMousedOverControl = BORD_PAN;
	else if ( hit( m_zoom ) )
		m_eMousedOverControl = BORD_ZOOM;
	else if ( hit( m_orbitBottom ) || hit( m_orbitRight ) )
		m_eMousedOverControl = BORD_ORBIT;
	else if ( IsPointInQuad( m_nThinBorderTopLeftStartX, 0,
		m_nThinBorderTopRightEndX - m_nThinBorderTopLeftStartX, 2 * m_nToolbarHeight, x, y ) )
		m_eMousedOverControl = BORD_TOOLBAR;
	return m_eMousedOverControl;
}

void CEditorUIBorderControls::SetZoomed()
{
	m_flZoomEndTime = float( g_flCurTime + 0.8f + 1.0 );
	m_bDrawZoomBar = true;
	m_nZoomBarAlpha = ActiveAlpha;
}

void CEditorUIBorderControls::FrameUpdate()
{
	// The original advances the clock and also shortens the deadline each frame.
	if ( m_flZoomEndTime > g_flCurTime )
	{
		m_flZoomEndTime = float( m_flZoomEndTime - g_flDeltaTime );
		if ( g_flCurTime + 1.0 > m_flZoomEndTime )
			m_nZoomBarAlpha = int( ActiveAlpha * ( m_flZoomEndTime - g_flCurTime ) );
	}
	if ( g_flCurTime >= m_flZoomEndTime ) m_bDrawZoomBar = false;
}

void CEditorUIBorderControls::Render()
{
	if ( !m_bVisible || !m_bEnabled ) return;
	auto *view = GetViewport();
	const int w = view->m_nCurWidth, h = view->m_nCurHeight;
	const ViewportViewState_t state = view->m_nViewState;
	if ( m_bDrawZoomBar || ( state == VIEW_ZOOM && g_nOpState == VWPT_PRESS_ZOOM ) )
	{
		const float range = view->maxCameraDistance - view->minCameraDistance;
		const float zoom = range ? ( view->cameraDistance - view->minCameraDistance ) / range : 0;
		const int barHeight = int( ( zoom + 0.1f ) * m_nZoomBarMaxHeight );
		const int alpha = g_nOpState == VWPT_PRESS_ZOOM ? ActiveAlpha : m_nZoomBarAlpha;
		view->Draw2DQuadFilled( m_nZoomBarX, h / 2 - barHeight / 2, m_zoom.width, barHeight, BorderColor( alpha ) );
	}

	const float scale = g_pUIManager->GetBorderAlphaScale();
	if ( scale == 0 ) return;
	const QColor normal = BorderColor( int( NormalAlpha * scale ) );
	const QColor hover = BorderColor( int( HoverAlpha * scale ) );
	const QColor active = BorderColor( int( ActiveAlpha * scale ) );

	const int t = m_nThinBorderHeight, b = Bevel( t );
	auto topStrip = [&]( int start, int end ) {
		view->Draw2DQuadFilled( start, 0, end - start, t, normal );
		view->Draw2DTriangleFilled( start - b, t, start, t, start, 0, normal );
		view->Draw2DTriangleFilled( end, 0, end, t, end + b, t, normal );
	};
	topStrip( m_nThinBorderTopLeftStartX, m_nThinBorderTopLeftEndX );
	topStrip( m_nThinBorderTopRightStartX, m_nThinBorderTopRightEndX );
	const int bottom = m_orbitBottom.x;
	view->Draw2DQuadFilled( 0, h - t, bottom, t, normal );
	view->Draw2DTriangleFilled( bottom, h, bottom + b, h - t, bottom, h - t, normal );
	const int y1 = m_nThinBorderLeftTopEndY, y2 = m_nThinBorderLeftBottomStartY;
	view->Draw2DQuadFilled( 0, m_nThinBorderLeftTopStartY, t, y1 - m_nThinBorderLeftTopStartY, normal );
	view->Draw2DTriangleFilled( 0, y1, t, y1 + b, t, y1, normal );
	view->Draw2DQuadFilled( 0, y2, t, m_nThinBorderLeftBottomEndY - y2, normal );
	view->Draw2DTriangleFilled( 0, y2, t, y2, t, y2 - b, normal );
	view->Draw2DTexturedQuad( m_nRoundedEdgeX, m_nRoundedEdgeY, m_nRoundedEdgeSize, m_nRoundedEdgeSize,
		m_uiRoundedEdge, normal );

	const QColor pan = state == VIEW_PAN ? ( g_nOpState == VWPT_PRESS_PAN ? active : hover ) : normal;
	const int p = Bevel( m_panTop.height );
	const int x = m_panTop.x + p;
	view->Draw2DQuadFilled( x, m_panTop.y, m_panTop.width - p, m_panTop.height, pan );
	view->Draw2DTriangleFilled( x, m_panTop.y + m_panTop.height, x, m_panTop.y, m_panTop.x, m_panTop.y, pan );
	const int panEnd = m_panRight.y + m_panRight.height - p;
	view->Draw2DQuadFilled( m_panRight.x, m_panRight.y, m_panRight.width, m_panRight.height - p, pan );
	view->Draw2DTriangleFilled( m_panRight.x, panEnd, w, panEnd + p, w, panEnd, pan );

	const QColor zoom = state == VIEW_ZOOM ? ( g_nOpState == VWPT_PRESS_ZOOM ? active : hover ) : normal;
	const int z = Bevel( m_zoom.width );
	const int zoomStart = m_zoom.y + 2 * z, zoomEnd = m_zoom.y + m_zoom.height - 2 * z;
	view->Draw2DQuadFilled( m_zoom.x, zoomStart, m_zoom.width, zoomEnd - zoomStart, zoom );
	view->Draw2DTriangleFilled( m_zoom.x, zoomStart, w, zoomStart, w, zoomStart - z, zoom );
	view->Draw2DTriangleFilled( m_zoom.x, zoomEnd, w, zoomEnd + z, w, zoomEnd, zoom );

	// Orbit highlights keep their full opacity even while the other edges fade.
	QColor orbit = normal;
	if ( state == VIEW_ORBIT || ( state == VIEW_ORBIT_BACKGROUND && g_nOpState == VWPT_PRESS_ORBIT ) )
		orbit = BorderColor( g_nOpState == VWPT_PRESS_ORBIT ? ActiveAlpha : HoverAlpha );
	const int o = Bevel( m_orbitRight.width );
	const int orbitStart = m_orbitRight.y + o;
	view->Draw2DQuadFilled( m_orbitRight.x, orbitStart, m_orbitRight.width, m_orbitRight.height - o, orbit );
	view->Draw2DTriangleFilled( m_orbitRight.x, orbitStart, w, orbitStart, w, m_orbitRight.y, orbit );
	const int orbitY = m_orbitBottom.y, orbitX = bottom + o;
	view->Draw2DQuadFilled( orbitX, orbitY, m_orbitBottom.width - o, m_orbitBottom.height, orbit );
	view->Draw2DTriangleFilled( bottom, orbitY + m_orbitBottom.height, orbitX, orbitY + m_orbitBottom.height,
		orbitX, orbitY, orbit );
}

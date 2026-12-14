#include "itemVMFExport.h"
#include "editoruimanager.h"
#include "materialsystem/imaterialsystem.h"

void glMatrixMode( MaterialMatrixMode_t );
void glPushMatrix();
void glPopMatrix();
void glLoadIdentity();

static_assert( offsetof( CQP2EditorViewport, m_renderPass ) == 0x210 &&
	offsetof( CQP2EditorViewport, m_allowedGeometry ) == 0x214 &&
	offsetof( CQP2EditorViewport, m_iEnabledGeometryTypes ) == 0x218 &&
	offsetof( CQP2EditorViewport, m_nForceBackfaceSurfaceRendering ) == 0xa48, "Win32 render state" );

void CQP2EditorViewport::EnableGeometry( GeometryTypeFlag_t flags )
{
	m_iEnabledGeometryTypes |= m_allowedGeometry & flags;
}

void CQP2EditorViewport::DisableGeometry( GeometryTypeFlag_t flags )
{
	m_iEnabledGeometryTypes &= ~flags;
}

bool CQP2EditorViewport::ShouldDrawObscured()
{
	return g_nOpState == VWPT_DRAG_EXTRUDE || g_nOpState == VWPT_PRESS_ORBIT ||
		m_nForceBackfaceSurfaceRendering || m_bShowBackfaces;
}

// The first four passes each own one bit. Other geometry can stay enabled across passes.
static GeometryTypeFlag_t PassGeometry( RenderPass_t pass )
{
	return GeometryTypeFlag_t( unsigned( pass ) < 4 ? 8u << pass : 0 );
}

void CQP2EditorViewport::StartRenderPass( RenderPass_t pass )
{
	static const unsigned masks[] = { 0x0f, 0x11, 0x21, 0x41, 0x01 };
	m_renderPass = pass;
	m_allowedGeometry = unsigned( pass ) < 5 ? masks[pass] : 0;
	EnableGeometry( PassGeometry( pass ) );

	glMatrixMode( MATERIAL_MODEL );
	glPushMatrix();
	glLoadIdentity();
	glMatrixMode( MATERIAL_VIEW );
	glPushMatrix();
	glLoadIdentity();
	glMatrixMode( MATERIAL_PROJECTION );
	glPushMatrix();
	if ( pass == 3 )
	{
		m_currentCamera = &m_shadowCamera;
		ApplyShadowCameraMatrix();
	}
	else
	{
		m_currentCamera = &m_camera;
		ApplyMainCameraMatrix();
	}
	glMatrixMode( MATERIAL_VIEW );
}

void CQP2EditorViewport::EndRenderPass()
{
	glMatrixMode( MATERIAL_PROJECTION );
	glPopMatrix();
	glMatrixMode( MATERIAL_VIEW );
	glPopMatrix();
	glMatrixMode( MATERIAL_MODEL );
	glPopMatrix();
	m_currentCamera = nullptr;
	DisableGeometry( PassGeometry( m_renderPass ) );
	m_renderPass = RenderPass_t( -1 );
	m_allowedGeometry = 0;
}

void glEnable( int );
void glDisable( int );
void glFogi( unsigned, unsigned );
void glFogfv( unsigned, float * );
void glFogf( unsigned, float );

bool CQP2EditorViewport::ShadowsEnabled()
{
	return m_shadowCamera.width != 0;
}

void CQP2EditorViewport::EnableShadowMap( bool enabled, int size )
{
	m_shadowCamera.width = m_shadowCamera.height = enabled ? size : 0;
}

void CQP2EditorViewport::EnableFog( bool items )
{
	// These are the editor renderer's packed command IDs.
	const unsigned fog = 0x5f474f46, mode = 0x444d4746, color = 0x4c434746;
	const unsigned density = 0x4e444746, start = 0x54534746, end = 0x44454746;
	if ( !m_fogMode || ( items && !m_itemFog ) )
	{
		glDisable( fog );
		return;
	}

	const float distance = cameraDistance * m_zoomScale;
	switch ( m_fogMode )
	{
	case 1:
	{
		const auto tint = QColor( 229, 233, 230, 255 ).lighter( items ? 80 : 23 );
		float rgba[] = { tint.redF(), tint.greenF(), tint.blueF(), 1 };
		glFogi( mode, 0x524e494c ); // Linear
		glFogfv( color, rgba );
		glFogf( start, distance - 3 );
		glFogf( end, distance + 30 );
		break;
	}
	case 2:
		glFogi( mode, 0x5f505845 ); // Exponential
		glFogf( density, 0.15f );
		glFogf( start, distance - 5 );
		glFogf( end, distance + 320 );
		break;
	case 3:
		glFogi( mode, 0x32505845 ); // Exponential squared
		glFogf( start, distance - 500 );
		glFogf( end, distance + 320 );
		break;
	default:
		return;
	}
	glEnable( fog );
}

void qglClearColor( const QColor & );
void glClear( unsigned );
void glOrtho( double, double, double, double, double, double );
void glDepthFunc( int );

static_assert( offsetof( CQP2EditorViewport, m_autoSaving ) == 0x3e9 &&
	offsetof( CQP2EditorViewport, m_updateUI ) == 0x9b5, "Win32 overlay state" );

bool CQP2EditorViewport::ScreenCapture( const QString &path )
{
	return g_PuzzleMaker.TakeScreenshotSync( path );
}

void CQP2EditorViewport::SetAutoSaving( bool saving ) { m_autoSaving = saving; }
void CQP2EditorViewport::ShowInGameUI() { m_updateUI = true; }
void CQP2EditorViewport::HideInGameUI() { m_updateUI = false; }

// Empty hooks in the Win32 client. The game drives the passes directly.
void CQP2EditorViewport::DrawAutoSaveText() {}
void CQP2EditorViewport::DrawUIText() {}
void CQP2EditorViewport::paintGL() {}

void CQP2EditorViewport::DrawBackground()
{
	qglClearColor( QColor( 205, 208, 206, 255 ) );
	glClear( 0x4100 ); // Color and depth
	Draw2DBackdropRadial();
}

void CQP2EditorViewport::DrawForeground()
{
	if ( m_updateUI ) DrawUI();
	ZeroDragSpeed();
}

void CQP2EditorViewport::DrawUI()
{
	const int blend = 0x444e4c42, always = 0x59574c41, less = 0x5353454c;
	glMatrixMode( MATERIAL_PROJECTION );
	glPushMatrix();
	glLoadIdentity();
	glOrtho( 0, m_nCurWidth, 0, m_nCurHeight, -1, 1 );
	glMatrixMode( MATERIAL_VIEW );
	glPushMatrix();
	glLoadIdentity();
	glDepthFunc( always );
	glEnable( blend );
	reinterpret_cast<CEditorUIManager *>( uiStorage )->Render();
	glDisable( blend );
	glDepthFunc( less );
	glPopMatrix();
	glMatrixMode( MATERIAL_PROJECTION );
	glPopMatrix();
}

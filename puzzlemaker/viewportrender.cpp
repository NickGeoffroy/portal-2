#include "itemVMFExport.h"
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

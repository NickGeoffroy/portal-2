#include "itemVMFExport.h"
#include "editoractions.h"
#include "editoruimanager.h"
#include "editorwidgets.h"
#include "materialsystem/imaterialsystem.h"
#include <math.h>

// Use the VC10 CRT entry points available to the Win32 client.
#pragma function( exp, sqrt, tan )

extern double g_flDeltaTime;
float CalcFovXFromFovY( float, float );
void glMatrixMode( MaterialMatrixMode_t );
void glPushMatrix();
void glPopMatrix();
void glLoadMatrixd( const float * );
void gluPerspective( double, double, double, double );

static_assert( sizeof( Camera_t ) == 0xf4 && offsetof( Camera_t, position ) == 0x70 &&
	offsetof( Camera_t, pixelScale ) == 0xa0, "Win32 editor camera" );
static_assert( offsetof( CQP2EditorViewport, m_cameraYaw ) == 0xc &&
	offsetof( CQP2EditorViewport, m_camera ) == 0x24 &&
	offsetof( CQP2EditorViewport, m_shadowCamera ) == 0x118, "Win32 viewport cameras" );
static_assert( offsetof( CQP2EditorViewport, m_dragState ) == 0x220 &&
	offsetof( CQP2EditorViewport, m_dragDelta ) == 0x244 &&
	offsetof( CQP2EditorViewport, m_easingOrbit ) == 0x270 &&
	offsetof( CQP2EditorViewport, m_animationAngle ) == 0x3e0 &&
	offsetof( CQP2EditorViewport, m_updateUI ) == 0x9b5, "Win32 viewport motion" );

namespace
{
	QVector3D ChamberCenter()
	{
		return g_TestChamber.m_ivChamberSize.ToQVector3D() * 0.5f;
	}

	bool ResumeAfterDrag( ViewportOperationState_t state )
	{
		// Only these two operations survive a temporary change of view.
		return state == 6 || state == VWPT_PALETTE_SUPPRESSED;
	}


}

void Camera_t::MovePivot( const QVector3D &point )
{
	pivot = point;
	Update();
}

void Camera_t::Update( const QVector3D &point, float range, float elevation, float azimuth,
	float horizontal, float vertical, float nearClip, float farClip, int w, int h )
{
	pivot = point;
	distance = range;
	pitch = elevation;
	yaw = azimuth;
	fovX = horizontal;
	fovY = vertical;
	nearPlane = nearClip;
	farPlane = farClip;
	width = w;
	height = h;
	Update();
}

void CQP2EditorViewport::MoveMainCameraPivot( const QVector3D &delta )
{
	const auto &pivot = m_camera.pivot;
	CActionFactory::Get()->AddAction( new CMoveCamera( pivot, pivot + delta ) );
}

void CQP2EditorViewport::ResetMainCameraPivot()
{
	m_camera.MovePivot( ChamberCenter() );
}

void CQP2EditorViewport::ViewReset()
{
	m_cameraYaw = 22.5f;
	m_cameraPitch = 24;
	cameraDistance = 39;
	ZeroKineticMotion();
	ResetMainCameraPivot();
	g_nOpState = OPRT_READY;
}

float CQP2EditorViewport::GetZoomRatio()
{
	return ( cameraDistance - minCameraDistance ) / ( maxCameraDistance - minCameraDistance );
}

void CQP2EditorViewport::SetZoomScale( float scale ) { m_zoomScale = scale; }
float CQP2EditorViewport::GetZoomFactor() { return m_zoomScale * cameraDistance; }

void CQP2EditorViewport::ConstrainZoom()
{
	if ( cameraDistance > maxCameraDistance ) cameraDistance = maxCameraDistance;
	if ( cameraDistance < minCameraDistance ) cameraDistance = minCameraDistance;
}

void CQP2EditorViewport::Pan( float x, float y )
{
	m_camera.MovePivot( m_camera.pivot - m_camera.cameraRight * x + m_camera.cameraUp * y );
}

void CQP2EditorViewport::GetMaxPanningDistance( float &horizontal, float &vertical )
{
	const QVector3D center = ChamberCenter();
	const QVector3D forward( m_camera.cameraX, m_camera.cameraY, m_camera.cameraVertical );
	const float depth = QVector3D::dotProduct( center - m_camera.position, forward ) * 0.7f;
	const float fovX = CalcFovXFromFovY( 20, float( m_widgetWidth ) / m_widgetHeight );
	const float radians = 0.01745329252f;
	horizontal = fabsf( QVector3D::dotProduct( center, m_camera.cameraRight ) ) +
		fabsf( float( tan( double( fovX * 0.5f * radians ) ) ) * depth );
	vertical = fabsf( QVector3D::dotProduct( center, m_camera.cameraUp ) ) +
		fabsf( float( tan( double( 10 * radians ) ) ) * depth );
}

void CQP2EditorViewport::ConstrainPan()
{
	const QVector3D delta = ChamberCenter() - m_camera.position;
	const float x = QVector3D::dotProduct( delta, m_camera.cameraRight );
	const float y = QVector3D::dotProduct( delta, m_camera.cameraUp );
	float maxX, maxY;
	GetMaxPanningDistance( maxX, maxY );
	if ( x == 0 && y == 0 ) return;

	// Reduce both limits on diagonal drags using the same projected direction.
	const float scale = 1.0f / ( ( fabsf( x ) + fabsf( y ) ) / float( sqrt( double( x * x + y * y ) ) ) );
	const float excessX = fabsf( x ) - maxX * scale;
	const float excessY = fabsf( y ) - maxY * scale;
	const float dx = excessX > 0 ? x / fabsf( x ) * excessX : 0;
	const float dy = excessY > 0 ? y / fabsf( y ) * excessY : 0;
	if ( dx != 0 || dy != 0 ) Pan( -dx, dy );
}
void CQP2EditorViewport::NudgeViewUp() { m_panVelocity.v[1] -= m_widgetHeight * 0.0028f; }
void CQP2EditorViewport::NudgeViewDown() { m_panVelocity.v[1] += m_widgetHeight * 0.0028f; }
void CQP2EditorViewport::NudgeViewLeft() { m_panVelocity.v[0] += m_widgetWidth * 0.003f; }
void CQP2EditorViewport::NudgeViewRight() { m_panVelocity.v[0] -= m_widgetWidth * 0.003f; }
void CQP2EditorViewport::NudgeViewIn() { m_zoomVelocity.v[1] += m_widgetHeight * 0.002f; }
void CQP2EditorViewport::NudgeViewOut() { m_zoomVelocity.v[1] -= m_widgetHeight * 0.002f; }
void CQP2EditorViewport::NudgeViewOrbitUp() { m_orbitVelocity.v[1] += m_widgetHeight * 0.0025f; }
void CQP2EditorViewport::NudgeViewOrbitDown() { m_orbitVelocity.v[1] -= m_widgetHeight * 0.0025f; }
void CQP2EditorViewport::NudgeViewOrbitLeft() { m_orbitVelocity.v[0] += m_widgetWidth * 0.0025f; }
void CQP2EditorViewport::NudgeViewOrbitRight() { m_orbitVelocity.v[0] -= m_widgetWidth * 0.0025f; }

void CQP2EditorViewport::DragOrbitStart( bool background )
{
	g_PuzzleMaker.SetMouseCursor( Cursors().at( 10 ).shape() );
	m_dragState = 2;
	m_nViewState = background ? VIEW_ORBIT_BACKGROUND : VIEW_ORBIT;
	g_nOpState_BeforeView = g_nOpState;
	g_nOpState = VWPT_PRESS_ORBIT;
}

void CQP2EditorViewport::DragOrbitUpdate( const QVector2D &delta )
{
	m_cameraYaw += delta.x() / m_widgetWidth * 310;
	m_cameraPitch += delta.y() / m_widgetHeight * 120;
	if ( m_cameraPitch < -90 ) m_cameraPitch = -90;
	if ( m_cameraPitch > 90 ) m_cameraPitch = 90;
}

void CQP2EditorViewport::DragPanStart()
{
	g_PuzzleMaker.SetMouseCursor( Cursors().at( 8 ).shape() );
	m_dragState = 2;
	m_nViewState = VIEW_PAN;
	if ( !ResumeAfterDrag( g_nOpState_BeforeView ) ) g_nOpState_BeforeView = g_nOpState;
	g_nOpState = VWPT_PRESS_PAN;
}

void CQP2EditorViewport::DragPanUpdate( const QVector2D &delta )
{
	const float scale = GetZoomFactor() * m_camera.pixelScale;
	Pan( delta.x() * scale, delta.y() * scale );
	ConstrainPan();
}

void CQP2EditorViewport::DragZoomStart()
{
	g_PuzzleMaker.SetMouseCursor( Cursors().at( 6 ).shape() );
	m_dragState = 2;
	m_nViewState = VIEW_ZOOM;
	g_nOpState_BeforeView = g_nOpState;
	g_nOpState = VWPT_PRESS_ZOOM;
}

void CQP2EditorViewport::DragZoomUpdate( const QVector2D &delta )
{
	cameraDistance *= 1.0f - delta.y() / m_widgetHeight * 3.198f;
	ConstrainPan();
	ConstrainZoom();
}

void CQP2EditorViewport::EndViewDrag( int cursor )
{
	g_PuzzleMaker.SetMouseCursor( Cursors().at( cursor ).shape() );
	m_nViewState = VIEW_READY;
	m_dragState = 0;
	g_nOpState = ResumeAfterDrag( g_nOpState_BeforeView ) ? g_nOpState_BeforeView : OPRT_READY;
}

void CQP2EditorViewport::DragOrbitEnd() { EndViewDrag( 9 ); }
void CQP2EditorViewport::DragPanEnd() { EndViewDrag( 7 ); }
void CQP2EditorViewport::DragZoomEnd() { EndViewDrag( 0 ); }

void CQP2EditorViewport::ZeroKineticMotion()
{
	m_dragDelta = m_panVelocity = m_zoomVelocity = m_orbitVelocity = QVector2D();
	m_targetYaw = m_cameraYaw;
	m_targetPitch = m_cameraPitch;
	m_targetDistance = cameraDistance;
	m_easingOrbit = false;
}

bool CQP2EditorViewport::InitKineticFlick()
{
	const auto operation = g_nOpState;
	const bool moving = m_dragDelta.length() > 1;
	QVector2D *velocity;
	switch ( operation )
	{
	case VWPT_PRESS_ORBIT: DragOrbitEnd(); velocity = &m_orbitVelocity; break;
	case VWPT_PRESS_PAN: DragPanEnd(); velocity = &m_panVelocity; break;
	case VWPT_PRESS_ZOOM: DragZoomEnd(); velocity = &m_zoomVelocity; break;
	default: return false;
	}
	if ( moving )
	{
		*velocity = m_dragDelta;
		g_PuzzleMaker.SetMouseCursor( Cursors().at( 0 ).shape() );
	}
	return moving;
}

void CQP2EditorViewport::ApplyKineticFlickDecay( float halfLife, float elapsed, QVector2D &velocity )
{
	const float factor = float( exp( double( -0.69314718f * elapsed / halfLife ) ) );
	velocity = QVector2D( velocity.x() * factor, velocity.y() * factor );
}

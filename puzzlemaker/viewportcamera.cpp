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

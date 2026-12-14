#include "itemVMFExport.h"
#include "editorevents.h"
#include "materialsystem/imaterialsystem.h"
#include <math.h>

#pragma function( tan, sqrt )

float CalcFovXFromFovY( float, float );
QVector3D GetCenterOnPlane( const IntVector3D &, Orientation_t );

namespace
{
	QVector3D Forward( const Camera_t &camera )
	{
		return QVector3D( camera.cameraX, camera.cameraY, camera.cameraVertical );
	}
}

QVector3D CQP2EditorViewport::ProjectPointToScreen( const QVector3D &point, bool main ) const
{
	const auto &camera = main ? m_camera : *m_currentCamera;
	const auto offset = point - camera.position;
	const float depth = QVector3D::dotProduct( offset, Forward( camera ) );
	const float inverseDepth = 1.0f / depth, pixels = 1.0f / camera.pixelScale;
	// Screen projection uses an integer center even for odd widget dimensions.
	return QVector3D( m_widgetWidth / 2 + QVector3D::dotProduct( offset, camera.cameraRight ) * inverseDepth * pixels,
		m_widgetHeight / 2 - QVector3D::dotProduct( offset, camera.cameraUp ) * inverseDepth * pixels, depth );
}

float CQP2EditorViewport::ComputePixelWidthAtPoint( const QVector3D &point, bool main )
{
	const auto &camera = main ? m_camera : *m_currentCamera;
	const auto &eye = camera.position;
	const double depth = ( double( point.x() ) - eye.x() ) * camera.cameraX +
		( double( point.y() ) - eye.y() ) * camera.cameraY +
		( double( point.z() ) - eye.z() ) * camera.cameraVertical;
	return float( depth * camera.pixelScale );
}

QVector3D CQP2EditorViewport::GetMouseOnPlaneModelSpace( const QPoint &mouse,
	const QVector3D &point, const QVector3D &normal ) const
{
	// Dragging uses the fixed 20-degree main view, independent of the current render pass.
	const float vertical = 0.34906584f;
	const float horizontal = CalcFovXFromFovY( vertical, float( m_widgetWidth ) / m_widgetHeight );
	const float x = ( 2.0f * mouse.x() / m_widgetWidth - 1 ) * float( tan( horizontal * 0.5 ) );
	const float y = ( 2.0f * mouse.y() / m_widgetHeight - 1 ) * float( tan( vertical * 0.5 ) );
	const auto ray = ( Forward( m_camera ) + m_camera.cameraRight * x - m_camera.cameraUp * y ).normalized();
	const float denominator = QVector3D::dotProduct( normal, ray );
	if ( denominator == 0 ) return QVector3D();
	const float distance = QVector3D::dotProduct( normal, point - m_camera.position ) / denominator;
	return m_camera.position + ray * distance;
}

QVector3D CQP2EditorViewport::GetDraggingPosition( const QPoint &mouse,
	const QVector3D &origin, const IntVector3D &direction )
{
	const auto axis = direction.ToQVector3D();
	const auto tangent = QVector3D::crossProduct( m_camera.position - origin, axis ).normalized();
	return GetMouseOnPlaneModelSpace( mouse, origin, QVector3D::crossProduct( axis, tangent ) );
}

float CQP2EditorViewport::GetMouseDistanceRelativeToPoint( const QPoint &mouse, const QVector3D &point,
	const QVector3D &normal, const IntVector3D &direction )
{
	const auto hit = GetMouseOnPlaneModelSpace( mouse, point, normal );
	return float( ( double( hit.x() ) - point.x() ) * direction.x() +
		( double( hit.y() ) - point.y() ) * direction.y() + ( double( hit.z() ) - point.z() ) * direction.z() );
}

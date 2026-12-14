#include "itemVMFExport.h"
#include "beamrender.h"
#include <math.h>

// The Win32 editor links against the VC10 math entry points.
#pragma function( tan )

static_assert( sizeof( Camera_t ) == 0xf4 && offsetof( Camera_t, viewMatrix ) == 0x30 &&
	offsetof( Camera_t, clipPlanes ) == 0xa4, "Win32 camera transform layout" );

QMatrix4x4 &QMatrix4x4::operator=( const QMatrix4x4 &other )
{
	VMatrix::operator=( other );
	return *this;
}

const float *QMatrix4x4::constData() const { return Base(); }
void QMatrix4x4::setToIdentity() { MatrixSetIdentity( *this ); }

QVector4D QMatrix4x4::row( int i ) const
{
	return QVector4D( m[i][0], m[i][1], m[i][2], m[i][3] );
}

QVector4D QMatrix4x4::column( int i ) const
{
	return QVector4D( m[0][i], m[1][i], m[2][i], m[3][i] );
}

QMatrix4x4 QMatrix4x4::inverted( bool *invertible ) const
{
	QMatrix4x4 inverse;
	const bool ok = InverseGeneral( inverse );
	if ( invertible ) *invertible = ok;
	return inverse;
}

void QMatrix4x4::translate( const QVector3D &offset )
{
	translate( offset.x(), offset.y(), offset.z() );
}

void QMatrix4x4::translate( float x, float y, float z )
{
	MatrixTranslate( *this, Vector( x, y, z ) );
}

void QMatrix4x4::rotate( float degrees, const QVector3D &axis )
{
	rotate( degrees, axis.x(), axis.y(), axis.z() );
}

void QMatrix4x4::rotate( float degrees, float x, float y, float z )
{
	MatrixRotate( *this, Vector( x, y, z ), degrees );
}

namespace
{
	float HalfAngleTangent( float degrees )
	{
		const float radians = degrees * 0.5f * 0.01745329252f;
		return float( tan( double( radians ) ) );
	}

	// Start at the upper right and follow the winding used by the clipping planes.
	void FrustumCorners( const QVector3D &center, const QVector3D &right,
		const QVector3D &up, QVector3D ( &corners )[4] )
	{
		corners[0] = center + right + up;
		corners[1] = center - right + up;
		corners[2] = center - right - up;
		corners[3] = center + right - up;
	}
}

void Camera_t::Update()
{
	viewMatrix.setToIdentity();
	viewMatrix.translate( 0, 0, -distance );
	viewMatrix.rotate( pitch, 1, 0, 0 );
	viewMatrix.rotate( yaw, 0, 1, 0 );
	viewMatrix.rotate( -90, 1, 0, 0 );
	viewMatrix.translate( -pivot.x(), -pivot.y(), -pivot.z() );

	cameraRight = viewMatrix.row( 0 ).toVector3D();
	cameraUp = viewMatrix.row( 1 ).toVector3D();
	const QVector3D forward = viewMatrix.row( 2 ).toVector3D() * -1.0f;
	cameraX = forward.x();
	cameraY = forward.y();
	cameraVertical = forward.z();
	position = viewMatrix.inverted().column( 3 ).toVector3D();

	const float halfHeight = HalfAngleTangent( fovY );
	pixelScale = ( 2 * halfHeight ) / height;
	QVector3D corners[4];
	FrustumCorners( position + forward, cameraRight * HalfAngleTangent( fovX ),
		cameraUp * halfHeight, corners );
	clipPlanes[0].normal = forward;
	clipPlanes[0].distance = QVector3D::dotProduct( position, forward ) + nearPlane;
	for ( int i = 0; i < 4; ++i )
	{
		// Keep the Win32 cross-product magnitude for the side-plane tests.
		auto &plane = clipPlanes[i + 1];
		plane.normal = QVector3D::crossProduct( corners[( i + 1 ) % 4] - position, corners[i] - position );
		plane.distance = QVector3D::dotProduct( position, plane.normal );
	}
}

void glDepthFunc( int );

void CQP2EditorViewport::DrawCameraFrustum( Camera_t *camera, float start, float end, const QColor &color )
{
	camera->Update();
	const QVector3D forward( camera->cameraX, camera->cameraY, camera->cameraVertical );
	QVector3D rays[4];
	FrustumCorners( forward, camera->cameraRight * HalfAngleTangent( camera->fovX ),
		camera->cameraUp * HalfAngleTangent( camera->fovY ), rays );
	QVector3D front[4], back[4];
	for ( int i = 0; i < 4; ++i )
	{
		front[i] = camera->position + rays[i] * start;
		back[i] = camera->position + rays[i] * end;
	}

	BeginBeamLines( 2, 12 );
	glDepthFunc( 0x59574c41 ); // ALWY
	for ( int i = 0; i < 4; ++i )
	{
		const int next = ( i + 1 ) % 4;
		DrawLine( front[i], front[next], color, color, true );
		DrawLine( back[i], back[next], color, color, true );
		DrawLine( front[i], back[i], color, color, true );
	}
	glDepthFunc( 0x5353454c ); // LESS
	glEnd();
}

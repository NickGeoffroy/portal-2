#include "exportplane.h"
#include "mathlib/vector.h"
#include <math.h>

// Use the VC10 CRT entry points available to the Win32 client.
#pragma function( sqrt )

static_assert( sizeof( QVector2D ) == 8 && sizeof( QVector3D ) == 12 &&
	sizeof( QVector4D ) == 16, "Win32 editor vector layout" );

float QVector2D::x() const { return v[0]; }
float QVector2D::y() const { return v[1]; }
void QVector2D::setX( float value ) { v[0] = value; }
void QVector2D::setY( float value ) { v[1] = value; }
float QVector2D::length() const { return float( sqrt( double( x() * x() + y() * y() ) ) ); }

QVector3D::QVector3D( const Vector &source ) : v{ source.x, source.y, source.z } {}
float QVector3D::x() const { return v[0]; }
float QVector3D::y() const { return v[1]; }
float QVector3D::z() const { return v[2]; }
void QVector3D::setZ( float value ) { v[2] = value; }
float QVector3D::lengthSquared() const { return dotProduct( *this, *this ); }
float QVector3D::length() const { return float( sqrt( double( lengthSquared() ) ) ); }

void QVector3D::normalize()
{
	Vector value( x(), y(), z() );
	VectorNormalize( value );
	*this = QVector3D( value );
}

QVector3D QVector3D::normalized() const
{
	QVector3D result( *this );
	result.normalize();
	return result;
}

float QVector3D::dotProduct( const QVector3D &a, const QVector3D &b )
{
	return a.x() * b.x() + a.y() * b.y() + a.z() * b.z();
}

QVector3D QVector3D::crossProduct( const QVector3D &a, const QVector3D &b )
{
	QVector3D result;
	result.v[0] = a.y() * b.z() - a.z() * b.y();
	result.v[1] = a.z() * b.x() - a.x() * b.z();
	result.v[2] = a.x() * b.y() - a.y() * b.x();
	return result;
}

const QVector3D operator+( const QVector3D &a, const QVector3D &b )
{
	return QVector3D( a.x() + b.x(), a.y() + b.y(), a.z() + b.z() );
}

const QVector3D operator-( const QVector3D &a, const QVector3D &b )
{
	return QVector3D( a.x() - b.x(), a.y() - b.y(), a.z() - b.z() );
}

const QVector3D operator*( const QVector3D &a, const float &factor )
{
	return QVector3D( a.x() * factor, a.y() * factor, a.z() * factor );
}

const QVector3D operator*( const float &factor, const QVector3D &a ) { return a * factor; }

const QVector3D operator*( const QVector3D &a, const QVector3D &b )
{
	return QVector3D( a.x() * b.x(), a.y() * b.y(), a.z() * b.z() );
}

QVector4D::QVector4D( float x, float y, float z, float w ) : v{ x, y, z, w } {}
QVector3D QVector4D::toVector3D() const { return QVector3D( v[0], v[1], v[2] ); }

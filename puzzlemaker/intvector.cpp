#include "intvector.h"
#include <math.h>

IntVector3D::IntVector3D() : IntVector3D( 0, 0, 0 ) {}
IntVector3D::IntVector3D( int x, int y, int z ) { Init( x, y, z ); }
IntVector3D::IntVector3D( float x, float y, float z ) { Init( x, y, z ); }
IntVector3D::IntVector3D( const IntVector3D &v ) : IntVector3D( v.x(), v.y(), v.z() ) {}

void IntVector3D::Init( int x, int y, int z )
{
	m_nX = x;
	m_nY = y;
	m_nZ = z;
}

void IntVector3D::Init( float x, float y, float z )
{
	Init( SnapFloat( x ), SnapFloat( y ), SnapFloat( z ) );
}

IntVector3D IntVector3D::ApproximateQVector3D_Round( const QVector3D &v )
{
	return FromQVector3D( v );
}

IntVector3D IntVector3D::ApproximateQVector3D_Truncate( const QVector3D &v )
{
	// Grid cells below zero use floor, even for small negative fractions.
	return IntVector3D( floorf( v.v[0] ), floorf( v.v[1] ), floorf( v.v[2] ) );
}

bool IntVector3D::isNull() const { return !x() && !y() && !z(); }
int IntVector3D::lengthSquared() const { return dotProduct( *this, *this ); }

static int Sign( int n ) { return ( n > 0 ) - ( n < 0 ); }

void IntVector3D::normalizeInPlace()
{
	Init( Sign( x() ), Sign( y() ), Sign( z() ) );
}

int IntVector3D::dotProduct( const IntVector3D &a, const IntVector3D &b )
{
	return a.x() * b.x() + a.y() * b.y() + a.z() * b.z();
}

const IntVector3D IntVector3D::crossProduct( const IntVector3D &a, const IntVector3D &b )
{
	return IntVector3D( a.y() * b.z() - a.z() * b.y(), a.z() * b.x() - a.x() * b.z(),
						a.x() * b.y() - a.y() * b.x() );
}

IntVector3D IntVector3D::operator-() const { return IntVector3D( -x(), -y(), -z() ); }
IntVector3D IntVector3D::operator+( const IntVector3D &b ) const
{
	return IntVector3D( x() + b.x(), y() + b.y(), z() + b.z() );
}
IntVector3D IntVector3D::operator-( const IntVector3D &b ) const
{
	return IntVector3D( x() - b.x(), y() - b.y(), z() - b.z() );
}
IntVector3D &IntVector3D::operator+=( const IntVector3D &b )
{
	Init( x() + b.x(), y() + b.y(), z() + b.z() );
	return *this;
}
IntVector3D &IntVector3D::operator-=( const IntVector3D &b )
{
	Init( x() - b.x(), y() - b.y(), z() - b.z() );
	return *this;
}
IntVector3D &IntVector3D::operator*=( int factor )
{
	Init( x() * factor, y() * factor, z() * factor );
	return *this;
}

// Bounds comparisons require all three axes to agree.
bool IntVector3D::operator==( const IntVector3D &b ) const
{
	return x() == b.x() && y() == b.y() && z() == b.z();
}
bool IntVector3D::operator!=( const IntVector3D &b ) const { return !( *this == b ); }
bool IntVector3D::operator<( const IntVector3D &b ) const
{
	return x() < b.x() && y() < b.y() && z() < b.z();
}
bool IntVector3D::operator>( const IntVector3D &b ) const { return b < *this; }
bool IntVector3D::operator<=( const IntVector3D &b ) const
{
	return x() <= b.x() && y() <= b.y() && z() <= b.z();
}
bool IntVector3D::operator>=( const IntVector3D &b ) const { return b <= *this; }

IntVector3D operator*( const QMatrix4x4 &matrix, const IntVector3D &point )
{
	float result[3];
	for ( int i = 0; i < 3; ++i )
	{
		const float *row = matrix.m[i];
		result[i] = row[0] * point.x() + row[1] * point.y() + row[2] * point.z() + row[3];
	}
	return IntVector3D( result[0], result[1], result[2] );
}

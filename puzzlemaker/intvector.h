#pragma once
#include "mathlib/vmatrix.h"

// The statically linked Win32 editor uses its own Qt-compatible math types.
// Its transform is row-major, with translation in the last column.
class QVector3D
{
public:
	QVector3D() : v{} {}
	QVector3D( const float ( &values )[3] ) : v{ values[0], values[1], values[2] } {}
	QVector3D( float x, float y, float z ) : v{ x, y, z } {}
	QVector3D( const QVector3D &other ) : v{ other.v[0], other.v[1], other.v[2] } {}
	explicit QVector3D( const Vector & );
	QVector3D &operator=( const QVector3D &other )
	{
		for ( int i = 0; i < 3; ++i ) v[i] = other.v[i];
		return *this;
	}
	float x() const;
	float y() const;
	float z() const;
	void setZ( float );
	float lengthSquared() const;
	float length() const;
	void normalize();
	QVector3D normalized() const;
	static float dotProduct( const QVector3D &, const QVector3D & );
	static QVector3D crossProduct( const QVector3D &, const QVector3D & );
	float v[3];
};

const QVector3D operator+( const QVector3D &, const QVector3D & );
const QVector3D operator-( const QVector3D &, const QVector3D & );
const QVector3D operator*( const QVector3D &, const float & );
const QVector3D operator*( const float &, const QVector3D & );
const QVector3D operator*( const QVector3D &, const QVector3D & );

class QVector4D
{
public:
	QVector4D( float x, float y, float z, float w );
	QVector3D toVector3D() const;
	float v[4];
};

class QMatrix4x4 : public VMatrix
{
public:
	QMatrix4x4() { MatrixSetIdentity( *this ); }
	QMatrix4x4( const float ( &values )[4][4] )
	{
		for ( int i = 0; i < 4; ++i )
			for ( int j = 0; j < 4; ++j ) m[i][j] = values[i][j];
	}
	QMatrix4x4 &operator=( const QMatrix4x4 & );
	const float *constData() const;
	QVector4D row( int ) const;
	QVector4D column( int ) const;
	void setToIdentity();
	QMatrix4x4 inverted( bool *invertible = nullptr ) const;
	void translate( const QVector3D & );
	void translate( float, float, float );
	void rotate( float, const QVector3D & );
	void rotate( float, float, float, float );
};

class IntVector3D
{
public:
	IntVector3D();
	IntVector3D( int x, int y, int z );
	IntVector3D( float x, float y, float z );
	IntVector3D( const IntVector3D &v );
	void Init( int x, int y, int z );
	void Init( float x, float y, float z );

	int x() const { return m_nX; }
	int y() const { return m_nY; }
	int z() const { return m_nZ; }
	void setX( int x ) { m_nX = x; }
	void setY( int y ) { m_nY = y; }
	void setZ( int z ) { m_nZ = z; }
	void setX( float x ) { m_nX = SnapFloat( x ); }
	void setY( float y ) { m_nY = SnapFloat( y ); }
	void setZ( float z ) { m_nZ = SnapFloat( z ); }

	static IntVector3D FromQVector3D( const QVector3D &v )
	{
		return IntVector3D( v.v[0], v.v[1], v.v[2] );
	}
	static IntVector3D ApproximateQVector3D_Round( const QVector3D &v );
	static IntVector3D ApproximateQVector3D_Truncate( const QVector3D &v );
	QVector3D ToQVector3D() const
	{
		QVector3D result = { float( x() ), float( y() ), float( z() ) };
		return result;
	}

	bool isNull() const;
	int lengthSquared() const;
	void normalizeInPlace();
	static int dotProduct( const IntVector3D &a, const IntVector3D &b );
	static const IntVector3D crossProduct( const IntVector3D &a, const IntVector3D &b );

	IntVector3D operator-() const;
	IntVector3D operator+( const IntVector3D &b ) const;
	IntVector3D operator-( const IntVector3D &b ) const;
	IntVector3D &operator+=( const IntVector3D &b );
	IntVector3D &operator-=( const IntVector3D &b );
	IntVector3D &operator*=( int factor );
	bool operator==( const IntVector3D &b ) const;
	bool operator!=( const IntVector3D &b ) const;
	bool operator<( const IntVector3D &b ) const;
	bool operator>( const IntVector3D &b ) const;
	bool operator<=( const IntVector3D &b ) const;
	bool operator>=( const IntVector3D &b ) const;

private:
	int SnapFloat( float value )
	{
		return int( value >= 0 ? value + 0.5f : value - 0.5f );
	}
	int m_nX, m_nY, m_nZ;
};

IntVector3D operator*( const QMatrix4x4 &matrix, const IntVector3D &point );

static_assert( sizeof( IntVector3D ) == 12 && sizeof( QVector3D ) == 12 && sizeof( QMatrix4x4 ) == 64,
			   "Unexpected editor math layout" );

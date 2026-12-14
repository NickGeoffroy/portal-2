#pragma once

// The statically linked Win32 editor uses its own Qt-compatible math types.
// Its transform is row-major, with translation in the last column.
class QVector3D
{
public:
	float v[3];
};

class QMatrix4x4
{
public:
	float m[4][4];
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

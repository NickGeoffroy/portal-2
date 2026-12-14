#include "render_utils.h"
#include "mathlib/vector.h"
#include <math.h>
#include <xmmintrin.h>

void glEnd();
void glColor4ub( unsigned char, unsigned char, unsigned char, unsigned char );
void glVertex3f( float, float, float );
void glRotatef( float, float, float, float );
void glPushMatrix();
void glPopMatrix();
void GetXYonPlane( Orientation_t, IntVector3D &, IntVector3D & );
void AngleVectors( const IntVector3D &, IntVector3D *, IntVector3D *, IntVector3D * );

int g_glLineWidth = 1;

namespace
{
	const int Quads = 0x44415551;
	Vector Vec( const QVector3D &p ) { return Vector( p.v[0], p.v[1], p.v[2] ); }
	QVector3D Point( const Vector &p ) { return {{p.x, p.y, p.z}}; }
	void SetDrawColor( const QColor &c )
	{
		unsigned v = c.rgba;
		glColor4ub( v & 255, ( v >> 8 ) & 255, ( v >> 16 ) & 255, v >> 24 );
	}
	void Vertex( const Vector &p ) { glVertex3f( p.x, p.y, p.z ); }
	float Length( const Vector &v ) { return _mm_cvtss_f32( _mm_sqrt_ss( _mm_set_ss( v.z*v.z + v.y*v.y + v.x*v.x ) ) ); }
	void BoxPoints( const Vector &low, const Vector &high, QVector3D *points )
	{
		for ( int i = 0; i < 8; ++i )
			points[i] = {{ i & 4 ? high.x : low.x, i & 2 ? high.y : low.y, i & 1 ? high.z : low.z }};
	}
}

Camera_t *CQP2EditorViewport::GetCurrentCamera() { return m_currentCamera; }

static void qglVertex( const QVector3D &p ) { Vertex( Vec( p ) ); }

void glRotateEulerAngles( const QVector3D &angles )
{
	glRotatef( angles.v[1], 0, 0, 1 );
	glRotatef( angles.v[0], 0, 1, 0 );
	glRotatef( angles.v[2], 1, 0, 0 );
}
void glRotateEulerAngles( const IntVector3D &angles ) { glRotateEulerAngles( angles.ToQVector3D() ); }

int GetRenderAlphaForItem( const CEditorItemBase *item )
{
	const bool dim = GetViewport()->IsGeometryEnabled( GeometryTypeFlag_t( 4 ) );
	const bool selected = item->GetSelectState() == SELECT_STATE_SOLE_SELECTION;
	return dim ? ( selected ? 155 : 100 ) : ( selected ? 255 : 155 );
}

QColor QColorLerp( const QColor &a, const QColor &b, float t )
{
	unsigned color = 0;
	for ( int shift = 0; shift < 32; shift += 8 )
	{
		int start = ( a.rgba >> shift ) & 255, end = ( b.rgba >> shift ) & 255;
		float value = start + ( end - start ) * t;
		color |= unsigned( static_cast<unsigned char>( int( value + ( value < 0 ? -0.5f : 0.5f ) ) ) ) << shift;
	}
	return QColor( color );
}

bool ClipLineToPlane( QVector3D &a, QVector3D &b, const Plane_t &plane )
{
	float da = DotProduct( Vec( plane.normal ), Vec( a ) ) - plane.distance;
	float db = DotProduct( Vec( plane.normal ), Vec( b ) ) - plane.distance;
	if ( da > 0 && db > 0 ) return true;
	if ( ( da <= 0 && db <= 0 ) || fabsf( da - db ) < 0.001f ) return false;
	Vector step = ( Vec( b ) - Vec( a ) ) * ( 1.f / ( da - db ) );
	if ( db < 0 ) b = Point( Vec( b ) + step * db );
	else a = Point( Vec( a ) + step * da );
	return true;
}

bool ClipDottedLine( QVector3D &a, QVector3D &b )
{
	auto *camera = GetViewport()->GetCurrentCamera();
	if ( !camera ) return false;
	for ( const auto &plane : camera->clipPlanes )
		if ( !ClipLineToPlane( a, b, plane ) ) return false;
	return true;
}

IntVector3D GetQuadStartPosition( const IntVector3D &x, const IntVector3D &y, const IntVector3D &p, Orientation_t side )
{
	static const IntVector3D normals[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
	if ( side < 0 || side >= ORIENTATION_COUNT ) return IntVector3D();
	auto project = [&]( const IntVector3D &axis ) {
		return IntVector3D::dotProduct( p, axis ) - ( axis.x() + axis.y() + axis.z() < 0 );
	};
	return IntVector3D( project( x ), project( y ), project( normals[side] ) );
}

void InitQuad( const IntVector3D &x, const IntVector3D &y, float left, float bottom,
	float right, float top, float depth, QVector3D *points )
{
	Vector u = Vec( x.ToQVector3D() ), v = Vec( y.ToQVector3D() );
	Vector offset = u.Cross( v ) * depth;
	for ( int i = 0; i < 4; ++i )
		points[i] = Point( u * ( i < 2 ? left : right ) + v * ( i == 1 || i == 2 ? top : bottom ) + offset );
}

void DrawTriangle( const QVector3D &a, const QVector3D &b, const QVector3D &c, const QColor &color )
{
	SetDrawColor( color );
	qglVertex( a ); qglVertex( b ); qglVertex( c );
}

void DrawQuad( QVector3D *points, const QColor &color )
{
	SetDrawColor( color );
	glBegin( Quads, 1 );
	for ( int i = 0; i < 4; ++i ) qglVertex( points[i] );
	glEnd();
}

void DrawQuad( float left, float bottom, float right, float top, float depth, Orientation_t side, const QColor &color )
{
	IntVector3D x, y;
	GetXYonPlane( side, x, y );
	QVector3D points[4];
	InitQuad( x, y, left, bottom, right, top, depth, points );
	DrawQuad( points, color );
}

void DrawBox( const QVector3D *points, const QColor &color, int mask )
{
	static const int faces[6][4] = { {5,4,6,7}, {7,6,2,3}, {1,5,7,3}, {3,2,0,1}, {1,0,4,5}, {2,6,4,0} };
	int count = 0;
	for ( int i = 0; i < 6; ++i ) if ( mask & ( 1 << i ) ) ++count;
	SetDrawColor( color );
	glBegin( Quads, count );
	for ( int i = 0; i < 6; ++i )
		if ( mask & ( 1 << i ) )
			for ( int corner : faces[i] ) qglVertex( points[corner] );
	glEnd();
}

void DrawAABB( const QVector3D &a, const QVector3D &b, const QColor &color, int mask )
{
	QVector3D points[8];
	BoxPoints( Vec( a ).Min( Vec( b ) ), Vec( a ).Max( Vec( b ) ), points );
	DrawBox( points, color, mask );
}

void DrawLine( const QVector3D &start, const QVector3D &end, const QColor &first, const QColor &last, bool clip )
{
	if ( g_glLineWidth <= 1 )
	{
		SetDrawColor( first ); qglVertex( start );
		SetDrawColor( last ); qglVertex( end );
		return;
	}
	auto *viewport = GetViewport();
	auto *camera = viewport->GetCurrentCamera();
	QVector3D a = start, b = end;
	if ( !camera || ( clip && !ClipLineToPlane( a, b, camera->clipPlanes[0] ) ) )
	{
		// The batch has already reserved a quad for this segment.
		for ( int i = 0; i < 4; ++i ) glVertex3f( 0, 0, 0 );
		return;
	}
	const Vector delta = Vec( b ) - Vec( a );
	auto offset = [&]( const QVector3D &p ) {
		float width = viewport->ComputePixelWidthAtPoint( p, false ) * g_glLineWidth;
		Vector side = delta.Cross( Vec( p ) - Vec( camera->position ) );
		if ( side.LengthSqr() > 0.00001f ) VectorNormalize( side );
		return side * ( width * 0.5f );
	};
	const Vector u = offset( a ), v = offset( b );
	SetDrawColor( first );
	Vertex( Vec( a ) + u ); Vertex( Vec( a ) - u );
	SetDrawColor( last );
	Vertex( Vec( b ) - v ); Vertex( Vec( b ) + v );
}

static void Dashes( QVector3D a, QVector3D b, QColor first, QColor last, int width, int pixels, float spacing )
{
	if ( !ClipDottedLine( a, b ) ) return;
	auto *viewport = GetViewport();
	Vector p = Vec( viewport->ProjectPointToScreen( a, false ) );
	Vector q = Vec( viewport->ProjectPointToScreen( b, false ) );
	float length = Length( Vec( b ) - Vec( a ) );
	if ( pixels > 0 )
	{
		p.z = q.z = 0;
		float projected = Length( q - p );
		if ( projected < .1f ) return;
		spacing = float( double( pixels ) / projected * length );
	}
	if ( spacing > length ) spacing = length;
	if ( spacing <= length * .0001f ) return;
	// Keep the first dash anchored to the same end when the camera rotates.
	if ( q.y > p.y || ( q.y == p.y && p.x > q.x ) )
	{
		auto temp = a; a = b; b = temp;
		auto color = first; first = last; last = color;
	}
	float fraction = spacing / length;
	int count = int( ceil( 1.f / fraction ) );
	glBeginLines( ( count + 1 ) / 2, width );
	Vector step = ( Vec( b ) - Vec( a ) ) * fraction;
	QVector3D prev = a;
	QColor color = first;
	float t = 0;
	for ( int i = 0; i < count - 1; ++i )
	{
		t = MIN( t + fraction, 1.f );
		QVector3D next = Point( Vec( prev ) + step );
		QColor end = QColorLerp( first, last, t );
		if ( !( i & 1 ) ) DrawLine( prev, next, color, end, false );
		prev = next;
		color = end;
	}
	if ( count & 1 ) DrawLine( prev, b, color, last, false );
	glEnd();
}

void DrawDottedLine( const QVector3D &a, const QVector3D &b, const QColor &first, const QColor &last, int width, int pixels )
{
	if ( pixels > 0 ) Dashes( a, b, first, last, width, pixels, 0 );
}
void DrawDottedLine( const QVector3D &a, const QVector3D &b, const QColor &color, int width, int pixels )
{
	DrawDottedLine( a, b, color, color, width, pixels );
}
void DrawDottedLine_NumSegments( const QVector3D &a, const QVector3D &b, const QColor &color, int width, int count )
{
	if ( count >= 0 ) Dashes( a, b, color, color, width, 0, Length( Vec( b ) - Vec( a ) ) / MAX( 1, count ) );
}

void DrawLineLoop( const QVector3D &a, const QVector3D &b, const QVector3D &c, const QVector3D &d,
	const QColor &color, int width, int pixels )
{
	const QVector3D *points[] = { &a, &b, &c, &d, &a };
	if ( pixels <= 0 ) glBeginLines( 4, width );
	for ( int i = 0; i < 4; ++i )
	{
		if ( pixels > 0 ) DrawDottedLine( *points[i], *points[i+1], color, width, pixels );
		else DrawLine( *points[i], *points[i+1], color );
	}
	if ( pixels <= 0 ) glEnd();
}

void DrawLineAABB( const QVector3D &a, const QVector3D &b, const QColor &color, float pad, int width, int pixels )
{
	static const int faces[6][4] = { {0,4,6,2}, {0,2,3,1}, {2,6,7,3}, {3,7,5,1}, {4,5,7,6}, {0,1,5,4} };
	QVector3D p[8];
	const Vector margin( pad, pad, pad );
	BoxPoints( Vec( a ) - margin, Vec( b ) + margin, p );
	for ( const auto &f : faces ) DrawLineLoop( p[f[0]], p[f[1]], p[f[2]], p[f[3]], color, width, pixels );
}

void DrawDottedArc( int count, const QVector3D &start, const QVector3D &velocity, float time, const QColor &color )
{
	glBeginLines( ( count + 1 ) / 2, 3 );
	QVector3D prev = start;
	for ( int i = 0; i < count; ++i )
	{
		float t = ( i + 1.f ) * time / count;
		Vector pos = Vec( start ) + Vec( velocity ) * t;
		pos.z -= .5f * t * t * 4.6875f;
		QVector3D next = Point( pos );
		if ( !( i & 1 ) ) DrawLine( prev, next, color );
		prev = next;
	}
	glEnd();
}

void DrawConnectionLine( CEditorItemBase *item, const QVector3D &end )
{
	glPushMatrix();
	QVector3D start = GetCenterOnPlane( item->GetVoxelPos(), item->GetUp() );
	DrawDottedLine( start, end, QColor( 0xff635b55 ), QColor( 0x225e5e5e ), 3, 10 );
	glBeginLines( 1, 3 );
	DrawLine( start, end, QColor( 0xbccbbeb1 ), QColor( 0x26b3aba3 ), true );
	glEnd();
	glPopMatrix();
}

void DrawConnectionLine( CEditorItemBase *a, CEditorItemBase *b, const QColor &color )
{
	auto anchor = []( CEditorItemBase *item ) {
		return Point( Vec( item->GetPos() ) + Vector( .5f, .5f, .5f ) - Vec( item->GetUp().ToQVector3D() ) * .5f );
	};
	glBeginLines( 1, 3 );
	DrawLine( anchor( a ), anchor( b ), color );
	glEnd();
}

void DrawAxes( const QVector3D &p, const IntVector3D &x, const IntVector3D &y, const IntVector3D &z )
{
	glBeginLines( 3, 2 );
	DrawLine( p, Point( Vec( p ) + Vec( x.ToQVector3D() ) ), QColor( 0xff0000ff ) );
	DrawLine( p, Point( Vec( p ) + Vec( y.ToQVector3D() ) ), QColor( 0xff00ff00 ) );
	DrawLine( p, Point( Vec( p ) + Vec( z.ToQVector3D() ) ), QColor( 0xffff0000 ) );
	glEnd();
}

void DrawAxes( const QVector3D &p, const IntVector3D &angles )
{
	IntVector3D forward, right, up;
	AngleVectors( angles, &forward, &right, &up );
	DrawAxes( p, right, forward, up );
}

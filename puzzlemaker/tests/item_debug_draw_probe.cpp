// The isolated clients share this batch implementation. Capture only
// the submissions made by the collision and debug drawing tests.
#define glBegin ProbeBegin
#define glEnd ProbeEnd
#define qglColor ProbeColor
#define glVertex3f ProbeVertex
#include "../render_batch.cpp"
#undef glBegin
#undef glEnd
#undef qglColor
#undef glVertex3f

void glBegin( int primitive, int count );
void glEnd();
void qglColor( const QColor & );
void glVertex3f( float, float, float );

namespace
{
	int captureIndex = -1;
	unsigned boxes, vertices, hash, tint;

	void Mix( unsigned value ) { hash = ( hash ^ value ) * 16777619u; }
	void Point( float x, float y, float z )
	{
		const float coords[] = { x,y,z };
		for ( float f : coords ) Mix( int( f*100000 + ( f < 0 ? -.5f : .5f ) ) );
	}
}

void BeginDebugCapture( int i )
{
	captureIndex = i;
	boxes = vertices = tint = 0;
	hash = 2166136261u;
}

void EndDebugCapture()
{
	Msg( "LINKED_DEBUG i=%d boxes=%u vertices=%u hash=%08x\n", captureIndex, boxes, vertices, hash );
	captureIndex = -1;
}

bool CaptureDebugBox( const QVector3D &lo, const QVector3D &hi, const QColor &color, int mask )
{
	if ( captureIndex < 0 ) return false;
	++boxes;
	Mix( color.rgba );
	Mix( mask );
	Point( lo.v[0],lo.v[1],lo.v[2] );
	Point( hi.v[0],hi.v[1],hi.v[2] );
	Msg( "LINKED_BOX i=%d mask=%02x color=%08x min=%.3f,%.3f,%.3f max=%.3f,%.3f,%.3f\n",
		captureIndex, mask, color.rgba, lo.v[0],lo.v[1],lo.v[2],hi.v[0],hi.v[1],hi.v[2] );
	return true;
}

void ProbeBegin( int primitive, int count )
{
	if ( captureIndex < 0 ) return glBegin( primitive,count );
	Mix( primitive );
	Mix( count );
}

void ProbeColor( const QColor &color )
{
	if ( captureIndex < 0 ) return qglColor( color );
	tint = color.rgba;
}

void ProbeVertex( float x, float y, float z )
{
	if ( captureIndex < 0 ) return glVertex3f( x,y,z );
	++vertices;
	Mix( tint );
	Point( x,y,z );
	if ( captureIndex == 2 || captureIndex == 4 )
		Msg( "LINKED_VERTEX i=%d n=%u c=%08x pos=%.6f,%.6f,%.6f\n", captureIndex, vertices,tint,x,y,z );
}

void ProbeEnd()
{
	if ( captureIndex < 0 ) glEnd();
}

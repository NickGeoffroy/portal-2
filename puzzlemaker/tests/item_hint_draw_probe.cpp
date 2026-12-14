// Link this object before the editor library in both isolated clients.
// Keep the usual drawing path except during the hint comparison.
#define DrawAABB DrawUntrackedAABB
#define DrawLineLoop DrawUntrackedLoop
#define DrawQuad DrawUntrackedQuad
// Two reference item objects already emit the single-color inline overload.
#define DrawDottedLine DrawUntrackedDottedLine
#include "../render_utils.cpp"
#undef DrawDottedLine
#undef DrawLineLoop
#undef DrawAABB

bool CaptureDebugBox( const QVector3D &, const QVector3D &, const QColor &, int );
void DrawAABB( const QVector3D &lo, const QVector3D &hi, const QColor &color, int mask )
{
	if ( !CaptureDebugBox( lo,hi,color,mask ) ) DrawUntrackedAABB( lo,hi,color,mask );
}
#undef DrawQuad

void DrawDottedLine( const QVector3D &a, const QVector3D &b, const QColor &first, const QColor &last, int width, int pixels )
{
	DrawUntrackedDottedLine( a,b,first,last,width,pixels );
}

inline void DrawDottedLine( const QVector3D &a, const QVector3D &b, const QColor &color, int width, int pixels )
{
	DrawDottedLine( a,b,color,color,width,pixels );
}

namespace
{
	bool capturing;
	unsigned lines, fills, hash;

	void MixHint( unsigned value ) { hash = ( hash ^ value ) * 16777619u; }
	void MixCorner( const QVector3D &v )
	{
		for ( float f : v.v ) MixHint( int( f * 2 ) );
	}
}

void BeginHintCapture()
{
	capturing = true;
	lines = fills = 0;
	hash = 2166136261u;
}

void EndHintCapture( int index )
{
	capturing = false;
	Msg( "LINKED_HINT i=%d outlines=%u fills=%u hash=%08x\n", index, lines, fills, hash );
}

void DrawLineLoop( const QVector3D &a, const QVector3D &b, const QVector3D &c, const QVector3D &d,
	const QColor &color, int width, int pixels )
{
	if ( !capturing ) return DrawUntrackedLoop( a,b,c,d,color,width,pixels );
	++lines;
	MixHint( color.rgba );
	MixHint( width );
	MixHint( pixels );
	MixCorner( a );
	MixCorner( b );
	MixCorner( c );
	MixCorner( d );
}

void DrawQuad( QVector3D *points, const QColor &color )
{
	if ( !capturing ) return DrawUntrackedQuad( points,color );
	++fills;
	MixHint( color.rgba );
	for ( int i = 0; i < 4; ++i ) MixCorner( points[i] );
}

void DrawQuad( float left, float bottom, float right, float top, float depth, Orientation_t side, const QColor &color )
{
	DrawUntrackedQuad( left,bottom,right,top,depth,side,color );
}

#include "render_utils.h"
#include "utils.h"
#include "materialsystem/imaterialsystem.h"
#include <stdlib.h>
#include <math.h>

// Use the trigonometry entry points provided by the VC10 client runtime.
#pragma function( sin, cos )

void qglColor( const QColor & );
void glVertex3f( float, float, float );
void glTexCoord2f( float, float );
void glEnd();
void glEnable( int );
void glDisable( int );
void glBindTexture( int, int );

namespace
{
	// Packed command IDs used by the editor renderer.
	const int quads = 0x44415551, triangles = 0x5f495254, texture2D = 0x44325854;

	// UI coordinates start at the top left. Emit vertices from the lower left.
	void DrawRectangle( int x, int top, int width, int height, const QColor &color, bool textured )
	{
		const float left = float( x ), right = float( x + width ), bottom = float( top - height );
		qglColor( color );
		glBegin( quads, 1 );
		if ( textured ) glTexCoord2f( 0, 0 );
		glVertex3f( left, bottom, 0 );
		if ( textured ) glTexCoord2f( 1, 0 );
		glVertex3f( right, bottom, 0 );
		if ( textured ) glTexCoord2f( 1, 1 );
		glVertex3f( right, float( top ), 0 );
		if ( textured ) glTexCoord2f( 0, 1 );
		glVertex3f( left, float( top ), 0 );
		glEnd();
	}
}

void CQP2EditorViewport::Draw2DQuadFilled( int x, int y, int width, int height, QColor color )
{
	DrawRectangle( x, m_nCurHeight - y, width, height, color, false );
}

void CQP2EditorViewport::Draw2DTexturedQuad( int x, int y, int width, int height, unsigned texture, QColor color )
{
	glEnable( texture2D );
	glBindTexture( texture2D, texture );
	DrawRectangle( x, m_nCurHeight - y, width, height, color, true );
	glDisable( texture2D );
}

void CQP2EditorViewport::Draw2DTriangleFilled( int x1, int y1, int x2, int y2, int x3, int y3, const QColor &color )
{
	qglColor( color );
	glBegin( triangles, 1 );
	glVertex3f( float( x1 ), float( m_nCurHeight - y1 ), 0 );
	glVertex3f( float( x2 ), float( m_nCurHeight - y2 ), 0 );
	glVertex3f( float( x3 ), float( m_nCurHeight - y3 ), 0 );
	glEnd();
}

void glPushMatrix();
void glPopMatrix();
void glTranslatef( float, float, float );

static void BeginPixelLines( int count )
{
	glPushMatrix();
	glTranslatef( 0.5f, 0.5f, 0 );
	glBeginLines( count, 1 );
}

void CQP2EditorViewport::Draw2DLine( int x1, int y1, int x2, int y2, const QColor &color )
{
	BeginPixelLines( 1 );
	DrawLine( QVector3D( float( x1 ), float( m_nCurHeight - y1 ), 0 ),
		QVector3D( float( x2 ), float( m_nCurHeight - y2 ), 0 ), color );
	glEnd();
	glPopMatrix();
}

void CQP2EditorViewport::Draw2DBoxOutline( int x, int y, int width, int height, const QColor &color )
{
	const float left = float( x ), right = float( x + width );
	const float top = float( m_nCurHeight - y ), bottom = float( m_nCurHeight - y - height );
	const QVector3D corners[] = { { left, bottom, 0 }, { right, bottom, 0 }, { right, top, 0 }, { left, top, 0 } };
	BeginPixelLines( 4 );
	for ( int i = 0; i < 4; ++i ) DrawLine( corners[i], corners[( i + 1 ) % 4], color );
	glEnd();
	glPopMatrix();
}

void CQP2EditorViewport::Draw2DLineThickAxisAligned( int x1, int y1, int x2, int y2, int thickness, const QColor &color )
{
	const int x = ( x1 < x2 ? x1 : x2 ) - thickness / 2;
	const int y = ( y1 < y2 ? y1 : y2 ) - thickness / 2;
	int width = abs( x2 - x1 ), height = abs( y2 - y1 );
	if ( !width ) width = thickness;
	else if ( !height ) height = thickness;
	Draw2DQuadFilled( x, y, width, height, color );
}

void glMatrixMode( MaterialMatrixMode_t );
void glLoadIdentity();
void glDepthMask( bool );

void CQP2EditorViewport::Draw2DBackdropRadial()
{
	glMatrixMode( MATERIAL_VIEW );
	glPushMatrix();
	glLoadIdentity();
	glTranslatef( 0, 0, -25 );
	const float aspect = float( m_widgetWidth ) / m_widgetHeight;
	const float radius = 3.7505f * ( aspect > 1 ? aspect : 1 );
	const QColor center( 0xffe6e9e5 ), edge( 0xffced0cd );
	glDepthMask( false );
	glBegin( triangles, 36 );
	float x = radius, y = 0;
	for ( int degrees = 10; degrees <= 360; degrees += 10 )
	{
		qglColor( center );
		glVertex3f( 0, 0, 0 );
		qglColor( edge );
		glVertex3f( x, y, 0 );
		const float angle = degrees * 0.0174532925f;
		x = float( cos( double( angle ) ) ) * radius;
		y = float( sin( double( angle ) ) ) * radius;
		glVertex3f( x, y, 0 );
	}
	glEnd();
	glDepthMask( true );
	glPopMatrix();
}

void glLoadName( unsigned );
void glPushName( unsigned );
void glPopName();

static void BeginHandleSelection( const QVector3D &origin, const IntVector3D &angles )
{
	glPushMatrix();
	glTranslatef( origin.x(), origin.y(), origin.z() );
	glRotateEulerAngles( angles );
	glLoadName( RENDER_NAME_ITEM_HANDLE );
}

static void HandleVertex( float radians, float radius, float height )
{
	glVertex3f( float( sin( double( radians ) ) ) * radius, float( cos( double( radians ) ) ) * radius, height );
}

void CQP2EditorViewport::DrawHandleSelectionQuad( float inner, float outer, float innerGap,
	float outerGap, float height, bool deadZone, float offset )
{
	// Four wedges. Each quarter turn spans nine slots of the 36-position handle.
	auto vertex = [height]( float degrees, float radius ) {
		HandleVertex( float( degrees * 0.0174532925 ), radius, height );
	};
	for ( int i = 0; i < 4; ++i )
	{
		const int shade = i * 60;
		qglColor( deadZone ? QColor( 0xff000080 ) : QColor( shade, shade, 255 - shade, 255 ) );
		if ( !deadZone ) glPushName( int( i * 9 + offset ) );
		const float start = float( i * 90 - 135 ), end = start + 90;
		glBegin( quads, 1 );
		vertex( start + outerGap, outer );
		vertex( start + innerGap, inner );
		vertex( end - innerGap, inner );
		vertex( end - outerGap, outer );
		glEnd();
		if ( !deadZone ) glPopName();
	}
}

void CQP2EditorViewport::DrawHandleSelection4Way( const QVector3D &origin, const IntVector3D &angles )
{
	BeginHandleSelection( origin, angles );
	DrawHandleSelectionQuad( 0.1f, 20, 15, 0.25f, -0.4f, false, 0 );
	glPopMatrix();
}

void CQP2EditorViewport::DrawHandleSelection5Way( const QVector3D &origin, const IntVector3D &angles )
{
	BeginHandleSelection( origin, angles );
	DrawHandleSelectionQuad( 0.29f, 20, 15, 0.25f, -0.25f, false, 0 );
	glLoadName( RENDER_NAME_DEADZONE );
	DrawHandleSelectionQuad( 0.25f, 0.313f, 0, 0, -0.25f, true, 0 );
	glLoadName( RENDER_NAME_CENTER );
	DrawHandleSelectionQuad( 0, 0.25f, 0, 0, -0.25f, false, 0 );
	glPopMatrix();
}

void CQP2EditorViewport::DrawHandleSelection6Way( const QVector3D &origin, const IntVector3D &angles )
{
	BeginHandleSelection( origin, angles );
	DrawHandleSelectionQuad( 0.49f, 20, 5, 0.25f, -0.25f, false, 0 );
	DrawHandleSelectionQuad( 0.1f, 0.5f, 5, 1, -0.25f, false, 4 );
	glPopMatrix();
}

void CQP2EditorViewport::DrawHandleSelection36Way( const QVector3D &origin, const IntVector3D &angles )
{
	BeginHandleSelection( origin, angles );
	// The pick IDs use five-degree steps. Shift snaps to 45 degrees.
	const int step = m_shiftHeld ? 9 : 1;
	auto edge = []( float slot ) { HandleVertex( ( slot * 5 - 90 ) * 0.0174532925f, 20, -0.25f ); };
	for ( int slot = 0; slot < 72; slot += step )
	{
		glPushName( slot );
		glBegin( triangles, 1 );
		edge( slot - step * 0.5f );
		glVertex3f( 0, 0, -0.25f );
		edge( slot + step * 0.5f );
		glEnd();
		glPopName();
	}
	glPopMatrix();
}

static_assert( offsetof( CQP2EditorViewport, m_fullOutline ) == 0x3b4 &&
	offsetof( CQP2EditorViewport, m_camera ) + offsetof( Camera_t, position ) == 0x94, "Win32 outline state" );

void CQP2EditorViewport::DrawBackfaceOutline( const IntVector3D &cell, Orientation_t side,
	const CEditorItemBase *item, QColor color )
{
	if ( !item && ( !m_fullOutline || g_TestChamber.IsSolid( cell ) || !ShouldDrawObscured() ) ) return;

	const auto center = GetVoxelCenter( cell );
	const auto normal = FaceNormal( side ).ToQVector3D();
	IntVector3D x, y;
	GetXYonPlane( side, x, y );
	const IntVector3D edges[] = { -x, -y, x, y };
	auto facing = [&]( const IntVector3D &axis ) {
		const auto direction = axis.ToQVector3D();
		const auto midpoint = center + direction * 0.5f;
		return QVector3D::dotProduct( m_camera.position - midpoint, direction ) > 0;
	};
	for ( int i = 0; i < 4; ++i )
	{
		const auto &a = edges[i], &b = edges[( i + 1 ) % 4];
		const auto corner = a + b;
		// Adjacent cells must agree. An embedded item hides its own internal edges.
		if ( item )
		{
			if ( g_TestChamber.ItemEmbedsAtVoxel( cell + corner, item ) ||
				g_TestChamber.ItemEmbedsAtVoxel( cell + a, item ) != g_TestChamber.ItemEmbedsAtVoxel( cell + b, item ) )
				continue;
		}
		else if ( !g_TestChamber.IsSolid( cell + corner ) ||
			g_TestChamber.IsSolid( cell + a ) != g_TestChamber.IsSolid( cell + b ) || !facing( a ) || !facing( b ) )
			continue;
		const auto delta = corner.ToQVector3D();
		DrawDottedLine_NumSegments( center + ( delta + normal ) * 0.5f,
			center + ( delta - normal ) * 0.5f, color, 2, 16 );
	}
}

void CQP2EditorViewport::DrawBackfaceSelection( const IntVector3D &cell, Orientation_t side )
{
	if ( !IsGeometryEnabled( GeometryTypeFlag_t( 0x20 ) ) || !g_TestChamber.HasSurface( cell, side ) ) return;
	const bool placing = g_nOpState == VWPT_PRESS_PIECE || g_nOpState == VWPT_PRESS_PIECE_LOCK;
	if ( !( m_bShowBackfaces && placing ) && !( m_nForceBackfaceSurfaceRendering & ( 1u << side ) ) ) return;

	// Pick the original face using a quad wound for the opposite side.
	glPushName( side );
	glPushName( cell.x() );
	glPushName( cell.y() );
	glPushName( cell.z() );
	const auto opposite = GetOppositeSide( side );
	IntVector3D x, y;
	GetXYonPlane( opposite, x, y );
	const auto start = GetQuadStartPosition( x, y, cell, opposite ).ToQVector3D();
	QVector3D points[4];
	InitQuad( x, y, start.x(), start.y() + 1, start.x() + 1, start.y(), start.z(), points );
	const auto normal = FaceNormal( opposite ).ToQVector3D();
	for ( auto &point : points ) point = point + normal;
	DrawQuad( points, QColor( 0xffe6d2be ) );
	for ( int i = 0; i < 4; ++i ) glPopName();
}

void CQP2EditorViewport::DrawSelectionResizeHandles( bool translucent )
{
	auto &carat = g_TestChamber.m_carat;
	if ( !ShouldDrawCarat() || carat.IsSurfaceSelection() ||
		g_nOpState == VWPT_DRAG_ITEM_HANDLE || g_nOpState == VWPT_DRAG_EXTRUDE ) return;

	const int alpha = translucent ? 128 : 255;
	const QColor idle( 240, 210, 0, alpha ), hover( 255, 255, 0, alpha );
	const QVector3D half( 0.5f, 0.5f, 0.5f ), margin( 0.05f, 0.05f, 0.05f );
	const auto low = carat.GetMins().ToQVector3D() - half - margin;
	DrawDisplayListModel( gripResize, m_nHoverState == RENDER_NAME_HANDLE_CARAT_MINS ? hover : idle,
		low, IntVector3D(), RENDER_NAME_HANDLE_CARAT_MINS, 0, 0, 0 );
	const auto high = carat.GetMaxs().ToQVector3D() + half + margin;
	DrawDisplayListModel( gripResize, m_nHoverState == RENDER_NAME_HANDLE_CARAT_MAXS ? hover : idle,
		high, IntVector3D(), RENDER_NAME_HANDLE_CARAT_MAXS, 0, 0, 0 );
}

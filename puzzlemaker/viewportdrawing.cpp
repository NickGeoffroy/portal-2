#include "render_utils.h"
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

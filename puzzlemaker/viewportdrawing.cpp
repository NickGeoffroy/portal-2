#include "render_utils.h"
#include "materialsystem/imaterialsystem.h"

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

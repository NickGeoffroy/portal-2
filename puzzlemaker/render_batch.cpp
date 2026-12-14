#include "batchgeometry.h"

void glBegin( int primitive, int count );
void glEnd();
void glVertex3f( float x, float y, float z );
void glTexCoord2f( float u, float v );
void glEnable( int mode );
void glDisable( int mode );
void glBindTexture( int mode, int texture );
void qglColor( const QColor &color );

// The editor's drawing wrappers use four-character primitive identifiers.
static const int Quads = 0x44415551, Triangles = 0x5F495254, Texture2D = 0x44325854;

int CQP2EditorViewport::GetTextureCount() const
{
	return reinterpret_cast<const ResourceMap *>( textureStorage )->Count();
}

CBatchGeometry::CBatchGeometry() : vertsPerItem( 0 ) { SetTextureCount( 1 ); }

void CBatchGeometry::SetTextureCount( int count )
{
	if ( count > lists.Count() ) lists.AddMultipleToTail( count - lists.Count() );
	else if ( count >= 0 && count < lists.Count() ) lists.RemoveMultipleFromTail( lists.Count() - count );
}

CBatchGeometryQuadPrivate::CBatchGeometryQuadPrivate() { vertsPerItem = 6; }
CBatchGeometryTrianglePrivate::CBatchGeometryTrianglePrivate() { vertsPerItem = 3; }
CBatchGeometrySurfaceTexturePrivate::CBatchGeometrySurfaceTexturePrivate()
{
	vertsPerItem = 12;
	SetTextureCount( GetViewport()->GetTextureCount() );
}

void CBatchGeometry::SubmitPlain( int texture, int primitive, int corners )
{
	auto &list = lists[texture];
	GetViewport();
	glBegin( primitive, list.Count() );
	for ( int i = 0; i < list.Count(); ++i )
	{
		const auto &item = list[i];
		for ( int j = 0; j < corners; ++j )
		{
			qglColor( item.colors[j] );
			const auto &p = item.positions[j];
			glVertex3f( p.v[0], p.v[1], p.v[2] );
		}
	}
	glEnd();
	list.Purge();
}

void CBatchGeometryQuadPrivate::Submit( int texture ) { SubmitPlain( texture, Quads, 4 ); }
void CBatchGeometryTrianglePrivate::Submit( int texture ) { SubmitPlain( texture, Triangles, 3 ); }

void CBatchGeometrySurfaceTexturePrivate::Submit( int texture )
{
	auto &list = lists[texture];
	GetViewport();
	glEnable( Texture2D );
	glBindTexture( Texture2D, texture );
	glBegin( Triangles, 4 * list.Count() );
	for ( int i = 0; i < list.Count(); ++i )
	{
		const auto &item = list[i];
		QVector3D center;
		for ( int j = 0; j < 3; ++j )
			center.v[j] = ( item.positions[0].v[j] + item.positions[2].v[j] ) * 0.5f;

		// Each edge forms a triangle with the independently shaded center.
		for ( int edge = 0; edge < 4; ++edge )
		{
			for ( int k = 0; k < 2; ++k )
			{
				int corner = ( edge + k ) % 4;
				qglColor( item.colors[corner] );
				glTexCoord2f( item.uv[corner][0], item.uv[corner][1] );
				const auto &p = item.positions[corner];
				glVertex3f( p.v[0], p.v[1], p.v[2] );
			}
			qglColor( item.colors[4] );
			glTexCoord2f( 0.5f, 0.5f );
			glVertex3f( center.v[0], center.v[1], center.v[2] );
		}
	}
	glEnd();
	glDisable( Texture2D );
	list.Purge();
}

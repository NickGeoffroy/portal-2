#include "editorgraphics.h"
#include "render_utils.h"
#include "materialsystem/imesh.h"

void glBegin_RenderState();
void glEnd_RenderState();

namespace
{
	constexpr int Lines = 0x454e494c, Triangles = 0x5f495254, Quads = 0x44415551;
}

void glBegin( int mode, int count )
{
	static_assert( sizeof( CMeshBuilder ) == 0x1e8, "Win32 dynamic mesh builder" );
	auto &state = g_PuzzleMaker.GLState();
	if ( state.mesh ) return;

	int vertices;
	switch ( mode )
	{
	case Lines:     state.primitive = MATERIAL_LINES;     vertices = 2; break;
	case Triangles: state.primitive = MATERIAL_TRIANGLES; vertices = 3; break;
	case Quads:     state.primitive = MATERIAL_QUADS;     vertices = 4; break;
	default: return;
	}
	state.remaining = count * vertices;
	++state.batchCount;

	// Build against texture zero (white) before selecting the draw material.
	state.context->Bind( g_PuzzleMaker.GetOpenGLTexture( 0 ) );
	state.mesh = state.context->GetDynamicMesh();
	state.builder = new CMeshBuilder;
	state.builder->Begin( state.mesh, state.primitive, count );
}

void glVertex3f( float x, float y, float z )
{
	auto &state = g_PuzzleMaker.GLState();
	if ( !state.mesh || --state.remaining < 0 ) return;

	auto &builder = *state.builder;
	builder.TexCoord2f( 0, state.u, state.v );
	builder.Color4ub( state.color.red(), state.color.green(), state.color.blue(), state.color.alpha() );
	builder.Position3f( x, y, z );
	builder.AdvanceVertex();
}

void qglVertex( const QVector3D &v )
{
	glVertex3f( v.v[0], v.v[1], v.v[2] );
}

void glEnd()
{
	auto &state = g_PuzzleMaker.GLState();
	if ( !state.mesh ) return;

	state.builder->End();
	// The Win32 editor compares the stored material primitive to the
	// four-character line command. Texturing also applies to MATERIAL_LINES.
	if ( state.textured )
		state.context->Bind( g_PuzzleMaker.GetOpenGLTexture( state.texture ) );
	glBegin_RenderState();
	state.mesh->Draw();
	state.context->MatrixMode( state.matrixMode );
	glEnd_RenderState();

	delete state.builder;
	state.builder = nullptr;
	state.mesh = nullptr;
}

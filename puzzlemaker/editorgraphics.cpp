#include "editorgraphics.h"

extern IMaterialSystem *materials;
float CalcFovXFromFovY( float, float );

GLGlobalState::GLGlobalState() = default;
GLGlobalState::~GLGlobalState() = default;

void glMatrixMode( MaterialMatrixMode_t mode )
{
	auto &state = g_PuzzleMaker.GLState();
	state.matrixMode = mode;
	state.context->MatrixMode( mode );
}

void glPushMatrix()
{
	auto &state = g_PuzzleMaker.GLState();
	state.context->PushMatrix();
	++state.matrixDepth;
}

void glPopMatrix()
{
	auto &state = g_PuzzleMaker.GLState();
	if ( state.matrixDepth > 0 )
	{
		state.context->PopMatrix();
		--state.matrixDepth;
	}
}

void glLoadIdentity() { g_PuzzleMaker.GLState().context->LoadIdentity(); }

void glLoadMatrixd( const float *values )
{
	VMatrix matrix;
	memcpy( matrix.Base(), values, sizeof( matrix ) );
	g_PuzzleMaker.GLState().context->LoadMatrix( matrix );
}

void glTranslatef( float x, float y, float z )
{
	g_PuzzleMaker.GLState().context->Translate( x, y, z );
}

void glRotatef( float angle, float x, float y, float z )
{
	g_PuzzleMaker.GLState().context->Rotate( angle, x, y, z );
}

void gluPerspective( double fovY, double aspect, double nearClip, double farClip )
{
	const float fovX = CalcFovXFromFovY( float( fovY ), float( aspect ) );
	g_PuzzleMaker.GLState().context->PerspectiveX( fovX, aspect, nearClip, farClip );
}

void glOrtho( double left, double right, double bottom, double top, double nearClip, double farClip )
{
	g_PuzzleMaker.GLState().context->Ortho( left, bottom, right, top, 0, farClip - nearClip );
	glTranslatef( 0.5f, 0.5f, 0 );
}

void gluPickMatrix( double x, double y, double width, double height, int *const )
{
	g_PuzzleMaker.GLState().context->PickMatrix( int( x ), int( y ), int( width ), int( height ) );
}

void CGLStateScope::ValidateMatrixStack()
{
	while ( g_PuzzleMaker.GLState().matrixDepth > 0 )
		glPopMatrix();
}

// The original renderer tracks one push count across all three stacks.
static const MaterialMatrixMode_t modes[] = { MATERIAL_PROJECTION, MATERIAL_MODEL, MATERIAL_VIEW };

CGLStateScope::CGLStateScope()
{
	auto &state = g_PuzzleMaker.GLState();
	state.context.GetFrom( materials );
	int x, y;
	state.context->GetViewport( x, y, state.width, state.height );

	QMatrix4x4 matrix;
	QVector3D position, right, up, forward;
	float fov, nearClip, farClip;
	QColor color;
	g_PuzzleMaker.GetMainWindow()->m_pViewport->GetShadowMapParams(
		matrix, position, right, up, forward, fov, nearClip, farClip, color );
	state.shadowForward = forward;

	state.context->FlipCullMode();
	ValidateMatrixStack();
	for ( auto mode : modes )
	{
		glMatrixMode( mode );
		glPushMatrix();
		glLoadIdentity();
	}
}

CGLStateScope::~CGLStateScope()
{
	for ( auto mode : modes )
	{
		glMatrixMode( mode );
		glPopMatrix();
	}
	ValidateMatrixStack();
	auto &context = g_PuzzleMaker.GLState().context;
	context->FlipCullMode();
	context.SafeRelease();
}

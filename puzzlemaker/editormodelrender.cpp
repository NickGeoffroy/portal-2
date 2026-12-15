#include "editorgraphics.h"
#include "editorresources.h"
#include "render_utils.h"
#include "mathlib/lightdesc.h"

extern IStudioRender *g_pStudioRender;
extern IVModelRender *modelrender;
extern IMDLCache *g_pMDLCache;
namespace ShadowTweaks { extern float flDirectional, flAmbient; }

void glBegin_RenderState();
void glEnd_RenderState();
void glEnd();
void qglVertex( const QVector3D & );
void glMatrixMode( MaterialMatrixMode_t );
void glPushMatrix();
void glPopMatrix();
void glLoadIdentity();

static void DrawSelectionMesh( Reader3DS &mesh, bool wireframe )
{
	const int count = mesh.TriArraySize();
	if ( wireframe )
		glBeginLines( count * 3, 1 );
	else
		glBegin( 0x5f495254, count ); // triangles

	const QColor red( 0xff0000ffu );
	for ( int i = 0; i < count; ++i )
	{
		const auto face = mesh.FaceAt( i );
		const auto a = mesh.VertexPosAt( face.a );
		const auto b = mesh.VertexPosAt( face.b );
		const auto c = mesh.VertexPosAt( face.c );
		if ( wireframe )
		{
			DrawLine( a, b, red );
			DrawLine( b, c, red );
			DrawLine( c, a, red );
		}
		else
		{
			qglVertex( a );
			qglVertex( b );
			qglVertex( c );
		}
	}
	glEnd();
}

static void SetModelLighting( const GLGlobalState &state, bool handle )
{
	float ambient = 1.0f;
	if ( handle )
		g_pStudioRender->SetLocalLights( 0, nullptr );
	else
	{
		const float intensity = state.shadows ? ShadowTweaks::flDirectional : 0.75f;
		ambient = state.shadows ? ShadowTweaks::flAmbient : 0.35f;
		const float *forward = state.shadowForward.v;
		LightDesc_t light;
		light.InitDirectional( Vector( forward[0], forward[1], forward[2] ),
			Vector( intensity, intensity, intensity * 0.9f ) );
		g_pStudioRender->SetLocalLights( 1, &light );
	}

	Vector cube[6];
	for ( auto &side : cube ) side.Init( ambient, ambient, ambient );
	g_pStudioRender->SetAmbientLightColors( cube );
}

void CPuzzleModel::Render( bool wireframe, int sequence, float cycle )
{
	if ( !m_loaded ) return;
	if ( m_selection )
	{
		DrawSelectionMesh( m_mesh, wireframe );
		return;
	}

	auto &state = g_PuzzleMaker.GLState();
	const auto previous = state.matrixMode;
	glMatrixMode( MATERIAL_MODEL );
	glPushMatrix();
	glMatrixMode( MATERIAL_VIEW );
	glPushMatrix();
	state.context->FlipCullMode();
	{
		CMDLCacheCriticalSection lock( g_pMDLCache );
		SetModelLighting( state, m_handle );
		glMatrixMode( MATERIAL_MODEL );
		VMatrix transform;
		state.context->GetMatrix( MATERIAL_MODEL, &transform );
		glLoadIdentity();
		m_origin = transform.GetTranslation();
		MatrixToAngles( transform, m_angles );
		m_sequence = sequence;
		m_cycle = cycle;

		static_assert( sizeof( DrawModelInfo_t ) == 0x1e0, "Win32 studio draw parameters" );
		DrawModelInfo_t info;
		memset( &info, 0, sizeof( info ) );
		if ( auto *bones = modelrender->DrawModelShadowSetup( this, 0, 0, &info ) )
		{
			const auto &tint = state.color;
			const float rgb[] = { tint.redF(), tint.greenF(), tint.blueF() };
			g_pStudioRender->SetColorModulation( rgb );
			g_pStudioRender->SetAlphaModulation( tint.alphaF() );
			g_pStudioRender->DrawModel( nullptr, info, bones, nullptr, nullptr, vec3_origin, 0 );
			state.context->SetFlashlightMode( state.flashlight );
		}
	}
	state.context->FlipCullMode();
	glMatrixMode( MATERIAL_VIEW );
	glPopMatrix();
	glMatrixMode( MATERIAL_MODEL );
	glPopMatrix();
	glMatrixMode( previous );
}

void glCallList( int index, int sequence, float cycle, bool wireframe )
{
	glBegin_RenderState();
	if ( auto *model = g_PuzzleMaker.GetOpenGLModel( index ) )
		model->Render( wireframe, sequence, cycle );
	glEnd_RenderState();
}

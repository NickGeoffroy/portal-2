#include "../editorgraphics.h"
#include "../editorresources.h"
#include "../render_utils.h"
#include "bone_setup.h"
#include "globalvars_base.h"
#include "filesystem_passthru.h"
#include "service_fixture.h"
#include <stdio.h>

static bool passed = true;
#define CHECK( value ) do { if ( !( value ) ) { printf( "Model mismatch at line %d\n", __LINE__ ); passed = false; } } while ( 0 )

// Supply one triangle and a two-sequence studio model. Only the engine,
// loader and draw sinks are simulated.
ICvar *g_pCVar;
IVModelInfoClient *modelinfo;
IVModelRender *modelrender;
IMDLCache *g_pMDLCache;
IStudioRender *g_pStudioRender;
namespace ShadowTweaks { float flDirectional, flAmbient; }
static CGlobalVarsBase globals( true );
CGlobalVarsBase *gpGlobals = &globals;
CPuzzleMaker g_PuzzleMaker;
int g_glLineWidth;
static CPuzzleModel *current;
static int scopes, vertices, lines, ends, builds, animations;
static int sequence, lod;
static bool prop;
static const char *expectedPath;

class ModelFiles : public CFileSystemPassThru
{
public:
	bool FileExists( const char *path, const char *id ) override
	{
		CHECK( !strcmp( path, "models/props_map_editor/test.mdl" ) && !id );
		return prop;
	}
};
static ModelFiles files;
IFileSystem *g_pFullFileSystem = &files;

Reader3DS::Reader3DS() = default;
int Reader3DS::TriArraySize() { return 1; }
Reader3DS::Face_t Reader3DS::FaceAt( int i ) { CHECK( !i ); return { 0, 1, 2 }; }
QVector3D Reader3DS::VertexPosAt( int i ) { return QVector3D( i, 1, 2 ); }

CStudioHdr::CStudioHdr() : m_pStudioHdr( nullptr ), m_pVModel( nullptr ) {}
void CStudioHdr::Term() {}
int CStudioHdr::GetNumSeq_Internal() const { UnexpectedServiceCall(); }
void CStudioHdr::Init( const studiohdr_t *header, IMDLCache * ) { m_pStudioHdr = header; }
void DefaultRenderBoundsWorldspace( IClientRenderable *, Vector &, Vector & ) { UnexpectedServiceCall(); }

bool CPuzzleModel::LoadModel()
{
	CHECK( m_path == expectedPath );
	CHECK( m_loaded == false && m_sequence == -1 && m_cycle == 0 );
	m_loaded = true;
	if ( !m_selection )
	{
		CHECK( m_handle == !prop );
		static studiohwdata_t hardware{};
		static studiohdr_t header;
		header.numlocalseq = 2;
		hardware.m_RootLOD = lod;
		m_studio.Init( &header, nullptr );
		m_hardware = &hardware;
		m_model = reinterpret_cast<const model_t *>( &header );
		m_origin.Init( 3, 5, 7 );
		m_angles.Init( 11, 13, 17 );
		m_sequence = sequence;
		m_cycle = 0.25f;
	}
	return true;
}

static int ExpectedMask() { return BONE_USED_BY_VERTEX_LOD0 << ( lod < 0 ? 0 : lod ); }
IBoneSetup::IBoneSetup( const CStudioHdr *studio, int mask, const float pose[], IPoseDebugger *debug )
{
	CHECK( studio->GetRenderHdr() && mask == ExpectedMask() && !pose && !debug );
}
IBoneSetup::~IBoneSetup() = default;
void IBoneSetup::InitPose( Vector pos[], QuaternionAligned q[] )
{
	pos[0].Init( 1, 2, 3 );
	q[0].w = 1;
}
void IBoneSetup::AccumulatePose( Vector pos[], Quaternion q[], int index, float cycle, float weight, float time, CIKContext *ik )
{
	CHECK( pos[0].z == 3 && q[0].w == 1 && !ik );
	CHECK( index == ( sequence >= 2 ? 0 : sequence ) && cycle == .25f && weight == 1 && time == 42 );
	++animations;
}
void Studio_BuildMatrices( const CStudioHdr *studio, const QAngle &angles, const Vector &origin,
	const Vector pos[], const Quaternion q[], int bone, float scale, matrix3x4a_t out[], int mask )
{
	CHECK( studio->GetRenderHdr() && angles == QAngle( 11, 13, 17 ) && origin == Vector( 3, 5, 7 ) );
	CHECK( pos[0].z == 3 && q[0].w == 1 && bone == -1 && scale == .0078125f && mask == ExpectedMask() );
	out[0][0][0] = 123;
	++builds;
}

CPuzzleModel *CPuzzleMaker::GetOpenGLModel( unsigned index ) { return index == 0 ? current : nullptr; }
GLGlobalState &CPuzzleMaker::GLState() { UnexpectedServiceCall(); }
void glBegin_RenderState() { ++scopes; }
void glEnd_RenderState() { --scopes; }
void glBegin( int mode, int count )
{
	CHECK( scopes == 1 && ( ( mode == 0x5f495254 && count == 1 ) || ( mode == 0x454e494c && count == 3 ) ) );
}
void glEnd() { ++ends; }
void qglVertex( const QVector3D &v ) { CHECK( v.v[0] == vertices && v.v[1] == 1 && v.v[2] == 2 ); ++vertices; }
void DrawLine( const QVector3D &a, const QVector3D &b, const QColor &c, const QColor &d, bool solid )
{
	CHECK( a.v[0] == lines && b.v[0] == ( lines + 1 ) % 3 );
	CHECK( solid && c.rgba == 0xff0000ffu && c.rgba == d.rgba && g_glLineWidth == 1 );
	++lines;
}
void glMatrixMode( MaterialMatrixMode_t ) { UnexpectedServiceCall(); }
void glPushMatrix() { UnexpectedServiceCall(); }
void glPopMatrix() { UnexpectedServiceCall(); }
void glLoadIdentity() { UnexpectedServiceCall(); }
float QColor::redF() const { UnexpectedServiceCall(); }
float QColor::greenF() const { UnexpectedServiceCall(); }
float QColor::blueF() const { UnexpectedServiceCall(); }
float QColor::alphaF() const { UnexpectedServiceCall(); }
void glCallList( int, int, float, bool );

int main()
{
	globals.realtime = 42;
	CPuzzleModel selection( "Selection_Test.MDL", true );
	expectedPath = "models/puzzlemaker/Selection_Test.3ds";
	current = &selection;
	glCallList( 0, -1, 0, false );
	CHECK( !ends && !scopes );
	selection.LoadModel();
	glCallList( 0, -1, 0, false );
	glCallList( 0, -1, 0, true );
	glCallList( -1, -1, 0, false );
	CHECK( vertices == 3 && lines == 3 && ends == 2 && !scopes );

	for ( lod = -1; lod <= 2; ++lod )
	{
		for ( sequence = -1; sequence <= 2; ++sequence )
		{
			prop = sequence >= 0;
			expectedPath = prop ? "models/props_map_editor/test.mdl" : "models/handles_map_editor/test.mdl";
			CPuzzleModel model( "test.mdl", true );
			model.LoadModel();
			IClientRenderable *renderable = model.GetClientRenderable();
			CHECK( renderable->GetIClientUnknown() == &model && renderable->GetModel() && renderable->ShouldDraw() );
			Vector mins, maxs;
			renderable->GetRenderBounds( mins, maxs );
			CHECK( mins == -maxs && maxs == Vector( .0078125f, .0078125f, .0078125f ) );
			renderable->GetRenderBoundsWorldspace( mins, maxs );
			CHECK( mins == -maxs && maxs == Vector( 8000, 8000, 8000 ) );
			CHECK( renderable->GetRenderOrigin() == vec3_origin && renderable->GetRenderAngles() == vec3_angle );
			const auto &matrix = renderable->RenderableToWorldTransform();
			for ( int i = 0; i < 3; ++i )
				for ( int j = 0; j < 4; ++j ) CHECK( matrix[i][j] == ( i == j ? 1 : 0 ) );
			matrix3x4a_t out[1];
			CHECK( renderable->SetupBones( out, 1, 0, 0 ) && out[0][0][0] == 123 );
		}
	}
	CHECK( builds == 16 && animations == 12 );
	if ( !passed ) return 1;
	puts( "Matched model paths, renderable bounds, selection geometry, LOD masks and pose setup." );
	return 0;
}

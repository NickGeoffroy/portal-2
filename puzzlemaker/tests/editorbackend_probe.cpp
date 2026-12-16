#include "../editorgraphics.h"
#include "../editorresources.h"
#include "studio.h"
#define PUZZLEMAKER_TEST_MATERIAL_REFERENCES
#include "service_fixture.h"
#include "editormodel_fixture.h"
#include <stdio.h>

static bool passed = true;
#define CHECK( value ) do { if ( !( value ) ) { printf( "Backend mismatch at line %d\n", __LINE__ ); passed = false; } } while ( 0 )

// Record the data handed back to the reader when the service unloads a
// selection mesh. These three cases exercise both failure paths and success.
static int scenario, opens, reads, unloads;

CPuzzleModel::CPuzzleModel( const char *path, bool selection )
	: m_path( path ), m_selection( selection ), m_loaded( false ), m_model( nullptr ), m_studio{} {}

Reader3DS::Reader3DS() = default;
bool Reader3DS::SetFile( const QString &path )
{
	CHECK( !strcmp( path.Get(), "selection_test.3ds" ) );
	++opens;
	return scenario != 0;
}

bool Reader3DS::ReadFile()
{
	++reads;
	return scenario == 2;
}

void Reader3DS::UnloadFile()
{
	++unloads;
	if ( scenario == 2 )
	{
		CHECK( x.size() == 0 && a.size() == 0 );
		return;
	}
	CHECK( x.size() == 24 && y.size() == 24 && z.size() == 24 && u.size() == 24 && v.size() == 24 );
	CHECK( a.size() == 12 && b.size() == 12 && c.size() == 12 );
	if ( !passed ) return;
	const int corners[] = { 0,4,6,2, 1,3,7,5, 0,1,5,4, 2,6,7,3, 0,2,3,1, 4,5,7,6 };
	for ( int i = 0; i < 24; ++i )
	{
		CHECK( x[i] == ( corners[i] & 1 ? .2f : -.2f ) );
		CHECK( y[i] == ( corners[i] & 2 ? .2f : -.2f ) );
		CHECK( z[i] == ( corners[i] & 4 ? .2f : -.2f ) );
		CHECK( u[i] == 0 && v[i] == 0 );
	}
	for ( int i = 0; i < 12; ++i )
	{
		const int start = ( i / 2 ) * 4;
		CHECK( a[i] == start && b[i] == start + 1 + i % 2 && c[i] == b[i] + 1 );
	}
	x.Purge(); y.Purge(); z.Purge(); u.Purge(); v.Purge();
	a.Purge(); b.Purge(); c.Purge();
}

// No engine, filesystem or GPU is available to this probe.
ICvar *g_pCVar;
CQP2EditorMainWindow *CPuzzleMaker::GetMainWindow() { UnexpectedServiceCall(); }
bool CQP2EditorViewport::GetShadowMapParams( QMatrix4x4 &, QVector3D &, QVector3D &, QVector3D &,
	QVector3D &, float &, float &, float &, QColor & ) { UnexpectedServiceCall(); }
float CalcFovXFromFovY( float, float ) { UnexpectedServiceCall(); }
QColor::QColor( int, int, int, int ) { UnexpectedServiceCall(); }
int QColor::red() const { UnexpectedServiceCall(); }
int QColor::green() const { UnexpectedServiceCall(); }
int QColor::blue() const { UnexpectedServiceCall(); }
IVModelInfoClient *modelinfo;
IMDLCache *g_pMDLCache;
IMaterialSystem *materials;
IFileSystem *g_pFullFileSystem;
CPuzzleMaker g_PuzzleMaker;
static GLGlobalState state;
GLGlobalState &CPuzzleMaker::GLState() { return state; }
void CStudioHdr::Init( const studiohdr_t *, IMDLCache * ) { UnexpectedServiceCall(); }
mstudioseqdesc_t &CStudioHdr::pSeqdesc_Internal( int ) { UnexpectedServiceCall(); }
float Studio_CPS( const CStudioHdr *, mstudioseqdesc_t &, int, const float [] ) { UnexpectedServiceCall(); }

static IMaterial *unlit, *lit;
static int references, released;
CMaterialReference::CMaterialReference( const char *, const char *, bool ) : m_pMaterial( nullptr )
{
	if ( unlit ) m_pMaterial = references++ == 0 ? unlit : lit;
}
CMaterialReference::~CMaterialReference() = default;
void CMaterialReference::Init( IMaterial *material ) { m_pMaterial = material; }
void CMaterialReference::Shutdown( bool remove )
{
	CHECK( remove && m_pMaterial == ( released == 0 ? unlit : lit ) );
	++released;
	m_pMaterial = nullptr;
}

void glDepthFunc( int );
void glDepthMask( bool );
void glEnable( int );
void glDisable( int );
void glBindTexture( int, int );
void glTexCoord2f( float, float );
void glFogfv( unsigned, float * );
void glGetIntegerv( unsigned, int * );
void glSelectBuffer( int, unsigned * );
void glPopMatrix();

static void CheckGraphics()
{
	CHECK( state.depthWrite && state.depthTest && !state.fog && !state.textured );
	CHECK( state.color.rgba == ~0u && state.clearColor.rgba == ~0u && state.fogEnd == 10000 );
	glPopMatrix();
	CHECK( state.matrixDepth == 0 );
	glDepthMask( false );
	glDepthFunc( 0x59574c41 );
	glDepthFunc( 0 );
	CHECK( !state.depthWrite && !state.depthTest );
	glDepthFunc( 0x5353454c );
	const int texture = 0x44325854;
	glEnable( texture );
	glBindTexture( texture, 13 );
	glBindTexture( 0, 7 );
	glTexCoord2f( .5f, .75f );
	CHECK( state.depthTest && state.textured && state.texture == 13 && state.u == .5f && state.v == .25f );
	glDisable( texture );
	float fog[] = { .5f, .25f, 1 };
	glFogfv( 0, fog );
	CHECK( !state.textured && state.fogColor[0] == 127 && state.fogColor[1] == 63 &&
		state.fogColor[2] == 255 && state.fogColor[3] == 255 );
	int viewport[] = { 1, 1, 1, 1 };
	state.width = 800;
	state.height = 600;
	glGetIntegerv( 0x54505756, viewport );
	CHECK( !viewport[0] && !viewport[1] && viewport[2] == 800 && viewport[3] == 600 );
	unsigned hits[32];
	glSelectBuffer( 32, hits );
	CHECK( state.selectionBuffer == hits && state.selectionSize == 32 );
	glSelectBuffer( 0, nullptr );
}

int main()
{
	for ( scenario = 0; scenario < 3; ++scenario )
	{
		CPuzzleModel model( "selection_test.3ds", true );
		opens = reads = unloads = 0;
		for ( int pass = 1; pass <= 2; ++pass )
		{
			CHECK( model.LoadModel() && model.LoadModel() && model.IsValid() );
			CHECK( model.GetSequenceCycleRate( 0 ) == 1 && !model.IsSequenceLooping( 0 ) );
			model.UnloadModel();
			model.UnloadModel();
			CHECK( opens == pass && reads == ( scenario ? pass : 0 ) && unloads == pass );
		}
	}
	CheckGraphics();
	int tags[3];
	unlit = reinterpret_cast<IMaterial *>( &tags[0] );
	lit = reinterpret_cast<IMaterial *>( &tags[1] );
	auto *overrideMaterial = reinterpret_cast<IMaterial *>( &tags[2] );
	CPuzzleTexture texture( "vgui/white", false );
	CHECK( texture.LoadTexture() && texture.GetMaterial() == unlit );
	state.flashlight = true;
	CHECK( texture.GetMaterial() == lit );
	state.overrideMaterial.Init( overrideMaterial );
	CHECK( texture.GetMaterial() == overrideMaterial );
	state.overrideMaterial.Init( static_cast<IMaterial *>( nullptr ) );
	texture.UnloadTexture();
	CHECK( !texture.GetMaterial() && released == 2 );
	if ( !passed ) return 1;
	puts( "Matched selection mesh fallback, reloads, material overrides and graphics state." );
	return 0;
}

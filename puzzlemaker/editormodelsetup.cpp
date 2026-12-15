#include "editorresources.h"
#include "bone_setup.h"
#include "engine/ivmodelinfo.h"
#include "filesystem.h"
#include "globalvars_base.h"
#include "tier1/strtools.h"

extern IFileSystem *g_pFullFileSystem;
extern IVModelInfoClient *modelinfo;
extern IMDLCache *g_pMDLCache;
extern CGlobalVarsBase *gpGlobals;

static constexpr float modelScale = 1.0f / 128.0f;

CPuzzleModel::CPuzzleModel( const char *path, bool resolve )
	: m_path( path ), m_selection( V_stristr( path, "selection_" ) != nullptr ),
	  m_handle( false ), m_resolve( resolve ), m_loaded( false ),
	  m_origin( vec3_origin ), m_angles( vec3_angle ), m_sequence( -1 ), m_cycle( 0 ),
	  m_model( nullptr ), m_hardware( nullptr )
{
	static_assert( sizeof( CDefaultClientRenderable ) == 12 &&
		offsetof( CPuzzleModel, m_path ) == 0x0c && offsetof( CPuzzleModel, m_selection ) == 0x1c &&
		offsetof( CPuzzleModel, m_loaded ) == 0x1f && offsetof( CPuzzleModel, m_origin ) == 0x20 &&
		offsetof( CPuzzleModel, m_sequence ) == 0x38 && offsetof( CPuzzleModel, m_model ) == 0x40 &&
		offsetof( CPuzzleModel, m_studio ) == 0x48 && offsetof( CPuzzleModel, m_mesh ) == 0xac,
		"Win32 renderable model layout" );

	if ( m_selection )
	{
		char mesh[4096];
		V_StrSubst( path, ".mdl", ".3ds", mesh, sizeof( mesh ), false );
		m_path = QString( resolve ? "models/puzzlemaker/" : "" );
		m_path += mesh;
	}
	else if ( resolve )
	{
		QString candidate( "models/props_map_editor/" );
		candidate += path;
		m_handle = !g_pFullFileSystem->FileExists( candidate.Get() );
		if ( m_handle )
		{
			candidate = QString( "models/handles_map_editor/" );
			candidate += path;
		}
		m_path = candidate;
	}
}

CPuzzleModel::~CPuzzleModel() = default;

// Placement is already baked into the bone matrices. The engine-facing
// renderable therefore reports an identity transform.
const Vector &CPuzzleModel::GetRenderOrigin() { return vec3_origin; }
const QAngle &CPuzzleModel::GetRenderAngles() { return vec3_angle; }
const model_t *CPuzzleModel::GetModel() const { return m_model; }
bool CPuzzleModel::ShouldDraw() { return true; }
int CPuzzleModel::DrawModel( int, const RenderableInstance_t & ) { return 0; }

const matrix3x4_t &CPuzzleModel::RenderableToWorldTransform()
{
	static matrix3x4_t identity;
	SetIdentityMatrix( identity );
	return identity;
}

void CPuzzleModel::GetRenderBounds( Vector &mins, Vector &maxs )
{
	maxs.Init( modelScale, modelScale, modelScale );
	mins = -maxs;
}

void CPuzzleModel::GetRenderBoundsWorldspace( Vector &mins, Vector &maxs )
{
	maxs.Init( 8000, 8000, 8000 );
	mins = -maxs;
}

bool CPuzzleModel::SetupBones( matrix3x4a_t *out, int, int, float )
{
	if ( !out || !m_model || !m_studio.IsValid() )
		return false;
	if ( !m_hardware )
		m_hardware = g_pMDLCache->GetHardwareData( modelinfo->GetCacheHandle( m_model ) );
	if ( !m_hardware )
		return false;

	const int lod = MAX( 0, m_hardware->m_RootLOD );
	const int mask = BONE_USED_BY_VERTEX_AT_LOD( lod );
	IBoneSetup setup( &m_studio, mask, nullptr );
	Vector positions[MAXSTUDIOBONES];
	QuaternionAligned rotations[MAXSTUDIOBONES];
	setup.InitPose( positions, rotations );

	// Negative sequences keep the bind pose. High indices use sequence zero.
	if ( m_sequence >= m_studio.GetNumSeq() )
		m_sequence = 0;
	if ( m_sequence >= 0 )
		setup.AccumulatePose( positions, rotations, m_sequence, m_cycle, 1, gpGlobals->realtime, nullptr );
	Studio_BuildMatrices( &m_studio, m_angles, m_origin, positions, rotations, -1, modelScale, out, mask );
	return true;
}

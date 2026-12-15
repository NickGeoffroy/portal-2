#include "editorresources.h"
#include "studio.h"
#include "bone_setup.h"
#include "datacache/imdlcache.h"
#include "engine/ivmodelinfo.h"
#include "tier1/strtools.h"

extern IVModelInfoClient *modelinfo;
extern IMDLCache *g_pMDLCache;

// The Win32 model constructor and destructor own the embedded studio header.
CStudioHdr &CPuzzleModel::Studio() const
{
	static_assert( offsetof( CPuzzleModel, m_path ) == 0x0c &&
		offsetof( CPuzzleModel, m_selection ) == 0x1c &&
		offsetof( CPuzzleModel, m_loaded ) == 0x1f &&
		offsetof( CPuzzleModel, m_model ) == 0x40 &&
		offsetof( CPuzzleModel, m_studio ) == 0x48 &&
		sizeof( CStudioHdr ) == sizeof( m_studio ) &&
		offsetof( CPuzzleModel, m_mesh ) == 0xac, "Win32 model layout" );
	return *reinterpret_cast<CStudioHdr *>( m_studio );
}

bool CPuzzleModel::IsValid() const
{
	return m_selection || ( m_model && V_stricmp( Studio().pszName(), "error.mdl" ) != 0 );
}

float CPuzzleModel::GetSequenceCycleRate( int sequence )
{
	auto &studio = Studio();
	if ( !studio.IsValid() ) return 1.0f;
	return Studio_CPS( &studio, studio.pSeqdesc( sequence ), sequence, nullptr );
}

bool CPuzzleModel::IsSequenceLooping( int sequence )
{
	auto &studio = Studio();
	return studio.IsValid() && ( studio.pSeqdesc( sequence ).flags & STUDIO_LOOPING ) != 0;
}

void CPuzzleModel::AddQuad( const Vector &a, const Vector &b, const Vector &c, const Vector &d )
{
	const Vector vertices[] = { a, b, c, d };
	for ( const Vector &v : vertices )
	{
		m_mesh.u.append( 0 );
		m_mesh.v.append( 0 );
		m_mesh.x.append( v.x );
		m_mesh.y.append( v.y );
		m_mesh.z.append( v.z );
	}

	const int first = ( m_mesh.a.size() / 2 ) * 4;
	for ( int i = 1; i <= 2; ++i )
	{
		m_mesh.a.append( first );
		m_mesh.b.append( first + i );
		m_mesh.c.append( first + i + 1 );
	}
}

bool CPuzzleModel::LoadModel()
{
	if ( m_loaded ) return IsValid();

	if ( m_selection )
	{
		if ( !m_mesh.SetFile( m_path ) || !m_mesh.ReadFile() )
		{
			Msg( "[PORTAL2 PUZZLEMAKER]  Failed to load selection mesh: %s\n", m_path.Get() );
			// A missing selection mesh must still be pickable. Keep the
			// six faces in the same order and winding as the original.
			const float s = 0.2f;
			const Vector p[] = {
				{ -s, -s, -s }, { s, -s, -s }, { -s, s, -s }, { s, s, -s },
				{ -s, -s,  s }, { s, -s,  s }, { -s, s,  s }, { s, s,  s }
			};
			AddQuad( p[0], p[4], p[6], p[2] );
			AddQuad( p[1], p[3], p[7], p[5] );
			AddQuad( p[0], p[1], p[5], p[4] );
			AddQuad( p[2], p[6], p[7], p[3] );
			AddQuad( p[0], p[2], p[3], p[1] );
			AddQuad( p[4], p[5], p[7], p[6] );
		}
	}
	else
	{
		const model_t *model = modelinfo->FindOrLoadModel( m_path.Get() );
		auto *header = g_pMDLCache->GetStudioHdr( modelinfo->GetCacheHandle( model ) );
		if ( model && header )
		{
			m_model = model;
			Studio().Init( header, g_pMDLCache );
		}
	}

	// Cache failed lookups too. Unloading allows a new attempt.
	m_loaded = true;
	return IsValid();
}

void CPuzzleModel::UnloadModel()
{
	if ( !m_loaded ) return;
	if ( m_selection )
		m_mesh.UnloadFile();
	else
	{
		m_model = nullptr;
		m_modelState = nullptr;
		Studio().Init( nullptr, nullptr );
	}
	m_loaded = false;
}

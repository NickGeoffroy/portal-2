#include "editorgraphics.h"
#include "editorresources.h"
#include "filesystem.h"
#include "tier1/KeyValues.h"

extern IFileSystem *g_pFullFileSystem;
extern IMaterialSystem *materials;

CPuzzleTexture::CPuzzleTexture( const char *path, bool resolve ) : m_path( path ), m_resolve( resolve )
{
	static_assert( offsetof( CPuzzleTexture, m_path ) == 4 &&
		offsetof( CPuzzleTexture, m_resolve ) == 0x14 &&
		offsetof( CPuzzleTexture, m_unlit ) == 0x18 &&
		offsetof( CPuzzleTexture, m_lit ) == 0x1c, "Win32 texture layout" );
}

CPuzzleTexture::~CPuzzleTexture() = default;

static IMaterial *CreateEditorMaterial( const char *path, bool flashlight )
{
	auto *properties = new KeyValues( flashlight ? "VertexLitGeneric" : "UnlitGeneric" );
	properties->SetString( "$basetexture", path );
	properties->SetInt( "$vertexcolor", 1 );
	properties->SetInt( "$vertexalpha", 1 );
	properties->SetInt( "$translucent", 1 );
	if ( flashlight )
		properties->SetInt( "$flashlightnolambert", 1 );
	return materials->CreateMaterial( path, properties );
}

bool CPuzzleTexture::LoadTexture()
{
	if ( !m_unlit.IsValid() )
	{
		// Resolve once so reloading never prepends a second directory.
		if ( m_resolve )
		{
			QString file( "materials/models/props_map_editor/" );
			file += m_path;
			file += ".vtf";
			QString path( g_pFullFileSystem->FileExists( file.Get() )
				? "models/props_map_editor/" : "models/handles_map_editor/" );
			path += m_path;
			m_path = path;
			m_resolve = false;
		}
		m_unlit.Init( CreateEditorMaterial( m_path.Get(), false ) );
		m_lit.Init( CreateEditorMaterial( m_path.Get(), true ) );
	}
	return m_unlit.IsValid() && m_lit.IsValid();
}

void CPuzzleTexture::UnloadTexture()
{
	m_unlit.Shutdown( true );
	m_lit.Shutdown( true );
}

IMaterial *CPuzzleTexture::GetMaterial()
{
	auto &state = g_PuzzleMaker.GLState();
	if ( state.overrideMaterial.IsValid() ) return state.overrideMaterial;
	return state.flashlight ? m_lit : m_unlit;
}

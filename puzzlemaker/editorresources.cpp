#include "editorclient.h"
#include "itemVMFExport.h"
#include "editorresources.h"
#include "tier1/strtools.h"

// The viewport caches handles by name. Each request that reaches the
// service appends a resource, even if another handle has the same path.
static QString ResourcePath( const QString &name, const char *from, const char *to )
{
	if ( !name.Length() )
		return QString();
	char path[4096];
	V_StrSubst( name.Get(), from, to, path, sizeof( path ), false );
	return QString( path );
}

unsigned CPuzzleMaker::LoadOpenGLModel( const QString &name )
{
	static_assert( offsetof( CPuzzleMaker, m_models ) == 0x50, "Win32 model handles" );
	const QString path = ResourcePath( name, ".3ds", ".mdl" );
	return m_models.AddToTail( new CPuzzleModel( path.Get(), true ) );
}

unsigned CPuzzleMaker::LoadOpenGLTexture( const QString &name )
{
	static_assert( offsetof( CPuzzleMaker, m_textures ) == 0x64, "Win32 texture handles" );
	const QString path = ResourcePath( name, ".png", "" );
	return m_textures.AddToTail( new CPuzzleTexture( path.Get(), true ) );
}

CPuzzleModel *CPuzzleMaker::GetOpenGLModel( unsigned index )
{
	return m_models.IsValidIndex( index ) ? m_models[index] : nullptr;
}

IMaterial *CPuzzleMaker::GetOpenGLTexture( unsigned index )
{
	return m_textures.IsValidIndex( index ) ? m_textures[index]->GetMaterial() : nullptr;
}

void CPuzzleMaker::GetAnimationInfo( unsigned index, int sequence, float *rate, bool *looping )
{
	CPuzzleModel *model = GetOpenGLModel( index );
	*rate = model ? model->GetSequenceCycleRate( sequence ) : 1.0f;
	*looping = model && model->IsSequenceLooping( sequence );
}

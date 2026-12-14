#include "itemVMFExport.h"

static_assert( offsetof( CQP2EditorViewport, modelStorage ) == 0x2cc &&
	offsetof( CQP2EditorViewport, textureStorage ) == 0x2e8 &&
	sizeof( CQP2EditorViewport::ResourceMap ) == 28, "Win32 viewport resource maps" );

unsigned CQP2EditorViewport::LoadOpenGLTexture( const QString &name )
{
	auto &textures = *reinterpret_cast<ResourceMap *>( textureStorage );
	const auto index = textures.Find( name );
	if ( index != textures.InvalidIndex() ) return textures[index];
	const unsigned handle = g_PuzzleMaker.LoadOpenGLTexture( name );
	textures.InsertOrReplace( name, handle );
	return handle;
}

unsigned CQP2EditorViewport::LoadOpenGLModel( const QString &name )
{
	auto &models = *reinterpret_cast<ResourceMap *>( modelStorage );
	const auto index = models.Find( name );
	if ( index != models.InvalidIndex() ) return models[index];
	const unsigned handle = g_PuzzleMaker.LoadOpenGLModel( name );
	models.InsertOrReplace( name, handle );
	return handle;
}

ModelHandle_t CQP2EditorViewport::LoadOpenGLModel( const QString &name, const QString & )
{
	// The Win32 editor loads a matching selection mesh and leaves the texture unset.
	ModelHandle_t handle = {};
	handle.nRenderModel = LoadOpenGLModel( name );
	QString selection( "selection_" );
	selection += name;
	handle.nSelectModel = LoadOpenGLModel( selection );
	return handle;
}

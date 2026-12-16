#include "editorclient.h"
#include "itemVMFExport.h"
#include "editorresources.h"

void CPuzzleMaker::LevelInitPreEntity()
{
	Msg( "[PORTAL2 PUZZLEMAKER]  --------START loading assets--------\n\n" );
	for ( int i = 0; i < m_models.Count(); ++i )
		m_models[i]->LoadModel();
	for ( int i = 0; i < m_textures.Count(); ++i )
		m_textures[i]->LoadTexture();
	Msg( "[PORTAL2 PUZZLEMAKER]  ---------END loading assets---------\n\n" );
}

void CPuzzleMaker::LevelShutdownPostEntity()
{
	ClientCmd( "unpause nomsg" );
	m_levelReady = false;

	// Keep the handle tables intact. The next level reloads the same entries.
	for ( int i = 0; i < m_models.Count(); ++i )
		m_models[i]->UnloadModel();
	for ( int i = 0; i < m_textures.Count(); ++i )
		m_textures[i]->UnloadTexture();
}

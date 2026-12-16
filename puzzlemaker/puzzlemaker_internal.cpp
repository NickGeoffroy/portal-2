#include "editorgraphics.h"
#include "editorresources.h"
#include "editorevents.h"
#include <limits.h>

CPuzzleMaker g_PuzzleMaker;
IPuzzleMaker *g_pPuzzleMaker = &g_PuzzleMaker;

// Keep the original startup reference to the shared precompiled header unit.
extern int pch_func();
static const int pch_func_ref = pch_func();

CPuzzleMaker::CPuzzleMaker()
	: m_visible( false ), m_active( false ), m_visibility( 0 ), m_zoomRatio( 0 ),
	  m_inputEnabled( false ), m_lastFrame( -1 ), m_levelReady( false ), m_quitting( false ),
	  m_savedForceUser( 0 ), m_window( nullptr ), m_gl( nullptr ), m_frame( nullptr ),
	  m_renderWorld( false ), m_savedQueueMode( INT_MAX ), m_cursorX( 0 ), m_cursorY( 0 ),
	  m_screenshotPending( false ), m_screenshotAutoSave( false ), m_screenshotCallback( nullptr ),
	  m_saving( false ), m_saveStarted( 0 ), m_previewing( false )
{
	// Handle zero is available before the viewport registers its resources.
	// The game filesystem needs the model path relative to the mod root.
	m_models.AddToTail( new CPuzzleModel( "models/error.mdl", false ) );
	m_textures.AddToTail( new CPuzzleTexture( "vgui/white", false ) );
	m_gl = new GLGlobalState;
}

CPuzzleMaker::~CPuzzleMaker()
{
	// Pending events use the same raw storage release as ProcessQtEventQueue.
	// Shutdown must not dispatch callbacks into a window being destroyed.
	IQEvent *event;
	while ( m_events.PopItem( &event ) )
		::operator delete( event );

	for ( int i = 0; i < m_models.Count(); ++i )
		delete m_models[i];
	for ( int i = 0; i < m_textures.Count(); ++i )
		delete m_textures[i];
	delete m_window;
	delete m_gl;
}

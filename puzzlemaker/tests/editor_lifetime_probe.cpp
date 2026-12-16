#include "../editorgraphics.h"
#include "../editorresources.h"
#include "../editorevents.h"
#define PUZZLEMAKER_TEST_EDITOR_LIFETIME
#include "service_fixture.h"
#include "editormodel_fixture.h"
#include <stdio.h>
#include <limits.h>

static bool passed = true;
#define CHECK( value ) do { if ( !( value ) ) { printf( "Lifetime mismatch at line %d\n", __LINE__ ); passed = false; } } while ( 0 )

// Link the real global service with lightweight resources. A second instance
// exercises destruction while the test can still report failures.
static int models, textures, graphics;
static int released;
static CPuzzleMaker *destroying;
static CPuzzleModel *firstModel;
static CPuzzleTexture *firstTexture;

Reader3DS::Reader3DS() = default;
CPuzzleModel::CPuzzleModel( const char *path, bool resolve )
{
	CHECK( !resolve && !strcmp( path, "models/error.mdl" ) );
	++models;
}
CPuzzleTexture::CPuzzleTexture( const char *path, bool resolve )
{
	CHECK( !resolve && !strcmp( path, "vgui/white" ) );
	++textures;
}
GLGlobalState::GLGlobalState() { ++graphics; }
void CQP2EditorMainWindow::closeEvent( QEvent * ) { UnexpectedServiceCall(); }

IQEvent::IQEvent() = default;
struct PendingEvent : IQEvent
{
	void Process() override { UnexpectedServiceCall(); }
	bool IsReady() override { UnexpectedServiceCall(); }
};

struct EditorServiceProbe
{
	static void CheckDefaults( CPuzzleMaker &service )
	{
		CHECK( !service.m_visible && !service.m_active && !service.m_visibility && !service.m_zoomRatio );
		CHECK( !service.m_inputEnabled && service.m_lastFrame == -1 && !service.m_levelReady && !service.m_quitting );
		CHECK( !service.m_savedForceUser && !service.m_window && !service.m_frame && !service.m_events.Count() );
		CHECK( service.m_models.Count() == 1 && service.m_models[0] );
		CHECK( service.m_textures.Count() == 1 && service.m_textures[0] );
		CHECK( !service.m_renderWorld && service.m_savedQueueMode == INT_MAX && !service.m_cursorX && !service.m_cursorY );
		CHECK( !service.m_screenshotPending && !service.m_screenshotAutoSave && !service.m_screenshotCallback );
		CHECK( !service.m_saving && !service.m_saveStarted && !service.m_previewing );
		CHECK( service.m_gl );
		if ( !service.m_gl ) return;
		auto &gl = *service.m_gl;
		CHECK( !gl.context && gl.depthWrite && gl.depthTest && !gl.textured && !gl.shadows );
		CHECK( gl.clearColor.rgba == 0xffffffffu && gl.color.rgba == 0xffffffffu );
		CHECK( gl.fogEnd == 10000 && !gl.fog && !gl.fogStart && gl.matrixMode == MATERIAL_VIEW );
		CHECK( !gl.batchCount && !gl.pickCount && !gl.selectionBuffer && !gl.mesh && !gl.builder );
	}

	static void CheckQueue() { CHECK( !destroying->m_events.Count() ); }

	static void Run()
	{
		CHECK( g_pPuzzleMaker == &g_PuzzleMaker && models == 1 && textures == 1 && graphics == 1 );
		CheckDefaults( g_PuzzleMaker );
		{
			CPuzzleMaker local;
			CheckDefaults( local );
			CHECK( models == 2 && textures == 2 && graphics == 2 && local.m_gl != g_PuzzleMaker.m_gl );
			firstModel = local.m_models[0];
			firstTexture = local.m_textures[0];
			local.m_models.AddToTail( new CPuzzleModel( "models/error.mdl", false ) );
			local.m_textures.AddToTail( new CPuzzleTexture( "vgui/white", false ) );
			local.m_window = new CQP2EditorMainWindow();
			local.m_window->m_puzzle.m_strPuzzleTitle = "temporary";
			local.m_events.PushItem( new PendingEvent );
			local.m_events.PushItem( new PendingEvent );
			CHECK( local.m_events.Count() == 2 );
			destroying = &local;
		}
		destroying = nullptr;
		CHECK( released == 5 && models == 1 && textures == 1 && graphics == 1 );
		CheckDefaults( g_PuzzleMaker );
	}
};

CPuzzleModel::~CPuzzleModel()
{
	if ( destroying )
	{
		EditorServiceProbe::CheckQueue();
		CHECK( released == ( this == firstModel ? 0 : 1 ) );
		++released;
	}
	--models;
}

CPuzzleTexture::~CPuzzleTexture()
{
	if ( destroying )
	{
		CHECK( released == ( this == firstTexture ? 2 : 3 ) );
		++released;
	}
	--textures;
}

GLGlobalState::~GLGlobalState()
{
	if ( destroying )
	{
		CHECK( released == 4 );
		++released;
	}
	--graphics;
}

int main()
{
	EditorServiceProbe::Run();
	if ( !passed ) return 1;
	puts( "Matched global service, fallback resources, graphics defaults and shutdown order." );
	return 0;
}

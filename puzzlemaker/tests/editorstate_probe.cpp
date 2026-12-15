#include "../editoruimanager.h"
#include "../editorevents.h"
#include "../save_versioning.h"
#include "chamber_fixture.h"
#include "viewport_fixture.h"
#define PUZZLEMAKER_TEST_EDITOR_STATE
#include "service_fixture.h"
#include <stdio.h>

// Only the state and presentation entry points are real. No game, renderer,
// map compiler, files, console commands or Steam session are needed here.
ICvar *g_pCVar;
IVEngineClient *engine;
IGameEventManager2 *gameeventmanager;
IFileSystem *g_pFullFileSystem;
vgui::IVGUILocalize *g_pVGuiLocalize;
vgui::ISurface *g_pVGuiSurface;
double g_flCurTime;
CEditorItemFactory g_ItemManager;
CEditorUIManager::CEditorUIManager() = default;
CEditorUIManager::~CEditorUIManager() = default;
static CEditorUIManager ui;
CEditorUIManager *g_pUIManager = &ui;

static bool dirty, previewDirty, valid, over, compiling, saved, capture, canceled;
static int starts, stops, published, saves, automatic, captures, callbacks, cancels, quitReason;
static CQP2EditorMainWindow window;
static CQP2EditorViewport viewport;
struct Checks
{
	bool passed = true;
	void Require( bool value, int line )
	{
		if ( !value ) printf( "Editor state mismatch at line %d\n", line );
		passed &= value;
	}
};
static Checks checks;
#define CHECK( condition ) checks.Require( ( condition ), __LINE__ )

void CQP2EditorMainWindow::closeEvent( QEvent * ) { abort(); }
void CQP2EditorMainWindow::ClearAutoSaveFlag() { abort(); }
bool CQP2EditorMainWindow::IsCompiling() const { return compiling; }
void CQP2EditorMainWindow::ExportAndCompileForPreview() { ++starts; compiling = true; }
void CQP2EditorMainWindow::CompileCanceled() { ++stops; compiling = false; }
float CQP2EditorMainWindow::GetCurrentCompileProgress( int *error, QString *process, PuzzleCompileSteps *step )
{
	*step = m_step;
	if ( !m_failed ) return 0.75f;
	*error = 7;
	*process = QString( "vbsp" );
	return -1;
}
const PuzzleFilesInfo_t &CQP2EditorMainWindow::GetPuzzleInfo() const { return m_puzzle; }
bool CQP2EditorMainWindow::SaveChamber( bool autosave ) { CHECK( autosave ); ++saves; return true; }
void CQP2EditorMainWindow::PublishToSteam() { ++published; }
bool CQP2EditorMainWindow::AutoSaveTimerUpdate() { ++automatic; return saved; }
bool CQP2EditorViewport::CancelCurrentAction() { ++cancels; return canceled; }
void CQP2EditorViewport::KeyAction_Quit( PuzzleMakerQuitReason_t reason ) { quitReason = reason; }
bool CVoxelTestChamber::GetChamberDirty() const { return dirty; }
bool CVoxelTestChamber::GetPreviewDirty() const { return previewDirty; }
bool CEditorItemFactory::AllItemsValid() { return valid; }
bool CEditorUIManager::IsOverLimits() const { return over; }
void EnumerateTagsForCurrentPuzzle( CUtlVector<const char *> &tags ) { tags.AddToTail( "cube" ); }
static int upgrades;
void UpdateSaveFileVersionInternal( CKeyValues *data, const QString &filename )
{
	CHECK( !data && !strcmp( filename.Get(), "example.p2c" ) );
	++upgrades;
}

struct EditorServiceProbe : CPuzzleMaker
{
	bool allowQuit = false, rendering = false;
	int deactivations = 0, frames = 0;
	void SetActive( bool active ) override { CHECK( !active ); ++deactivations; }
	bool CanQuitGame() override { return allowQuit; }
	bool FrameUpdate( bool init ) override { frames += init ? 10 : 1; return rendering; }
	void Check()
	{
		m_window = &window;
		window.m_pViewport = &viewport;
		CompilePuzzle();
		CompilePuzzle();
		CHECK( IsCompiling() && starts == 1 );
		CancelCompile();
		CHECK( !IsCompiling() && stops == 1 );
		window.m_step = PUZZLE_COMPILE_VVIS;
		PuzzleCompileSteps step = PUZZLE_COMPILE_NONE;
		int error = 19;
		CUtlString process( "stale" );
		CHECK( GetCurrentCompileProgress( &error, &process, &step ) == .75f &&
			step == PUZZLE_COMPILE_VVIS && error == 19 && process.IsEmpty() );
		window.m_failed = true;
		CHECK( GetCurrentCompileProgress( &error, &process, &step ) == -1 && error == 7 && process == "vbsp" );
		CHECK( &GetPuzzleInfo() == &window.m_puzzle );
		CUtlVector<const char *> tags;
		GetTagsForCurrentPuzzle( tags );
		CHECK( tags.Count() == 1 && !strcmp( tags[0], "cube" ) );
		UpdateSaveFileVersion( nullptr, "example.p2c" );
		PublishPuzzle_Dev();
		AutoSave_Dev();
		CHECK( published == 1 && saves == 1 && upgrades == 1 );

		window.m_autoSaveFrequency = 3600;
		DoAutosave();
		saved = true;
		DoAutosave();
		DoAutosave();
		CHECK( automatic == 2 );

		for ( int i = 0; i < 16; ++i )
		{
			dirty = ( i & 1 ) != 0;
			previewDirty = ( i & 2 ) != 0;
			valid = ( i & 4 ) != 0;
			over = ( i & 8 ) != 0;
			CHECK( HasUnsavedChanges() == dirty && HasUncompiledChanges() == previewDirty );
			CHECK( HasErrors() == !valid && IsOverLimits() == over );
			m_active = dirty;
			m_visible = previewDirty;
			m_levelReady = valid;
			m_visibility = over ? .25f : 0;
			CHECK( GetActive() == dirty && IsVisible_Internal() == ( valid && ( previewDirty || over ) ) );
			cancels = 0;
			canceled = over;
			CHECK( CanShowInGameMenu() == !( dirty && previewDirty && over ) && cancels == int( dirty && previewDirty ) );
		}

		m_active = m_saving = true;
		m_saveStarted = 1;
		g_flCurTime = 2.999;
		UpdateSaveAsync();
		CHECK( IsSaving() );
		g_flCurTime = 3;
		UpdateSaveAsync();
		CHECK( !IsSaving() );
		m_active = false;
		m_saving = true;
		g_flCurTime = 1;
		UpdateSaveAsync();
		CHECK( !IsSaving() );

		for ( int i = 0; i < 16; ++i )
		{
			m_screenshotPending = ( i & 1 ) != 0;
			m_screenshotAutoSave = ( i & 2 ) != 0;
			capture = ( i & 4 ) != 0;
			m_screenshotCallback = ( i & 8 ) ? OnCapture : nullptr;
			window.m_puzzle.m_strScreenshotFileName = "before.jpg";
			captures = callbacks = 0;
			CHECK( IsTakingScreenshotASyncNotAutoSave() == ( ( i & 3 ) == 1 ) );
			UpdateScreenshotAsync();
			UpdateScreenshotAsync();
			CHECK( !m_screenshotPending && captures == ( i & 1 ) && callbacks == int( ( i & 13 ) == 13 ) );
		}

		m_visible = false;
		m_frame = nullptr;
		StopSounds();
		RestartSounds();
		m_levelReady = false;
		LevelInitPostEntity();
		CHECK( m_levelReady && frames == 10 );
		m_renderWorld = true;
		CHECK( ShouldRenderWorld() && frames == 10 );
		m_renderWorld = false;
		CHECK( ShouldRenderWorld() && frames == 11 );
		rendering = true;
		CHECK( !ShouldRenderWorld() && frames == 12 );
		CHECK( CPuzzleMaker::CanQuitGame() );
		m_active = m_quitting = true;
		CHECK( CPuzzleMaker::CanQuitGame() );
		allowQuit = true;
		CHECK( RequestQuitGame( PUZZLEMAKER_QUIT_APPLICATION ) && !deactivations );
		allowQuit = false;
		dirty = true;
		CHECK( !RequestQuitGame( PUZZLEMAKER_QUIT_TO_ACCEPT_COOP_INVITE ) &&
			quitReason == PUZZLEMAKER_QUIT_TO_ACCEPT_COOP_INVITE && !deactivations );
		dirty = false;
		CHECK( RequestQuitGame( PUZZLEMAKER_QUIT_APPLICATION ) && deactivations == 1 );
	}
	static void OnCapture( const char *path )
	{
		CHECK( !strcmp( path, "after.jpg" ) );
		++callbacks;
	}
};

bool ScreenCapture_JPEG( const QString &filename )
{
	CHECK( !strcmp( filename.Get(), "before.jpg" ) );
	window.m_puzzle.m_strScreenshotFileName = "after.jpg";
	++captures;
	return capture;
}

int main()
{
	EditorServiceProbe probe{};
	probe.Check();
	if ( !checks.passed ) return 1;
	puts( "Matched compile, save, screenshot, visibility, menu and quit behavior." );
	return 0;
}

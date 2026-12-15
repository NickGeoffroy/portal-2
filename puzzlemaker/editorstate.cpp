#include "editoruimanager.h"
#include "puzzlemaker_jpeg.h"
#include "save_versioning.h"
#include <float.h>

extern double g_flCurTime;

void CPuzzleMaker::CompilePuzzle()
{
	if ( !m_window->IsCompiling() )
		m_window->ExportAndCompileForPreview();
}

void CPuzzleMaker::CancelCompile() { m_window->CompileCanceled(); }
bool CPuzzleMaker::IsCompiling() { return m_window->IsCompiling(); }

float CPuzzleMaker::GetCurrentCompileProgress( int *error, CUtlString *process, PuzzleCompileSteps *step )
{
	QString failedProcess;
	const float progress = m_window->GetCurrentCompileProgress( error, &failedProcess, step );
	*process = failedProcess.Get();
	return progress;
}

bool CPuzzleMaker::HasUnsavedChanges() { return g_TestChamber.GetChamberDirty(); }
bool CPuzzleMaker::HasUncompiledChanges() { return g_TestChamber.GetPreviewDirty(); }
bool CPuzzleMaker::HasErrors() { return !g_ItemManager.AllItemsValid(); }
bool CPuzzleMaker::IsOverLimits() { return g_pUIManager->IsOverLimits(); }
const PuzzleFilesInfo_t &CPuzzleMaker::GetPuzzleInfo() const { return m_window->GetPuzzleInfo(); }
void CPuzzleMaker::GetTagsForCurrentPuzzle( CUtlVector<const char *> &tags ) { EnumerateTagsForCurrentPuzzle( tags ); }

void CPuzzleMaker::PublishPuzzle_Dev() { m_window->PublishToSteam(); }
void CPuzzleMaker::AutoSave_Dev() { m_window->SaveChamber( true ); }

void CPuzzleMaker::UpdateSaveFileVersion( KeyValues *data, const char *filename )
{
	UpdateSaveFileVersionInternal( reinterpret_cast<CKeyValues *>( data ), QString( filename ) );
}

void CPuzzleMaker::DoAutosave()
{
	static_assert( offsetof( CQP2EditorMainWindow, m_autoSaveFrequency ) == 0xe0, "Win32 autosave interval" );
	// Failed or skipped saves leave the timer due on the next frame.
	static double lastSave = -FLT_MAX;
	if ( Plat_FloatTime() > lastSave + m_window->m_autoSaveFrequency && m_window->AutoSaveTimerUpdate() )
		lastSave = Plat_FloatTime();
}

bool CPuzzleMaker::IsSaving() { return m_saving; }

void CPuzzleMaker::UpdateSaveAsync()
{
	static_assert( offsetof( CPuzzleMaker, m_saving ) == 0xa0 &&
		offsetof( CPuzzleMaker, m_saveStarted ) == 0xa4, "Win32 save state" );
	if ( m_saving && ( !m_active || g_flCurTime - m_saveStarted >= 2.0 ) )
		m_saving = false;
}

bool CPuzzleMaker::TakeScreenshotSync( const QString &filename )
{
	return ScreenCapture_JPEG( filename );
}

bool CPuzzleMaker::IsTakingScreenshotASyncNotAutoSave() const
{
	return m_screenshotPending && !m_screenshotAutoSave;
}

void CPuzzleMaker::UpdateScreenshotAsync()
{
	static_assert( offsetof( CPuzzleMaker, m_screenshotPending ) == 0x98 &&
		offsetof( CPuzzleMaker, m_screenshotCallback ) == 0x9c &&
		offsetof( PuzzleFilesInfo_t, m_strScreenshotFileName ) == 0x40, "Win32 screenshot state" );
	if ( !m_screenshotPending ) return;
	// Clear the request before capture. The callback can queue another one.
	m_screenshotPending = m_screenshotAutoSave = false;
	const QString filename( GetPuzzleInfo().m_strScreenshotFileName.Get() );
	if ( TakeScreenshotSync( filename ) && m_screenshotCallback )
		m_screenshotCallback( GetPuzzleInfo().m_strScreenshotFileName.Get() );
}

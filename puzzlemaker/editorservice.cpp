#include "editorclient.h"
#include "itemVMFExport.h"
#include "editorprocess.h"

CQP2EditorMainWindow *CPuzzleMaker::GetMainWindow()
{
	static_assert( offsetof( CPuzzleMaker, m_visible ) == 4 &&
		offsetof( CPuzzleMaker, m_inputEnabled ) == 0x10 &&
		offsetof( CPuzzleMaker, m_window ) == 0x20 &&
		offsetof( CPuzzleMaker, m_events ) == 0x30 &&
		offsetof( CPuzzleMaker, m_cursorX ) == 0x90, "Win32 editor service offsets" );
	return m_window;
}

static bool Finished( QProcess *tool )
{
	return tool && tool->state() == QProcess::NotRunning;
}

static bool Running( QProcess *tool )
{
	return tool && tool->state() != QProcess::NotRunning;
}

bool CPuzzleMaker::UpdateQProcesses()
{
	// A callback deletes the completed wrapper and can start the next tool.
	// Visit the new slot in the same frame, then poll for pending work.
	if ( Finished( m_window->m_vbsp ) )
		m_window->CompileMapVis( m_window->m_vbsp->exitCode() );
	if ( Finished( m_window->m_vvis ) )
		m_window->CompileMapLight( m_window->m_vvis->exitCode() );
	if ( Finished( m_window->m_vrad ) )
		m_window->CopyToGameMaps( m_window->m_vrad->exitCode() );
	if ( Finished( m_window->m_publish ) )
		m_window->PublishToSteamFinished( m_window->m_publish->exitCode() );

	return Running( m_window->m_vbsp ) || Running( m_window->m_vvis ) ||
		Running( m_window->m_vrad ) || Running( m_window->m_publish );
}

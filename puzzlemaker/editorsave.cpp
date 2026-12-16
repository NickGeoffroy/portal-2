#include "editorclient.h"
#include "itemVMFExport.h"
#include "editorfiles.h"
#include "cdll_int.h"
#include "filesystem.h"
#include "tier1/strtools.h"
#include <time.h>

extern IVEngineClient *engine;
extern double g_flCurTime;
extern QString PORTAL2_INSTALL_FOLDER, PORTAL2_MOD_FOLDER;

void CPuzzleMaker::SavePuzzle( bool generateFileName )
{
	// A reset chamber has an explicit empty title. CUtlString compares its
	// stored length too, so a default-constructed title is a different case.
	if ( GetPuzzleInfo().m_strPuzzleTitle == CUtlString( "" ) )
	{
		engine->ClientCmd_Unrestricted( "puzzlemaker_save_chamber" );
		return;
	}

	if ( generateFileName || !GetPuzzleInfo().m_strPuzzleFileName.Length() )
	{
		const time_t created = time( nullptr );
		CUtlString stamp;
		stamp.Format( "%lld", static_cast<long long>( created ) );
		QString name( "puzzles\\" );
		name += GetPuzzleInfo().m_strSteamIDPath;
		name += stamp;
		m_window->SetPuzzleFileID( 0 );
		m_window->SetTimeStampCreated( created );
		SetPuzzleName( name.Get() );
	}

	// UpdateSaveAsync owns the indicator even if writing the chamber fails.
	m_saving = true;
	m_saveStarted = static_cast<float>( g_flCurTime );
	if ( !m_window->SaveChamberAs() )
		return;

	const PuzzleFilesInfo_t &info = GetPuzzleInfo();
	if ( g_TestChamber.GetHasPreviewed() )
	{
		QString source( PORTAL2_INSTALL_FOLDER );
		source += "sdk_content\\maps\\preview.bsp";
		CUtlString stamp;
		stamp.Format( "%lld", static_cast<long long>( info.m_uTimeStamp_Created ) );
		QString target( PORTAL2_MOD_FOLDER );
		target += "maps/puzzlemaker/";
		target += info.m_strSteamIDPath;
		target += stamp;
		target += ".bsp";
		m_window->CopyFileTo( source, target );
	}

	const QString temporary = PuzzleScreenshotPath( info, false );
	const QString screenshot = PuzzleScreenshotPath( info, true );
	m_window->CopyFileTo( temporary, screenshot );

	QString autosave( "puzzles\\" );
	autosave += info.m_strSteamIDPath;
	autosave += "autosave.p2c";
	char path[MAX_PATH];
	V_strncpy( path, autosave.Get(), sizeof( path ) );
	V_FixSlashes( path );
	g_pFullFileSystem->RemoveFile( path );
}

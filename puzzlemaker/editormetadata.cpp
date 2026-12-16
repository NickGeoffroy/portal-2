#include "itemVMFExport.h"
#include "editorfiles.h"

extern QString PORTAL2_MOD_FOLDER;

QString PuzzleScreenshotPath( const PuzzleFilesInfo_t &info, bool usePuzzleName )
{
	QString path( PORTAL2_MOD_FOLDER );
	path += "puzzles\\";
	path += info.m_strSteamIDPath;
	if ( usePuzzleName && info.m_strPuzzleFileName.Length() )
	{
		const QFileInfo file( QString( info.m_strPuzzleFileName.Get() ) );
		path += file.completeBaseName();
		path += ".jpg";
	}
	else
	{
		path += "untitled.jpg";
	}
	return path;
}

void CPuzzleMaker::TakeScreenshotAsync( ScreenshotCallback_t callback, bool usePuzzleName, bool autoSave )
{
	m_window->SetScreenShotName( PuzzleScreenshotPath( GetPuzzleInfo(), usePuzzleName ) );
	m_screenshotPending = true;
	m_screenshotAutoSave = autoSave;
	m_screenshotCallback = callback;
}

void CPuzzleMaker::SetPuzzleInfo( const PuzzleFilesInfo_t &info )
{
	m_window->SetPuzzleTitle( QString( info.m_strPuzzleTitle.Get() ) );
	m_window->SetPuzzleDescription( QString( info.m_strDescription.Get() ) );
	m_window->SetMapFileName( QString( info.m_strMapFileName.Get() ) );
	m_window->SetScreenShotName( QString( info.m_strScreenshotFileName.Get() ) );
	m_window->SetPuzzleFileName( QString( info.m_strPuzzleFileName.Get() ) );
	m_window->SetSteamIDPath( QString( info.m_strSteamIDPath.Get() ) );
	m_window->SetTimeStampCreated( info.m_uTimeStamp_Created );
	m_window->SetTimeStampModified( info.m_uTimeStamp_Modified );
	// The Win32 editor window accepts only the low 32 bits of the Workshop ID.
	m_window->SetPuzzleFileID( static_cast<unsigned>( info.m_uFileID ) );
	m_window->SetPuzzleCoopState( info.m_bIsCoop );
}

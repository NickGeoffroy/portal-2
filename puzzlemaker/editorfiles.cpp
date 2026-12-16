#include "editorclient.h"
#include "itemVMFExport.h"
#include "cdll_int.h"
#include "tier1/strtools.h"

extern IVEngineClient *engine;

static const char developerFolder[] = "..\\sdk_content\\puzzles\\";

void CPuzzleMaker::SetPuzzleName( const char *name )
{
	CUtlString file( name );
	if ( !V_stristr( name, ".p2c" ) )
		file += ".p2c";
	m_window->SetPuzzleFileName( QString( file.Get() ) );
}

void CPuzzleMaker::LoadPuzzle_Dev( const char *name )
{
	SetPuzzleName( CUtlString( developerFolder ) + name );
	m_window->OpenChamberSlot();
}

void CPuzzleMaker::SavePuzzle_Dev( const char *name )
{
	// The developer command derives the regular file name from the title.
	const CUtlString title( GetPuzzleInfo().m_strPuzzleTitle );
	SetPuzzleName( CUtlString( developerFolder ) + name );
	m_window->SaveChamberAs();
	SetPuzzleName( title.Get() );
}

void CPuzzleMaker::ExportPuzzle_Dev( const char *name )
{
	char title[MAX_PATH];
	V_strncpy( title, GetPuzzleInfo().m_strPuzzleTitle.Get(), sizeof( title ) );
	m_window->SetPuzzleTitle( QString( name ) );
	m_window->ExportFileToVMF();
	m_window->SetPuzzleTitle( QString( title ) );
}

QString CPuzzleMaker::GetSteamIDPath() const
{
	// GetSaveDirName includes the trailing separator. Drop it before
	// extracting the final directory, then append the editor's separator.
	char path[MAX_PATH];
	const char *saveDir = engine->GetSaveDirName();
	if ( !*saveDir )
		return QString( "" );
	V_strncpy( path, saveDir, MIN( V_strlen( saveDir ), int( sizeof( path ) ) ) );
	V_FixSlashes( path );
	const char *separator = V_strrchr( path, '\\' );
	if ( !separator )
		return QString( "" );
	QString folder( separator + 1 );
	folder += "\\";
	return folder;
}

void CPuzzleMaker::NewPuzzle( bool fromGameMenu )
{
	if ( m_window->NewChamber( fromGameMenu ) )
		m_window->SetSteamIDPath( GetSteamIDPath() );
	m_saving = false;
}

void CPuzzleMaker::LoadPuzzle( const char *name )
{
	m_window->ResetPuzzleData();
	m_window->SetPuzzleFileName( QString( name ) );
	m_window->SetSteamIDPath( GetSteamIDPath() );
	m_window->OpenChamber( QString( name ) );
	m_saving = false;
}

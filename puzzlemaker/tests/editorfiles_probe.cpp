#include "../editorclient.h"
#include "../itemVMFExport.h"
#include "../editorfiles.h"
#include "chamber_fixture.h"
#define PUZZLEMAKER_TEST_EDITOR_FILES
#include "service_fixture.h"
#include "tier1/strtools.h"
#include <stdio.h>
#include <time.h>

static bool passed = true;
#define CHECK( value ) do { if ( !( value ) ) { printf( "Puzzle file mismatch at line %d\n", __LINE__ ); passed = false; } } while ( 0 )

// Record the engine and filesystem calls without touching a player's saves.
static const char *directory = "SAVE/1234/";
static int prompts, removes, copies, saves, titles, resets, opens;
static bool previewed, success, fromMenu;
static CUtlString sources[2], targets[2], savedName, openedName, exportedTitle;
static const char *__fastcall SaveDirectory( void *, void * ) { return directory; }
static void __fastcall Prompt( void *, void *, const char *cmd )
{
	CHECK( !strcmp( cmd, "puzzlemaker_save_chamber" ) );
	++prompts;
}
static void __fastcall Remove( void *, void *, const char *path, const char *pathID )
{
	CHECK( !pathID && !strcmp( path, "puzzles\\1234\\autosave.p2c" ) );
	++removes;
}
static void Captured( const char * ) { abort(); }

IVEngineClient *engine;
IFileSystem *g_pFullFileSystem;
double g_flCurTime = 27.25;
QString PORTAL2_INSTALL_FOLDER( "root/" ), PORTAL2_MOD_FOLDER( "root/mod/" );
bool CVoxelTestChamber::GetHasPreviewed() const { return previewed; }

QFileInfo::QFileInfo( const QString &name )
{
	char base[MAX_PATH];
	V_FileBase( name.Get(), base, sizeof( base ) );
	m_base = QString( base );
}
QFileInfo::~QFileInfo() = default;
const QString &QFileInfo::completeBaseName() const { return m_base; }

using Window = CQP2EditorMainWindow;
static Window window;
void Window::closeEvent( QEvent * ) { abort(); }
void Window::UpdateWindowTitle() { ++titles; }
void Window::SetPuzzleTitle( const QString &s ) { m_puzzle.m_strPuzzleTitle = s; UpdateWindowTitle(); }
void Window::SetPuzzleDescription( const QString &s ) { m_puzzle.m_strDescription = s; }
void Window::SetPuzzleFileName( const QString &s ) { m_puzzle.m_strPuzzleFileName = s; }
void Window::SetMapFileName( const QString &s ) { m_puzzle.m_strMapFileName = s; }
void Window::SetScreenShotName( const QString &s ) { m_puzzle.m_strScreenshotFileName = s; }
void Window::SetSteamIDPath( const QString &s ) { m_puzzle.m_strSteamIDPath = s; }
void Window::SetTimeStampCreated( uint64 t ) { m_puzzle.m_uTimeStamp_Created = t; }
void Window::SetTimeStampModified( uint64 t ) { m_puzzle.m_uTimeStamp_Modified = t; }
void Window::SetPuzzleFileID( unsigned id ) { m_puzzle.m_uFileID = id; }
void Window::SetPuzzleCoopState( bool coop ) { m_puzzle.m_bIsCoop = coop; }
void Window::ResetPuzzleData() { ++resets; m_puzzle = PuzzleFilesInfo_t{}; }
bool Window::NewChamber( bool menu ) { fromMenu = menu; return success; }
void Window::OpenChamber( const QString &name )
{
	CHECK( resets == 1 && m_puzzle.m_strPuzzleFileName == name && m_puzzle.m_strSteamIDPath == "1234\\" );
	openedName = name;
	++opens;
}
void Window::OpenChamberSlot() { openedName = m_puzzle.m_strPuzzleFileName; ++opens; }
void Window::ExportFileToVMF() { exportedTitle = m_puzzle.m_strPuzzleTitle; }
bool Window::SaveChamberAs() { ++saves; savedName = m_puzzle.m_strPuzzleFileName; return success; }
bool Window::CopyFileTo( const QString &source, const QString &target )
{
	CHECK( copies < 2 );
	if ( copies >= 2 ) return false;
	sources[copies] = source;
	targets[copies++] = target;
	return false; // A missing preview must still allow screenshot and autosave handling.
}

struct EditorServiceProbe : CPuzzleMaker
{
	const PuzzleFilesInfo_t &GetPuzzleInfo() const override { return window.m_puzzle; }

	void Check()
	{
		m_window = &window;
		auto &info = window.m_puzzle;
		info.m_strPuzzleFileName = "initial.p2c";
		SavePuzzle( false );
		CHECK( !prompts && saves == 1 && savedName == "initial.p2c" && m_saving );
		saves = 0;
		info.m_strPuzzleTitle = "";
		SavePuzzle( true );
		CHECK( prompts == 1 && saves == 0 && m_saving );
		NewPuzzle( true );
		CHECK( fromMenu && !m_saving && info.m_strSteamIDPath.IsEmpty() );
		success = true;
		NewPuzzle( false );
		CHECK( !fromMenu && info.m_strSteamIDPath == "1234\\" );
		directory = "flat/";
		CHECK( GetSteamIDPath().IsEmpty() );
		directory = "game\\save\\1234\\";
		m_saving = true;
		LoadPuzzle( "folder/level.p2c" );
		CHECK( !m_saving && opens == 1 && openedName == "folder/level.p2c" );
		LoadPuzzle_Dev( "level.P2C.test" );
		CHECK( openedName == "..\\sdk_content\\puzzles\\level.P2C.test" && opens == 2 );
		info.m_strPuzzleTitle = "previous";
		SavePuzzle_Dev( "sample" );
		CHECK( savedName == "..\\sdk_content\\puzzles\\sample.p2c" && info.m_strPuzzleFileName == "previous.p2c" );
		ExportPuzzle_Dev( "sample" );
		CHECK( titles == 2 && exportedTitle == "sample" && info.m_strPuzzleTitle == "previous" );

		PuzzleFilesInfo_t data{};
		data.m_strPuzzleTitle = "demo";
		data.m_strDescription = "description";
		data.m_strPuzzleFileName = "folder/a.b.p2c";
		data.m_strMapFileName = "other.bsp";
		data.m_strScreenshotFileName = "before.jpg";
		data.m_strSteamIDPath = "1234\\";
		data.m_uTimeStamp_Created = 12345678901ULL;
		data.m_uTimeStamp_Modified = 23456789012ULL;
		data.m_uFileID = 0x1122334455667788ULL;
		data.m_bIsCoop = true;
		SetPuzzleInfo( data );
		CHECK( titles == 3 && info.m_strPuzzleTitle == "demo" && info.m_strDescription == "description" );
		CHECK( info.m_strMapFileName == "other.bsp" && info.m_strScreenshotFileName == "before.jpg" );
		CHECK( info.m_uTimeStamp_Created == data.m_uTimeStamp_Created &&
			info.m_uTimeStamp_Modified == data.m_uTimeStamp_Modified && info.m_uFileID == 0x55667788 && info.m_bIsCoop );
		TakeScreenshotAsync( Captured, true, false );
		CHECK( m_screenshotPending && !m_screenshotAutoSave && m_screenshotCallback == Captured &&
			info.m_strScreenshotFileName == "root/mod/puzzles\\1234\\a.b.jpg" );
		TakeScreenshotAsync( nullptr, false, true );
		CHECK( m_screenshotPending && m_screenshotAutoSave && !m_screenshotCallback &&
			info.m_strScreenshotFileName == "root/mod/puzzles\\1234\\untitled.jpg" );

		success = false;
		SavePuzzle( false );
		CHECK( saves == 2 && m_saving && m_saveStarted == 27.25f && !copies && !removes );
		success = previewed = true;
		SavePuzzle( false );
		CHECK( saves == 3 && savedName == "folder/a.b.p2c" && copies == 2 && removes == 1 );
		CHECK( sources[0] == "root/sdk_content\\maps\\preview.bsp" &&
			targets[0] == "root/mod/maps/puzzlemaker/1234\\12345678901.bsp" );
		CHECK( sources[1] == "root/mod/puzzles\\1234\\untitled.jpg" &&
			targets[1] == "root/mod/puzzles\\1234\\a.b.jpg" );
		for ( int force = 0; force < 2; ++force )
		{
			if ( !force )
			{
				info.m_strPuzzleFileName = "";
				TakeScreenshotAsync( Captured, true, false );
				CHECK( info.m_strScreenshotFileName == "root/mod/puzzles\\1234\\untitled.jpg" );
			}
			else info.m_strPuzzleFileName = "replace.p2c";
			copies = 0;
			previewed = false;
			info.m_uFileID = 31;
			const time_t start = time( nullptr );
			SavePuzzle( force != 0 );
			CHECK( !info.m_uFileID && info.m_uTimeStamp_Created >= start && info.m_uTimeStamp_Created <= time( nullptr ) );
			CUtlString expected;
			expected.Format( "puzzles\\1234\\%lld.p2c", info.m_uTimeStamp_Created );
			CHECK( savedName == expected && copies == 1 && removes == 2 + force );
			expected.Format( "root/mod/puzzles\\1234\\%lld.jpg", info.m_uTimeStamp_Created );
			CHECK( targets[0] == expected );
		}
	}
};

int main()
{
	void *engineSlots[125] = {}, *fileSlots[19] = {};
	void **client = engineSlots, **files = fileSlots;
	engineSlots[108] = reinterpret_cast<void *>( Prompt );
	engineSlots[124] = reinterpret_cast<void *>( SaveDirectory );
	fileSlots[18] = reinterpret_cast<void *>( Remove );
	engine = reinterpret_cast<IVEngineClient *>( &client );
	g_pFullFileSystem = reinterpret_cast<IFileSystem *>( &files );
	EditorServiceProbe probe{};
	probe.Check();
	if ( !passed ) return 1;
	puts( "Matched chamber paths, metadata, screenshot requests and save side effects." );
	return 0;
}

#include "editorclient.h"
#include "editoractions.h"
#include "tier1/utlbuffer.h"
#include "editorprocess.h"
#include "editoruimanager.h"
#include "editoruipalette.h"
#include "tier1/convar.h"
#include "tier1/strtools.h"
#include <time.h>

extern double g_flCurTime, g_flDeltaTime;
extern QString PORTAL2_MOD_FOLDER, PORTAL2_INSTALL_FOLDER;
extern bool g_bIsDevPreview, g_bAnimateMenus;

static const char puzzleFolder[] = "puzzles\\";
static const char exportFolder[] = "sdk_content\\maps\\";
static const char autosaveName[] = "autosave.p2c";

using Window = CQP2EditorMainWindow;
static_assert( sizeof( Window ) == 0x128 && offsetof( Window, width ) == 8 &&
	offsetof( Window, m_modified ) == 0x10 && offsetof( Window, m_puzzle ) == 0x18 &&
	offsetof( Window, m_exportType ) == 0x98 && offsetof( Window, m_pViewport ) == 0x9c && offsetof( Window, m_compileTimer ) == 0xb0 &&
	offsetof( Window, m_failedProcess ) == 0xbc && offsetof( Window, m_step ) == 0xcc &&
	offsetof( Window, m_autoSaveFrequency ) == 0xe0 && offsetof( Window, m_canPlaySounds ) == 0xe8 &&
	offsetof( Window, m_compileCanceled ) == 0xfc && offsetof( Window, m_vbsp ) == 0x104 &&
	offsetof( Window, m_now ) == 0x118, "Win32 editor window layout" );

// The game provides these Qt compatibility functions in the retained object.
// Storage belongs to the corresponding Win32 constructor and destructor.
class QWidget;
class QFileInfo
{
public:
	explicit QFileInfo( const QString & );
	~QFileInfo();
	const QString &fileName() const;
	const QString &path() const;
	const QString &completeBaseName() const;
private:
	QString fields[5];
};
class QIODevice
{
public:
	enum OpenModeFlag { ReadOnly = 1, WriteOnly = 2 };
};
class QFile
{
public:
	explicit QFile( const char * );
	~QFile();
	bool exists() const;
	bool open( QIODevice::OpenModeFlag );
	void close();
	bool remove();

	QString name;
	bool isOpen;
	CUtlBuffer buffer;
	QIODevice::OpenModeFlag mode;
};
static_assert( offsetof( QFile, buffer ) == 0x14 && offsetof( QFile, mode ) == 0x44,
	"Win32 file buffer layout" );
class QDir
{
public:
	explicit QDir( const char * );
	~QDir();
	bool mkpath( const QString & );
	static QString currentPath();
	QString absolutePath();
private:
	alignas(4) unsigned char data[16];
};
namespace Qt { enum CursorShape { WaitCursor = 2 }; }
class QApplication
{
public:
	static void setOverrideCursor( Qt::CursorShape );
	static void restoreOverrideCursor();
};
class QMessageBox
{
public:
	enum StandardButtons { NoButton, Ok = 0x400, SaveDiscardCancel = 0xc00800 };
	static void warning( QWidget *, const QString &, const QString &, StandardButtons, StandardButtons );
};

static void EditorWarning( Window *window, const QString &message, const char *title = "Portal2 Puzzle Editor",
	QMessageBox::StandardButtons buttons = QMessageBox::Ok )
{
	QMessageBox::warning( reinterpret_cast<QWidget *>( &window->width ), QString( title ),
		message, buttons, QMessageBox::NoButton );
}

void Window::InitializeTimer()
{
	m_now = m_last = Plat_FloatTime();
}

void Window::Initialize()
{
	static_assert( offsetof( CActionFactory, m_window ) == 0x84, "Win32 action factory window" );
	InitializeTimer();
	CActionFactory::Get()->m_window = this;
}

void Window::UpdateMainTimer()
{
	m_last = m_now;
	m_now = Plat_FloatTime();
	const double elapsed = m_now - m_last;
	g_flDeltaTime = elapsed < 0.1 ? elapsed : 0.1;
	g_flCurTime += g_flDeltaTime;
	g_ItemManager.FrameUpdate();
	g_TestChamber.FrameUpdate();
	CActionFactory::Get()->FrameUpdate();
	m_pViewport->FrameUpdate();
}

// The in-game Win32 UI has no desktop window, file picker or settings backend.
void Window::CreatePublishingMessageBox() {}
void Window::DestroyPublishingMessageBox() {}
void Window::ReadAndApplyWindowGeometryPreferences() {}
void Window::WriteWindowGeometryPreferences() {}
void Window::ResetAutoSaveTimer() {}
void Window::UpdateRecentFileActions( QString ) {}
void Window::UpdateWindowTitle() {}

void Window::WriteOptionsToRegistry()
{
	if ( m_pViewport )
		m_pViewport->GetZoomToMouseMode();
}

void Window::SetCanPlaySounds( bool enabled ) { m_canPlaySounds = enabled; }

void Window::SetShouldShowBudgetNumbers( bool enabled )
{
	m_showBudgetNumbers = enabled;
	WriteOptionsToRegistry();
}

void Window::SetBudgetBarEnabled( bool enabled )
{
	m_budgetBarEnabled = enabled;
	WriteOptionsToRegistry();
}

void Window::AutoSaveFrequencyChanged( int frequency )
{
	m_autoSaveFrequency = frequency;
	WriteOptionsToRegistry();
}

// Game preferences read live ConVars independently of the desktop settings.
bool Window::CanPlaySounds()
{
	static ConVarRef sounds( "puzzlemaker_play_sounds" );
	return sounds.GetBool();
}

bool Window::ShouldShowBudgetNumbers()
{
	static ConVarRef numbers( "puzzlemaker_show_budget_numbers" );
	return numbers.GetBool();
}

bool Window::IsBudgetBarEnabled()
{
	static ConVarRef budget( "puzzlemaker_enable_budget_bar" );
	return budget.GetBool();
}

const PuzzleFilesInfo_t &Window::GetPuzzleInfo() const { return m_puzzle; }

void Window::ResetPuzzleData()
{
	m_puzzle.m_strPuzzleTitle = "";
	m_puzzle.m_strDescription = "";
	m_puzzle.m_strPuzzleFileName = "";
	m_puzzle.m_strMapFileName = "";
	m_puzzle.m_strScreenshotFileName = "";
	m_puzzle.m_strSteamIDPath = "";
	m_puzzle.m_uTimeStamp_Created = _time64( nullptr );
	m_puzzle.m_uTimeStamp_Modified = m_puzzle.m_uFileID = 0;
	m_puzzle.m_bIsCoop = false;
}

void Window::ChamberModified()
{
	m_modified = true;
	UpdateWindowTitle();
}

void Window::ChamberUnModified()
{
	m_modified = false;
	UpdateWindowTitle();
}

QString Window::GetSaveFileName() { return QString( m_puzzle.m_strPuzzleTitle.Get() ); }

void Window::SetFileInfo( const QString &path )
{
	QFileInfo info( path );
	m_puzzle.m_strPuzzleFileName = path;
	m_puzzle.m_strPuzzleFileName += ".p2c";
	m_puzzle.m_strPuzzleTitle = info.fileName();
	m_puzzle.m_uFileID = 0;
}

QString Window::GetPuzzlePath()
{
	QString path( PORTAL2_MOD_FOLDER );
	path += puzzleFolder;
	path += m_puzzle.m_strSteamIDPath;
	QFile folder( path.Get() );
	if ( !folder.exists() && !QDir( "." ).mkpath( path ) )
		return QString( "" );
	return path;
}

void Window::SaveError()
{
	EditorWarning( this, QString( "\nUnable to save file.\t\n" ) );
}

bool Window::OKtoContinue()
{
	if ( g_TestChamber.GetChamberDirty() )
	{
		QString message( "\n " );
		if ( m_puzzle.m_strPuzzleTitle.Length() )
		{
			message += "Puzzle  \"";
			message += m_puzzle.m_strPuzzleTitle;
			message += "\"  ";
		}
		else
			message += "Untitled puzzle ";
		message += "has unsaved changes.\t\n";
		EditorWarning( this, message, "Save Changes", QMessageBox::SaveDiscardCancel );
		Msg( "[PORTAL2 PUZZLEMAKER] Discarding existing puzzle\n" );
	}
	return true;
}

bool Window::NewChamber( bool loading )
{
	Msg( "[PORTAL2 PUZZLEMAKER] New chamber!\n" );
	if ( !OKtoContinue() )
		return false;
	m_pViewport->ResetTestChamber();
	ChamberUnModified();
	if ( !loading )
		g_TestChamber.MarkPreviewDirty( true );
	ResetPuzzleData();
	UpdateWindowTitle();
	m_lastCompileTime = g_TestChamber.GetLastCompileTimeMS();
	g_pUIManager->GetPallete()->ShowPalette();
	CActionFactory::Get()->ClearData();
	return true;
}

void Window::NewChamberSlot() { NewChamber( false ); }
void Window::OpenChamberSlot() { OKtoContinue(); }
void Window::SaveChamberSlot() { SaveChamber( false ); }
bool Window::SaveChamberAs() { return SaveChamber( false ); }
bool Window::AutoSaveTimerUpdate() { return SaveChamber( true ); }

bool Window::IsCompiling() const
{
	return m_vbsp || m_vvis || m_vrad;
}

float Window::GetCurrentCompileProgress( int *error, QString *process, PuzzleCompileSteps *step )
{
	*step = m_step;
	if ( m_failed )
	{
		*error = m_errorCode;
		*process = m_failedProcess;
		return -1.0f;
	}

	// Estimate progress from the typical output size of each compiler.
	QProcess *active;
	float typical;
	switch ( m_step )
	{
	case PUZZLE_COMPILE_VBSP: active = m_vbsp; typical = 1300; break;
	case PUZZLE_COMPILE_VVIS: active = m_vvis; typical = 650; break;
	case PUZZLE_COMPILE_VRAD: active = m_vrad; typical = 7100; break;
	default: return 0;
	}
	if ( !active )
		return 0;
	const float ratio = active->readAllStandardOutput().Length() / typical;
	return ratio / ( ratio + 0.2f );
}

void Window::CreateProgressDialog()
{
	*m_compileTimer = Plat_FloatTime();
	m_failed = m_compileCanceled = false;
	m_errorCode = 0;
	m_failedProcess = QString();
	QApplication::setOverrideCursor( Qt::WaitCursor );
}

void Window::DestroyProgressDialog() { QApplication::restoreOverrideCursor(); }

void Window::CreateProcess( QProcess **process, const QString &program, const QStringList &args,
	const QString &directory, const char * )
{
	*process = new QProcess( nullptr );
	( *process )->setWorkingDirectory( directory );
	( *process )->start( program, args );
}

void Window::DestroyProcess( QProcess **process, const char *name, int status )
{
	if ( !*process )
		return;
	static ConVarRef developer( "developer", false );
	if ( status || developer.GetInt() > 0 )
	{
		Warning( "\n%s %s.\n\n", name, status ? "failed" : "succeeded" );
		CSplitString lines( ( *process )->readAllStandardOutput().Get(), "\n" );
		for ( int i = 0; i < lines.Count(); ++i )
			Warning( "%s\n", lines[i] );
		Warning( "\n\n" );
	}
	if ( status )
	{
		m_failed = true;
		m_errorCode = status;
		m_failedProcess = QString( name );
		m_step = PUZZLE_COMPILE_NONE;
	}
	( *process )->close();
	delete *process;
	*process = nullptr;
}

void Window::CompileCanceled()
{
	Msg( "[PORTAL2 PUZZLEMAKER] Compilation canceled\n" );
	m_compileCanceled = true;
	DestroyProgressDialog();
	DestroyProcess( &m_vbsp, "", 0 );
	DestroyProcess( &m_vvis, "", 0 );
	DestroyProcess( &m_vrad, "", 0 );
	m_step = PUZZLE_COMPILE_NONE;
}

void Window::PublishToSteamFinished( int status )
{
	DestroyProcess( &m_publish, "PublishToSteam", status );
	Msg( "[PORTAL2 PUZZLEMAKER] CQP2EditorMainWindow::PublishToSteamFinished - Publish process complete\n" );
}

void Window::ExportAndCompileForPreview() { ExportAndCompileMap( PREVIEW ); }

void Window::PublishToSteam()
{
	if ( !g_ItemManager.AllItemsValid() )
	{
		EditorWarning( this, QString( "\nCannot publish to Steam.  One or more items are in an invalid state.\n" ) );
		return;
	}
	SaveChamber( false );
	ExportAndCompileMap( PUBLISH );
}

void Window::ReadOptionsFromRegistryAndApply()
{
	// QSettings in the game returns its defaults. The "/home" fallback
	// resolves to the current game directory in this Win32 build.
	const QString current = QDir::currentPath();
	PORTAL2_INSTALL_FOLDER = QDir( current.Get() ).absolutePath();
	PORTAL2_INSTALL_FOLDER += "/";
	PORTAL2_MOD_FOLDER = PORTAL2_INSTALL_FOLDER;
	PORTAL2_MOD_FOLDER += "portal2/";
	m_exportFile = PORTAL2_INSTALL_FOLDER;
	m_exportFile += exportFolder;
	m_exportFile += "preview.vmf";
	m_publishPath = QString( "" );
	m_autoSaveFrequency = 60;
	m_autoSaveEnabled = m_checkAutoSave = m_reservedSetting = true;
	reserved = 0;
	g_bAnimateMenus = true;
	m_canPlaySounds = m_showBudgetNumbers = m_budgetBarEnabled = false;
	if ( m_pViewport )
	{
		m_pViewport->SetZoomToMouseMode( 1 );
		m_pViewport->SetDiagonalNudgingEnabled( true );
		m_pViewport->SetNudgeScreenSpaceEnabled( true );
		m_pViewport->OutlineWipeSpeedChanged( 0 );
		m_pViewport->SetFull3DOutlineEnabled( true );
		m_pViewport->SetShouldDrawSelectionMeshes( false );
		m_pViewport->SetShouldDrawCaratSolidHint( true );
		m_pViewport->SetShouldDrawItemsDebugInfo( false );
	}
}

bool Window::CopyFileTo( const QString &source, const QString &destination )
{
	QFile input( source.Get() ), output( destination.Get() );
	if ( !input.open( QIODevice::ReadOnly ) || !output.open( QIODevice::WriteOnly ) )
		return false;

	// QFile::open loads the source into a binary buffer. Copy the full
	// payload, including any embedded zeros. QFile::close flushes the write.
	const int bytes = input.buffer.TellMaxPut();
	if ( bytes )
		output.buffer.Put( input.buffer.Base(), bytes );
	output.close();
	input.close();
	return true;
}

static void MissingAuthoringTools( Window *window )
{
	QString message( "\nPortal2 Authoring Tools could not be found.\n\n"
		"1. Verify that P2 Auth. Tools are installed in Steam->View->Tools\n\n"
		"2. Check install folder setting under Editor->Tools->Options\n\n(" );
	message += PORTAL2_INSTALL_FOLDER;
	message += ")\n";
	EditorWarning( window, message );
}

bool Window::SaveChamber( bool autosave )
{
	if ( autosave && m_pViewport->IsItemBeingCreated() )
		return false;

	const QString folder = GetPuzzlePath();
	if ( !folder.Length() )
	{
		MissingAuthoringTools( this );
		return false;
	}
	if ( !autosave && ( !m_puzzle.m_strPuzzleFileName.Length() || !m_puzzle.m_strPuzzleTitle.Length() ) )
	{
		SaveError();
		return false;
	}

	const CUtlString originalName( m_puzzle.m_strPuzzleFileName );
	if ( autosave )
	{
		m_puzzle.m_strPuzzleFileName = folder;
		m_puzzle.m_strPuzzleFileName += autosaveName;
	}
	m_puzzle.m_uTimeStamp_Modified = _time64( nullptr );
	const QString file( m_puzzle.m_strPuzzleFileName.Get() );
	const bool saved = g_TestChamber.WriteP2CFile( file );
	if ( saved )
	{
		Msg( "[PORTAL2 PUZZLEMAKER] Saved puzzle: %s\n", file.Get() );
		if ( !autosave )
		{
			ChamberUnModified();
			UpdateRecentFileActions( file );
			g_TestChamber.MarkChamberDirty( false );
		}
		g_pPuzzleMaker->TakeScreenshotAsync( nullptr, true, autosave );
	}
	// The screenshot request reads the temporary name, even on an autosave.
	m_puzzle.m_strPuzzleFileName = originalName;
	if ( !saved )
		SaveError();
	return saved;
}

static QString TimestampName( const PuzzleFilesInfo_t &info )
{
	QString name;
	name.Format( "%lld", static_cast<long long>( info.m_uTimeStamp_Created ) );
	return name;
}

void Window::OpenChamber( const QString &file )
{
	QString autosave( puzzleFolder );
	autosave += m_puzzle.m_strSteamIDPath;
	autosave += autosaveName;
	const bool recovered = file == autosave;
	if ( !g_TestChamber.ReadP2CFile( file ) )
	{
		EditorWarning( this, QString( "File could not be read" ), "Open Fail" );
		return;
	}

	// Reading the chamber replaces its metadata. Use the loaded timestamp
	// to restore a normal filename without overwriting the recovery file.
	if ( recovered )
	{
		m_puzzle.m_strPuzzleFileName = "";
		if ( m_puzzle.m_uTimeStamp_Created )
		{
			m_puzzle.m_strPuzzleFileName = puzzleFolder;
			m_puzzle.m_strPuzzleFileName += m_puzzle.m_strSteamIDPath;
			m_puzzle.m_strPuzzleFileName += TimestampName( m_puzzle );
			m_puzzle.m_strPuzzleFileName += ".p2c";
		}
	}
	m_lastCompileTime = g_TestChamber.GetLastCompileTimeMS();
	Msg( "[PORTAL2 PUZZLEMAKER] Loaded puzzle %s\n", file.Get() );
	m_pViewport->Reset();
	if ( recovered )
	{
		g_TestChamber.MarkChamberDirty( true );
		ChamberModified();
	}
	else
	{
		ChamberUnModified();
		UpdateRecentFileActions( file );
	}
	CActionFactory::Get()->ClearData();
}

void Window::CheckForAutoSave()
{
	if ( m_autoSaveEnabled && m_checkAutoSave )
	{
		// The original startup check appends another extension to the
		// autosave name. The in-game recovery path in OpenChamber does not.
		QString path( PORTAL2_INSTALL_FOLDER );
		path += puzzleFolder;
		path += autosaveName;
		path += ".p2c";
		if ( QFile( path.Get() ).exists() )
		{
			EditorWarning( this, QString( "Autosave found and loaded." ) );
			OpenChamber( path );
		}
	}
	m_checkAutoSave = true;
	WriteOptionsToRegistry();
}

void Window::ClearAutoSaveFlag()
{
	m_checkAutoSave = false;
	QString folder( PORTAL2_MOD_FOLDER );
	folder += puzzleFolder;
	folder += m_puzzle.m_strSteamIDPath;
	char normalized[260];
	if ( folder.Length() >= sizeof( normalized ) )
		return;
	V_strncpy( normalized, folder.Get(), sizeof( normalized ) );
	V_FixSlashes( normalized, '\\' );

	QString puzzle( normalized ), image( normalized );
	puzzle += autosaveName;
	image += "autosave.jpg";
	QFile( puzzle.Get() ).remove();
	QFile( image.Get() ).remove();
}

QString Window::GetExportFileName( VMFExportType type )
{
	QString file( PORTAL2_INSTALL_FOLDER );
	file += exportFolder;
	switch ( type )
	{
	case PREVIEW: file += "preview"; break;
	case PUBLISH: file += TimestampName( m_puzzle ); break;
	case EXPORT_VMF:
		file += m_puzzle.m_strPuzzleTitle;
		file += ".vmf";
		break;
	}
	QFileInfo info( file );
	QString path( info.path() );
	path += "/";
	path += info.completeBaseName();
	return path;
}

void Window::ExportFileToVMF()
{
	m_pViewport->CancelCurrentAction();
	if ( !g_ItemManager.AllItemsValid() )
	{
		EditorWarning( this, QString( "\nCannot export.  One or more items are in an invalid state.\n" ) );
		return;
	}
	g_bIsDevPreview = false;
	m_exportFile = GetExportFileName( EXPORT_VMF );
	m_exportFile += ".vmf";
	if ( !g_TestChamber.ExportVMFFile( m_exportFile ) )
		EditorWarning( this, QString( "Couldn't save file.\n" ), "Portal 2 Puzzle Builder" );
}

void Window::closeEvent( QEvent * )
{
	if ( OKtoContinue() )
	{
		WriteOptionsToRegistry();
		WriteWindowGeometryPreferences();
	}
}

static QString WithSuffix( const QString &path, const char *suffix )
{
	QString result( path );
	result += suffix;
	return result;
}

static const char errorFile[] = "error.p2c";

static int CompileMilliseconds( const Window &window )
{
	return static_cast<int>( ( Plat_FloatTime() - *window.m_compileTimer ) * 1000.0 );
}

void Window::ExportAndCompileMap( VMFExportType type )
{
	m_exportType = type;
	const QString folder = WithSuffix( PORTAL2_INSTALL_FOLDER, exportFolder );
	if ( !QFile( folder.Get() ).exists() )
	{
		MissingAuthoringTools( this );
		return;
	}
	if ( !g_ItemManager.AllItemsValid() )
	{
		EditorWarning( this, QString( "\nCannot compile.  One or more items are in an invalid state.\n" ) );
		return;
	}

	// Keep a recovery copy until the BSP has been copied successfully.
	g_TestChamber.WriteP2CFile( WithSuffix( GetPuzzlePath(), errorFile ) );
	CreateProgressDialog();
	g_bIsDevPreview = type == PREVIEW;
	m_compilePath = GetExportFileName( type );
	const QString vmf = WithSuffix( m_compilePath, ".vmf" );
	if ( !g_TestChamber.ExportVMFFile( vmf ) )
	{
		DestroyProgressDialog();
		EditorWarning( this, QString( "VMF Export failed." ), "Simulation Failed" );
		return;
	}

	Msg( "[PORTAL2 PUZZLEMAKER] Compilation time (after export): %d (ms)\n", CompileMilliseconds( *this ) );
	m_puzzle.m_strMapFileName = WithSuffix( m_compilePath, ".bsp" );
	const QString bin = WithSuffix( PORTAL2_INSTALL_FOLDER, "bin/" );
	QStringList args;
	args.AddToTail( QString( "-entity_limit" ) );
	args.AddToTail( QString( "1750" ) );
	args.AddToTail( QString( "-game" ) );
	args.AddToTail( PORTAL2_MOD_FOLDER );
	args.AddToTail( vmf );
	CreateProcess( &m_vbsp, WithSuffix( bin, "vbsp.exe" ), args, bin, "1CompileMapVis(int)" );
	m_step = PUZZLE_COMPILE_VBSP;
}

// VBSP uses the mod directory with its trailing separator. VVIS and VRAD
// use the installation's portal2 directory and the compiled BSP instead.
static void AddBspArguments( QStringList &args, const QString &path )
{
	args.AddToTail( QString( "-game" ) );
	args.AddToTail( WithSuffix( PORTAL2_INSTALL_FOLDER, "portal2" ) );
	args.AddToTail( WithSuffix( path, ".bsp" ) );
}

static bool CanContinueCompile( Window &window, int status, const char *stage )
{
	if ( window.m_compileCanceled || status )
	{
		QApplication::restoreOverrideCursor();
		window.m_step = PUZZLE_COMPILE_NONE;
		return false;
	}
	Msg( "[PORTAL2 PUZZLEMAKER] Compilation time (after %s): %d (ms)\n", stage, CompileMilliseconds( window ) );
	return true;
}

void Window::CompileMapVis( int status )
{
	DestroyProcess( &m_vbsp, "VBSP", status );
	if ( !CanContinueCompile( *this, status, "VBSP" ) )
		return;
	const QString bin = WithSuffix( PORTAL2_INSTALL_FOLDER, "bin/" );
	QStringList args;
	AddBspArguments( args, m_compilePath );
	CreateProcess( &m_vvis, WithSuffix( bin, "vvis.exe" ), args, bin, "1CompileMapLight(int)" );
	m_step = PUZZLE_COMPILE_VVIS;
}

void Window::CompileMapLight( int status )
{
	DestroyProcess( &m_vvis, "VVIS", status );
	if ( !CanContinueCompile( *this, status, "VVIS" ) )
		return;
	const QString bin = WithSuffix( PORTAL2_INSTALL_FOLDER, "bin/" );
	QStringList args;
	args.AddToTail( QString( "-final" ) );
	args.AddToTail( QString( "-staticproppolys" ) );
	args.AddToTail( QString( "-staticproplighting" ) );
	args.AddToTail( QString( "-textureshadows" ) );
	args.AddToTail( QString( "-hdr" ) );
	AddBspArguments( args, m_compilePath );
	CreateProcess( &m_vrad, WithSuffix( bin, "vrad.exe" ), args, bin, "1CopyToGameMaps(int)" );
	m_step = PUZZLE_COMPILE_VRAD;
}

void Window::CopyToGameMaps( int status )
{
	DestroyProcess( &m_vrad, "VRAD", status );
	if ( !CanContinueCompile( *this, status, "VRAD" ) )
		return;
	const QFileInfo info( m_compilePath );
	const QString source = WithSuffix( m_compilePath, ".bsp" );
	QString target = WithSuffix( PORTAL2_MOD_FOLDER, "maps/puzzlemaker/" );
	if ( m_exportType != PREVIEW )
		target += m_puzzle.m_strSteamIDPath;
	target += info.completeBaseName();
	target += ".bsp";
	if ( !CopyFileTo( source, target ) )
	{
		QString message( "CQP2EditorMainWindow::CopyToGameMaps - could not copy (" );
		message += source;
		message += ") to (";
		message += target;
		message += ")";
		EditorWarning( this, message, "Simulation Failed" );
		return;
	}
	CompileFinished();
}

// Keep the game and the direct completion probe on the same entry point.
__declspec(noinline) void Window::CompileFinished()
{
	DestroyProgressDialog();
	m_lastCompileTime = CompileMilliseconds( *this );
	Msg( "[PORTAL2 PUZZLEMAKER] Compilation time (complete): %d (ms) %s\n", m_lastCompileTime,
		m_exportType == PREVIEW ? "...launching map!" : "...publishing map!" );
	g_TestChamber.SetLastCompileTime( m_lastCompileTime * 0.001f );
	m_step = PUZZLE_COMPILE_NONE;
	const QString recovery = WithSuffix( GetPuzzlePath(), errorFile );
	QFile( recovery.Get() ).remove();
	if ( m_compileCanceled )
		return;

	g_TestChamber.SetHasPreviewed( true );
	g_TestChamber.MarkPreviewDirty( false );
	if ( m_exportType != PREVIEW )
		g_PuzzleMaker.ClientCmd( "puzzlemaker_request_publish" );
	else if ( m_puzzle.m_bIsCoop == g_pPuzzleMaker->IsInCoopSession() )
		g_PuzzleMaker.ClientCmd( "puzzlemaker_show 0; changelevel puzzlemaker/preview" );
	else
		g_PuzzleMaker.ClientCmd( m_puzzle.m_bIsCoop ?
			"puzzlemaker_show 0; puzzlemaker_switch_session puzzlemaker/preview mp" :
			"puzzlemaker_show 0; puzzlemaker_switch_session puzzlemaker/preview sp" );
}

void Window::LaunchPublishTool()
{
	const QString folder = WithSuffix( PORTAL2_INSTALL_FOLDER, "portal2_dlc2/screenshots/" );
	if ( !QFile( folder.Get() ).exists() && !QDir( "." ).mkpath( folder ) )
	{
		QString message( "\nPlease ensure that " );
		message += folder;
		message += " exists";
		EditorWarning( this, message, "Unable to take screenshot" );
		return;
	}

	const QFileInfo info( QString( m_puzzle.m_strPuzzleTitle.Get() ) );
	QString image( folder );
	image += info.completeBaseName();
	image += ".jpg";
	if ( !m_pViewport->ScreenCapture( image ) )
	{
		EditorWarning( this, QString( "\nUnknown error..." ), "Unable to take screenshot" );
		return;
	}
	Msg( "[PORTAL2 PUZZLEMAKER] Took screenshot: %s\n", image.Get() );
	QString map = WithSuffix( PORTAL2_INSTALL_FOLDER, "portal2/maps/" );
	map += info.completeBaseName();
	map += ".bsp";
	const QString bin = WithSuffix( PORTAL2_INSTALL_FOLDER, "bin/" );
	QStringList args;
	args.AddToTail( QString( "-map" ) );
	args.AddToTail( map );
	args.AddToTail( QString( "-preview" ) );
	args.AddToTail( image );
	CreateProcess( &m_publish, WithSuffix( bin, "p2map_publish.exe" ), args, bin, "1PublishToSteamFinished( int )" );
}

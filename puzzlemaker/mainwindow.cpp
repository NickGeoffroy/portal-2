#include "editorclient.h"
#include "itemVMFExport.h"
#include "editorfiles.h"
#include "editorprocess.h"
#include "keybindings.h"
#include "filesystem.h"
#include "tier1/strtools.h"
#include "vstdlib/iprocessutils.h"

// Keep the original initialization order. The chamber constructor belongs to
// the data model, and the factory must be destroyed before the chamber.
double g_flDeltaTime, g_flCurTime;
bool g_bIsDevPreview = true;
QString PORTAL2_INSTALL_FOLDER, PORTAL2_MOD_FOLDER;
CVoxelTestChamber g_TestChamber;
CEditorItemFactory g_ItemManager;

static_assert( offsetof( CVoxelTestChamber, chamberItems ) == 0x48 &&
	offsetof( CVoxelTestChamber, markedVoxels ) == 0x41345c &&
	offsetof( CVoxelTestChamber, additionalFaces ) == 0x413470, "Win32 chamber containers" );

CVoxelTestChamber::~CVoxelTestChamber()
{
	additionalFaces.Purge();
	markedVoxels.Purge();
	for ( int x = GridSize - 1; x >= 0; --x )
		for ( int y = GridSize - 1; y >= 0; --y )
			for ( int z = GridSize - 1; z >= 0; --z )
				delete m_extraVoxelData[x][y][z].entries;
}

CQP2EditorMainWindow *GetMainWindow()
{
	return g_PuzzleMaker.GetMainWindow();
}

CQP2EditorMainWindow::CQP2EditorMainWindow( QWidget * ) :
	width( 640 ), height( 480 ), m_modified( false ), m_pViewport( nullptr ),
	m_failed( false ), m_errorCode( 0 ), m_lastCompileTime( 0 ),
	m_vbsp( nullptr ), m_vvis( nullptr ), m_vrad( nullptr ), m_publish( nullptr )
{
	ResetPuzzleData();
	KeyBindings_Initialize();
	// Establish the game paths before loading items, then apply viewport settings.
	ReadOptionsFromRegistryAndApply();
	g_ItemManager.Init();
	m_pViewport = new CQP2EditorViewport( nullptr );
	ReadOptionsFromRegistryAndApply();
	m_modified = false;
	m_compileTimer = new double( -1.0 );
	m_exportFile = PORTAL2_INSTALL_FOLDER;
	m_exportFile += "sdk_content/maps/preview.vmf";
	m_step = PUZZLE_COMPILE_NONE;
	Initialize();
}

using Window = CQP2EditorMainWindow;
static_assert( offsetof( Window, m_puzzle ) == 0x18 &&
	offsetof( PuzzleFilesInfo_t, m_uTimeStamp_Created ) == 0x60 &&
	offsetof( PuzzleFilesInfo_t, m_bIsCoop ) == 0x78, "Win32 puzzle metadata" );
void Window::SetPuzzleTitle( const QString &value )
{
	m_puzzle.m_strPuzzleTitle = value;
	UpdateWindowTitle();
}
void Window::SetPuzzleDescription( const QString &value ) { m_puzzle.m_strDescription = value; }
void Window::SetPuzzleFileName( const QString &value ) { m_puzzle.m_strPuzzleFileName = value; }
void Window::SetMapFileName( const QString &value ) { m_puzzle.m_strMapFileName = value; }
void Window::SetScreenShotName( const QString &value ) { m_puzzle.m_strScreenshotFileName = value; }
void Window::SetSteamIDPath( const QString &value ) { m_puzzle.m_strSteamIDPath = value; }
void Window::SetTimeStampCreated( uint64 value ) { m_puzzle.m_uTimeStamp_Created = value; }
void Window::SetTimeStampModified( uint64 value ) { m_puzzle.m_uTimeStamp_Modified = value; }
void Window::SetPuzzleFileID( unsigned value ) { m_puzzle.m_uFileID = value; }
void Window::SetPuzzleCoopState( bool value ) { m_puzzle.m_bIsCoop = value; }

using Viewport = CQP2EditorViewport;
static_assert( offsetof( Viewport, m_zoomToMouseMode ) == 0x3a8 &&
	offsetof( Viewport, m_diagonalNudge ) == 0x3ac &&
	offsetof( Viewport, m_screenSpaceNudge ) == 0x3ad &&
	offsetof( Viewport, m_outlineWipeSpeed ) == 0x3b0 &&
	offsetof( Viewport, m_fullOutline ) == 0x3b4 &&
	offsetof( Viewport, m_caratSolidHint ) == 0x3c0 &&
	offsetof( Viewport, m_selectionMeshes ) == 0x3c1 &&
	offsetof( Viewport, m_itemDebugInfo ) == 0x3c2, "Win32 viewport preferences" );
int Viewport::GetZoomToMouseMode() { return m_zoomToMouseMode; }
void Viewport::SetZoomToMouseMode( int value ) { m_zoomToMouseMode = value; }
void Viewport::OutlineWipeSpeedChanged( int value ) { m_outlineWipeSpeed = value; }
void Viewport::SetShouldDrawSelectionMeshes( bool value ) { m_selectionMeshes = value; }
void Viewport::SetDiagonalNudgingEnabled( bool value ) { m_diagonalNudge = value; }
void Viewport::SetNudgeScreenSpaceEnabled( bool value ) { m_screenSpaceNudge = value; }
void Viewport::SetFull3DOutlineEnabled( bool value ) { m_fullOutline = value; }
void Viewport::SetShouldDrawCaratSolidHint( bool value ) { m_caratSolidHint = value; }
void Viewport::SetShouldDrawItemsDebugInfo( bool value ) { m_itemDebugInfo = value; }

QFileInfo::QFileInfo( const QString &name )
{
	char buffer[1024] = {};
	g_pFullFileSystem->RelativePathToFullPath( name.Get(), "GAME", buffer, sizeof( buffer ) );
	m_fullPath = QString( buffer );
	V_ExtractFilePath( m_fullPath.Get(), buffer, sizeof( buffer ) );
	V_StripTrailingSlash( buffer );
	m_path = QString( buffer );
	V_FileBase( m_fullPath.Get(), buffer, sizeof( buffer ) );
	m_base = QString( buffer );
	m_extension = QString( V_GetFileExtension( m_fullPath.Get() ) );
	// The Win32 editor keeps the dot even when the extension is empty.
	m_fileName = m_base;
	m_fileName += ".";
	m_fileName += m_extension;
}

QFileInfo::~QFileInfo() = default;
const QString &QFileInfo::path() const { return m_path; }
const QString &QFileInfo::fileName() const { return m_fileName; }
const QString &QFileInfo::completeBaseName() const { return m_base; }

bool QFile::exists() const
{
	CUtlString path( name );
	path.StripTrailingSlash();
	return g_pFullFileSystem->FileExists( path.Get() );
}

bool QFile::remove()
{
	if ( !exists() ) return false;
	close();
	g_pFullFileSystem->RemoveFile( name.Get() );
	return true;
}

static QString CleanPath( char *path )
{
	V_StripTrailingSlash( path );
	V_FixSlashes( path, '/' );
	return QString( path );
}

QDir::QDir( const char *path )
{
	char buffer[1024];
	V_strncpy( buffer, path, sizeof( buffer ) );
	name = CleanPath( buffer );
}

QString QDir::currentPath()
{
	char path[1024];
	V_GetCurrentDirectory( path, sizeof( path ) );
	return CleanPath( path );
}

QString QDir::absolutePath()
{
	char path[1024];
	V_MakeAbsolutePath( path, sizeof( path ), name.Get() );
	return CleanPath( path );
}

bool QDir::mkpath( const QString &path )
{
	g_pFullFileSystem->CreateDirHierarchy( path.Get() );
	return QFile( path.Get() ).exists();
}

void QMessageBox::warning( QWidget *, const QString &title, const QString &message,
	StandardButtons, StandardButtons )
{
	Warning( "[PORTAL2 PUZZLEMAKER] (%s) (%s)\n",
		title.Replace( '\n', ' ' ).Get(), message.Replace( '\n', ' ' ).Get() );
}

QProcess::QProcess( QWidget * ) : m_process( nullptr ), m_exitCode( 0 ) {}
QProcess::~QProcess() { close(); }
void QProcess::setWorkingDirectory( const QString &path ) { m_directory = path; }

void QProcess::AddArgument( const CUtlString &argument )
{
	if ( m_arguments.Length() ) m_arguments += " ";
	const bool quote = V_strstr( argument.Get(), " " ) && !V_strstr( argument.Get(), "\"" );
	if ( quote ) m_arguments += "\"";
	m_arguments += argument;
	if ( quote ) m_arguments += "\"";
}

void QProcess::start( const QString &program, const QStringList &arguments )
{
	AddArgument( program );
	for ( int i = 0; i < arguments.Count(); ++i )
		AddArgument( arguments[i] );

	m_process = g_pProcessUtils->StartProcess( m_arguments.Get(),
		STARTPROCESS_CONNECTSTDPIPES | STARTPROCESS_FATPIPES, m_directory.Get() );
	if ( !m_process )
	{
		m_stderr = QString( "Failed to start process (" );
		m_stderr += m_arguments;
		m_stderr += ") with working dir (";
		m_stderr += m_directory;
		m_stderr += ")";
		m_exitCode = -1;
	}
}

void QProcess::DrainPipes()
{
	if ( !m_process ) return;
	CUtlString text;
	if ( IPipeRead *out = m_process->GetStdout() )
	{
		out->ReadAvailable( text );
		m_stdout += text;
	}
	if ( IPipeRead *err = m_process->GetStderr() )
	{
		err->ReadAvailable( text );
		m_stderr += text;
	}
}

QProcess::ProcessState QProcess::state()
{
	DrainPipes();
	// close() drains once more for output that arrived during IsComplete().
	if ( m_process && m_process->IsComplete() ) close();
	return m_process ? Running : NotRunning;
}

int QProcess::exitCode() { return m_exitCode; }

void QProcess::close()
{
	if ( !m_process ) return;
	DrainPipes();
	m_exitCode = m_process->GetExitCode();
	m_process->Abort();
	m_process->Release();
	m_process = nullptr;
}

QString QProcess::readAllStandardOutput()
{
	DrainPipes();
	return QString( ( m_stdout + "\n\n" + m_stderr.Get() ).Get() );
}

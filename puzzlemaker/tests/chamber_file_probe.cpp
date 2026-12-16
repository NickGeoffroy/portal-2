#include "../chamberpuzzle.h"
#include "../save_versioning.h"
#include "filesystem_passthru.h"
#define CHAMBER_LIFETIME_FIXTURE
#include "chamber_fixture.h"

static int checks, failures, cursorDepth, loads;
static void Check( bool ok, int line )
{
	++checks;
	if ( !ok && ++failures <= 8 ) printf( "Chamber file mismatch at line %d\n", line );
}
#define CHECK( value ) Check( ( value ), __LINE__ )

class Capture : public CFileSystemPassThru
{
public:
	char bytes[256 * 1024];
	int count;
	bool reject, rejectRead;
	bool ReadFile( const char *, const char *, CUtlBuffer &out, int, int, FSAllocFunc_t ) override
	{
		if ( rejectRead ) return false;
		out.Put( bytes, count );
		return true;
	}
	FileHandle_t Open( const char *, const char *, const char * ) override
	{
		count = 0;
		return reject ? FILESYSTEM_INVALID_HANDLE : reinterpret_cast<FileHandle_t>( this );
	}
	int Write( const void *input, int n, FileHandle_t ) override
	{
		if ( n < 0 || n >= int( sizeof( bytes ) ) - count ) abort();
		memcpy( bytes + count, input, n );
		count += n;
		return n;
	}
	void Close( FileHandle_t ) override { bytes[count] = 0; }
	long GetFileTime( const char *, const char *id ) override { CHECK( !strcmp( id, "MOD" ) ); return 123; }
};
static Capture capture;
class ICvar;
ICvar *g_pCVar = nullptr;
IFileSystem *g_pFullFileSystem = &capture;
CEditorItemFactory g_ItemManager;
using Window = CQP2EditorMainWindow;
static Window window;
Window *GetMainWindow() { return &window; }
CQP2EditorViewport *GetViewport() { return nullptr; }
void CQP2EditorViewport::MarkVoxelDataDirty() { abort(); }
void Window::ChamberModified() { abort(); }
void Window::closeEvent( QEvent * ) { abort(); }
const PuzzleFilesInfo_t &Window::GetPuzzleInfo() const { return m_puzzle; }
void Window::SetPuzzleTitle( const QString &s ) { m_puzzle.m_strPuzzleTitle = s; }
void Window::SetPuzzleDescription( const QString &s ) { m_puzzle.m_strDescription = s; }
void Window::SetTimeStampCreated( uint64 t ) { m_puzzle.m_uTimeStamp_Created = t; }
void Window::SetTimeStampModified( uint64 t ) { m_puzzle.m_uTimeStamp_Modified = t; }
void Window::SetPuzzleFileID( unsigned id ) { m_puzzle.m_uFileID = id; }
void Window::SetPuzzleCoopState( bool coop ) { m_puzzle.m_bIsCoop = coop; }
void QApplication::setOverrideCursor( Qt::CursorShape shape ) { CHECK( shape == Qt::WaitCursor ); ++cursorDepth; }
void QApplication::restoreOverrideCursor() { CHECK( --cursorDepth == 0 ); }
void CVoxelTestChamber::InitializeEmpty() { memset( voxels, 0, sizeof( voxels ) ); }
void CEditorItemFactory::WriteDataToKeyValues( CKeyValues *root ) { root->SetInt( "Marker", 42 ); }
void CEditorItemFactory::ReadDataFromKeyValues( CKeyValues *root ) { CHECK( root->GetInt( "Marker" ) == 42 ); ++loads; }
void UpdateSaveFileVersionInternal( CKeyValues *, const QString & ) {}

// Feed invalid serialized files through the same file reader as valid puzzles.
static void RejectLoads( CVoxelTestChamber &c, const QString &path )
{
	capture.rejectRead = true;
	CHECK( !c.ReadP2CFile( path ) );
	capture.rejectRead = false;
	CHECK( c.m_chamberDirty && window.m_puzzle.m_strPuzzleTitle == "Unsaved" && c.voxels[1][0][0].m_bSolid );
	const QString original( capture.bytes );
	for ( int scenario = 2; scenario <= 9; ++scenario )
	{
		auto *root = new CKeyValues( "portal2_puzzle" );
		KeyValues::AutoDelete cleanup( root );
		root->UsesEscapeSequences( true );
		CHECK( root->LoadFromBuffer( path.Get(), original.Get() ) );
		switch ( scenario )
		{
		case 2: root->SetInt( "AppID", 1 ); break;
		case 3: root->SetInt( "Version", 15 ); break;
		case 4: root->SetString( "ChamberSize", "26 2 1" ); break;
		case 5: root->SetString( "ChamberSize", "1 -1 1" ); break;
		case 6: root->SetString( "Voxels/Solid/Z0/Y0", "f0" ); break;
		case 7: root->SetString( "Voxels/Portal2/Z1/Y2", "f010x" ); break;
		case 8: root->SetString( "Voxels/Portal1/Z0/Y1", "f00000" ); break;
		case 9: root->SetString( "Voxels/Portal0/Z1/Y0", "a0101" ); break;
		}
		CHECK( root->SaveToFile( path.Get() ) );
		CHECK( !c.ReadP2CFile( path ) );
		CHECK( c.m_chamberDirty && window.m_puzzle.m_strPuzzleTitle == "Unsaved" && c.voxels[1][0][0].m_bSolid );
	}
}

int main()
{
	auto &c = g_TestChamber;
	CHECK( c.m_ivChamberSize == IntVector3D( 8, 6, 4 ) && !c.m_lastCompileTime );
	const QString path( "test.p2c" );
	auto &info = window.m_puzzle;
	const int sizes[] = { 25, 3 };
	for ( int size : sizes )
	{
		const IntVector3D dims( size, size-1, size-2 );
		c.m_ivChamberSize = dims;
		c.m_lastCompileTime = 7.5f;
		c.m_previewDirty = true;
		info.m_strPuzzleTitle = "Boundary";
		info.m_strDescription = "Saved\n\"test\"";
		info.m_uTimeStamp_Created = 0;
		info.m_uTimeStamp_Modified = 0x100000005ull;
		info.m_uFileID = 101;
		info.m_bIsCoop = true;
		for ( int pass = 0; pass < 2; ++pass )
		{
			for ( int x = 0; x <= dims.x(); ++x )
				for ( int y = 0; y <= dims.y(); ++y )
					for ( int z = 0; z <= dims.z(); ++z )
					{
						int bits = ( 3*x + 5*y + 7*z ) % 16;
						auto &cell = c.voxels[x][y][z];
						if ( !pass )
						{
							cell.m_bSolid = bits & 1;
							for ( int i = 0; i < 3; ++i ) cell.portalable[i] = ( bits >> ( i+1 ) ) & 1;
						}
						else
						{
							CHECK( cell.m_bSolid == bool( bits & 1 ) );
							for ( int i = 0; i < 3; ++i ) CHECK( cell.portalable[i] == bool( bits & ( 2 << i ) ) );
						}
					}
			if ( pass ) break;
			CHECK( c.WriteP2CFile( path ) && capture.count > 0 );
			c.InitializeEmpty();
			c.m_ivChamberSize.Init( 1, 1, 1 );
			c.m_lastCompileTime = 0;
			c.m_previewDirty = false;
			info = PuzzleFilesInfo_t{};
			CHECK( c.ReadP2CFile( path ) && c.m_ivChamberSize == dims );
			CHECK( info.m_strPuzzleTitle == "Boundary" && info.m_strDescription == "Saved\n\"test\"" );
			CHECK( info.m_uTimeStamp_Created == 123 && info.m_uTimeStamp_Modified == 0x100000005ull );
			CHECK( info.m_bIsCoop && info.m_uFileID == 101 && c.m_lastCompileTime == 7.5f && c.m_previewDirty );
		}
	}
	c.m_chamberDirty = true;
	info.m_strPuzzleTitle = "Unsaved";
	RejectLoads( c, path );
	capture.reject = true;
	CHECK( !c.WriteP2CFile( path ) && !cursorDepth && loads == 2 );
	printf( "Chamber file checks %d, failures %d\n", checks, failures );
	return failures != 0;
}

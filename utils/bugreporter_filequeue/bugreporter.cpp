//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//
//#define PROTECTED_THINGS_DISABLE
#undef PROTECT_FILEIO_FUNCTIONS
#undef fopen
#ifdef WIN32
#include <winsock2.h>
#pragma comment( lib, "ws2_32.lib" )
#endif
#include "winlite.h"
#include <errno.h>
#include <time.h>
#ifdef WIN32
#include <io.h>
#include <direct.h>
#else
#include <sys/stat.h>
#define _stat stat
#endif
#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "basetypes.h"

#include "utlvector.h"
#include "utlsymbol.h"
#include "utldict.h"
#include "utlbuffer.h"
#include "utlstring.h"

#include "bugreporter/bugreporter.h"
#include "filesystem.h"
#include "KeyValues.h"
#include "vstdlib/random.h"

#ifdef WIN32
#define BUGSUB_CONFIG "\\\\bugbait.valvesoftware.com\\bugsub\\config.txt"
#else
#ifdef OSX
#define BUGSUB_CONFIG "/Volumes/bugsub/config.txt"
#define BUGSUB_MOUNT "/Volumes/bugsub"
#define BUGSUB_MOUNT_COMMAND "mount_smbfs //guest:@bugbait.valvesoftware.com/bugsub "  BUGSUB_MOUNT
#else
// We can't do sudo here, so we rely on /etc/fstab being setup for '/mnt/bugsub'. See comment in CBugReporter::Init().
#define BUGSUB_CONFIG "/mnt/bugsub/config.txt"
#define BUGSUB_MOUNT "/mnt/bugsub"
#define BUGSUB_MOUNT_COMMAND "mount /mnt/bugsub"
#endif
#define BUGSUB_UNMOUNT_COMMAND "umount "  BUGSUB_MOUNT
#endif

class CBugReporter *g_bugreporter = NULL;

class CBug
{
public:
	CBug()
	{
		Clear();
	}

	void Clear()
	{
		Q_memset( title, 0, sizeof( title ) );
		Q_memset( desc, 0, sizeof( desc ) );
		Q_memset( submitter, 0, sizeof( submitter ) );
		Q_memset( owner, 0, sizeof( owner ) );
		Q_memset( severity, 0, sizeof( severity ) );
		Q_memset( priority, 0, sizeof( priority ) );
		Q_memset( area, 0, sizeof( area ) );
		Q_memset( mapnumber, 0, sizeof( mapnumber) );
		Q_memset( reporttype, 0, sizeof( reporttype ) );
		Q_memset( level, 0, sizeof( level ) );
		Q_memset( build, 0, sizeof( build ) );
		Q_memset( position, 0, sizeof( position ) );
		Q_memset( orientation, 0, sizeof( orientation ) );
		Q_memset( screenshot_unc, 0, sizeof( screenshot_unc ) );
		Q_memset( savegame_unc, 0, sizeof( savegame_unc ) );
		Q_memset( bsp_unc, 0, sizeof( bsp_unc ) );
		Q_memset( vmf_unc, 0, sizeof( vmf_unc ) );
		Q_memset( driverinfo, 0, sizeof( driverinfo ) );
		Q_memset( misc, 0, sizeof( misc ) );

		consoleHistory.Clear();
		includedfiles.Purge();
	}

	char			title[ 256 ];
	char			desc[ 8192 ];
	char			owner[ 256 ];
	char			submitter[ 256 ];
	char			severity[ 256 ];
	char			priority[ 256 ];
	char			area[ 256 ];
	char			mapnumber[ 256 ];
	char			reporttype[ 256 ];
	char			level[ 256 ];
	char			build[ 256 ];
	char			position[ 256 ];
	char			orientation[ 256 ];
	char			screenshot_unc[ 256 ];
	char			savegame_unc[ 256 ];
	char			bsp_unc[ 256 ];
	char			vmf_unc[ 256 ];
	char			driverinfo[ 2048 ];
	char			misc[ 1024 ];

	CUtlString consoleHistory;

	struct incfile
	{
		char name[ 256 ];
	};

	CUtlVector< incfile >	includedfiles;
};

class CBugReporter : public IBugReporter
{
public:

	CBugReporter();
	virtual ~CBugReporter();

	// Initialize and login with default username/password for this computer (from resource/bugreporter.res)
	virtual bool		Init( CreateInterfaceFn engineFactory );
	virtual void		Shutdown();

	virtual bool		IsPublicUI() { return false; }

	virtual char const	*GetUserName();
	virtual char const	*GetUserDisplayName();

	virtual int			GetNameCount();
	virtual char const	*GetName( int index );

	virtual int			GetDisplayNameCount();
	virtual char const  *GetDisplayName( int index );
	virtual char const  *GetUserName( int index );

	virtual char const	*GetDisplayNameForUserName( char const *username );
	virtual char const  *GetUserNameForDisplayName( char const *display );
	virtual char const  *GetAreaMapForArea( char const * area);

	virtual int			GetSeverityCount();
	virtual char const	*GetSeverity( int index );

	virtual int			GetPriorityCount();
	virtual char const	*GetPriority( int index );

	virtual int			GetAreaCount();
	virtual char const	*GetArea( int index );

	virtual int			GetAreaMapCount();
	virtual char const	*GetAreaMap( int index );

	virtual int			GetMapNumberCount();
	virtual char const	*GetMapNumber( int index );

	virtual int			GetReportTypeCount();
	virtual char const	*GetReportType( int index );

	virtual char const *GetRepositoryURL( void );
	virtual char const *GetSubmissionURL( void );

	virtual int			GetLevelCount(int area);
	virtual char const	*GetLevel(int area, int index );
	virtual int			GetLevelOwnerCount( int area );
	virtual char const	*GetLevelOwner( int area, int index );

// Submission API
	virtual void		StartNewBugReport();
	virtual void		CancelNewBugReport();
	virtual bool		CommitBugReport( int& bugSubmissionId );

	virtual void		SetTitle( char const *title );
	virtual void		SetDescription( char const *description );
	virtual void		SetConsoleHistory( char const *pchText );

	// NULL for current user
	virtual void		SetSubmitter( char const *username = 0 );
	virtual void		SetOwner( char const *username );
	virtual void		SetSeverity( char const *severity );
	virtual void		SetPriority( char const *priority );
	virtual void		SetArea( char const *area );
	virtual void		SetMapNumber ( char const *mapnumber );
	virtual void		SetReportType( char const *reporttype );

	virtual void		SetLevel( char const *levelnamne );
	virtual void		SetPosition( char const *position );
	virtual void		SetOrientation( char const *pitch_yaw_roll );
	virtual void		SetBuildNumber( char const *build_num );

	virtual void		SetScreenShot( char const *screenshot_unc_address );
	virtual void		SetSaveGame( char const *savegame_unc_address );

	virtual void		SetBSPName( char const *bsp_unc_address );
	virtual void		SetVMFName( char const *vmf_unc_address );

	virtual void		AddIncludedFile( char const *filename );
	virtual void		ResetIncludedFiles();

	virtual void		SetZipAttachmentName( char const *zipfilename ) {} // only used by public bug reporter

	virtual void		SetDriverInfo( char const *info );

	virtual void		SetMiscInfo( char const *info );

	// These are stubbed here, but are used by the public version...
	virtual void		SetCSERAddress( const struct netadr_s& adr ) {}
	virtual void		SetExeName( char const *exename ) {}
	virtual void		SetGameDirectory( char const *pchGamedir ) {}
	virtual void		SetRAM( int ram ) {}
	virtual void		SetCPU( int cpu ) {}
	virtual void		SetProcessor( char const *processor ) {}
	virtual void		SetDXVersion( unsigned int high, unsigned int low, unsigned int vendor, unsigned int device ) {}
	virtual void		SetOSVersion( char const *osversion ) {}
	virtual void		SetSteamUserID( void *steamid, int idsize ) {};

private:

	void				PopulateLists();
	KeyValues			*GetLevelOwnerEntry( int area, int index );
	bool				PopulateChoiceList( char const *listname, CUtlVector< CUtlSymbol >& list );

	CUtlSymbolTable				m_BugStrings;

	CUtlVector< CUtlSymbol >	m_Severity;
	CUtlVector< CUtlSymbol >	m_SortedDisplayNames;
	CUtlVector< CUtlSymbol >	m_SortedUserNames;
	CUtlVector< CUtlSymbol >	m_Priority;
	CUtlVector< CUtlSymbol >	m_Area;
	CUtlVector< CUtlSymbol >	m_AreaMap;
	CUtlVector< CUtlSymbol >	m_MapNumber;
	CUtlVector< CUtlSymbol >	m_ReportType;
	CUtlVector<KeyValues *> m_LevelOwners;

	CUtlSymbol					m_UserName;

	CBug				*m_pBug;

	char						m_BugRootDirectory[512];
	KeyValues					*m_OptionsFile;

	int							m_CurrentBugID;
	char						m_CurrentBugDirectory[512];
	bool						m_bMountedBugSub;
};

CBugReporter::CBugReporter()
{
	m_pBug = NULL;
	m_CurrentBugID = 0;
	m_CurrentBugDirectory[0] = '\0';
	m_bMountedBugSub = false;
	m_OptionsFile = NULL;
	g_bugreporter = this;
}

CBugReporter::~CBugReporter()
{
	m_BugStrings.RemoveAll();
	m_Severity.Purge();
	m_SortedDisplayNames.Purge();
	m_Priority.Purge();
	m_Area.Purge();
	m_MapNumber.Purge();
	m_ReportType.Purge();
	if ( m_OptionsFile )
		m_OptionsFile->deleteThis();

	delete m_pBug;
}

#ifdef WIN32
static bool MatchesAlternateNetwork( KeyValues *pAlternate )
{
	const unsigned long network = inet_addr( pAlternate->GetString( "network" ) );
	const unsigned long mask = inet_addr( pAlternate->GetString( "netmask" ) );

	WSADATA winsock;
	if ( WSAStartup( MAKEWORD( 2, 2 ), &winsock ) != 0 )
		return false;

	bool matches = false;
	char hostname[256];
	if ( gethostname( hostname, sizeof( hostname ) ) == 0 )
	{
		hostent *pHost = gethostbyname( hostname );
		if ( pHost && pHost->h_addrtype == AF_INET &&
			pHost->h_length == sizeof( unsigned long ) && pHost->h_addr )
		{
			unsigned long address;
			Q_memcpy( &address, pHost->h_addr, sizeof( address ) );
			matches = ( address & mask ) == network;
		}
	}
	WSACleanup();
	return matches;
}
#endif

//-----------------------------------------------------------------------------
// Purpose: Initialize and login with default username/password for this computer (from resource/bugreporter.res)
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CBugReporter::Init( CreateInterfaceFn engineFactory )
{
	if ( m_OptionsFile )
		return true;

	const char *pConfigPath = BUGSUB_CONFIG;

#ifdef POSIX
	// check if we can see the config file
	struct _stat mount_info;
	if (_stat(BUGSUB_CONFIG, &mount_info))
	{
		// if not we may need to mount bugbait
		if ( _stat(BUGSUB_MOUNT, &mount_info ) )
		{
			// make the mount dir if needed
			mkdir( BUGSUB_MOUNT, S_IRWXU | S_IRWXG | S_IRWXO  );
		}

		// now run the smbmount on it
		system( BUGSUB_MOUNT_COMMAND );

#ifdef LINUX
		if( _stat( BUGSUB_CONFIG, &mount_info ) )
		{
			Color clr( 255, 100, 50, 255 );

			// The mount failed - probably because the /etc/fstab entry is missing?
			ConColorMsg( clr, "ERROR: failed to mount '" BUGSUB_MOUNT "' with '" BUGSUB_MOUNT_COMMAND "'.\n" );
			ConColorMsg( clr, "Bugsub not set up yet? Do 'sudo apt-get install smbfs', 'sudo mkdir /mnt/bugsub', and add this /etc/fstab:\n" );
			ConColorMsg( clr, "  bugbait.valvesoftware.com/bugsub /mnt/bugsub smbfs rw,user,username=guest,password=,noauto 0 0\n" );
			return false;
		}
#endif

		m_bMountedBugSub = true;
	}

#elif defined(WIN32)
	KeyValues::AutoDelete resource( "bugreporter repository" );
	if ( engineFactory )
	{
		IFileSystem *pFileSystem = static_cast<IFileSystem *>(
			engineFactory( FILESYSTEM_INTERFACE_VERSION, NULL ) );
		if ( !pFileSystem || !resource->LoadFromFile( pFileSystem, "resource/bugreporter.res" ) )
			return false;

		pConfigPath = resource->GetString( "config_file" );
		KeyValues *pAlternate = resource->FindKey( "alt_config" );
		if ( pAlternate && MatchesAlternateNetwork( pAlternate ) )
			pConfigPath = pAlternate->GetString( "config_file" );
	}
#else
#error "need to get to \\bugbait somehow"
#endif

	// open file old skool way to avoid steam filesystem restrictions
	struct _stat cfg_info;
	if (_stat(pConfigPath, &cfg_info)) {
		AssertMsg( 0, "Failed to find bugreporter options file." );
		return false;
	}

	int buf_size = (cfg_info.st_size + 1);
	char *buf = new char[buf_size];
	FILE *fp = fopen(pConfigPath, "rb");
	if (!fp) {
		AssertMsg(0, "failed to open bugreporter options file" );
		delete [] buf;
		return false;
	}

	const size_t readSize = fread( buf, 1, cfg_info.st_size, fp );
	fclose( fp );
	buf[readSize] = 0;

	KeyValues *pOptions = new KeyValues( "OptionsFile" );
	const bool loaded = readSize == cfg_info.st_size && pOptions->LoadFromBuffer( pConfigPath, buf );
	delete [] buf;
	if ( !loaded )
	{
		pOptions->deleteThis();
		AssertMsg( 0, "Failed to load bugreporter options file." );
		return false;
	}
	m_OptionsFile = pOptions;
#ifdef WIN32
	V_strncpy( m_BugRootDirectory, m_OptionsFile->GetString( "bug_directory", "." ), sizeof(m_BugRootDirectory) );
#elif defined(OSX)
	V_strncpy( m_BugRootDirectory, m_OptionsFile->GetString( "bug_directory_osx", BUGSUB_MOUNT ), sizeof(m_BugRootDirectory) );
#elif defined(LINUX)
	V_strncpy( m_BugRootDirectory, m_OptionsFile->GetString( "bug_directory_linux", BUGSUB_MOUNT ), sizeof(m_BugRootDirectory) );
#else
#error
#endif

	PopulateLists();

#ifdef WIN32
	const char *pUserName = getenv( "username" );
	IBugReporterDefaultUsername *pDefaultUser = engineFactory ?
		static_cast<IBugReporterDefaultUsername *>(
			engineFactory( INTERFACEVERSION_BUGREPORTER_DEFAULT_USER_NAME, NULL ) ) : NULL;
	if ( pDefaultUser )
	{
		const char *pOverride = pDefaultUser->GetDefaultUsername();
		if ( pOverride && pOverride[0] )
			pUserName = pOverride;
	}
	m_UserName = m_BugStrings.AddString( pUserName ? pUserName : "" );
#elif POSIX
	m_UserName = m_BugStrings.AddString(getenv( "USER" ));
#else
#error
#endif
	return true;
}

void CBugReporter::Shutdown()
{
#ifdef POSIX
	if ( m_bMountedBugSub )
	{
		system( BUGSUB_UNMOUNT_COMMAND );
		m_bMountedBugSub = false;
	}
#endif

	if ( m_OptionsFile )
	{
		m_OptionsFile->deleteThis();
		m_OptionsFile = NULL;
	}
	delete m_pBug;
	m_pBug = NULL;
	m_CurrentBugDirectory[0] = '\0';
	m_Severity.RemoveAll();
	m_SortedDisplayNames.RemoveAll();
	m_SortedUserNames.RemoveAll();
	m_Area.RemoveAll();
	m_AreaMap.RemoveAll();
	m_LevelOwners.RemoveAll();
}

char const *CBugReporter::GetUserName()
{
	return m_BugStrings.String( m_UserName );
}

char const *CBugReporter::GetUserDisplayName()
{
	return GetDisplayNameForUserName( GetUserName() );
}

int CBugReporter::GetNameCount()
{
	return GetDisplayNameCount();
}

char const *CBugReporter::GetName( int index )
{
	return GetDisplayName(index);
}

int CBugReporter::GetDisplayNameCount()
{
	return m_SortedDisplayNames.Count();
}

char const *CBugReporter::GetDisplayName( int index )
{
	if ( index < 0 || index >= (int)m_SortedDisplayNames.Count() )
		return "<<Invalid>>";

	return m_BugStrings.String( m_SortedDisplayNames[ index ] );
}

char const *CBugReporter::GetUserName( int index )
{
	if ( index < 0 || index >= (int)m_SortedUserNames.Count() )
		return "<<Invalid>>";

	return m_BugStrings.String( m_SortedUserNames[ index ] );
}

char const *CBugReporter::GetDisplayNameForUserName( char const *username )
{
	CUtlSymbol username_sym = m_BugStrings.Find(username);
	FOR_EACH_VEC(m_SortedUserNames, index) {
		if (m_SortedUserNames[index] == username_sym) {
			return GetDisplayName(index);
		}
	}
	return username;
}

char const *CBugReporter::GetUserNameForDisplayName( char const *display )
{
	CUtlSymbol display_sym = m_BugStrings.Find(display);
	FOR_EACH_VEC(m_SortedDisplayNames, index) {
		if (m_SortedDisplayNames[index] == display_sym) {
			return GetUserName(index);
		}
	}

	return display;
}

char const *CBugReporter::GetAreaMapForArea( char const *area)
{
	CUtlSymbol area_sym = m_BugStrings.Find(area);
	FOR_EACH_VEC(m_Area, index) {
		if (m_Area[index] == area_sym) {
			char const *areamap = m_BugStrings.String(m_AreaMap[index]);
			return areamap+1;
		}
	}

	return "<<Invalid>>";
}

int CBugReporter::GetSeverityCount()
{
	return m_Severity.Count() ;
}

char const *CBugReporter::GetSeverity( int index )
{
	if ( index < 0 || index >= m_Severity.Count() )
		return "<<Invalid>>";

	return m_BugStrings.String( m_Severity[ index ] );
}

int CBugReporter::GetPriorityCount()
{
	return m_Priority.Count();
}

char const *CBugReporter::GetPriority( int index )
{
	if ( index < 0 || index >= m_Priority.Count() )
		return "<<Invalid>>";

	return m_BugStrings.String( m_Priority[ index ] );
}

int CBugReporter::GetAreaCount()
{
	return m_Area.Count();
}

char const *CBugReporter::GetArea( int index )
{
	if ( index < 0 || index >= m_Area.Count() )
		return "<<Invalid>>";

	return m_BugStrings.String( m_Area[ index ] );
}

int CBugReporter::GetAreaMapCount()
{
	return m_AreaMap.Count();
}

char const *CBugReporter::GetAreaMap( int index )
{
	if ( index < 0 || index >= m_AreaMap.Count() )
		return "<<Invalid>>";

	return m_BugStrings.String( m_AreaMap[ index ] );
}

int CBugReporter::GetMapNumberCount()
{
	return m_MapNumber.Count();
}

char const *CBugReporter::GetMapNumber( int index )
{
	if ( index < 0 || index >= m_MapNumber.Count() )
		return "<<Invalid>>";

	return m_BugStrings.String( m_MapNumber[ index ] );
}

int CBugReporter::GetReportTypeCount()
{
	return m_ReportType.Count();
}

char const *CBugReporter::GetReportType( int index )
{
	if ( index < 0 || index >= m_ReportType.Count() )
		return "<<Invalid>>";

	return m_BugStrings.String( m_ReportType[ index ] );
}

char const *CBugReporter::GetRepositoryURL( void )
{
	return m_BugRootDirectory;
}

// only valid after calling CBugReporter::StartNewBugReport()
char const *CBugReporter::GetSubmissionURL( void )
{
	return m_CurrentBugDirectory;
}

int CBugReporter::GetLevelCount( int area )
{
	if ( !m_LevelOwners.IsValidIndex( area ) )
		return 0;

	int count = 0;
	for ( KeyValues *pEntry = m_LevelOwners[area]; pEntry; pEntry = pEntry->GetNextValue() )
		++count;
	return count;
}

KeyValues *CBugReporter::GetLevelOwnerEntry( int area, int index )
{
	if ( !m_LevelOwners.IsValidIndex( area ) || index < 0 )
		return NULL;

	KeyValues *pEntry = m_LevelOwners[area];
	for ( int i = 0; pEntry && i < index; ++i )
		pEntry = pEntry->GetNextValue();
	return pEntry;
}

const char *CBugReporter::GetLevel( int area, int index )
{
	KeyValues *pEntry = GetLevelOwnerEntry( area, index );
	return pEntry ? pEntry->GetName() : "";
}

int CBugReporter::GetLevelOwnerCount( int area )
{
	return GetLevelCount( area );
}

const char *CBugReporter::GetLevelOwner( int area, int index )
{
	KeyValues *pEntry = GetLevelOwnerEntry( area, index );
	return pEntry ? pEntry->GetString() : "";
}

void CBugReporter::StartNewBugReport()
{
	if ( !m_pBug )
	{
		m_pBug = new CBug();
	}
	else
	{
		m_pBug->Clear();
	}

	// Find the first available bug number by looking
	// for the next directory that doesn't exist.
	m_CurrentBugID = 0;
	struct tm t;

	do
	{
		Plat_GetLocalTime( &t );

		Q_snprintf(m_CurrentBugDirectory, sizeof(m_CurrentBugDirectory), "%s%c%04i%02i%02i-%02i%02i%02i-%s",
				   m_BugRootDirectory,
				   CORRECT_PATH_SEPARATOR,
				   t.tm_year + 1900, t.tm_mon+1, t.tm_mday,
				   t.tm_hour, t.tm_min, t.tm_sec,
				   m_BugStrings.String(m_UserName));
		if ( _mkdir( m_CurrentBugDirectory ) == 0 )
			return;
		if ( errno != EEXIST )
		{
			m_CurrentBugDirectory[0] = '\0';
			return;
		}

		// sleep for a second or two then try again
		ThreadSleep(RandomInt(1000,2000));
	} while ( 1 );
}

void CBugReporter::CancelNewBugReport()
{
	if ( !m_pBug )
		return;

	m_pBug->Clear();
	m_CurrentBugID = 0;
}

static void OutputField( CUtlBuffer &outbuf, char const *pFieldName, char const *pFieldValue )
{
	if ( pFieldValue && pFieldValue[0] )
	{
		char const *pTmpString = V_AddBackSlashesToSpecialChars( pFieldValue );
		outbuf.Printf( "%s=\"%s\"\n", pFieldName, pTmpString );
		delete[] pTmpString;
	}
}

bool CBugReporter::CommitBugReport( int& bugSubmissionId )
{
	bugSubmissionId = m_CurrentBugID;

	if ( !m_pBug || !m_CurrentBugDirectory[0] )
		return false;

	// Now create the bug descriptor file, and dump all the text keys in it
	CUtlBuffer buf(0, 0, CUtlBuffer::TEXT_BUFFER);

	OutputField( buf, "Title", m_pBug->title );
	OutputField( buf, "Owner", m_pBug->owner );
	OutputField( buf, "Submitter", m_pBug->submitter );
	OutputField( buf, "Severity", m_pBug->severity );
//	OutputField( buf, "Type", m_pBug->reporttype );
//	OutputField( buf, "Priority", m_pBug->priority );
	OutputField( buf, "Area", m_pBug->area );
	OutputField( buf, "Level", m_pBug->mapnumber );
	OutputField( buf, "Description", m_pBug->desc );

	//OutputField( buf, "Level", m_pBug->level );
	OutputField( buf, "Build", m_pBug->build );
	OutputField( buf, "Position", m_pBug->position );
	OutputField( buf, "Orientation", m_pBug->orientation );

	OutputField( buf, "Screenshot", m_pBug->screenshot_unc );
	OutputField( buf, "Savegame", m_pBug->savegame_unc );
	OutputField( buf, "Bsp", m_pBug->bsp_unc );
	OutputField( buf, "vmf", m_pBug->vmf_unc );

// 	if ( m_pBug->includedfiles.Count() > 0 )
// 	{
// 		int c = m_pBug->includedfiles.Count();
// 		for ( int i = 0 ; i < c; ++i )
// 		{
// 			buf.Printf( "include:  %s\n", m_pBug->includedfiles[ i ].name );
// 		}
// 	}
	OutputField( buf, "DriverInfo", m_pBug->driverinfo );

	OutputField( buf, "Misc", m_pBug->misc );
	OutputField( buf, "Console", m_pBug->consoleHistory.String() );


	// Write it out to the file
	// Need to use native calls to bypass steam filesystem
	char szBugFileName[1024];
	Q_snprintf(szBugFileName, sizeof(szBugFileName), "%s%cbug.txt", m_CurrentBugDirectory, CORRECT_PATH_SEPARATOR );
	FILE *fp = fopen(szBugFileName, "wb");
	if (!fp)
		return false;

	const bool written = fprintf( fp, "%s", (const char *)buf.Base() ) >= 0;
	const bool closed = fclose( fp ) == 0;
	if ( !written || !closed )
	{
		remove( szBugFileName );
		return false;
	}

	// Clear the bug
	m_pBug->Clear();

	return true;
}

void CBugReporter::SetTitle( char const *title )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->title, title, sizeof( m_pBug->title ) );
}

void CBugReporter::SetConsoleHistory( const char *pchText )
{
	if ( m_pBug )
		m_pBug->consoleHistory.Set( pchText ? pchText : "" );
}

void CBugReporter::SetDescription( char const *description )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->desc, description, sizeof( m_pBug->desc ) );
}

void CBugReporter::SetSubmitter( char const *username /* = 0 */)
{
	if ( !username )
	{
		username = GetUserName();
	}

	Assert( m_pBug );
	Q_strncpy( m_pBug->submitter, username, sizeof( m_pBug->submitter ) );
}

void CBugReporter::SetOwner( char const *username )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->owner, username, sizeof( m_pBug->owner ) );
}

void CBugReporter::SetSeverity( char const *severity )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->severity, severity, sizeof( m_pBug->severity ) );
}

void CBugReporter::SetPriority( char const *priority )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->priority, priority, sizeof( m_pBug->priority ) );
}

void CBugReporter::SetArea( char const *area )
{
	Assert( m_pBug );
	char const *game = GetAreaMapForArea(area);
	Q_strncpy( m_pBug->area, game, sizeof( m_pBug->area ) );
}

void CBugReporter::SetMapNumber( char const *mapnumber )
{
	Assert( m_pBug);
	Q_strncpy( m_pBug->mapnumber, mapnumber, sizeof( m_pBug->mapnumber ) );
}

void CBugReporter::SetReportType( char const *reporttype )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->reporttype, reporttype, sizeof( m_pBug->reporttype ) );
}

void CBugReporter::SetLevel( char const *levelnamne )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->level, levelnamne, sizeof( m_pBug->level ) );
}

void CBugReporter::SetDriverInfo( char const *info )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->driverinfo, info, sizeof( m_pBug->driverinfo ) );
}

void CBugReporter::SetMiscInfo( char const *info )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->misc, info, sizeof( m_pBug->misc ) );
}

void CBugReporter::SetPosition( char const *position )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->position, position, sizeof( m_pBug->position ) );
}

void CBugReporter::SetOrientation( char const *pitch_yaw_roll )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->orientation, pitch_yaw_roll, sizeof( m_pBug->orientation ) );
}

void CBugReporter::SetBuildNumber( char const *build_num )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->build, build_num, sizeof( m_pBug->build ) );
}

void CBugReporter::SetScreenShot( char const *screenshot_unc_address )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->screenshot_unc, screenshot_unc_address, sizeof( m_pBug->screenshot_unc ) );
}

void CBugReporter::SetSaveGame( char const *savegame_unc_address )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->savegame_unc, savegame_unc_address, sizeof( m_pBug->savegame_unc ) );
}

void CBugReporter::SetBSPName( char const *bsp_unc_address )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->bsp_unc, bsp_unc_address, sizeof( m_pBug->bsp_unc ) );
}

void CBugReporter::SetVMFName( char const *vmf_unc_address )
{
	Assert( m_pBug );
	Q_strncpy( m_pBug->vmf_unc, vmf_unc_address, sizeof( m_pBug->vmf_unc ) );
}

void CBugReporter::AddIncludedFile( char const *filename )
{
	CBug::incfile includedfile;
	Q_strncpy( includedfile.name, filename, sizeof( includedfile.name ) );
	m_pBug->includedfiles.AddToTail( includedfile );
}

void CBugReporter::ResetIncludedFiles()
{
	m_pBug->includedfiles.Purge();
}

bool CBugReporter::PopulateChoiceList( char const *listname, CUtlVector< CUtlSymbol >& list )
{
	// Read choice lists from text file
	KeyValues *pKV = m_OptionsFile->FindKey( listname );
	if ( !pKV )
		return false;
	pKV = pKV->GetFirstSubKey();
	while ( pKV )
	{
		CUtlSymbol sym = m_BugStrings.AddString( pKV->GetName() );
		list.AddToTail( sym );

		pKV = pKV->GetNextKey();
	}

	return true;
}

void CBugReporter::PopulateLists()
{
	PopulateChoiceList( "Severity", m_Severity );

	KeyValues *pNames = m_OptionsFile->FindKey( "Names" );
	if ( pNames )
	{
		FOR_EACH_VALUE( pNames, pName )
		{
			m_SortedDisplayNames.AddToTail( m_BugStrings.AddString( pName->GetName() ) );
			m_SortedUserNames.AddToTail( m_BugStrings.AddString( pName->GetString() ) );
		}
	}

	KeyValues *pAreas = m_OptionsFile->FindKey( "Area" );
	if ( !pAreas )
		return;

	KeyValues *pOwners = m_OptionsFile->FindKey( "LevelOwners" );
	FOR_EACH_VALUE( pAreas, pArea )
	{
		const char *pGame = pArea->GetString();
		char areaMap[256];
		Q_snprintf( areaMap, sizeof( areaMap ), "@%s", pGame );
		m_Area.AddToTail( m_BugStrings.AddString( pArea->GetName() ) );
		m_AreaMap.AddToTail( m_BugStrings.AddString( areaMap ) );

		KeyValues *pAreaOwners = pOwners ? pOwners->FindKey( pGame ) : NULL;
		m_LevelOwners.AddToTail( pAreaOwners ? pAreaOwners->GetFirstValue() : NULL );
	}
}

EXPOSE_SINGLE_INTERFACE( CBugReporter, IBugReporter, INTERFACEVERSION_BUGREPORTER );

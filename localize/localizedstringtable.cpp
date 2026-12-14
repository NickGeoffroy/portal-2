//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
// $NoKeywords: $
//===========================================================================//


#pragma warning( disable: 4018 ) // '==' : signed/unsigned mismatch in rbtree
#ifdef WIN32
#include <windows.h>
#include "steam/steam_api.h"
#endif
#include <limits.h>
#include <wchar.h>

#include "filesystem.h"
#include "localize/ilocalize.h"
#include "tier0/icommandline.h"
#include "tier1/convar.h"
#include "tier1/exprevaluator.h"
#include "tier1/utlbuffer.h"
#include "tier1/utlrbtree.h"
#include "tier1/utlstring.h"
#include "tier1/utlsymbol.h"
#include "tier1/utlvector.h"
#include "UnicodeFileHelpers.h"
#include "byteswap.h"

#ifdef _X360
#include "xbox/xbox_win32stubs.h"
#endif

#include "tier0/memdbgon.h"

#define MAX_LOCALIZED_CHARS	4096

//-----------------------------------------------------------------------------
//
// Internal implementation
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Purpose: Maps token names to localized unicode strings
//-----------------------------------------------------------------------------
class CLocalizedStringTable : public CBaseAppSystem<ILocalize>
{
public:
	CLocalizedStringTable();
	~CLocalizedStringTable();

	bool Connect( CreateInterfaceFn factory );
	void Disconnect();
	void Shutdown() { RemoveAll(); }
	AppSystemTier_t GetTier() { return APP_SYSTEM_TIER2; }

	const wchar_t *FindSafe( const char *pName );
	int ConvertANSIToUnicode( const char *pAnsi, wchar_t *pUnicode, int unicodeBytes );
	int ConvertUnicodeToANSI( const wchar_t *pUnicode, char *pAnsi, int ansiBytes );
	void SetTextQuery( ILocalizeTextQuery *pQuery ) { m_pTextQuery = pQuery; }
	void InstallChangeCallback( ILocalizationChangeCallback *pCallback );
	void RemoveChangeCallback( ILocalizationChangeCallback *pCallback );
	wchar_t *GetAsianFrequencySequence( const char *pLanguage );

protected:
	void ConstructStringVArgsInternal( char *pOutput, int outputBytes, const char *pFormat, int count, va_list args );
	void ConstructStringVArgsInternal( wchar_t *pOutput, int outputBytes, const wchar_t *pFormat, int count, va_list args );
	void ConstructStringKeyValuesInternal( char *pOutput, int outputBytes, const char *pFormat, KeyValues *pVariables );
	void ConstructStringKeyValuesInternal( wchar_t *pOutput, int outputBytes, const wchar_t *pFormat, KeyValues *pVariables );

public:

	// adds the contents of a file to the localization table
	virtual bool AddFile( const char *fileName, const char *pPathID, bool bIncludeFallbackSearchPaths );

	// saves the entire contents of the token tree to the file
	bool SaveToFile( const char *fileName );

	// adds a single name/unicode string pair to the table
	void AddString(const char *tokenName, wchar_t *unicodeString, const char *fileName);

	// Finds the localized text for pName
	wchar_t *Find(const char *pName);

	// finds the index of a token by token name
	LocalizeStringIndex_t FindIndex(const char *pName);

	// Remove all strings in the table.
	void RemoveAll();

	// iteration functions
	LocalizeStringIndex_t GetFirstStringIndex();

	// returns the next index, or LOCALIZE_INVALID_STRING_INDEX if no more strings available
	LocalizeStringIndex_t GetNextStringIndex(LocalizeStringIndex_t index);

	// gets the values from the index
	const char *GetNameByIndex(LocalizeStringIndex_t index);
	wchar_t *GetValueByIndex(LocalizeStringIndex_t index);
	const char *GetFileNameByIndex(LocalizeStringIndex_t index);

	// sets the value in the index
	// has bad memory characteristics, should only be used in the editor
	void SetValueByIndex(LocalizeStringIndex_t index, wchar_t *newValue);

	// iterates the filenames
	int GetLocalizationFileCount();
	const char *GetLocalizationFileName(int index);

	// returns whether a file has already been loaded
	bool LocalizationFileIsLoaded( const char *name );

	const char *FindAsUTF8( const char *pchTokenName );

	virtual void ConstructString(wchar_t *unicodeOutput, int unicodeBufferSizeInBytes, const char *tokenName, KeyValues *localizationVariables);
	virtual void ConstructString(wchar_t *unicodeOutput, int unicodeBufferSizeInBytes, LocalizeStringIndex_t unlocalizedTextSymbol, KeyValues *localizationVariables);

private:
	// for development only, reloads localization files
	virtual void ReloadLocalizationFiles( );

	bool AddAllLanguageFiles( const char *baseFileName );
	void NotifyChangeCallbacks();

	ILocalizeTextQuery *m_pTextQuery;
	CUtlVector<ILocalizationChangeCallback *> m_ChangeCallbacks;
	CUtlVector<wchar_t> m_AsianFrequency;

	void BuildFastValueLookup();
	void DiscardFastValueLookup();
	int FindExistingValueIndex( const wchar_t *value );

	char m_szLanguage[64];
	bool m_bUseOnlyLongestLanguageString;

	struct localizedstring_t
	{
		LocalizeStringIndex_t nameIndex;
		// nameIndex == LOCALIZE_INVALID_STRING_INDEX is used only for searches and implies
		// that pszValueString will be used from union fields.
		union
		{
			LocalizeStringIndex_t valueIndex;		// Used when nameIndex != LOCALIZE_INVALID_STRING_INDEX
			char const * pszValueString;	// Used only if nameIndex == LOCALIZE_INVALID_STRING_INDEX
		};
		CUtlSymbol filename;
	};

	// Stores the symbol lookup
	CUtlRBTree<localizedstring_t, LocalizeStringIndex_t> m_Lookup;

	// stores the string data
	CUtlVector<char> m_Names;
	CUtlVector<wchar_t> m_Values;
	CUtlSymbol m_CurrentFile;

	struct LocalizationFileInfo_t
	{
		CUtlSymbol	symName;
		CUtlSymbol	symPathID;
		bool		bIncludeFallbacks;

		static bool LessFunc( const LocalizationFileInfo_t& lhs, const LocalizationFileInfo_t& rhs )
		{
			int iresult = Q_stricmp( lhs.symPathID.String(), rhs.symPathID.String() );
			if ( iresult != 0 )
			{
				return iresult == -1;
			}

			return Q_stricmp( lhs.symName.String(), rhs.symName.String() ) < 0;
		}
	};

	CUtlVector< LocalizationFileInfo_t > m_LocalizationFiles;

	struct fastvalue_t
	{
		int				valueindex;
		const wchar_t	*search;

		static CLocalizedStringTable	*s_pTable;
	};

	CUtlRBTree< fastvalue_t, int >	m_FastValueLookup;

	static CLocalizedStringTable *s_pTable;

	// Less function, for sorting strings
	static bool SymLess( localizedstring_t const& i1, localizedstring_t const& i2 );

	static bool FastValueLessFunc( const fastvalue_t& lhs, const fastvalue_t& rhs );
};

// global instance of table
CLocalizedStringTable g_StringTable;

// expose the interface
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CLocalizedStringTable, ILocalize, LOCALIZE_INTERFACE_VERSION, g_StringTable );


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CLocalizedStringTable::CLocalizedStringTable() :
	m_Lookup( 0, 0, SymLess ), m_Names( 1024 ), m_Values( 2048 ), m_FastValueLookup( 0, 0, FastValueLessFunc )
{
	m_pTextQuery = NULL;
	m_bUseOnlyLongestLanguageString = false;
}

//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CLocalizedStringTable::~CLocalizedStringTable()
{
	m_Names.Purge();
	m_Values.Purge();
	m_LocalizationFiles.Purge();
}


bool CLocalizedStringTable::Connect( CreateInterfaceFn factory )
{
	if ( !factory )
		return false;

	ConnectInterfaces( &factory, 1 );
	if ( g_pFullFileSystem )
		return true;

	DisconnectInterfaces();
	return false;
}

void CLocalizedStringTable::Disconnect()
{
	m_pTextQuery = NULL;
	m_ChangeCallbacks.RemoveAll();
	m_AsianFrequency.RemoveAll();
	DisconnectInterfaces();
}

void CLocalizedStringTable::InstallChangeCallback( ILocalizationChangeCallback *pCallback )
{
	if ( pCallback && !m_ChangeCallbacks.HasElement( pCallback ) )
		m_ChangeCallbacks.AddToTail( pCallback );
}

void CLocalizedStringTable::RemoveChangeCallback( ILocalizationChangeCallback *pCallback )
{
	m_ChangeCallbacks.FindAndRemove( pCallback );
}

void CLocalizedStringTable::NotifyChangeCallbacks()
{
	CUtlVector<ILocalizationChangeCallback *> callbacks;
	callbacks.CopyArray( m_ChangeCallbacks.Base(), m_ChangeCallbacks.Count() );
	FOR_EACH_VEC( callbacks, i )
	{
		if ( m_ChangeCallbacks.HasElement( callbacks[i] ) )
			callbacks[i]->OnLocalizationChanged();
	}
}

const wchar_t *CLocalizedStringTable::FindSafe( const char *pName )
{
	const wchar_t *pValue = Find( pName );
	return pValue ? pValue : L"#FIXME_LOCALIZATION_FAIL_MISSING_STRING";
}

wchar_t *CLocalizedStringTable::GetAsianFrequencySequence( const char *pLanguage )
{
	if ( m_AsianFrequency.Count() )
		return m_AsianFrequency.Base();

	if ( !pLanguage || !pLanguage[0] || !g_pFullFileSystem )
		return NULL;

	char path[MAX_PATH];
	V_snprintf( path, sizeof( path ), "resource/%s_frequency.txt", pLanguage );
	CUtlBuffer data;
	if ( !g_pFullFileSystem->ReadFile( path, NULL, data ) ||
		data.TellPut() < sizeof( ucs2 ) || data.TellPut() % sizeof( ucs2 ) )
		return NULL;

	const ucs2 *pData = static_cast<const ucs2 *>( data.Base() );
	if ( LittleShort( pData[0] ) != 0xFEFF )
		return NULL;

	const int count = data.TellPut() / sizeof( ucs2 );
	m_AsianFrequency.SetCount( count );
	for ( int i = 1; i < count; ++i )
		m_AsianFrequency[i - 1] = LittleShort( pData[i] );
	m_AsianFrequency[count - 1] = 0;
	return m_AsianFrequency.Base();
}

static void GetRequestedLanguage( char *pLanguage, int bytes )
{
	const char *pOverride = CommandLine()->ParmValue( "-language", static_cast<const char *>( NULL ) );
	if ( pOverride && pOverride[0] )
	{
		V_strncpy( pLanguage, pOverride, bytes );
		return;
	}

#ifdef _X360
	V_strncpy( pLanguage, XBX_GetLanguageString(), bytes );
#else
	V_strncpy( pLanguage, "english", bytes );
#ifdef WIN32
	HMODULE steamModule = GetModuleHandleA( "steam_api.dll" );
	if ( steamModule )
	{
		typedef int (__cdecl *GetSteamUserFn)();
		typedef ISteamApps *(__cdecl *FindSteamAppsFn)( int, const char * );
		GetSteamUserFn getSteamUser = reinterpret_cast<GetSteamUserFn>(
			GetProcAddress( steamModule, "SteamAPI_GetHSteamUser" ) );
		FindSteamAppsFn findSteamApps = reinterpret_cast<FindSteamAppsFn>(
			GetProcAddress( steamModule, "SteamInternal_FindOrCreateUserInterface" ) );
		if ( getSteamUser && findSteamApps )
		{
			const int user = getSteamUser();
			ISteamApps *pApps = user ? findSteamApps( user, "STEAMAPPS_INTERFACE_VERSION008" ) : NULL;
			const char *pSteamLanguage = pApps ? pApps->GetCurrentGameLanguage() : NULL;
			if ( pSteamLanguage && pSteamLanguage[0] )
			{
				V_strncpy( pLanguage, pSteamLanguage, bytes );
				return;
			}
		}
	}

	HKEY key;
	if ( RegOpenKeyExA( HKEY_CURRENT_USER, "Software\\Valve\\Steam", 0, KEY_QUERY_VALUE, &key ) == ERROR_SUCCESS )
	{
		char language[64] = {};
		DWORD length = sizeof( language );
		DWORD type = 0;
		const LONG result = RegQueryValueExA( key, "Language", NULL, &type,
			reinterpret_cast<BYTE *>( language ), &length );
		RegCloseKey( key );
		language[sizeof( language ) - 1] = '\0';
		if ( result == ERROR_SUCCESS && type == REG_SZ && language[0] )
			V_strncpy( pLanguage, language, bytes );
	}
#endif
#endif
}

//-----------------------------------------------------------------------------
// Purpose: Adds the contents of a file
//-----------------------------------------------------------------------------
bool CLocalizedStringTable::AddFile( const char *szFileName, const char *pPathID, bool bIncludeFallbackSearchPaths )
{
	if ( !g_pFullFileSystem || !szFileName || !szFileName[0] )
		return false;

	// use the correct file based on the chosen language
	static const char *const LANGUAGE_STRING = "%language%";
	static const char *const ENGLISH_STRING = "english";
	static const int MAX_LANGUAGE_NAME_LENGTH = 64;
	char language[MAX_LANGUAGE_NAME_LENGTH];
	char fileName[MAX_PATH];
	int offs = 0;
	bool success = false;

	memset( language, 0, sizeof(language) );

	Q_strncpy( fileName, szFileName, sizeof( fileName ) );

	// Lowercase the *relative* portion of the filename,
	// in case people look for "Resource/file.txt" etc.  We always
	// use lowercase filenames for files in the game filesystem.
	V_strlower( fileName );

	const char *langptr = strstr(szFileName, LANGUAGE_STRING);
	if (langptr)
	{
		// LOAD THE ENGLISH FILE FIRST
		// always load the file to make sure we're not missing any strings
		// copy out the initial part of the string
		offs = langptr - szFileName;
		if ( offs >= sizeof( fileName ) )
			return false;
		V_strncpy( fileName, szFileName, offs + 1 );

		if ( CommandLine()->FindParm( "-all_languages" ) )
		{
			m_bUseOnlyLongestLanguageString = true;
			return AddAllLanguageFiles( fileName );
		}

		// append "english" as our default language
		Q_strncat(fileName, ENGLISH_STRING, sizeof( fileName ), COPY_ALL_CHARACTERS );

		// append the end of the initial string
		offs += strlen(LANGUAGE_STRING);
		Q_strncat(fileName, szFileName + offs, sizeof( fileName ), COPY_ALL_CHARACTERS);

		success = AddFile( fileName, pPathID, bIncludeFallbackSearchPaths );

		GetRequestedLanguage( language, sizeof( language ) );
		if ( language[0] && V_stricmp( language, ENGLISH_STRING ) )
		{
			const int prefixLength = langptr - szFileName;
			V_strncpy( fileName, szFileName, prefixLength + 1 );
			V_strncat( fileName, language, sizeof( fileName ) );
			V_strncat( fileName, szFileName + offs, sizeof( fileName ) );
			success &= AddFile( fileName, pPathID, bIncludeFallbackSearchPaths );
		}
		return success;
	}

	// store the localization file name if it doesn't already exist
	LocalizationFileInfo_t search;
	search.symName = fileName;
	search.symPathID = pPathID ? pPathID : "";
	search.bIncludeFallbacks = bIncludeFallbackSearchPaths;

	int lfc = m_LocalizationFiles.Count();
	for ( int lf = 0; lf < lfc; ++lf )
	{
		LocalizationFileInfo_t& entry = m_LocalizationFiles[ lf ];
		if ( !Q_stricmp( entry.symName.String(), fileName ) )
		{
			m_LocalizationFiles.Remove( lf );
			break;
		}
	}

	m_LocalizationFiles.AddToTail( search );

	// The filesystem resolves this path ID to the first file in its search order.
	FileHandle_t file = g_pFullFileSystem->Open( fileName, "rb", pPathID );
	if ( file == FILESYSTEM_INVALID_HANDLE )
	{
		Warning( "ILocalize::AddFile() failed to load file \"%s\".\n", szFileName );
		return false;
	}
	m_CurrentFile = fileName;

	const unsigned int fileSize = g_pFullFileSystem->Size( file );
	CUtlVector<ucs2> buffer;
	bool read = false;
	if ( fileSize >= sizeof( ucs2 ) && fileSize <= INT_MAX - sizeof( ucs2 ) &&
		fileSize % sizeof( ucs2 ) == 0 )
	{
		buffer.SetCount( fileSize / sizeof( ucs2 ) + 1 );
		read = g_pFullFileSystem->Read( buffer.Base(), fileSize, file ) == fileSize;
	}
	g_pFullFileSystem->Close( file );

	ucs2 *data = buffer.Base();
	if ( !read || LittleShort( data[0] ) != 0xFEFF )
	{
		Msg( "Ignoring non-unicode close caption file %s\n", fileName );
		Warning( "ILocalize::AddFile() failed to load file \"%s\".\n", szFileName );
		DiscardFastValueLookup();
		m_CurrentFile = UTL_INVAL_SYMBOL;
		return false;
	}
	data[buffer.Count() - 1] = 0;

	// ensure little-endian unicode reads correctly on all platforms
	CByteswap byteSwap;
	byteSwap.SetTargetBigEndian( false );
	byteSwap.SwapBufferToTargetEndian( data, data, fileSize / sizeof(ucs2) );

	// skip past signature
	data++;

	// parse out a token at a time
	enum states_e
	{
		STATE_BASE,		// looking for base settings
		STATE_TOKENS,	// reading in unicode tokens
	};

	bool bQuoted;
	bool bEnglishFile = false;
	if ( strstr(fileName, "_english.txt") )
	{
		bEnglishFile = true;
	}

	bool spew = false;
	if ( CommandLine()->FindParm( "-ccsyntax" ) )
	{
		spew = true;
	}

	BuildFastValueLookup();

	states_e state = STATE_BASE;
	while (1)
	{
		// read the key and the value
		ucs2 keytoken[128];
		ucs2 *pchNewdata = ReadUnicodeToken(data, keytoken, ARRAYSIZE(keytoken), bQuoted);
		if (!keytoken[0])
			break;	// we've hit the null terminator

		// convert the token to a string
		char key[128];
		V_UCS2ToUTF8(keytoken, key, static_cast<int>( sizeof(key) ));
		data = pchNewdata;

		// if we have a C++ style comment, read to end of line and continue
		if (!strnicmp(key, "//", 2))
		{
			data = ReadToEndOfLine(data);
			continue;
		}

		if ( spew )
		{
			Msg( "%s\n", key );
		}

		ucs2 valuetoken[ MAX_LOCALIZED_CHARS ];
		data = ReadUnicodeToken(data, valuetoken, MAX_LOCALIZED_CHARS, bQuoted);
		if (!valuetoken[0] && !bQuoted)
			break;	// we've hit the null terminator

		if (state == STATE_BASE)
		{
			if (!stricmp(key, "Language"))
			{
				// copy out our language setting
				char value[MAX_LOCALIZED_CHARS];
				V_UCS2ToUTF8(valuetoken, value, sizeof(value));
				strncpy(m_szLanguage, value, sizeof(m_szLanguage) - 1);
			}
			else if (!stricmp(key, "Tokens"))
			{
				state = STATE_TOKENS;
			}
			else if (!stricmp(key, "}"))
			{
				// we've hit the end
				break;
			}
		}
		else if (state == STATE_TOKENS)
		{
			if (!stricmp(key, "}"))
			{
				// end of tokens
				state = STATE_BASE;
			}
			else
			{
				// skip our [english] beginnings (in non-english files)
				if ( (bEnglishFile) || (!bEnglishFile && strnicmp(key, "[english]", 9)))
				{
					// Check for a conditional tag
					bool bAccepted = true;
					ucs2 conditional[ MAX_LOCALIZED_CHARS ];
					ucs2 *tempData = ReadUnicodeToken(data, conditional, MAX_LOCALIZED_CHARS, bQuoted);
					// Consume negated platform tags too. Leaving [!$PS3] in the
					// stream makes it the next key and shifts subsequent key/value pairs.
					const bool bNegated = conditional[0] == L'[' && conditional[1] == L'!' && conditional[2] == L'$';
					if ( !bQuoted && conditional[0] == L'[' && ( conditional[1] == L'$' || bNegated ) )
					{
						// Evaluate the conditional tag
						char cond[512];
						V_UCS2ToUTF8(conditional, cond, sizeof(cond));
						CExpressionEvaluator evaluator;
						bAccepted = false;
						evaluator.Evaluate( bAccepted, cond );

						// Robin: HACK: Cheesy support for language-based filtering. Main has much better
						// support for this, in all KV files, so this will be obsoleted in post-TF2 products.
						char *pszKey = &cond[bNegated ? 3 : 2];
						bool bNot = bNegated;
						if ( pszKey[0] == '!' )
						{
							bNot = true;
							pszKey++;
						}
						// Trim off the ]
						if ( pszKey && pszKey[0] )
						{
							pszKey[ V_strlen(pszKey)-1 ] = '\0';
							if ( !V_stricmp( pszKey, "ENGLISH" ) ||
								!V_stricmp( pszKey, "JAPANESE" ) ||
								!V_stricmp( pszKey, "GERMAN" ) ||
								!V_stricmp( pszKey, "FRENCH" ) ||
								!V_stricmp( pszKey, "SPANISH" ) ||
								!V_stricmp( pszKey, "ITALIAN" ) ||
								!V_stricmp( pszKey, "KOREAN" ) ||
								!V_stricmp( pszKey, "TCHINESE" ) ||
								!V_stricmp( pszKey, "PORTUGUESE" ) ||
								!V_stricmp( pszKey, "SCHINESE" ) ||
								!V_stricmp( pszKey, "POLISH" ) ||
								!V_stricmp( pszKey, "RUSSIAN" ) )
							{
								// the language symbols are true if we are in that language
								// english is assumed when no language is present
								const char *pLanguageString;
#ifdef _X360
								pLanguageString = XBX_GetLanguageString();
#else
								ConVarRef cl_language( "cl_language", true );
								pLanguageString = cl_language.IsValid() ? cl_language.GetString() : "";
#endif
								bool bMatched = pLanguageString && pLanguageString[0] && !V_stricmp( pszKey, pLanguageString );
								bAccepted = (bMatched && !bNot) || (!bMatched && bNot);
							}
						}

						data = tempData;
					}
					if ( bAccepted )
					{
						wchar_t fullString[MAX_LOCALIZED_CHARS+1];
						int i = 0;
						for ( i = 0; i < MAX_LOCALIZED_CHARS && valuetoken[i] != 0; i++ )
							fullString[i] = valuetoken[i]; // explode the ucs2 into a wchar_t wide buffer
						fullString[i] = 0;

						// add the string to the table
						AddString(key, fullString, NULL);
					}
				}
			}
		}
	}

	DiscardFastValueLookup();
	m_CurrentFile = UTL_INVAL_SYMBOL;
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Load all the localized language strings, and uses the longest string from each language
//-----------------------------------------------------------------------------
bool CLocalizedStringTable::AddAllLanguageFiles( const char *baseFileName )
{
	bool success = true;

	// work out the path the files are in
	char szFilePath[MAX_PATH];
	Q_strncpy( szFilePath, baseFileName, sizeof(szFilePath) );
	char *lastSlash = strrchr( szFilePath, '\\' );
	if (!lastSlash)
	{
		lastSlash = strrchr( szFilePath, '/' );
	}
	if (lastSlash)
	{
		lastSlash[1] = 0;
	}
	else
	{
		szFilePath[0] = 0;
	}

	// iterate through and add all the languages (for development)
	// the longest string out of all the languages will be used
	char szSearchPath[MAX_PATH];
	Q_snprintf( szSearchPath, sizeof(szSearchPath), "%s*.txt", baseFileName );

	FileFindHandle_t hFind = NULL;
	const char *file = g_pFullFileSystem->FindFirst( szSearchPath, &hFind );
	while ( file )
	{
		// re-add in the search path
		char szFile[MAX_PATH];
		Q_snprintf( szFile, sizeof(szFile), "%s%s", szFilePath, file );

		// add the file
		success &= AddFile( szFile, NULL, true );

		// next file
		file = g_pFullFileSystem->FindNext( hFind );
	}
	g_pFullFileSystem->FindClose( hFind );
	return success;
}

//-----------------------------------------------------------------------------
// Purpose: saves the entire contents of the token tree to the file
//-----------------------------------------------------------------------------
bool CLocalizedStringTable::SaveToFile( const char *szFileName )
{
	// parse out the file
	FileHandle_t file = g_pFullFileSystem->Open(szFileName, "wb");
	if (!file)
		return false;

	// only save the symbols relevant to this file
	CUtlSymbol fileName = szFileName;

	// write litte-endian unicode marker
	unsigned short marker = 0xFEFF;
	marker = LittleShort( marker );
	g_pFullFileSystem->Write(&marker, sizeof( marker ), file);

	const char *startStr = "\"lang\"\r\n{\r\n\"Language\" \"English\"\r\n\"Tokens\"\r\n{\r\n";
	const char *endStr = "}\r\n}\r\n";

	// write out the first string
	static wchar_t unicodeString[1024];
	int strLength = ConvertANSIToUnicode(startStr, unicodeString, sizeof(unicodeString));
	if ( !strLength )
	{
		g_pFullFileSystem->Close( file );
		return false;
	}

	g_pFullFileSystem->Write(unicodeString, wcslen( unicodeString ) * sizeof(wchar_t), file);

	// convert our spacing characters to unicode
//	wchar_t unicodeSpace = L' ';
	wchar_t unicodeQuote = L'\"';
	wchar_t unicodeCR = L'\r';
	wchar_t unicodeNewline = L'\n';
	wchar_t unicodeTab = L'\t';

	// write out all the key/value pairs
	for (LocalizeStringIndex_t idx = GetFirstStringIndex(); idx != LOCALIZE_INVALID_STRING_INDEX; idx = GetNextStringIndex(idx))
	{
		// only write strings that belong in this file
		if (fileName != m_Lookup[idx].filename)
			continue;

		const char *name = GetNameByIndex(idx);
		wchar_t *value = GetValueByIndex(idx);

		// convert the name to a unicode string
		ConvertANSIToUnicode(name, unicodeString, sizeof(unicodeString));

		g_pFullFileSystem->Write(&unicodeTab, sizeof(wchar_t), file);

		// write out
		g_pFullFileSystem->Write(&unicodeQuote, sizeof(wchar_t), file);
		g_pFullFileSystem->Write(unicodeString, wcslen( unicodeString ) * sizeof(wchar_t), file);
		g_pFullFileSystem->Write(&unicodeQuote, sizeof(wchar_t), file);

		g_pFullFileSystem->Write(&unicodeTab, sizeof(wchar_t), file);
		g_pFullFileSystem->Write(&unicodeTab, sizeof(wchar_t), file);

		g_pFullFileSystem->Write(&unicodeQuote, sizeof(wchar_t), file);
		g_pFullFileSystem->Write(value, wcslen(value) * sizeof(wchar_t), file);
		g_pFullFileSystem->Write(&unicodeQuote, sizeof(wchar_t), file);

		g_pFullFileSystem->Write(&unicodeCR, sizeof(wchar_t), file);
		g_pFullFileSystem->Write(&unicodeNewline, sizeof(wchar_t), file);
	}

	// write end string
	strLength = ConvertANSIToUnicode(endStr, unicodeString, sizeof(unicodeString));
	g_pFullFileSystem->Write(unicodeString, strLength * sizeof(wchar_t), file);

	g_pFullFileSystem->Close(file);
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: for development, reloads localization files
//-----------------------------------------------------------------------------
void CLocalizedStringTable::ReloadLocalizationFiles( )
{
	// re-add all the localization files
	CUtlVector<LocalizationFileInfo_t> files;
	files.CopyArray( m_LocalizationFiles.Base(), m_LocalizationFiles.Count() );
	FOR_EACH_VEC( files, i )
	{
		const LocalizationFileInfo_t &entry = files[i];
		AddFile
		(
			entry.symName.String(),
			entry.symPathID.String()[0] ? entry.symPathID.String() : NULL,
			entry.bIncludeFallbacks
		);
	}
}

//-----------------------------------------------------------------------------
// Purpose: Used to sort strings
//-----------------------------------------------------------------------------
bool CLocalizedStringTable::SymLess(localizedstring_t const &i1, localizedstring_t const &i2)
{
	const char *str1 = (i1.nameIndex == LOCALIZE_INVALID_STRING_INDEX) ? i1.pszValueString :
											&g_StringTable.m_Names[i1.nameIndex];
	const char *str2 = (i2.nameIndex == LOCALIZE_INVALID_STRING_INDEX) ? i2.pszValueString :
											&g_StringTable.m_Names[i2.nameIndex];

	return stricmp(str1, str2) < 0;
}


//-----------------------------------------------------------------------------
// Purpose: Finds a string in the table
//-----------------------------------------------------------------------------
wchar_t *CLocalizedStringTable::Find(const char *pName)
{
	LocalizeStringIndex_t idx = FindIndex(pName);
	if (idx == LOCALIZE_INVALID_STRING_INDEX)
		return NULL;

	return &m_Values[m_Lookup[idx].valueIndex];
}

//-----------------------------------------------------------------------------
// Purpose: Finds a string in the table
//-----------------------------------------------------------------------------
const char *CLocalizedStringTable::FindAsUTF8( const char *pchTokenName )
{
	wchar_t *pwch = Find( pchTokenName );
	if ( !pwch )
		return pchTokenName;

	static char rgchT[MAX_LOCALIZED_CHARS * 4];
	V_UnicodeToUTF8( pwch, rgchT, sizeof( rgchT ) );
	return rgchT;
}


//-----------------------------------------------------------------------------
// Purpose: finds the index of a token by token name
//-----------------------------------------------------------------------------
LocalizeStringIndex_t CLocalizedStringTable::FindIndex(const char *pName)
{
	if ( !pName )
		return LOCALIZE_INVALID_STRING_INDEX;

	// strip the pound character (which is used elsewhere to indicate that it's a string that should be translated)
	if (pName[0] == '#')
	{
		pName++;
	}

	// Passing this special invalid symbol makes the comparison function
	// use the string passed in the context
	localizedstring_t invalidItem;
	invalidItem.nameIndex = LOCALIZE_INVALID_STRING_INDEX;
	invalidItem.pszValueString = pName;
	return m_Lookup.Find( invalidItem );
}

//-----------------------------------------------------------------------------
// Finds and/or creates a symbol based on the string
//-----------------------------------------------------------------------------
void CLocalizedStringTable::AddString(const char *pString, wchar_t *pValue, const char *fileName)
{
	if ( !pString || !pString[0] || !pValue )
		return;
	MEM_ALLOC_CREDIT();

	// see if the value is already in our string table
	int valueIndex = FindExistingValueIndex( pValue );
	if ( valueIndex == LOCALIZE_INVALID_STRING_INDEX )
	{
		int len = wcslen( pValue ) + 1;
		valueIndex = m_Values.AddMultipleToTail( len );
		memcpy( &m_Values[valueIndex], pValue, len * sizeof(wchar_t) );
	}

	// see if the key is already in the table
	LocalizeStringIndex_t stridx = FindIndex( pString );
	localizedstring_t item;
	item.nameIndex = stridx;

	if ( stridx == LOCALIZE_INVALID_STRING_INDEX )
	{
		// didn't find, insert the string into the vector.
		int len = strlen(pString) + 1;
		stridx = m_Names.AddMultipleToTail( len );
		memcpy( &m_Names[stridx], pString, len * sizeof(char) );

		item.nameIndex = stridx;
		item.valueIndex = valueIndex;
		item.filename = fileName ? fileName : m_CurrentFile;

		m_Lookup.Insert( item );
	}
	else
	{
		// it's already in the table

		if ( m_bUseOnlyLongestLanguageString && m_pTextQuery )
		{
			// check which string is longer
			wchar_t *newValue = pValue;
			wchar_t *oldValue = GetValueByIndex( stridx );

			// get the width of the string, using just the first font
			const int newWide = m_pTextQuery->ComputeTextWidth( newValue );
			const int oldWide = m_pTextQuery->ComputeTextWidth( oldValue );

			// if the new one is shorter, don't let it be added
			if (newWide < oldWide)
				return;
		}

		// replace the current item
		item.nameIndex = GetNameByIndex( stridx ) - &m_Names[ 0 ];
		item.valueIndex = valueIndex;
		item.filename = fileName ? fileName : m_CurrentFile;
		const bool changed = wcscmp( GetValueByIndex( stridx ), pValue ) != 0;
		m_Lookup[ stridx ] = item;
		if ( changed )
			NotifyChangeCallbacks();
	}
}

//-----------------------------------------------------------------------------
// Remove all symbols in the table.
//-----------------------------------------------------------------------------
void CLocalizedStringTable::RemoveAll()
{
	m_Lookup.RemoveAll();
	m_Names.RemoveAll();
	m_Values.RemoveAll();
	m_LocalizationFiles.RemoveAll();
}

//-----------------------------------------------------------------------------
// Purpose: iteration functions
//-----------------------------------------------------------------------------
LocalizeStringIndex_t CLocalizedStringTable::GetFirstStringIndex()
{
	return m_Lookup.FirstInorder();
}

//-----------------------------------------------------------------------------
// Purpose: returns the next index, or LOCALIZE_INVALID_STRING_INDEX if no more strings available
//-----------------------------------------------------------------------------
LocalizeStringIndex_t CLocalizedStringTable::GetNextStringIndex(LocalizeStringIndex_t index)
{
	LocalizeStringIndex_t idx = m_Lookup.NextInorder(index);
	if (idx == m_Lookup.InvalidIndex())
		return LOCALIZE_INVALID_STRING_INDEX;
	return idx;
}

//-----------------------------------------------------------------------------
// Purpose: gets the name of the localization string by index
//-----------------------------------------------------------------------------
const char *CLocalizedStringTable::GetNameByIndex(LocalizeStringIndex_t index)
{
	localizedstring_t &lstr = m_Lookup[index];
	return &m_Names[lstr.nameIndex];
}

//-----------------------------------------------------------------------------
// Purpose: gets the localized string value by index
//-----------------------------------------------------------------------------
wchar_t *CLocalizedStringTable::GetValueByIndex(LocalizeStringIndex_t index)
{
	if (index == LOCALIZE_INVALID_STRING_INDEX)
		return NULL;

	localizedstring_t &lstr = m_Lookup[index];
	return &m_Values[lstr.valueIndex];
}


CLocalizedStringTable *CLocalizedStringTable::s_pTable = NULL;

bool CLocalizedStringTable::FastValueLessFunc( const fastvalue_t& lhs, const fastvalue_t& rhs )
{
	Assert( s_pTable );

	const wchar_t *w1 = lhs.search ? lhs.search : &s_pTable->m_Values[ lhs.valueindex ];
	const wchar_t *w2 = rhs.search ? rhs.search : &s_pTable->m_Values[ rhs.valueindex ];

	return ( wcscmp( w1, w2 ) < 0 ) ? true : false;
}

void CLocalizedStringTable::BuildFastValueLookup()
{
	m_FastValueLookup.RemoveAll();
	s_pTable = this;

	// Build it
	int c = m_Lookup.Count();
	for ( int i = 0; i < c; ++i )
	{
		fastvalue_t val;
		val.valueindex = m_Lookup[ i ].valueIndex;
		val.search = NULL;

		m_FastValueLookup.Insert( val );
	}
}

void CLocalizedStringTable::DiscardFastValueLookup()
{
	m_FastValueLookup.RemoveAll();
	s_pTable = NULL;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
int CLocalizedStringTable::FindExistingValueIndex( const wchar_t *value )
{
	if ( !s_pTable )
		return LOCALIZE_INVALID_STRING_INDEX;

	fastvalue_t val;
	val.valueindex = -1;
	val.search = value;

	int idx = m_FastValueLookup.Find( val );
	if ( idx != m_FastValueLookup.InvalidIndex() )
	{
		return m_FastValueLookup[ idx ].valueindex;
	}
	return LOCALIZE_INVALID_STRING_INDEX;
}

//-----------------------------------------------------------------------------
// Purpose: returns which file a string was loaded from
//-----------------------------------------------------------------------------
const char *CLocalizedStringTable::GetFileNameByIndex(LocalizeStringIndex_t index)
{
	localizedstring_t &lstr = m_Lookup[index];
	return lstr.filename.String();
}

//-----------------------------------------------------------------------------
// Purpose: sets the value in the index
//-----------------------------------------------------------------------------
void CLocalizedStringTable::SetValueByIndex( LocalizeStringIndex_t index, wchar_t *pValue )
{
	if ( !pValue || !m_Lookup.IsValidIndex( index ) ||
		!wcscmp( GetValueByIndex( index ), pValue ) )
		return;

	const int count = wcslen( pValue ) + 1;
	CUtlVector<wchar_t> copy;
	copy.CopyArray( pValue, count );
	localizedstring_t &entry = m_Lookup[index];
	entry.valueIndex = m_Values.AddMultipleToTail( count, copy.Base() );
	NotifyChangeCallbacks();
}

//-----------------------------------------------------------------------------
// Purpose: returns number of localization files currently loaded
//-----------------------------------------------------------------------------
int CLocalizedStringTable::GetLocalizationFileCount()
{
	return m_LocalizationFiles.Count();
}

//-----------------------------------------------------------------------------
// Purpose: returns localization filename by index
//-----------------------------------------------------------------------------
const char *CLocalizedStringTable::GetLocalizationFileName(int index)
{
	return m_LocalizationFiles[index].symName.String();
}

//-----------------------------------------------------------------------------
// Purpose: returns whether a localization file has been loaded already
//-----------------------------------------------------------------------------
bool CLocalizedStringTable::LocalizationFileIsLoaded(const char *name)
{
	int c = m_LocalizationFiles.Count();
	for ( int i = 0; i < c; ++i )
	{
		if ( !Q_stricmp( m_LocalizationFiles[ i ].symName.String(), name ) )
			return true;
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: Constructs a string, inserting variables where necessary
//-----------------------------------------------------------------------------
void CLocalizedStringTable::ConstructString(wchar_t *unicodeOutput, int unicodeBufferSizeInBytes, const char *tokenName, KeyValues *localizationVariables)
{
	LocalizeStringIndex_t index = FindIndex(tokenName);

	if (index != LOCALIZE_INVALID_STRING_INDEX)
	{
		ConstructString(unicodeOutput, unicodeBufferSizeInBytes, index, localizationVariables);
	}
	else
	{
		// string not found, just return the token name
		ConvertANSIToUnicode(tokenName, unicodeOutput, unicodeBufferSizeInBytes);
	}
}

//-----------------------------------------------------------------------------
// Purpose: Constructs a string, inserting variables where necessary
//-----------------------------------------------------------------------------
void CLocalizedStringTable::ConstructString(wchar_t *unicodeOutput, int unicodeBufferSizeInBytes, LocalizeStringIndex_t unlocalizedTextSymbol, KeyValues *localizationVariables)
{
	if ( !unicodeOutput || unicodeBufferSizeInBytes < sizeof( wchar_t ) )
		return;

	unicodeOutput[0] = 0;
	const wchar_t *searchPos = GetValueByIndex(unlocalizedTextSymbol);
	if (!searchPos)
	{
		V_UTF8ToUnicode( "[unknown string]", unicodeOutput, unicodeBufferSizeInBytes );
		return;
	}

	ILocalize::ConstructString( unicodeOutput, unicodeBufferSizeInBytes, searchPos, localizationVariables );
}

//-----------------------------------------------------------------------------
// Purpose: converts an english string to unicode
//-----------------------------------------------------------------------------
int CLocalizedStringTable::ConvertANSIToUnicode(const char *ansi, wchar_t *unicode, int unicodeBufferSizeInBytes)
{
	if ( !ansi || !unicode || unicodeBufferSizeInBytes < sizeof( wchar_t ) )
		return 0;
#ifdef POSIX
	// V_UTF8ToUnicode returns bytes, but the interface returns characters.
	return V_UTF8ToUnicode(ansi, unicode, unicodeBufferSizeInBytes) / sizeof( wchar_t );
#else
	int chars = MultiByteToWideChar(CP_UTF8, 0, ansi, -1, unicode, unicodeBufferSizeInBytes / sizeof(wchar_t));
	unicode[(unicodeBufferSizeInBytes / sizeof(wchar_t)) - 1] = 0;
	return chars;
#endif
}

//-----------------------------------------------------------------------------
// Purpose: converts an unicode string to an english string
//-----------------------------------------------------------------------------
int CLocalizedStringTable::ConvertUnicodeToANSI(const wchar_t *unicode, char *ansi, int ansiBufferSize)
{
	if ( !unicode || !ansi || ansiBufferSize < 1 )
		return 0;
#ifdef POSIX
	return V_UnicodeToUTF8(unicode, ansi, ansiBufferSize);
#else
	int result = WideCharToMultiByte(CP_UTF8, 0, unicode, -1, ansi, ansiBufferSize, NULL, NULL);
	ansi[ansiBufferSize - 1] = 0;
	return result;
#endif
}

//-----------------------------------------------------------------------------
// Purpose: construct string helper
//-----------------------------------------------------------------------------
static const char *NullFormatArgument( const char * ) { return "(null)"; }
static const wchar_t *NullFormatArgument( const wchar_t * ) { return L"(null)"; }

template < typename T >
void ConstructStringVArgsInternal_Impl(T *unicodeOutput, int unicodeBufferSizeInBytes, const T *formatString, int numFormatParameters, va_list argList)
{
	static const int k_cMaxFormatStringArguments = 9; // We only look one character ahead and start at %s1
	Assert( numFormatParameters <= k_cMaxFormatStringArguments );

	// Safety check
	if ( unicodeOutput == NULL || unicodeBufferSizeInBytes < sizeof( T ) )
	{
		return;
	}

	if ( !formatString || numFormatParameters < 0 || numFormatParameters > k_cMaxFormatStringArguments )
	{
		unicodeOutput[0] = 0;
		return;
	}

	int unicodeBufferSize = unicodeBufferSizeInBytes / sizeof(T);
	const T *searchPos = formatString;
	T *outputPos = unicodeOutput;

	T *argParams[k_cMaxFormatStringArguments];
	for ( int i = 0; i < numFormatParameters; i++ )
	{
		argParams[i] = va_arg( argList, T* );
	}

	//assumes we can't have %s10
	//assume both are 0 terminated?
	int formatLength = StringFuncs<T>::Length( formatString );

	while ( searchPos[0] != '\0' && unicodeBufferSize > 1 )
	{
		if ( formatLength >= 3 && searchPos[0] == '%' && searchPos[1] == 's' )
		{
			//this is an escape sequence - %s1, %s2 etc, up to %s9

			int argindex = ( searchPos[2] ) - '0' - 1; // 0 for %s1, 1 for %s2, etc.

			if ( argindex < 0 || argindex >= k_cMaxFormatStringArguments )
			{
				Warning( "Bad format string in CLocalizeStringTable::ConstructString\n" );
				*outputPos = '\0';
				return;
			}

			if ( argindex < numFormatParameters )
			{
				T const *param = argParams[argindex];

				if ( param == NULL )
					param = NullFormatArgument( param );

				int paramSize = StringFuncs<T>::Length(param);
				if (paramSize >= unicodeBufferSize)
				{
					paramSize = unicodeBufferSize - 1;
				}

				memcpy(outputPos, param, paramSize * sizeof(T));

				unicodeBufferSize -= paramSize;
				outputPos += paramSize;

				searchPos += 3;
				formatLength -= 3;
			}
			else
			{
				AssertMsg( argindex < numFormatParameters, "ConstructStringVArgsInternal_Impl() - Found a %%s# escape sequence whose index was more than the number of args." );

				//copy it over, char by char
				*outputPos = *searchPos;

				outputPos++;
				unicodeBufferSize--;

				searchPos++;
				formatLength--;
			}
		}
		else
		{
			//copy it over, char by char
			*outputPos = *searchPos;

			outputPos++;
			unicodeBufferSize--;

			searchPos++;
			formatLength--;
		}
	}

	// ensure null termination
	Assert( outputPos - unicodeOutput < unicodeBufferSizeInBytes/sizeof(T) );
	*outputPos = L'\0';
}

void CLocalizedStringTable::ConstructStringVArgsInternal(char *unicodeOutput, int unicodeBufferSizeInBytes, const char *formatString, int numFormatParameters, va_list argList)
{
	ConstructStringVArgsInternal_Impl<char>( unicodeOutput, unicodeBufferSizeInBytes, formatString, numFormatParameters, argList );
}

void CLocalizedStringTable::ConstructStringVArgsInternal(wchar_t *unicodeOutput, int unicodeBufferSizeInBytes, const wchar_t *formatString, int numFormatParameters, va_list argList)
{
	ConstructStringVArgsInternal_Impl<wchar_t>( unicodeOutput, unicodeBufferSizeInBytes, formatString, numFormatParameters, argList );
}

//-----------------------------------------------------------------------------
// Purpose: construct string helper
//-----------------------------------------------------------------------------
template < typename T >
const T *GetTypedKeyValuesString( KeyValues *pKeyValues, const char *pKeyName );

template < >
const char *GetTypedKeyValuesString<char>( KeyValues *pKeyValues, const char *pKeyName )
{
	return pKeyValues->GetString( pKeyName, "[unknown]" );
}

template < >
const wchar_t *GetTypedKeyValuesString<wchar_t>( KeyValues *pKeyValues, const char *pKeyName )
{
	return pKeyValues->GetWString( pKeyName, L"[unknown]" );
}

template < typename T >
void ConstructStringKeyValuesInternal_Impl( T *unicodeOutput, int unicodeBufferSizeInBytes, const T *formatString, KeyValues *localizationVariables )
{
	if ( !unicodeOutput || unicodeBufferSizeInBytes < sizeof( T ) )
		return;
	if ( !formatString )
	{
		unicodeOutput[0] = 0;
		return;
	}

	T *outputPos = unicodeOutput;

	//assumes we can't have %s10
	//assume both are 0 terminated?
	int unicodeBufferSize = unicodeBufferSizeInBytes / sizeof(T);

	while ( *formatString != '\0' && unicodeBufferSize > 1 )
	{
		bool shouldAdvance = true;

		if ( *formatString == '%' )
		{
			// this is an escape sequence that specifies a variable name
			if ( formatString[1] == 's' && formatString[2] >= '0' && formatString[2] <= '9' )
			{
				// old style escape sequence, ignore
			}
			else if ( formatString[1] == '%' )
			{
				// just a '%' char, just write the second one
				formatString++;
			}
			else if ( localizationVariables )
			{
				// get out the variable name
				const T *varStart = formatString + 1;
				const T *varEnd = StringFuncs<T>::FindChar( varStart, '%' );

				if ( varEnd && *varEnd == '%' )
				{
					shouldAdvance = false;

					// assume variable names must be ascii, do a quick convert
					char variableName[32];
					char *vset = variableName;
					for ( const T *pws = varStart; pws < varEnd && (vset < variableName + sizeof(variableName) - 1); ++pws, ++vset )
					{
						*vset = (char)*pws;
					}
					*vset = 0;

					// look up the variable name
					const T *value = GetTypedKeyValuesString<T>( localizationVariables, variableName );

					int paramSize = StringFuncs<T>::Length( value );
					if (paramSize >= unicodeBufferSize)
					{
						paramSize = MAX( 0, unicodeBufferSize - 1 );
					}

					StringFuncs<T>::Copy( outputPos, value, paramSize );

					unicodeBufferSize -= paramSize;
					outputPos += paramSize;
					formatString = varEnd + 1;
				}
			}
		}

		if (shouldAdvance)
		{
			//copy it over, char by char
			*outputPos = *formatString;

			outputPos++;
			unicodeBufferSize--;

			formatString++;
		}
	}

	// ensure null termination
	*outputPos = '\0';
}

void CLocalizedStringTable::ConstructStringKeyValuesInternal(char *unicodeOutput, int unicodeBufferSizeInBytes, const char *formatString, KeyValues *localizationVariables)
{
	ConstructStringKeyValuesInternal_Impl<char>( unicodeOutput, unicodeBufferSizeInBytes, formatString, localizationVariables );
}

void CLocalizedStringTable::ConstructStringKeyValuesInternal(wchar_t *unicodeOutput, int unicodeBufferSizeInBytes, const wchar_t *formatString, KeyValues *localizationVariables)
{
	ConstructStringKeyValuesInternal_Impl<wchar_t>( unicodeOutput, unicodeBufferSizeInBytes, formatString, localizationVariables );
}

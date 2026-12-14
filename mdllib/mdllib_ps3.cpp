#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "mdllib_common.h"
#include "tier0/threadtools.h"

namespace
{

IMdlLib *LoadPs3ModelLibrary()
{
	wchar_t path[MAX_PATH];
	const DWORD length = GetEnvironmentVariableW( L"PORTAL2_PS3_MDLLIB", path, ARRAYSIZE( path ) );
	if ( length == 0 )
		return NULL;

	// Deliberately require a full drive path to the SDK's DLL.
	if ( length >= ARRAYSIZE( path ) || length < 3 || path[1] != L':' || ( path[2] != L'\\' && path[2] != L'/' ) )
	{
		Log_Warning( LOG_MDL_LIB, "PORTAL2_PS3_MDLLIB must name the Dino D-Day SDK mdllib.dll by absolute path.\n" );
		return NULL;
	}

	HMODULE module = LoadLibraryExW( path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH );
	if ( !module )
	{
		Log_Warning( LOG_MDL_LIB, "Could not load the configured PS3 model library (Windows error %lu).\n", GetLastError() );
		return NULL;
	}

	HMODULE self = NULL;
	GetModuleHandleExW( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		reinterpret_cast<LPCWSTR>( &LOG_MDL_LIB ), &self );

	IMdlLib *pBackend = NULL;
	if ( self && module != self )
	{
		CreateInterfaceFn factory = reinterpret_cast<CreateInterfaceFn>( GetProcAddress( module, "CreateInterface" ) );
		if ( factory )
			pBackend = static_cast<IMdlLib *>( factory( MDLLIB_INTERFACE_VERSION, NULL ) );
	}

	if ( !pBackend )
	{
		Log_Warning( LOG_MDL_LIB, "The configured PS3 model library did not supply a separate %s interface.\n", MDLLIB_INTERFACE_VERSION );
		FreeLibrary( module );
	}

	// Keep the successful load alive for the process. Returned strip-info objects
	// call back into the SDK, even after the conversion itself returns.
	return pBackend;
}

CThreadFastMutex s_Ps3ModelLibraryMutex;
IMdlLib *s_pPs3ModelLibrary = NULL;
bool s_bPs3ModelLibraryChecked = false;

} // namespace

IMdlLib *GetPs3ModelLibrary()
{
	AUTO_LOCK( s_Ps3ModelLibraryMutex );
	if ( !s_bPs3ModelLibraryChecked )
	{
		s_pPs3ModelLibrary = LoadPs3ModelLibrary();
		s_bPs3ModelLibraryChecked = true;
	}
	return s_pPs3ModelLibrary;
}

bool CMdlLib::PrepareModelForPs3( CUtlBuffer &mdlBuffer, CUtlBuffer &vvdBuffer, CUtlBuffer &vtxBuffer, IMdlStripInfo **ppStripInfo )
{
	IMdlLib *pBackend = GetPs3ModelLibrary();
	return pBackend && pBackend->PrepareModelForPs3( mdlBuffer, vvdBuffer, vtxBuffer, ppStripInfo );
}

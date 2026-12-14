// Win32 declarations used by the Miles voice and MP3 wrappers.
#ifndef MILES_WIN32_ABI_H
#define MILES_WIN32_ABI_H
#pragma once

#include "tier0/platform.h"

static_assert( sizeof( void * ) == 4, "Miles declarations require Win32 pointers" );

#define AILCALLBACK __stdcall

typedef int32 S32;
typedef uint32 U32;
typedef uintp UINTa;
typedef UINTa HPROVIDER;
typedef UINTa HPROPERTY;
typedef UINTa HASISTREAM;
typedef struct _DIG_DRIVER *HDIGDRIVER;

typedef S32 ( AILCALLBACK *AILASIFETCHCB )( UINTa user, void *pBuffer, S32 bytes, S32 offset );
typedef void *( AILCALLBACK *MSSAllocInfoFn )( UINTa, UINTa, UINTa, UINTa );
typedef void ( AILCALLBACK *MSSFreeInfoFn )( UINTa, UINTa, UINTa, UINTa );
typedef HASISTREAM ( AILCALLBACK *ASI_STREAM_OPEN )( MSSAllocInfoFn allocate, MSSFreeInfoFn release,
	UINTa user, AILASIFETCHCB fetch, U32 totalBytes );
typedef U32 ( AILCALLBACK *ASI_STREAM_PROCESS )( HASISTREAM stream, void *pBuffer, U32 bytes );
typedef S32 ( AILCALLBACK *ASI_STREAM_CLOSE )( HASISTREAM stream );
typedef S32 ( AILCALLBACK *ASI_STREAM_SEEK )( HASISTREAM stream, S32 offset );
typedef S32 ( AILCALLBACK *ASI_STREAM_PROPERTY )( HASISTREAM stream, HPROPERTY property,
	void *pPrevious, const void *pNew, void *pCurrent );

enum RIB_ENTRY_TYPE
{
	RIB_FUNCTION = 0,
	RIB_PROPERTY = 1
};

struct RIB_INTERFACE_ENTRY
{
	RIB_ENTRY_TYPE type;
	const char *pName;
	UINTa *pDestination;
	U32 subtype;
};

static_assert( sizeof( RIB_INTERFACE_ENTRY ) == 16, "Unexpected Miles interface entry layout" );

typedef S32 RIBRESULT;
const RIBRESULT RIB_NOERR = 0;
const S32 MSS_MC_51_DISCRETE = 0x60;

extern "C"
{
	__declspec( dllimport ) S32 __stdcall AIL_startup();
	__declspec( dllimport ) void __stdcall AIL_shutdown();
	__declspec( dllimport ) void __stdcall AIL_set_redist_directory( const char *pDirectory );
	__declspec( dllimport ) HDIGDRIVER __stdcall AIL_open_digital_driver( U32 rate, S32 bits,
		S32 channelMode, U32 flags );
	__declspec( dllimport ) void __stdcall AIL_close_digital_driver( HDIGDRIVER driver );
	__declspec( dllimport ) HPROVIDER __stdcall RIB_find_files_provider( const char *pInterface,
		const char *pOutputProperty, const char *pOutputType, const char *pInputProperty, const char *pInputType );
}

void RIB_free_provider_library( HPROVIDER provider );
RIBRESULT RIB_request_interface( HPROVIDER provider, const char *pInterface, U32 count, const RIB_INTERFACE_ENTRY *pEntries );

#define FN( function ) { RIB_FUNCTION, #function, reinterpret_cast<UINTa *>( &(function) ), 0 }
#define PR( name, property ) { RIB_PROPERTY, name, &(property), 0 }

template <size_t count>
inline RIBRESULT RIB_request( HPROVIDER provider, const char *pInterface, const RIB_INTERFACE_ENTRY (&entries)[count] )
{
	return RIB_request_interface( provider, pInterface, static_cast<U32>( count ), entries );
}

#endif

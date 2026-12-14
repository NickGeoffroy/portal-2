// Win32 declarations for the Bink runtime used by valve_avi.
#ifndef BINK_WIN32_ABI_H
#define BINK_WIN32_ABI_H
#pragma once

#include "tier0/platform.h"

#define RADLINK __stdcall
#define PTR4
typedef uint32 U32;
typedef int32 S32;

const U32 BINKNOFRAMEBUFFERS = 0x00000400;
const U32 BINKPRELOADALL = 0x00002000;
const U32 BINKSNDTRACK = 0x00004000;
const U32 BINKFROMMEMORY = 0x04000000;

// Only the fields consumed by the wrapper are declared here. The runtime owns the handle.
struct BinkMovie
{
	U32 Width;
	U32 Height;
	U32 Frames;
	U32 FrameNum;
	U32 LastFrameNum;
	U32 FrameRate;
	U32 FrameRateDiv;
	uint8 reserved[0xE0 - 0x1C];
	U32 NumTracks;
};
typedef BinkMovie *HBINK;

struct BinkPlane
{
	S32 Allocate;
	void *Buffer;
	U32 BufferPitch;
};

struct BinkFramePlanes
{
	BinkPlane YPlane;
	BinkPlane cRPlane;
	BinkPlane cBPlane;
	BinkPlane APlane;
};

struct BINKFRAMEBUFFERS
{
	S32 TotalFrames;
	U32 YABufferWidth;
	U32 YABufferHeight;
	U32 cRcBBufferWidth;
	U32 cRcBBufferHeight;
	U32 FrameNum;
	BinkFramePlanes Frames[2];
};

static_assert( sizeof( void * ) == 4, "Bink declarations require Win32 pointers" );
static_assert( offsetof( BinkMovie, NumTracks ) == 0xE0, "Unexpected Bink track count offset" );
static_assert( offsetof( BINKFRAMEBUFFERS, Frames ) == 0x18, "Unexpected Bink frame plane offset" );
static_assert( sizeof( BINKFRAMEBUFFERS ) == 0x78, "Unexpected Bink frame buffer size" );

struct BINKSUMMARY
{
	U32 Width, Height, TotalTime, FileFrameRate, FileFrameRateDiv, FrameRate, FrameRateDiv;
	U32 TotalOpenTime, TotalFrames, TotalPlayedFrames, SkippedFrames, SkippedBlits, SoundSkips;
	U32 TotalBlitTime, TotalReadTime, TotalVideoDecompTime, TotalAudioDecompTime;
	U32 TotalIdleReadTime, TotalBackReadTime, TotalReadSpeed;
	U32 SlowestFrameTime, Slowest2FrameTime, SlowestFrameNum, Slowest2FrameNum;
	U32 AverageDataRate, AverageFrameSize, HighestMemAmount, TotalIOMemory, HighestIOUsed;
	U32 Highest1SecRate, Highest1SecFrame;
};

static_assert( sizeof( BINKSUMMARY ) == 0x7C, "Unexpected Bink summary size" );

typedef void *( RADLINK *BinkAllocateFn )( U32 bytes );
typedef void ( RADLINK *BinkFreeFn )( void *pMemory );
typedef void *( RADLINK *BinkSoundOpenFn )( uintp device );

extern "C"
{
	__declspec( dllimport ) HBINK RADLINK BinkOpen( const char *pFile, U32 flags );
	__declspec( dllimport ) void RADLINK BinkClose( HBINK movie );
	__declspec( dllimport ) void RADLINK BinkSetMemory( BinkAllocateFn allocate, BinkFreeFn release );
	__declspec( dllimport ) void RADLINK BinkGetFrameBuffersInfo( HBINK movie, BINKFRAMEBUFFERS *pBuffers );
	__declspec( dllimport ) void RADLINK BinkRegisterFrameBuffers( HBINK movie, BINKFRAMEBUFFERS *pBuffers );
	__declspec( dllimport ) void RADLINK BinkGetSummary( HBINK movie, BINKSUMMARY *pSummary );
	__declspec( dllimport ) S32 RADLINK BinkDoFrame( HBINK movie );
	__declspec( dllimport ) void RADLINK BinkNextFrame( HBINK movie );
	__declspec( dllimport ) S32 RADLINK BinkWait( HBINK movie );
	__declspec( dllimport ) S32 RADLINK BinkShouldSkip( HBINK movie );
	__declspec( dllimport ) void RADLINK BinkGoto( HBINK movie, U32 frame, U32 flags );
	__declspec( dllimport ) S32 RADLINK BinkPause( HBINK movie, S32 pause );
	__declspec( dllimport ) void RADLINK BinkSetSoundTrack( U32 count, const U32 *pTracks );
	__declspec( dllimport ) U32 RADLINK BinkGetTrackID( HBINK movie, U32 track );
	__declspec( dllimport ) void RADLINK BinkSetVolume( HBINK movie, U32 track, S32 volume );
	__declspec( dllimport ) void RADLINK BinkSetMixBinVolumes( HBINK movie, U32 track, const U32 *pBins,
		const S32 *pVolumes, U32 count );
	__declspec( dllimport ) S32 RADLINK BinkSetSoundSystem( BinkSoundOpenFn open, uintp device );
	__declspec( dllimport ) void *RADLINK BinkOpenDirectSound( uintp device );
	__declspec( dllimport ) void *RADLINK BinkOpenMiles( uintp device );
	__declspec( dllimport ) void *RADLINK BinkOpenWaveOut( uintp device );
}

inline S32 BinkSoundUseDirectSound( void *pDevice )
{
	return BinkSetSoundSystem( BinkOpenDirectSound, reinterpret_cast<uintp>( pDevice ) );
}

inline S32 BinkSoundUseMiles( void *pDevice )
{
	return BinkSetSoundSystem( BinkOpenMiles, reinterpret_cast<uintp>( pDevice ) );
}

inline S32 BinkSoundUseWaveOut()
{
	return BinkSetSoundSystem( BinkOpenWaveOut, 0 );
}

#endif

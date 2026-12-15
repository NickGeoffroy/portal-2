#pragma once

class IMaterial;

// Storage sizes from the Win32 resource allocators. Construction, rendering
// and destruction still live in the recovered graphics backend.
class CPuzzleModel
{
public:
	CPuzzleModel( const char *, bool );
	float GetSequenceCycleRate( int );
	bool IsSequenceLooping( int );

private:
	alignas(8) unsigned char storage[0x158];
};

class CPuzzleTexture
{
public:
	CPuzzleTexture( const char *, bool );
	IMaterial *GetMaterial();

private:
	alignas(4) unsigned char storage[0x20];
};

static_assert( sizeof( CPuzzleModel ) == 0x158 && sizeof( CPuzzleTexture ) == 0x20,
	"Win32 resource allocation sizes" );

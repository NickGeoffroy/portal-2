#pragma once

#include "itemVMFExport.h"
#include "materialsystem/materialsystemutil.h"

// Model construction and rendering still use the Win32 backend.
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
	virtual ~CPuzzleTexture();
	bool LoadTexture();
	void UnloadTexture();
	IMaterial *GetMaterial();

private:
	QString m_path;
	bool m_resolve;
	CMaterialReference m_unlit, m_lit;
};

static_assert( sizeof( CPuzzleModel ) == 0x158 && sizeof( CPuzzleTexture ) == 0x20,
	"Win32 resource allocation sizes" );

#pragma once
#include "tier1/KeyValues.h"

// The editor's file reader uses the game filesystem and the Win32 KeyValues layout.
class CKeyValues : public KeyValues
{
public:
	explicit CKeyValues( const char *name ) : KeyValues( name ) {}
	bool LoadFromFile( const char *path );
	bool SaveToFile( const char *path );
};

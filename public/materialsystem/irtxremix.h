//===========================================================================//
//
// Purpose: Lets the engine hand scene data to the RTX Remix renderer.
//
// Only shaderapirtx.dll exposes this interface. The engine asks that module
// for it directly, because nothing else in the material system needs it.
//
//===========================================================================//

#ifndef IRTXREMIX_H
#define IRTXREMIX_H

#ifdef _WIN32
#pragma once
#endif

#include "tier1/interface.h"

// A small quad that a Remix mod uses as an anchor for lights and other
// additions to a map. The index selects the size of the quad, which makes
// its mesh hash unique. Angles are in radians.
struct RtxRemixMarker_t
{
	int		m_nIndex;
	float	m_flOrigin[3];
	float	m_flAngles[3];
	float	m_flScale[3];
};

abstract_class IRtxRemix
{
public:
	// Draws the markers into the view that is being rendered. Call on the
	// render thread while the view and projection matrices of that view are set.
	// Returns false when Remix would not ray trace a draw in the current pass
	// (depth-only pass, off-screen render target); try again in a later pass.
	virtual bool DrawMarkers( const RtxRemixMarker_t *pMarkers, int nCount ) = 0;
};

#define RTX_REMIX_INTERFACE_VERSION "RtxRemix001"

#endif // IRTXREMIX_H

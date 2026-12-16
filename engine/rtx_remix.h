//===========================================================================//
//
// Purpose: Engine support for the RTX Remix renderer, selected with -rtx.
//
// A path tracer needs the geometry around the camera, not just the part the
// camera looks at. Surfaces behind the player still cast shadows and show up
// in reflections. Render passes that only exist to feed shader effects are
// switched off, because Remix replaces those effects.
//
//===========================================================================//

#ifndef RTX_REMIX_H
#define RTX_REMIX_H

#ifdef _WIN32
#pragma once
#endif

#include "mathlib/vector.h"

// True when the game was started with -rtx.
bool RtxRemix_IsEnabled();

// Applies the settings Remix depends on. Call once per rendered frame.
void RtxRemix_UpdateConVars();

// True if a box is close enough to the camera to be kept regardless of the
// view frustum and of which way its surfaces face.
bool RtxRemix_KeepBox( const Vector &vecCenter, const Vector &vecHalfDiagonal );

// Draws the marker quads of the current map, which a Remix mod uses as
// anchors for its lights. Call while the main view is being rendered.
void RtxRemix_DrawMarkers();

#endif // RTX_REMIX_H

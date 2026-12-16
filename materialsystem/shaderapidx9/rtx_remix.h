//===========================================================================//
//
// Purpose: Fixed-function draw submission for the RTX Remix renderer.
//
// RTX Remix builds its ray-traced scene from Direct3D 9 draw calls. It only
// accepts geometry that arrives without a vertex shader, in object space,
// with the world, view and projection matrices set on the device. This file
// is compiled into every shader API module but only shaderapirtx enables it.
//
//===========================================================================//

#ifndef RTX_REMIX_H
#define RTX_REMIX_H

#ifdef _WIN32
#pragma once
#endif

#ifdef SHADERAPIRTX

struct matrix3x4_t;

// Called once per frame, before any draw call.
void RtxRemix_BeginFrame();

// Wrap every draw call with this pair. Pass the pose-to-world matrices of
// the instance being drawn, or NULL to use the current model matrix.
// Returns false if the draw call should be skipped. Call EndDraw either way.
bool RtxRemix_BeginDraw( const matrix3x4_t *pPoseToWorld, int nBoneCount );
void RtxRemix_EndDraw();

#endif // SHADERAPIRTX

#endif // RTX_REMIX_H

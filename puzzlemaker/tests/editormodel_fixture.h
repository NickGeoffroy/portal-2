#pragma once

// Resource and reader probes supply their own model constructors. Neither
// fixture should reach the game's renderable or animation entry points.
CStudioHdr::CStudioHdr() : m_pStudioHdr( nullptr ), m_pVModel( nullptr ) {}
void CStudioHdr::Term() {}
#ifndef PUZZLEMAKER_TEST_EDITOR_LIFETIME
CPuzzleModel::~CPuzzleModel() = default;
#endif
const Vector &CPuzzleModel::GetRenderOrigin() { UnexpectedServiceCall(); }
const QAngle &CPuzzleModel::GetRenderAngles() { UnexpectedServiceCall(); }
const model_t *CPuzzleModel::GetModel() const { UnexpectedServiceCall(); }
bool CPuzzleModel::ShouldDraw() { UnexpectedServiceCall(); }
int CPuzzleModel::DrawModel( int, const RenderableInstance_t & ) { UnexpectedServiceCall(); }
const matrix3x4_t &CPuzzleModel::RenderableToWorldTransform() { UnexpectedServiceCall(); }
void CPuzzleModel::GetRenderBounds( Vector &, Vector & ) { UnexpectedServiceCall(); }
void CPuzzleModel::GetRenderBoundsWorldspace( Vector &, Vector & ) { UnexpectedServiceCall(); }
bool CPuzzleModel::SetupBones( matrix3x4a_t *, int, int, float ) { UnexpectedServiceCall(); }
void DefaultRenderBoundsWorldspace( IClientRenderable *, Vector &, Vector & ) { UnexpectedServiceCall(); }

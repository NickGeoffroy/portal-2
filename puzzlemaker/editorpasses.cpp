#include "editorclient.h"
#include "itemVMFExport.h"
#include "materialsystem/materialsystemutil.h"
#include "istudiorender.h"
#include "engine/ivmodelrender.h"
#include "tier1/convar.h"

extern IStudioRender *g_pStudioRender;
extern IVModelRender *modelrender;

// Only the prefix accessed by these passes. The graphics backend owns the
// complete state and can replace it when entering or leaving a scope.
struct GLGlobalState
{
	IMatRenderContext *context;
	unsigned char state[0x38];
	bool shadows, flashlight, glow;
	unsigned char flags[5];
	CMaterialReference overrideMaterial;
};
static_assert( offsetof( GLGlobalState, shadows ) == 0x3c &&
	offsetof( GLGlobalState, overrideMaterial ) == 0x44, "Win32 graphics state" );

GLGlobalState &CPuzzleMaker::GLState()
{
	static_assert( offsetof( CPuzzleMaker, m_gl ) == 0x24, "Win32 graphics state pointer" );
	return *m_gl;
}

void CPuzzleMaker::UpdateDepthShadowMap( FlashlightState_t *light, CTextureReference *depth,
	CTextureReference *color, VMatrix *worldToShadow )
{
	static_assert( offsetof( FlashlightState_t, m_flShadowMapResolution ) == 0x74 &&
		offsetof( FlashlightState_t, m_flShadowDepthBias ) == 0x80, "Win32 shadow settings" );
	static_assert( offsetof( CPuzzleMaker, m_depthMaterial ) == 0x80 &&
		sizeof( CMaterialReference ) == sizeof( m_depthMaterial ), "Win32 shadow material" );

	CGLStateScope scope;
	if ( !light )
	{
		m_window->m_pViewport->EnableShadowMap( false, 0 );
		return;
	}

	const float resolution = light->m_flShadowMapResolution;
	const int size = int( resolution + ( resolution >= 0 ? 0.5f : -0.5f ) );
	auto *context = g_PuzzleMaker.GLState().context;
	context->PushRenderTargetAndViewport( *color, *depth, 0, 0, size, size );
	context->ClearBuffers( false, true, false );
	context->SetShadowDepthBiasFactors( light->m_flShadowSlopeScaleDepthBias, light->m_flShadowDepthBias );
	context->DepthRange( 0, 1 );
	modelrender->ForcedMaterialOverride( nullptr, OVERRIDE_DEPTH_WRITE );
	g_PuzzleMaker.GLState().overrideMaterial = *reinterpret_cast<CMaterialReference *>( m_depthMaterial );
	m_window->m_pViewport->EnableShadowMap( true, size );
	m_window->m_pViewport->Draw3DScene( RenderPass_t( 3 ) );
	g_PuzzleMaker.GLState().overrideMaterial = CMaterialReference();
	modelrender->ForcedMaterialOverride( nullptr );
	g_PuzzleMaker.GLState().context->PopRenderTargetAndViewport();
}

void CPuzzleMaker::RenderFlashlightPass( FlashlightState_t *light, CTextureReference *depth, VMatrix *worldToShadow )
{
	if ( !light )
		return;

	CGLStateScope scope;
	auto *context = g_PuzzleMaker.GLState().context;
	context->SetFlashlightMode( true );
	context->SetFlashlightStateEx( *light, *worldToShadow, *depth );
	g_pStudioRender->ClearAllShadows();
	g_pStudioRender->AddShadow( nullptr, nullptr, light, worldToShadow, *depth );
	g_PuzzleMaker.GLState().flashlight = true;
	g_PuzzleMaker.GLState().shadows = true;
	m_window->m_pViewport->Draw3DScene( RenderPass_t( 4 ) );
	g_PuzzleMaker.GLState().flashlight = false;
	g_PuzzleMaker.GLState().context->SetFlashlightMode( false );
	g_pStudioRender->ClearAllShadows();
}

void CPuzzleMaker::RenderPuzzleMaker( FlashlightState_t *light, CTextureReference *depth,
	CTextureReference *color, VMatrix *worldToShadow )
{
	static ConVarRef selection( "puzzlemaker_drawselectionmeshes" );
	m_window->m_pViewport->SetShouldDrawSelectionMeshes( selection.GetBool() );
	static ConVarRef zoom( "puzzlemaker_zoom_to_mouse" );
	m_window->m_pViewport->SetZoomToMouseMode( zoom.GetInt() );

	UpdateDepthShadowMap( light, depth, color, worldToShadow );
	{
		CGLStateScope scope;
		g_PuzzleMaker.GLState().shadows = light != nullptr;
		m_window->m_pViewport->DrawBackground();
		m_window->m_pViewport->Draw3DScene( RenderPass_t( 0 ) );
	}
	RenderFlashlightPass( light, depth, worldToShadow );
}

void CPuzzleMaker::RenderPuzzleMakerGlow()
{
	CGLStateScope scope;
	UpdateScreenshotAsync();
	g_PuzzleMaker.GLState().glow = true;
	m_window->m_pViewport->Draw3DScene( RenderPass_t( 1 ) );
	g_PuzzleMaker.GLState().glow = false;
}

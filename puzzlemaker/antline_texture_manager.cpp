#include "antline_texture_manager.h"
#include "itemVMFExport.h"

CAntLineTextureManager g_AntLineTextureManager;
CAntLineTextureManager *GetAntLineTextureManager() { return &g_AntLineTextureManager; }

CAntLineTextureManager::CAntLineTextureManager()
{
	// Hollow dots and co-op door signs are only drawn in the editor.
	m_indicatorDotMaterials[INDICATOR_DOT_FULL] = QString( "signage/indicator_lights/indicator_lights_floor" );
	m_indicatorDotMaterials[INDICATOR_DOT_CORNER] = QString( "signage/indicator_lights/indicator_lights_corner_floor" );
	const char *shapes[] = {
		"signage/shape05", "signage/shape04", "signage/shape01", "signage/shape02",
		"signage/signage_shape_slash", "signage/shape03", "signage/signage_shape_sine",
		"signage/signage_shape_star", "signage/signage_shape_circle", "signage/signage_shape_wavy"
	};
	static_assert( ARRAYSIZE( shapes ) == INDICATOR_SIGNAGE_NONE, "Missing indicator material" );
	for ( int i = 0; i < INDICATOR_SIGNAGE_NONE; ++i ) m_indicatorSignageMaterials[i] = QString( shapes[i] );
	m_doorSignageMaterials[DOOR_SIGNAGE_STICKMAN] = QString( "signage/signage_exit" );
	m_doorSignageMaterials[DOOR_SIGNAGE_ARROW] = QString( "signage/signage_overlay_arrow" );
}

CAntLineTextureManager::~CAntLineTextureManager() = default;

template <size_t N>
static void LoadTextures( CQP2EditorViewport *view, unsigned (&ids)[N], const char *const (&names)[N] )
{
	for ( size_t i = 0; i < N; ++i ) ids[i] = view->LoadOpenGLTexture( QString( names[i] ) );
}

void CAntLineTextureManager::LoadAntLineTextures()
{
	auto *view = GetViewport();
	LoadTextures( view, m_indicatorDotTextures, {
		"antline_circle_full.png", "antline_circle_aperture.png", "antline_circle_hollow.png"
	} );
	LoadTextures( view, m_indicatorPanelTextures, { "signage_indicator_unchecked.png", "signage_indicator_timer.png" } );
	LoadTextures( view, m_indicatorSignageTextures, {
		"signage_shape_box.png", "signage_shape_cross.png", "signage_shape_dot.png", "signage_shape_moon.png",
		"signage_shape_slash.png", "signage_shape_triangle.png", "signage_shape_sine.png", "signage_shape_star.png",
		"signage_shape_circle.png", "signage_shape_wavy.png"
	} );
	LoadTextures( view, m_doorSignageTextures, {
		"signage_doorexit02.png", "signage_doorexit01.png", "signage_doorexit_coop_orange.png", "signage_doorexit_coop_blue.png"
	} );
}

IndicatorSignageType_t CAntLineTextureManager::GetIndicatorSignageType()
{
	auto type = IndicatorSignageType_t( m_nCurrentSignage );
	m_nCurrentSignage = ( m_nCurrentSignage + 1 ) % INDICATOR_SIGNAGE_NONE;
	return type;
}
unsigned CAntLineTextureManager::GetIndicatorDotTexture( IndicatorDotType_t type ) const
{
	return m_indicatorDotTextures[type];
}
QString CAntLineTextureManager::GetIndicatorDotMaterial( IndicatorDotType_t type ) const
{
	return m_indicatorDotMaterials[type];
}
unsigned CAntLineTextureManager::GetIndicatorSignageTexture( IndicatorSignageType_t type ) const
{
	return m_indicatorSignageTextures[type];
}
QString CAntLineTextureManager::GetIndicatorSignageMaterial( IndicatorSignageType_t type ) const
{
	return m_indicatorSignageMaterials[type];
}
unsigned CAntLineTextureManager::GetIndicatorPanelTexture( IndicatorPanelType_t type ) const
{
	return m_indicatorPanelTextures[type];
}
unsigned CAntLineTextureManager::GetDoorSignageTexture( DoorSignage_t type ) const
{
	return m_doorSignageTextures[type];
}
QString CAntLineTextureManager::GetDoorSignageMaterial( DoorSignage_t type ) const
{
	return m_doorSignageMaterials[type];
}

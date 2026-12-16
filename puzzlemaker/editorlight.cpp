#include "editorgraphics.h"
#include "tier1/convar.h"

namespace ShadowTweaks
{
	extern bool bCookie;
	extern float flDepthBias, flDepthSlopeBias, flFlashlight;
}

static Vector LightVector( const QVector3D &v )
{
	return Vector( v.v[0], v.v[1], v.v[2] );
}

bool CPuzzleMaker::GetDepthShadowState( FlashlightState_t &light )
{
	CGLStateScope scope;
	QMatrix4x4 view;
	QVector3D position, right, up, forward;
	QColor color;
	float fov;
	const bool enabled = m_window->m_pViewport->GetShadowMapParams(
		view, position, right, up, forward, fov, light.m_NearZ, light.m_FarZ, color );
	BasisToQuaternion( LightVector( forward ), LightVector( right ), LightVector( up ), light.m_quatOrientation );
	light.m_vecLightOrigin = LightVector( position );
	light.m_fHorizontalFOVDegrees = light.m_fVerticalFOVDegrees = fov;
	light.m_bEnableShadows = true;
	light.m_bShadowHighRes = true;
	light.m_bOrtho = false;
	light.m_flShadowSlopeScaleDepthBias = ShadowTweaks::flDepthSlopeBias;
	light.m_flShadowDepthBias = ShadowTweaks::flDepthBias;
	light.m_flShadowFilterSize = 3;
	light.m_nShadowQuality = 1;
	light.m_fQuadraticAtten = 0;
	light.m_fLinearAtten = 10 * light.m_FarZ;
	light.m_fConstantAtten = 0;
	light.m_FarZAtten = light.m_FarZ;
	light.m_Color[0] = color.redF();
	light.m_Color[1] = color.greenF();
	light.m_Color[2] = color.blueF();
	light.m_Color[3] = 0;
	light.m_pSpotlightTexture = ShadowTweaks::bCookie ? m_securityLight : m_flashlight;
	light.m_nSpotlightTextureFrame = 0;
	static ConVarRef brightness( "r_flashlightbrightness" );
	light.m_fBrightnessScale = ( 0.25f / brightness.GetFloat() ) * ShadowTweaks::flFlashlight;
	return enabled;
}

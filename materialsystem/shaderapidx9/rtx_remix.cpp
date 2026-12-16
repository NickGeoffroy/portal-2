//===========================================================================//
//
// Purpose: Fixed-function draw submission for the RTX Remix renderer.
//
//===========================================================================//

#ifdef SHADERAPIRTX

#include "locald3dtypes.h"
#include "shaderapidx8_global.h"
#include "shaderapi/ishaderapi.h"
#include "imaterialinternal.h"
#include "shaderapidx8.h"
#include "vertexshaderdx8.h"
#include "mathlib/mathlib.h"
#include "tier1/strtools.h"
#include "convar.h"
#include "materialsystem/irtxremix.h"
#include "rtx_remix.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// 0 keeps every vertex shader. Remix then relies on vertex capture alone.
static ConVar rtx_fixedfunction( "rtx_fixedfunction", "1", 0, "Submit draw calls to RTX Remix without a vertex shader." );

// Draws without a perspective projection are the HUD, menus and full-screen
// passes. Remix rasterizes them on top of the path-traced image. Their pixel
// shaders expect inputs that only the matching vertex shader provides.
static ConVar rtx_screenspace( "rtx_screenspace", "1", 0,
	"How -rtx draws the HUD, menus and full-screen passes. 0 = keep the pixel shader, 1 = texture times vertex color, 2 = skip them." );

// These shaders build their geometry in the vertex shader, for example by
// expanding a particle into a camera-facing quad. Their vertex buffers make
// no sense to the fixed-function pipeline, so they keep the shader.
static const char *s_pVertexShaderOnly[] =
{
	"spritecard",
	"splinerope",
	"particlesphere",
	"cable",
};

// Remix turns a quad into a ray portal when its first texture is one that
// rtx.conf lists in rtx.rayPortalModelTextureHashes. The game's own portal
// material is animated and never has the same hash twice, so the portal quads
// get these two fixed textures instead. The order is blue, orange.
static const char *s_pPortalTextureFile[2] =
{
	"rtx-remix\\textures\\portal_blue.png",
	"rtx-remix\\textures\\portal_orange.png",
};
static IDirect3DTexture9 *s_pPortalTexture[2];
static bool s_bPortalTexturesLoaded = false;
static bool s_bTextureReplaced = false;
static IDirect3DBaseTexture9 *s_pReplacedTexture = NULL;
static DWORD s_nReplacedTextureFactor = 0;

static bool s_bVertexShaderRemoved = false;
static bool s_bPixelShaderRemoved = false;
static bool s_bTransformValid[3];
static D3DXMATRIX s_Transform[3];

static void SetCachedTransform( int nSlot, D3DTRANSFORMSTATETYPE nState, const D3DXMATRIX &matrix )
{
	if ( s_bTransformValid[nSlot] && !memcmp( &s_Transform[nSlot], &matrix, sizeof( D3DXMATRIX ) ) )
		return;

	s_Transform[nSlot] = matrix;
	s_bTransformValid[nSlot] = true;
	Dx9Device()->SetTransform( nState, &matrix );
}

static bool NeedsVertexShader( IMaterialInternal *pMaterial )
{
	if ( !pMaterial )
		return false;

	const char *pShaderName = pMaterial->GetShaderName();
	if ( !pShaderName )
		return false;

	for ( int i = 0; i < ARRAYSIZE( s_pVertexShaderOnly ); ++i )
	{
		if ( !Q_strnicmp( pShaderName, s_pVertexShaderOnly[i], Q_strlen( s_pVertexShaderOnly[i] ) ) )
			return true;
	}
	return false;
}

// Returns 0 for the blue portal, 1 for the orange portal, -1 for anything else.
static int RayPortalIndex( IMaterialInternal *pMaterial )
{
	static const char s_Suffix[] = "portalstaticoverlay_";
	const int nSuffixLength = sizeof( s_Suffix ) - 1;

	const char *pName = pMaterial ? pMaterial->GetName() : NULL;
	if ( !pName )
		return -1;

	int nLength = Q_strlen( pName );
	if ( nLength < nSuffixLength + 1 )
		return -1;

	const char *pTail = pName + nLength - ( nSuffixLength + 1 );
	if ( Q_strnicmp( pTail, s_Suffix, nSuffixLength ) )
		return -1;

	if ( pTail[nSuffixLength] == '1' )
		return 0;
	if ( pTail[nSuffixLength] == '2' )
		return 1;
	return -1;
}

static IDirect3DTexture9 *RayPortalTexture( int nPortal )
{
	if ( !s_bPortalTexturesLoaded )
	{
		s_bPortalTexturesLoaded = true;
		for ( int i = 0; i < 2; ++i )
		{
			// Managed pool, so the textures survive a device reset.
			if ( FAILED( D3DXCreateTextureFromFileA( Dx9Device(), s_pPortalTextureFile[i], &s_pPortalTexture[i] ) ) )
			{
				s_pPortalTexture[i] = NULL;
				Warning( "RTX Remix: cannot load %s. Portals will not show the other side.\n", s_pPortalTextureFile[i] );
			}
		}
	}
	return s_pPortalTexture[nPortal];
}

void RtxRemix_BeginFrame()
{
	// A device reset or another code path may have changed these behind our back.
	s_bTransformValid[0] = s_bTransformValid[1] = s_bTransformValid[2] = false;

	// Without a vertex shader, lighting would replace the vertex color.
	Dx9Device()->SetRenderState( D3DRS_LIGHTING, FALSE );

	// Without a pixel shader, draw the first texture tinted by the vertex color.
	Dx9Device()->SetTextureStageState( 0, D3DTSS_COLOROP, D3DTOP_MODULATE );
	Dx9Device()->SetTextureStageState( 0, D3DTSS_COLORARG1, D3DTA_TEXTURE );
	Dx9Device()->SetTextureStageState( 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE );
	Dx9Device()->SetTextureStageState( 0, D3DTSS_ALPHAOP, D3DTOP_MODULATE );
	Dx9Device()->SetTextureStageState( 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE );
	Dx9Device()->SetTextureStageState( 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE );
	Dx9Device()->SetTextureStageState( 1, D3DTSS_COLOROP, D3DTOP_DISABLE );
	Dx9Device()->SetTextureStageState( 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE );
}

bool RtxRemix_BeginDraw( const matrix3x4_t *pPoseToWorld, int nBoneCount )
{
	s_bVertexShaderRemoved = false;
	s_bPixelShaderRemoved = false;

	// Remix reads the camera from the device, also for draws that keep their shader.
	D3DXMATRIX matrix;
	ShaderAPI()->GetMatrix( MATERIAL_VIEW, (float*)&matrix );
	SetCachedTransform( 1, D3DTS_VIEW, matrix );
	ShaderAPI()->GetMatrix( MATERIAL_PROJECTION, (float*)&matrix );
	SetCachedTransform( 2, D3DTS_PROJECTION, matrix );

	// A perspective projection divides by depth, so its last column is 0, 0, 1, 0.
	bool bScreenSpace = ( matrix.m[3][3] != 0.0f );
	if ( bScreenSpace && rtx_screenspace.GetInt() == 2 )
		return false;

	if ( !rtx_fixedfunction.GetBool() || !ShaderManager()->GetCurrentVertexShader() )
		return true;

	// One world matrix per draw. Hardware-skinned meshes keep their shader.
	if ( pPoseToWorld ? ( nBoneCount > 1 ) : ( ShaderAPI()->GetCurrentNumBones() > 0 ) )
		return true;

	if ( NeedsVertexShader( ShaderAPI()->GetBoundMaterial() ) )
		return true;

	if ( pPoseToWorld )
	{
		// Source stores column vectors, Direct3D expects row vectors.
		const matrix3x4_t &pose = pPoseToWorld[0];
		matrix.m[0][0] = pose[0][0]; matrix.m[0][1] = pose[1][0]; matrix.m[0][2] = pose[2][0]; matrix.m[0][3] = 0.0f;
		matrix.m[1][0] = pose[0][1]; matrix.m[1][1] = pose[1][1]; matrix.m[1][2] = pose[2][1]; matrix.m[1][3] = 0.0f;
		matrix.m[2][0] = pose[0][2]; matrix.m[2][1] = pose[1][2]; matrix.m[2][2] = pose[2][2]; matrix.m[2][3] = 0.0f;
		matrix.m[3][0] = pose[0][3]; matrix.m[3][1] = pose[1][3]; matrix.m[3][2] = pose[2][3]; matrix.m[3][3] = 1.0f;
	}
	else
	{
		ShaderAPI()->GetMatrix( MATERIAL_MODEL, (float*)&matrix );
	}
	SetCachedTransform( 0, D3DTS_WORLD, matrix );

	// The pixel shader stays bound. Remix takes the material from sampler 0.
	Dx9Device()->SetVertexShader( NULL );
	s_bVertexShaderRemoved = true;

	int nPortal = bScreenSpace ? -1 : RayPortalIndex( ShaderAPI()->GetBoundMaterial() );
	IDirect3DTexture9 *pPortalTexture = ( nPortal >= 0 ) ? RayPortalTexture( nPortal ) : NULL;
	if ( pPortalTexture )
	{
		s_pReplacedTexture = NULL;
		Dx9Device()->GetTexture( 0, &s_pReplacedTexture );
		Dx9Device()->SetTexture( 0, pPortalTexture );

		// The client stores two animated values in the color of the portal
		// material: red = how closed the surface is, green = how far the oval
		// has grown.
		float flClosed = 1.0f, flOpen = 1.0f, flUnused;
		ShaderAPI()->GetBoundMaterial()->GetColorModulation( &flClosed, &flOpen, &flUnused );
		flClosed = clamp( flClosed, 0.0f, 1.0f );
		flOpen = clamp( flOpen, 0.0f, 1.0f );

		// The portal texture is an oval. Enlarging the texture coordinates
		// around the center shrinks it, down to a fifth for a portal that has
		// just been placed.
		float flScale = 5.0f - 4.0f * flOpen;
		D3DXMATRIX textureMatrix;
		D3DXMatrixIdentity( &textureMatrix );
		textureMatrix.m[0][0] = flScale;
		textureMatrix.m[1][1] = flScale;
		textureMatrix.m[3][0] = 0.5f - 0.5f * flScale;
		textureMatrix.m[3][1] = 0.5f - 0.5f * flScale;
		Dx9Device()->SetTransform( D3DTS_TEXTURE0, &textureMatrix );
		Dx9Device()->SetTextureStageState( 0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2 );

		// Remix reads the alpha of the texture factor: 255 keeps the portal
		// surface closed, 0 lets rays through to the other portal.
		Dx9Device()->GetRenderState( D3DRS_TEXTUREFACTOR, &s_nReplacedTextureFactor );
		Dx9Device()->SetRenderState( D3DRS_TEXTUREFACTOR, D3DCOLOR_RGBA( 0, 0, 0, (int)( flClosed * 255.0f + 0.5f ) ) );
		Dx9Device()->SetTextureStageState( 0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR );
		s_bTextureReplaced = true;
	}

	if ( ( pPortalTexture || ( bScreenSpace && rtx_screenspace.GetInt() == 1 ) ) && ShaderManager()->GetCurrentPixelShader() )
	{
		Dx9Device()->SetPixelShader( NULL );
		s_bPixelShaderRemoved = true;
	}
	return true;
}

void RtxRemix_EndDraw()
{
	if ( s_bTextureReplaced )
	{
		Dx9Device()->SetTexture( 0, s_pReplacedTexture );
		Dx9Device()->SetRenderState( D3DRS_TEXTUREFACTOR, s_nReplacedTextureFactor );
		Dx9Device()->SetTextureStageState( 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE );
		Dx9Device()->SetTextureStageState( 0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE );
		if ( s_pReplacedTexture )
		{
			s_pReplacedTexture->Release();
			s_pReplacedTexture = NULL;
		}
		s_bTextureReplaced = false;
	}

	if ( s_bPixelShaderRemoved )
	{
		Dx9Device()->SetPixelShader( (IDirect3DPixelShader9*)ShaderManager()->GetCurrentPixelShader() );
		s_bPixelShaderRemoved = false;
	}

	if ( !s_bVertexShaderRemoved )
		return;

	// The shader manager still believes its shader is bound. Make that true again.
	Dx9Device()->SetVertexShader( (IDirect3DVertexShader9*)ShaderManager()->GetCurrentVertexShader() );
	s_bVertexShaderRemoved = false;
}

//-----------------------------------------------------------------------------
// Markers. The quad must reach Remix exactly as p2-rtx draws it: four
// vertices of position, color and one texture coordinate, as a strip without
// an index buffer. The p2-rtx base mod finds it by the hash of that mesh.
//-----------------------------------------------------------------------------
static const char *s_pMarkerTextureFile = "rtx-remix\\textures\\white.dds";
static IDirect3DTexture9 *s_pMarkerTexture = NULL;
static bool s_bMarkerTextureLoaded = false;

struct RtxMarkerVertex_t
{
	D3DXVECTOR3 m_Position;
	D3DCOLOR m_Color;
	float m_flU, m_flV;
};

class CRtxRemix : public IRtxRemix
{
public:
	virtual bool DrawMarkers( const RtxRemixMarker_t *pMarkers, int nCount );
};

static CRtxRemix s_RtxRemix;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CRtxRemix, IRtxRemix, RTX_REMIX_INTERFACE_VERSION, s_RtxRemix );

// Remix ray traces a draw only when it writes colour to a render target of the size of
// the back buffer. Depth pre-passes and off-screen views fail that test.
static bool RemixWouldTraceCurrentPass()
{
	DWORD nColorWrite = 0;
	Dx9Device()->GetRenderState( D3DRS_COLORWRITEENABLE, &nColorWrite );
	const DWORD nRgb = D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE;
	if ( ( nColorWrite & nRgb ) != nRgb )
		return false;

	bool bPrimary = false;
	IDirect3DSurface9 *pTarget = NULL;
	IDirect3DSurface9 *pBackBuffer = NULL;
	if ( SUCCEEDED( Dx9Device()->GetRenderTarget( 0, &pTarget ) ) && pTarget &&
		 SUCCEEDED( Dx9Device()->GetBackBuffer( 0, 0, D3DBACKBUFFER_TYPE_MONO, &pBackBuffer ) ) && pBackBuffer )
	{
		D3DSURFACE_DESC target, backBuffer;
		if ( SUCCEEDED( pTarget->GetDesc( &target ) ) && SUCCEEDED( pBackBuffer->GetDesc( &backBuffer ) ) )
		{
			bPrimary = target.Width == backBuffer.Width && target.Height == backBuffer.Height;
		}
	}
	if ( pTarget ) pTarget->Release();
	if ( pBackBuffer ) pBackBuffer->Release();
	return bPrimary;
}

bool CRtxRemix::DrawMarkers( const RtxRemixMarker_t *pMarkers, int nCount )
{
	if ( nCount <= 0 || !Dx9Device() )
		return true;

	D3DXMATRIX matrix;
	ShaderAPI()->GetMatrix( MATERIAL_PROJECTION, (float*)&matrix );
	if ( matrix.m[3][3] != 0.0f )
		return false;		// not a perspective view
	if ( !RemixWouldTraceCurrentPass() )
		return false;
	SetCachedTransform( 2, D3DTS_PROJECTION, matrix );
	ShaderAPI()->GetMatrix( MATERIAL_VIEW, (float*)&matrix );
	SetCachedTransform( 1, D3DTS_VIEW, matrix );

	if ( !s_bMarkerTextureLoaded )
	{
		s_bMarkerTextureLoaded = true;
		if ( FAILED( D3DXCreateTextureFromFileA( Dx9Device(), s_pMarkerTextureFile, &s_pMarkerTexture ) ) )
		{
			s_pMarkerTexture = NULL;
			Warning( "RTX Remix: cannot load %s. The lights of the Remix mod will be missing.\n", s_pMarkerTextureFile );
		}
	}
	if ( !s_pMarkerTexture )
		return true;

	// The shader API caches all of this state, so put every piece back.
	IDirect3DBaseTexture9 *pOldTexture = NULL;
	IDirect3DVertexDeclaration9 *pOldDeclaration = NULL;
	IDirect3DVertexBuffer9 *pOldStream = NULL;
	UINT nOldOffset = 0, nOldStride = 0;
	DWORD nOldBlend = FALSE;
	Dx9Device()->GetTexture( 0, &pOldTexture );
	Dx9Device()->GetVertexDeclaration( &pOldDeclaration );
	Dx9Device()->GetStreamSource( 0, &pOldStream, &nOldOffset, &nOldStride );
	Dx9Device()->GetRenderState( D3DRS_ALPHABLENDENABLE, &nOldBlend );

	Dx9Device()->SetVertexShader( NULL );
	Dx9Device()->SetPixelShader( NULL );
	Dx9Device()->SetTexture( 0, s_pMarkerTexture );
	Dx9Device()->SetRenderState( D3DRS_ALPHABLENDENABLE, FALSE );
	Dx9Device()->SetFVF( D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1 );

	for ( int i = 0; i < nCount; ++i )
	{
		const RtxRemixMarker_t &marker = pMarkers[i];
		int nIndex = marker.m_nIndex;
		float flIndex = (float)nIndex;
		float flSize = 4.1337f + flIndex * 0.01f;
		float flCoord = flIndex / 100.0f;

		RtxMarkerVertex_t verts[4];
		verts[0].m_Position = D3DXVECTOR3( -flSize, -flSize, 0.0f );
		verts[0].m_Color = D3DCOLOR_XRGB( nIndex, 0, 0 );
		verts[0].m_flU = 0.0f; verts[0].m_flV = flCoord;
		verts[1].m_Position = D3DXVECTOR3( flSize, -flSize, 0.0f );
		verts[1].m_Color = D3DCOLOR_XRGB( 0, nIndex, 0 );
		verts[1].m_flU = flCoord; verts[1].m_flV = 0.0f;
		verts[2].m_Position = D3DXVECTOR3( flSize, flSize, 0.0f );
		verts[2].m_Color = D3DCOLOR_XRGB( 0, 0, nIndex );
		verts[2].m_flU = 0.0f; verts[2].m_flV = flCoord;
		verts[3].m_Position = D3DXVECTOR3( -flSize, flSize, 0.0f );
		verts[3].m_Color = D3DCOLOR_XRGB( nIndex, 0, nIndex );
		verts[3].m_flU = 0.0f; verts[3].m_flV = flCoord;

		D3DXMATRIX scale, rotationX, rotationY, rotationZ, translation;
		D3DXMatrixScaling( &scale, marker.m_flScale[0], marker.m_flScale[1], marker.m_flScale[2] );
		D3DXMatrixRotationX( &rotationX, marker.m_flAngles[0] );
		D3DXMatrixRotationY( &rotationY, marker.m_flAngles[1] );
		D3DXMatrixRotationZ( &rotationZ, marker.m_flAngles[2] );
		D3DXMatrixTranslation( &translation, marker.m_flOrigin[0], marker.m_flOrigin[1], marker.m_flOrigin[2] );
		D3DXMATRIX world = scale * ( rotationZ * rotationY * rotationX ) * translation;

		Dx9Device()->SetTransform( D3DTS_WORLD, &world );
		Dx9Device()->DrawPrimitiveUP( D3DPT_TRIANGLESTRIP, 2, verts, sizeof( RtxMarkerVertex_t ) );
	}

	// The next ray-traced draw must set its own world matrix again.
	s_bTransformValid[0] = false;

	Dx9Device()->SetVertexDeclaration( pOldDeclaration );
	Dx9Device()->SetStreamSource( 0, pOldStream, nOldOffset, nOldStride );
	Dx9Device()->SetTexture( 0, pOldTexture );
	Dx9Device()->SetRenderState( D3DRS_ALPHABLENDENABLE, nOldBlend );
	Dx9Device()->SetPixelShader( (IDirect3DPixelShader9*)ShaderManager()->GetCurrentPixelShader() );
	Dx9Device()->SetVertexShader( (IDirect3DVertexShader9*)ShaderManager()->GetCurrentVertexShader() );
	if ( pOldDeclaration ) pOldDeclaration->Release();
	if ( pOldStream ) pOldStream->Release();
	if ( pOldTexture ) pOldTexture->Release();
	return true;
}

#endif // SHADERAPIRTX

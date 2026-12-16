//===========================================================================//
//
// Purpose: Engine support for the RTX Remix renderer, selected with -rtx.
//
//===========================================================================//

#include "quakedef.h"
#include "tier0/icommandline.h"
#include "tier1/strtools.h"
#include "tier1/interface.h"
#include "tier1/KeyValues.h"
#include "tier1/utlvector.h"
#include "filesystem.h"
#include "filesystem_engine.h"
#include "materialsystem/irtxremix.h"
#include "convar.h"
#include "icvar.h"
#include "client.h"
#include "host.h"
#include "cmodel_engine.h"
#include "rtx_remix.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern Vector g_CurrentViewOrigin;

static ConVar rtx_nocull_distance( "rtx_nocull_distance", "600", 0,
	"With -rtx, world geometry and displacements within this distance of the camera are drawn even outside the view frustum. -1 keeps everything in the visible set." );

static ConVar rtx_force_settings( "rtx_force_settings", "1", 0,
	"With -rtx, keep the settings RTX Remix depends on at their required values." );

struct RtxForcedConVar_t
{
	const char *m_pName;
	const char *m_pValue;
	ConVar *m_pVar;
};

// Missing names are skipped. The client registers some of these after the engine starts.
static RtxForcedConVar_t s_ForcedConVars[] =
{
	// Remix reads Direct3D state as it is set, on one thread, in draw order.
	{ "mat_queue_mode", "0" },
	{ "r_threaded_particles", "0" },

	// Sampler 0 must hold the plain surface color. Remix supplies the lighting.
	{ "mat_fullbright", "1" },
	{ "mat_fastnobump", "1" },
	{ "mat_parallaxmap", "0" },
	{ "mat_displacementmap", "0" },

	// World-space vertices need no bone matrices in a vertex shader.
	{ "mat_softwareskin", "1" },
	{ "r_lod", "0" },
	{ "r_staticprop_lod", "0" },

	// The batched fast paths skip the per-draw state the fixed-function path reads.
	{ "cl_brushfastpath", "0" },
	{ "cl_modelfastpath", "0" },
	{ "cl_tlucfastpath", "0" },

	// Extra views and screen-space passes that Remix replaces.
	{ "r_3dsky", "0" },
	{ "r_flashlightrender", "0" },
	{ "r_dopixelvisibility", "0" },
	{ "r_WaterDrawRefraction", "0" },
	{ "r_WaterDrawReflection", "0" },
	{ "mat_disable_bloom", "1" },
	{ "mat_postprocess_enable", "0" },
	{ "mat_motion_blur_enabled", "0" },
	{ "mat_colorcorrection", "0" },
	{ "mat_dof_enabled", "0" },
	{ "mat_depthfeather_enable", "0" },
	{ "mat_force_vertexfog", "1" },
	{ "fog_override", "1" },
	{ "fog_enable", "0" },

	// Portals are drawn once, in the main view. Remix traces rays through them.
	{ "r_portalstencildisable", "1" },
	{ "r_portal_stencil_depth", "0" },
	{ "r_portal_earlyz", "0" },
	{ "r_portal_use_pvs_optimization", "0" },

	// Keep geometry and entities that are outside the view frustum.
	{ "r_PortalTestEnts", "0" },
	{ "r_ClipAreaFrustums", "0" },
	{ "r_entityclips", "0" },
};

bool RtxRemix_IsEnabled()
{
	static int s_nEnabled = -1;
	if ( s_nEnabled < 0 )
	{
		s_nEnabled = CommandLine()->FindParm( "-rtx" ) ? 1 : 0;
	}
	return s_nEnabled != 0;
}

void RtxRemix_UpdateConVars()
{
	if ( !RtxRemix_IsEnabled() || !rtx_force_settings.GetBool() )
		return;

	for ( int i = 0; i < ARRAYSIZE( s_ForcedConVars ); ++i )
	{
		RtxForcedConVar_t &forced = s_ForcedConVars[i];
		if ( !forced.m_pVar )
		{
			forced.m_pVar = g_pCVar->FindVar( forced.m_pName );
			if ( !forced.m_pVar )
				continue;
		}

		// Cheat-protected settings are reset when a map loads without sv_cheats.
		if ( Q_strcmp( forced.m_pVar->GetString(), forced.m_pValue ) )
		{
			forced.m_pVar->SetValue( forced.m_pValue );
		}
	}
}

bool RtxRemix_KeepBox( const Vector &vecCenter, const Vector &vecHalfDiagonal )
{
	if ( !RtxRemix_IsEnabled() )
		return false;

	float flDistance = rtx_nocull_distance.GetFloat();
	if ( flDistance < 0.0f )
		return true;

	// Distance from the camera to the nearest point of the box.
	const Vector &vecOrigin = g_CurrentViewOrigin;
	float flDistSqr = 0.0f;
	for ( int i = 0; i < 3; ++i )
	{
		float flDelta = fabs( vecOrigin[i] - vecCenter[i] ) - vecHalfDiagonal[i];
		if ( flDelta > 0.0f )
		{
			flDistSqr += flDelta * flDelta;
		}
	}
	return flDistSqr <= flDistance * flDistance;
}

//-----------------------------------------------------------------------------
// Markers. A Remix mod cannot place a light at a position in a map. It can
// only attach one to a mesh it recognizes. p2-rtx therefore draws small
// marker quads at fixed places, and the p2-rtx base mod hangs the lights and
// light blockers of each map on them. This draws the same quads.
//-----------------------------------------------------------------------------
static ConVar rtx_markers( "rtx_markers", "1", 0, "With -rtx, draw the marker quads that the Remix mod attaches its lights to." );

static const char *s_pMarkerFile = "rtx-remix/markers.txt";

struct RtxMarkerEntry_t
{
	RtxRemixMarker_t m_Marker;
	CUtlVector< int > m_Areas;
	CUtlVector< int > m_NotLeafs;
};

static CUtlVector< RtxMarkerEntry_t * > s_Markers;
static char s_szMarkerMap[MAX_PATH];
static IRtxRemix *s_pRtxRemix = NULL;
static bool s_bRtxRemixQueried = false;

static void ParseIntList( const char *pText, CUtlVector< int > &list )
{
	while ( *pText )
	{
		char *pEnd;
		long nValue = strtol( pText, &pEnd, 10 );
		if ( pEnd == pText )
			break;
		list.AddToTail( (int)nValue );
		pText = pEnd;
	}
}

static void LoadMarkers( const char *pMapName )
{
	s_Markers.PurgeAndDeleteElements();
	Q_strncpy( s_szMarkerMap, pMapName, sizeof( s_szMarkerMap ) );
	if ( !pMapName[0] )
		return;

	KeyValues *pRoot = new KeyValues( "RtxMarkers" );
	// The game runs from the directory of portal2.exe, where rtx.conf lives too.
	// That directory is not on a search path, so use the full name.
	char szDirectory[MAX_PATH], szFile[MAX_PATH];
	szDirectory[0] = 0;
	V_GetCurrentDirectory( szDirectory, sizeof( szDirectory ) );
	Q_ComposeFileName( szDirectory, s_pMarkerFile, szFile, sizeof( szFile ) );
	if ( pRoot->LoadFromFile( g_pFileSystem, szFile, NULL ) )
	{
		KeyValues *pMap = pRoot->FindKey( pMapName );
		for ( KeyValues *pKey = pMap ? pMap->GetFirstTrueSubKey() : NULL; pKey; pKey = pKey->GetNextTrueSubKey() )
		{
			RtxMarkerEntry_t *pEntry = new RtxMarkerEntry_t;
			RtxRemixMarker_t &marker = pEntry->m_Marker;
			float flAngles[3] = { 0.0f, 0.0f, 0.0f };
			marker.m_nIndex = pKey->GetInt( "index", 0 );
			marker.m_flOrigin[0] = marker.m_flOrigin[1] = marker.m_flOrigin[2] = 0.0f;
			marker.m_flScale[0] = marker.m_flScale[1] = marker.m_flScale[2] = 1.0f;
			sscanf( pKey->GetString( "origin", "" ), "%f %f %f", &marker.m_flOrigin[0], &marker.m_flOrigin[1], &marker.m_flOrigin[2] );
			sscanf( pKey->GetString( "angles", "" ), "%f %f %f", &flAngles[0], &flAngles[1], &flAngles[2] );
			sscanf( pKey->GetString( "scale", "" ), "%f %f %f", &marker.m_flScale[0], &marker.m_flScale[1], &marker.m_flScale[2] );
			for ( int i = 0; i < 3; ++i )
			{
				marker.m_flAngles[i] = DEG2RAD( flAngles[i] );
			}
			ParseIntList( pKey->GetString( "areas", "" ), pEntry->m_Areas );
			ParseIntList( pKey->GetString( "notleafs", "" ), pEntry->m_NotLeafs );
			s_Markers.AddToTail( pEntry );
		}
	}
	pRoot->deleteThis();

	DevMsg( "RTX Remix: %d markers for %s\n", s_Markers.Count(), pMapName );
}

void RtxRemix_DrawMarkers()
{
	if ( !RtxRemix_IsEnabled() || !rtx_markers.GetBool() )
		return;

	// Only the player's own view. The first world pass of a frame can be the 3D skybox, a
	// reflection or a monitor, and Remix drops or misplaces what is drawn there.
	if ( g_CurrentViewOrigin != MainViewOrigin() )
		return;

	// Once per frame is enough. Remix collects the draw calls of a whole frame.
	static int s_nLastFrame = -1;
	if ( s_nLastFrame == host_framecount )
		return;

	if ( !s_bRtxRemixQueried )
	{
		// The material system loaded this module. Loading it again returns the same one.
		s_bRtxRemixQueried = true;
		CSysModule *pModule = Sys_LoadModule( "shaderapirtx" DLL_EXT_STRING );
		CreateInterfaceFn factory = pModule ? Sys_GetFactory( pModule ) : NULL;
		s_pRtxRemix = factory ? (IRtxRemix *)factory( RTX_REMIX_INTERFACE_VERSION, NULL ) : NULL;
	}
	if ( !s_pRtxRemix )
		return;

	const char *pMapName = GetBaseLocalClient().m_szLevelNameShort.Get();
	if ( !pMapName )
		pMapName = "";
	if ( Q_stricmp( pMapName, s_szMarkerMap ) )
	{
		LoadMarkers( pMapName );
	}
	if ( !s_Markers.Count() )
		return;

	int nLeaf = CM_PointLeafnum( g_CurrentViewOrigin );
	int nArea = CM_LeafArea( nLeaf );

	CUtlVector< RtxRemixMarker_t > visible;
	for ( int i = 0; i < s_Markers.Count(); ++i )
	{
		const RtxMarkerEntry_t *pEntry = s_Markers[i];
		if ( pEntry->m_Areas.Count() && ( !pEntry->m_Areas.HasElement( nArea ) || pEntry->m_NotLeafs.HasElement( nLeaf ) ) )
			continue;
		visible.AddToTail( pEntry->m_Marker );
	}
	// A pass that Remix would not ray trace does not count: try the next pass of this frame.
	if ( !visible.Count() || s_pRtxRemix->DrawMarkers( visible.Base(), visible.Count() ) )
	{
		s_nLastFrame = host_framecount;
	}
}

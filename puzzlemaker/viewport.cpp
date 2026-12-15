#include "editoruimanager.h"

CQP2EditorMainWindow *GetMainWindow();

CQP2EditorViewport *GetViewport()
{
	static_assert( offsetof( CQP2EditorMainWindow, m_pViewport ) == 0x9c, "Win32 viewport pointer" );
	return GetMainWindow()->m_pViewport;
}

CEditorUIManager *g_pUIManager = nullptr;
ViewportOperationState_t g_nOpState = OPRT_READY;
ViewportOperationState_t g_nOpState_BeforeView = OPRT_READY;
bool g_bDisableAllAsserts = false;

namespace ShadowTweaks
{
	bool bMainCamCulling = false, bCookie = false, bTwoSidedVoxels = true;
	float flInclScale = 0, flInclBias = 65;
	float flAzScale = 0, flAzBias = 135;
	float flZoomScale = 1, flZoomBias = 0;
	float flNearZoomScale = 0.5f, flFarZoomScale = 2, flFov = 31;
	float flDepthBias = 0.003f, flDepthSlopeBias = 0;
	float flAmbient = 0.175f, flDirectional = 0.275f, flFlashlight = 0.7f;
	float flDimLight = 0.75f, flDimDark = 1;
}

QString basepath( "../" );

static QString ResourcePath( const char *suffix )
{
	QString path( basepath );
	path += suffix;
	return path;
}

QString modelpath = ResourcePath( "portal2_dlc2/models/puzzlemaker/" );
QString texturepath = ResourcePath( "portal2_dlc2/materials/puzzlemaker/" );
QString datapath = ResourcePath( "portal2_dlc2/scripts/" );

// Each entry supplies the selection priority, carat update flag and debug label.
#define PICK_INFO( name, priority, carat ) { name, priority, carat, CUtlString( #name ) }
PickingInfo_t s_PickingInfo[] =
{
	PICK_INFO( RENDER_NAME_NONE, false, false ),
	PICK_INFO( RENDER_NAME_BACKGROUND, false, false ),
	PICK_INFO( RENDER_NAME_SURFACE, false, true ),
	PICK_INFO( RENDER_NAME_HANDLE_EXTRUDE, false, false ),
	PICK_INFO( RENDER_NAME_NO_MOVE_MODEL, false, true ),
	PICK_INFO( RENDER_NAME_HANDLE_CARAT_MINS, true, true ),
	PICK_INFO( RENDER_NAME_HANDLE_CARAT_MAXS, true, true ),
	PICK_INFO( RENDER_NAME_ITEM_HANDLE, true, false ),
	PICK_INFO( RENDER_NAME_HANDLE_DIR, true, false ),
	PICK_INFO( RENDER_NAME_MODEL, false, true ),
	PICK_INFO( RENDER_NAME_DEADZONE, true, false ),
	PICK_INFO( RENDER_NAME_CENTER, true, false ),
	PICK_INFO( RENDER_NAME_GHOST_MODEL, true, true ),
	PICK_INFO( RENDER_NAME_ITEM_SURFACE, true, true ),
	PICK_INFO( RENDER_NAME_UI, true, false )
};
#undef PICK_INFO
static_assert( ARRAYSIZE( s_PickingInfo ) == RENDER_NAME_UI + 1, "Win32 picking table" );

#include "../editoruimanager.h"
#include "../editorwidgets.h"
#define PUZZLEMAKER_TEST_VIEWPORT_LIFETIME
#include "viewport_fixture.h"
#include <new>
#include <stdio.h>

// Replace the engine callbacks while exercising the real viewport constructor.
extern PickingInfo_t s_PickingInfo[RENDER_NAME_UI + 1];
extern QString basepath, modelpath, texturepath, datapath;
CQP2EditorMainWindow *GetMainWindow() { return nullptr; }

static bool CheckGlobals()
{
	if ( strcmp( basepath.Get(), "../" ) ||
		strcmp( modelpath.Get(), "../portal2_dlc2/models/puzzlemaker/" ) ||
		strcmp( texturepath.Get(), "../portal2_dlc2/materials/puzzlemaker/" ) ||
		strcmp( datapath.Get(), "../portal2_dlc2/scripts/" ) ) return false;

	const char *const labels[] = {
		"NONE", "BACKGROUND", "SURFACE", "HANDLE_EXTRUDE", "NO_MOVE_MODEL",
		"HANDLE_CARAT_MINS", "HANDLE_CARAT_MAXS", "ITEM_HANDLE", "HANDLE_DIR",
		"MODEL", "DEADZONE", "CENTER", "GHOST_MODEL", "ITEM_SURFACE", "UI"
	};
	static_assert( ARRAYSIZE( labels ) == ARRAYSIZE( s_PickingInfo ), "Win32 render names" );
	for ( int i = 0; i <= RENDER_NAME_UI; ++i )
	{
		const auto &info = s_PickingInfo[i];
		const char *description = info.description.Get();
		if ( info.name != i || strncmp( description, "RENDER_NAME_", 12 ) ||
			strcmp( description + 12, labels[i] ) ) return false;
		const bool priority = ( i >= 5 && i <= 8 ) || i >= 10;
		const bool carat = i == 2 || ( i >= 4 && i <= 6 ) || i == 9 || i == 12 || i == 13;
		if ( info.priority != priority || info.updatesCarat != carat ) return false;
	}
	return true;
}
static int phase;
static bool ok;
CEditorUIManager::CEditorUIManager() { ok &= phase++ == 0; }
CEditorUIManager::~CEditorUIManager() { ok &= phase++ == 4; }

static bool CameraDefaults( const Camera_t &camera )
{
	Camera_t expected;
	memset( &expected, 0, sizeof( expected ) );
	expected.distance = expected.nearPlane = 1;
	expected.fovX = expected.fovY = 20;
	expected.farPlane = 150;
	expected.width = expected.height = 1024;
	return !memcmp( &camera, &expected, sizeof( expected ) );
}

void CQP2EditorViewport::ResetTestChamber()
{
	ok &= phase++ == 1 && m_widgetWidth == 640 && m_widgetHeight == 480;
	ok &= CameraDefaults( m_camera ) && CameraDefaults( m_shadowCamera );
	ok &= !m_autoSaving && !m_pressX && !m_pressY && !m_lastDragX && !m_lastDragY;
	ok &= !reinterpret_cast<QVector<int> *>( m_faceHistory )->Count();
	ok &= !reinterpret_cast<QVector<PickingInfo_t> *>( pickingDetails )->Count();
	ok &= !reinterpret_cast<QVector<CEditorItemBase *> *>( sortedItemStorage )->Count();
	ok &= !reinterpret_cast<QVector<QCursor> *>( cursorStorage )->Count();
	m_camera.pivot = QVector3D( 1, 2, 3 );
}

void CQP2EditorViewport::ZeroKineticMotion()
{
	ok &= phase++ == 2 && m_cameraYaw == 22.5f && m_cameraPitch == 24 && cameraDistance == 39;
	ok &= !m_shadowCamera.width && !m_shadowCamera.height;
	ok &= m_lastDragX == 320 && m_lastDragY == 240 && m_freeMouseX == 320 && m_freeMouseY == 240;
}

bool CQP2EditorViewport::InitializeCursors()
{
	ok &= phase++ == 3 && *m_frameInterval == 16 && *m_pickTimer == -1 && m_timerElapsed == 0;
	return true;
}

static bool Check( unsigned char fill, bool sparse )
{
	for ( int i = 0; i <= RENDER_NAME_UI; ++i )
	{
		auto &info = s_PickingInfo[i];
		info.name = RenderName_t( RENDER_NAME_UI - i );
		info.priority = ( i & 1 ) != 0;
		info.updatesCarat = ( i & 2 ) != 0;
		info.description = i ? "item" : "ui";
	}
	if ( sparse ) s_PickingInfo[1].name = RENDER_NAME_UI;
	phase = 0;
	ok = true;
	alignas( CQP2EditorViewport ) unsigned char storage[sizeof( CQP2EditorViewport )];
	memset( storage, fill, sizeof( storage ) );
	auto &v = *new( storage ) CQP2EditorViewport( nullptr );
	ok &= phase == 4 && v.m_camera.pivot.v[2] == 3;
	ok &= v.m_zoomScale == 1 && v.minCameraDistance == 12 && v.maxCameraDistance == 140;
	ok &= v.m_renderPass == -1 && !v.m_currentCamera && !v.m_allowedGeometry && !v.m_iEnabledGeometryTypes;
	ok &= !v.m_previewModel.nRenderModel && !v.m_previewModel.nSelectModel && !v.m_previewModel.nTexture;
	ok &= v.m_previewIndex == -1 && v.m_placementIndex == -1 && v.m_previewSubType == -1;
	ok &= v.m_nViewState == VIEW_READY && !v.m_dragState && !v.m_connectionSource && !v.m_pHoveringItem;
	ok &= v.m_fogMode == 1 && !v.m_itemFog && v.m_verticalCue && v.m_ambientFloor && v.m_ambientWalls;
	ok &= v.m_dropShadows && v.m_profileLines && v.m_profileWidth == 3 && v.m_outlineSettings == 195;
	ok &= v.m_diagonalNudge && v.m_screenSpaceNudge && v.m_zoomToMouseMode == 1;
	ok &= v.m_fullOutline && !v.m_outlineWipeSpeed && v.m_caratSolidHint && !v.m_selectionMeshes;
	ok &= !v.m_itemDebugInfo && !v.m_visibleSelection && !v.m_stampCopy && !v.m_duplicatePending;
	ok &= !v.m_extrusionSteps && v.m_extrusionSide == INVALID_ORIENTATION && !v.m_collisionHintTime;
	ok &= v.m_voxelDataDirty && v.m_menuOpen && v.m_backgroundMenu && v.m_updateUI && !v.m_uiPressed;
	ok &= !v.m_shiftHeld && !v.m_controlHeld && !v.m_bShowBackfaces && !v.m_bExtrudeModifier;
	ok &= !v.m_nCurWidth && !v.m_nCurHeight && !v.m_lastWidth && !v.m_lastHeight;
	ok &= !v.m_doubleClick && !v.m_moveCopy && !v.m_backgroundOrbit && !v.m_nForceBackfaceSurfaceRendering;

	auto &details = *reinterpret_cast<QVector<PickingInfo_t> *>( v.pickingDetails );
	ok &= details.Count() == ARRAYSIZE( s_PickingInfo ) - int( sparse );
	for ( int i = 0; i < details.Count(); ++i )
	{
		const int name = sparse && i == RENDER_NAME_UI - 1 ? RENDER_NAME_UI : i;
		const auto &source = s_PickingInfo[RENDER_NAME_UI - name];
		ok &= details[i].name == name && details[i].priority == source.priority &&
			details[i].updatesCarat == source.updatesCarat && !strcmp( details[i].description.Get(), source.description.Get() );
	}
	using Map = CQP2EditorViewport::ResourceMap;
	unsigned char *maps[] = { v.modelStorage, v.textureStorage };
	for ( auto *bytes : maps )
	{
		auto &map = *reinterpret_cast<Map *>( bytes );
		ok &= map.Count() == 0;
		map.InsertOrReplace( QString( "Grid" ), 1 );
		map.InsertOrReplace( QString( "GRID" ), 2 );
		ok &= map.Count() == 1 && map[map.Find( QString( "Grid" ) )] == 2;
	}
	for ( auto &grid : v.gridStorage )
	{
		auto *list = reinterpret_cast<QVector<unsigned> *>( grid );
		ok &= list->Count() == 0;
		list->AddToTail( 42 );
	}
	reinterpret_cast<QVector<int> *>( v.m_faceHistory )->AddToTail( 7 );
	reinterpret_cast<QVector<CEditorItemBase *> *>( v.sortedItemStorage )->AddToTail( nullptr );
	{
		CQP2EditorViewport snapshot( v );
		CQP2EditorViewport empty;
		double timer = 0;
		snapshot.m_pickTimer = &timer;
		ok &= !snapshot.m_resources.owned && !empty.m_resources.owned;
	}
	ok &= phase == 4 && v.m_resources.owned && details[0].name == RENDER_NAME_NONE;
	v.~CQP2EditorViewport();
	ok &= phase == 5;
	return ok;
}

int main()
{
	if ( !CheckGlobals() || !Check( 0, false ) || !Check( 0xa5, false ) || !Check( 0x5a, true ) ) return 1;
	puts( "Matched viewport startup, resource maps, picking order and single-owner cleanup." );
	return 0;
}

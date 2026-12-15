#include "editoruimanager.h"
#include "editorwidgets.h"
#include <new>

extern PickingInfo_t s_PickingInfo[RENDER_NAME_UI + 1];

static bool ResourceLess( const QString &a, const QString &b )
{
	return V_stricmp( a.Get(), b.Get() ) < 0;
}

using Viewport = CQP2EditorViewport;
static_assert( sizeof( Viewport ) == 0xa6c && offsetof( Viewport, m_camera ) == 0x24 &&
	offsetof( Viewport, m_shadowCamera ) == 0x118 && offsetof( Viewport, m_frameInterval ) == 0x278 &&
	offsetof( Viewport, m_outlineSettings ) == 0x3bc && offsetof( Viewport, m_resources ) == 0xa55 &&
	offsetof( Viewport, cursorStorage ) == 0xa58, "Win32 viewport startup layout" );
static_assert( sizeof( CEditorUIManager ) == sizeof( Viewport::uiStorage ) &&
	sizeof( QVector<PickingInfo_t> ) == sizeof( Viewport::pickingDetails ) &&
	sizeof( PickingInfo_t ) == 24, "Win32 viewport members" );

CQP2EditorViewport::CQP2EditorViewport( QWidget * )
	: m_widgetWidth( 640 ), m_widgetHeight( 480 ),
	  m_pressX( 0 ), m_pressY( 0 ), m_lastDragX( 0 ), m_lastDragY( 0 ), m_freeMouseX( 0 ), m_freeMouseY( 0 ),
	  m_autoSaving( false )
{
	// Only the live viewport owns these objects. Probe copies use the same
	// storage layout without constructing a second editor or changing its UI.
	new( m_faceHistory ) QVector<int>();
	for ( auto &grid : gridStorage ) new( grid ) QVector<unsigned>();
	new( modelStorage ) ResourceMap( ResourceLess );
	new( textureStorage ) ResourceMap( ResourceLess );
	new( uiStorage ) CEditorUIManager();
	auto *details = new( pickingDetails ) QVector<PickingInfo_t>();
	new( sortedItemStorage ) QVector<CEditorItemBase *>();
	new( cursorStorage ) QVector<QCursor>();
	m_resources.owned = true;

	ResetTestChamber();
	m_previewModel = {};
	m_previewIndex = -1;
	m_animationAngle = m_pulse = 0;
	m_renderPass = RenderPass_t( -1 );
	m_currentCamera = nullptr;
	m_allowedGeometry = m_iEnabledGeometryTypes = 0;
	m_cameraYaw = 22.5f;
	m_cameraPitch = 24;
	cameraDistance = 39;
	minCameraDistance = 12;
	maxCameraDistance = 140;
	m_zoomScale = 1;
	m_shadowCamera.width = m_shadowCamera.height = 0;
	m_lastDragX = m_freeMouseX = m_widgetWidth / 2;
	m_lastDragY = m_freeMouseY = m_widgetHeight / 2;
	ZeroKineticMotion();
	m_timerElapsed = 0;
	m_frameInterval = new float( 16 );
	m_pickTimer = new double( -1 );
	InitializeCursors();

	m_connectionSource = nullptr;
	m_nViewState = VIEW_READY;
	m_dragState = 0;
	m_fogMode = 1;
	m_itemFog = false;
	fogPadding = 0;
	m_verticalCue = m_ambientFloor = m_ambientWalls = m_dropShadows = m_profileLines = true;
	m_zoomToMouseMode = 1;
	m_diagonalNudge = m_screenSpaceNudge = true;
	m_outlineWipeSpeed = 0;
	m_fullOutline = true;
	m_profileWidth = 3;
	m_outlineSettings = 195;
	m_caratSolidHint = true;
	m_selectionMeshes = m_itemDebugInfo = m_visibleSelection = false;
	m_placementIndex = m_previewSubType = -1;
	m_stampCopy = m_duplicatePending = false;
	m_extrusionSteps = 0;
	m_extrusionSide = INVALID_ORIENTATION;
	m_extrusionDirection = IntVector3D( 0, 0, 0 );
	m_collisionHintTime = 0;
	m_pHoveringItem = nullptr;
	m_nForceBackfaceSurfaceRendering = 0;
	m_surfaceOffset = 0;
	m_lastWidth = m_lastHeight = m_nCurWidth = m_nCurHeight = 0;
	m_uiPressed = false;
	m_updateUI = m_menuOpen = m_backgroundMenu = true;
	m_backgroundOrbit = m_doubleClick = m_moveCopy = false;
	m_shiftHeld = m_controlHeld = m_bShowBackfaces = m_bExtrudeModifier = false;
	m_voxelDataDirty = true;

	// Picking indexes this vector by render name, independent of table order.
	for ( int name = RENDER_NAME_NONE; name <= RENDER_NAME_UI; ++name )
	{
		for ( const auto &info : s_PickingInfo )
		{
			if ( info.name != name ) continue;
			details->AddToTail( info );
			break;
		}
	}
}

CQP2EditorViewport::~CQP2EditorViewport()
{
	if ( !m_resources.owned ) return;

	// Match the Win32 teardown order. These members were placement-constructed
	// in the live viewport's storage and have no implicit destructors.
	reinterpret_cast<QVector<QCursor> *>( cursorStorage )->~QVector();
	reinterpret_cast<QVector<CEditorItemBase *> *>( sortedItemStorage )->~QVector();
	reinterpret_cast<QVector<PickingInfo_t> *>( pickingDetails )->~QVector();
	reinterpret_cast<CEditorUIManager *>( uiStorage )->~CEditorUIManager();
	reinterpret_cast<ResourceMap *>( textureStorage )->~ResourceMap();
	reinterpret_cast<ResourceMap *>( modelStorage )->~ResourceMap();
	for ( int i = ARRAYSIZE( gridStorage ) - 1; i >= 0; --i )
		reinterpret_cast<QVector<unsigned> *>( gridStorage[i] )->~QVector();
	reinterpret_cast<QVector<int> *>( m_faceHistory )->~QVector();

	// The live constructor allocates both timers. Probe copies can replace
	// their borrowed pointers with stack values, so only the owner frees them.
	delete m_pickTimer;
	delete m_frameInterval;
}

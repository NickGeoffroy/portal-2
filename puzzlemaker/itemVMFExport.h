#pragma once
#include "exportsolid.h"
#include "editoritemconnection.h"
#include "tier1/utlvector.h"
#include "tier1/utlmap.h"
#include "tier0/tslist.h"
#include "editorclient.h"

template <typename T> class QVector : public CUtlVector<T>
{
public:
	int size() const { return this->Count(); }
	T &at( int i ) { return this->Element( i ); }
	T &last() { return at( size() - 1 ); }
	void pop_back() { this->RemoveMultipleFromTail( 1 ); }
	void push_back( const T &value ) { this->AddToTail( value ); }
	void clear() { this->Purge(); }
	void append( const T &value ) { this->AddToTail( value ); }
};

enum ItemPropertyType_t
{
	INVALID_ITEM_PROPERTY = -1,
	ITEM_PROPERTY_CONNECTION_COUNT = 0,
	ITEM_PROPERTY_CONNECTION_COUNT_POLARITY = 1,
	ITEM_PROPERTY_BUTTON_TYPE = 2,
	ITEM_PROPERTY_ANGLED_PANEL_TYPE = 3,
	ITEM_PROPERTY_PAINT_TYPE = 4,
	ITEM_PROPERTY_BARRIER_HAZARD_TYPE = 5,
	ITEM_PROPERTY_CUBE_TYPE = 6,
	ITEM_PROPERTY_DROPPER_ENABLED = 7,
	ITEM_PROPERTY_ALLOW_STREAK_PAINT = 8,
	ITEM_PROPERTY_DROPPER_FALL_STRAIGHT_DOWN = 9,
	ITEM_PROPERTY_PAINT_FLOW_TYPE = 10,
	ITEM_PROPERTY_START_ENABLED = 11,
	ITEM_PROPERTY_START_DEPLOYED = 12,
	ITEM_PROPERTY_START_OPEN = 13,
	ITEM_PROPERTY_START_REVERSED = 14,
	ITEM_PROPERTY_AUTO_DROP_CUBE = 15,
	ITEM_PROPERTY_AUTO_RESPAWN_CUBE = 16,
	ITEM_PROPERTY_TIMER_DELAY = 17,
	ITEM_PROPERTY_TIMER_SOUND = 18,
	ITEM_PROPERTY_CATAPULT_SPEED = 19,
	ITEM_PROPERTY_PORTALABLE = 21,
	ITEM_PROPERTY_INDICATOR_NAME = 22,
	ITEM_PROPERTY_ANGLED_PANEL_ANIMATION = 23,
	ITEM_PROPERTY_PISTON_LIFT_BOTTOM_LEVEL = 24,
	ITEM_PROPERTY_PISTON_LIFT_TOP_LEVEL = 25,
	ITEM_PROPERTY_PISTON_LIFT_START_UP = 26,
	ITEM_PROPERTY_VERTICAL_ALIGNMENT = 27,
	ITEM_PROPERTY_RAIL_OSCILLATE = 28,
	ITEM_PROPERTY_RAIL_STARTING_POSITION = 29,
	ITEM_PROPERTY_RAIL_TRAVEL_DISTANCE = 30,
	ITEM_PROPERTY_RAIL_SPEED = 31,
	ITEM_PROPERTY_RAIL_TRAVEL_DIRECTION = 32,
	ITEM_PROPERTY_RAIL_START_ACTIVE = 33,
	ITEM_PROPERTY_PAINT_EXPORT_TYPE = 34,
	ITEM_PROPERTY_IS_PANEL_TIMER = 35,
	ITEM_PROPERTY_BARRIER_TYPE = 36,
	ITEM_PROPERTY_PISTON_ALLOW_AUTO_TRIGGER = 40,
	ITEM_PROPERTY_DOOR_IS_COOP = 42,
	ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED = 43,
	ITEM_PROPERTY_COUNT = 44
};

enum InvalidItemState_t
{
	INVALID_POSITION, INVALID_CONNECTION, INVALID_SUBMERGED_IN_GOO,
	INVALID_POSITION_NOT_ALLIGNED, INVALID_NO_CONNECTIONS, INVALID_STATE_COUNT
};

enum EditorSoundEvent_t
{
	SOUND_ADD_CONNECTION = 1, SOUND_REMOVE_CONNECTION = 2, SOUND_EXTRUDE_SOLID, SOUND_EXTRUDE_VOID, SOUND_ERROR = 5,
	SOUND_MENU_FOCUS = 6, SOUND_MENU_SELECT, SOUND_TIMER_UP, SOUND_TIMER_DOWN,
	SOUND_PANEL_LOWER, SOUND_PANEL_RAISE,
	SOUND_HANDLE_4_WAY, SOUND_HANDLE_5_WAY, SOUND_HANDLE_POSITION, SOUND_HANDLE_ROTATE,
	SOUND_MOVE_LOCKED = 16, SOUND_ERROR_CORRECTED = 17, SOUND_SELECT = 18, SOUND_DOUBLE_CLICK = 19, SOUND_DROPPER_ENABLED = 20, SOUND_DROPPER_DISABLED,
	EDITOR_SOUND_COUNT
};
enum ItemSoundEvent_t { ITEM_SOUND_EDITING_DEACTIVATE = 2, ITEM_SOUND_DELETE = 3 };
enum KeyAction_t : int;
enum DesiredOrientation_t { DESIRES_ANYTHING, DESIRES_UP, DESIRES_DOWN, DESIRES_HORIZONTAL };
enum SelectState_t { SELECT_STATE_UNSELECTED, SELECT_STATE_HOVER, SELECT_STATE_SOLE_SELECTION, SELECT_STATE_ONE_OF_MANY };
enum ConnectionVisibility_t
{
	CONNECTION_VISIBILITY_ANTLINE, CONNECTION_VISIBILITY_SIGNAGE, CONNECTION_VISIBILITY_NONE, CONNECTION_VISIBILITY_TYPE_COUNT
};
enum HandleType_t : int { HANDLE_NONE, HANDLE_4_DIRECTIONS, HANDLE_36_DIRECTIONS,
	HANDLE_8_POSITIONS, HANDLE_6_POSITIONS, HANDLE_5_POSITIONS, HANDLE_CATAPULT };
struct ModelHandle_t { unsigned nRenderModel, nSelectModel, nTexture; };
// The supplied Win32 library returns QColor through a hidden result pointer.
// A plain aggregate would make free functions such as QColorLerp return in EAX.
class QColor
{
public:
	QColor() : rgba( 0xffffffffu ) {}
	QColor( unsigned value ) : rgba( value ) {}
	QColor( int r, int g, int b, int a );
	QColor &operator=( const QColor &other ) { rgba = other.rgba; return *this; }
	int red() const;
	int green() const;
	int blue() const;
	int alpha() const;
	float redF() const;
	float greenF() const;
	float blueF() const;
	float alphaF() const;
	void setAlphaF( float );
	QColor lighter( int factor ) const;
	unsigned rgba;
};

enum ViewportViewState_t
{
	VIEW_READY, VIEW_ORBIT, VIEW_ORBIT_BACKGROUND, VIEW_PAN, VIEW_ZOOM,
	VIEW_PANZOOM, VIEW_TOOLBAR, VIEW_MENU, VIEW_ITEM_PALETTE
};

struct Plane_t
{
	QVector3D normal;
	float distance;
};

enum GeometryTypeFlag_t : int;

struct Camera_t
{
	// Keep the editor constructor distinct from the unrelated mathlib Camera_t().
	Camera_t( int initialWidth = 1024, int initialHeight = 1024 );
	void MovePivot( const QVector3D & );
	void Update();
	void Update( const QVector3D &, float, float, float, float, float, float, float, int, int );
	QVector3D pivot;
	float distance, pitch, yaw, fovX, fovY, nearPlane, farPlane;
	int width, height;
	QMatrix4x4 viewMatrix;
	QVector3D position;
	float cameraX, cameraY, cameraVertical;
	QVector3D cameraRight, cameraUp;
	float pixelScale;
	Plane_t clipPlanes[5];
};

// Fields accessed by placement, movement and the editor UI in the Win32 viewport.
class QCursor;
class QWidget;
class QEvent;
class QMouseEvent;
class QInputEvent;
class QKeyEvent;
struct UI_MouseState_t;
class QPoint;
enum RenderPass_t : int;
enum RenderName_t : int
{
	RENDER_NAME_NONE, RENDER_NAME_BACKGROUND, RENDER_NAME_SURFACE, RENDER_NAME_HANDLE_EXTRUDE,
	RENDER_NAME_NO_MOVE_MODEL, RENDER_NAME_HANDLE_CARAT_MINS, RENDER_NAME_HANDLE_CARAT_MAXS,
	RENDER_NAME_ITEM_HANDLE, RENDER_NAME_HANDLE_DIR, RENDER_NAME_MODEL, RENDER_NAME_DEADZONE,
	RENDER_NAME_CENTER, RENDER_NAME_GHOST_MODEL, RENDER_NAME_ITEM_SURFACE, RENDER_NAME_UI
};

struct PickingInfo_t
{
	RenderName_t name;
	bool priority, updatesCarat;
	CUtlString description;
};
class QWheelEvent;
class QContextMenuEvent;
class CBatchGeometryQuadPrivate;
class CBatchGeometrySurfaceTexturePrivate;
template <class T> class CBatchGeometrySubmitter;
class CQP2EditorViewport
{
	friend class QEvent;
	friend class CPuzzleMaker;
	friend class CGLStateScope;
	friend struct EditorServiceProbe;
	static IntVector3D FaceNormal( int side )
	{
		const int sign = side < ORIENTATION_X_NEG ? 1 : -1;
		return IntVector3D( side % 3 == 0 ? sign : 0, side % 3 == 1 ? sign : 0, side % 3 == 2 ? sign : 0 );
	}
	void MoveSelectedPiece( const QPoint & );
	void MoveSelectedPieceToCarat();
	void MoveItemHandle( const QPoint & );
	void CreateConnectionPickTargetEnd( const QPoint & );
	void CommitItemDragCreation();
	void UpdateItemDragCreation( int, int );
	bool PlaceItemLandOnSurface();
	bool PlacePaletteItem( int index, bool lock );
	void DragCatapultHandle( const QPoint & );
	bool CloseMenus();
	bool CancelForViewPress();
	void ClearCarat();
	void ClearSelectionIfFloatingItem();
	void GetMouseState( UI_MouseState_t &, QMouseEvent * );
	const QVector2D &UpdateDragSpeed( const QPoint & );
	void ZeroDragSpeed();
	void BeginDragOrOrbit();
	bool IsExtrudableDirection( const QVector3D & ) const;
	bool CanDragExtrude();
	bool ShouldDrawCarat();
	void Hover( float, float, bool );
	IntVector3D GetMostFacingPlaneNormal() const;
	int GetProjectedExtrusionAxes( const QVector3D &, QVector<QVector3D> & ) const;
	Orientation_t GetExcludedExtrusionSide( const QVector<QVector3D> &, int ) const;
	Orientation_t GetExtrusionSideFromProjectedAxes( const QPoint & ) const;
	void DragExtrudeHandleStart( const QPoint & );
	void DragExtrudeHandle( const QPoint & );
	void DragResizeHandleStart( int );
	void DragResizeHandle( const QPoint & );
	bool InitializeCursors();
	void SetDirectionalCursor( const IntVector3D & );
	void SetExtrudeCursor();
	QVector3D GetMouseOnPlaneModelSpace( const QPoint &, const QVector3D &, const QVector3D & ) const;
	QVector3D GetDraggingPosition( const QPoint &, const QVector3D &, const IntVector3D & );
	float GetMouseDistanceRelativeToPoint( const QPoint &, const QVector3D &, const QVector3D &, const IntVector3D & );
	void Draw3DScene( RenderPass_t );
	void Draw2DBackdropRadial();
	void DrawDropShadowsSimple();
	void DrawDropShadowsHard();
	void DrawDropShadowsSoft();
	int HighlightDashPixels( bool );
	void DrawExtrusionCollisionHint();
	void DrawExtrusionHint();
	void DrawExtrusionHintSide( Orientation_t, IntVector3D, IntVector3D, const QColor & );
	void DrawExtrusionHintTrail( Orientation_t, IntVector3D, IntVector3D, const QColor &, int );
	void DrawCarat();
	void DrawCaratSurface();
	void DrawCaratVolume();
	void DrawCaratSelectionMesh();
	void DrawVoxelDecorators();
	void DrawOpaqueVoxels();
	void DrawTexturedSquareXYShaded( Orientation_t, const IntVector3D &, float,
		CBatchGeometrySubmitter<CBatchGeometrySurfaceTexturePrivate> &, CBatchGeometrySubmitter<CBatchGeometryQuadPrivate> & );
	void DrawOutline( const IntVector3D &, Orientation_t, float, CBatchGeometrySubmitter<CBatchGeometryQuadPrivate> & );
	void DrawFrontFaceProfile( const IntVector3D &, Orientation_t );
	void DrawFaceHighlight( const QVector3D &, const QVector3D &, const QColor &, float, int, bool );
	void DrawBoundingQuadsInner( const QVector3D &, const QVector3D &, const QColor &, float, int, bool );
	unsigned RandMaterial( bool );
	bool RandDK();
	QColor SetSurfaceColor( const IntVector3D &, Orientation_t, const QColor &, const QColor &, bool );
	void DrawSelectionResizeHandles( bool );
	void DrawBackfaceSelection( const IntVector3D &, Orientation_t );
	void DrawHandles( const CEditorItemBase * );
	void DrawHandleSelectionQuad( float, float, float, float, float, bool, float );
	void DrawHandleSelection4Way( const QVector3D &, const IntVector3D & );
	void DrawHandleSelection5Way( const QVector3D &, const IntVector3D & );
	void DrawHandleSelection6Way( const QVector3D &, const IntVector3D & );
	void DrawHandleSelection36Way( const QVector3D &, const IntVector3D & );
	void DrawBackground();
	void DrawForeground();
	void DrawUI();
	void DrawAutoSaveText();
	int GetPickingInfo( const QPoint &, unsigned *, int );
	RenderName_t GetFaceIDAtPosition( const QPoint & );
	RenderName_t PickFace( const QPoint &, bool update, bool start, bool extend );
	RenderName_t GetFaceIDAtPositionUpdateCarat( const QPoint &, bool start, bool extend );
	void NudgeCarat( const IntVector3D &, bool extend, bool moveStart );
	void NudgeCaratLeft( bool, bool );
	void NudgeCaratRight( bool, bool );
	void NudgeCaratTop( bool, bool );
	void NudgeCaratBottom( bool, bool );
	void NudgeCursor( const IntVector3D &, bool );
	void NudgeCursorIn( bool );
	void NudgeCursorOut( bool );
	void NudgeCursorUpAlongFloor( bool );
	void NudgeCursorDownAlongFloor( bool );
	void NudgeCursorZPos( bool );
	void NudgeCursorZNeg( bool );
	QVector<QCursor> &Cursors();

	void DragOrbitStart( bool background );
	void DragOrbitUpdate( const QVector2D & );
	void DragOrbitEnd();
	void DragPanStart();
	void DragPanUpdate( const QVector2D & );
	void DragPanEnd();
	void DragZoomStart();
	void DragZoomUpdate( const QVector2D & );
	void DragZoomEnd();
	void EndViewDrag( int );
	void Pan( float, float );
	void ConstrainPan();
	void GetMaxPanningDistance( float &, float & );
	void ConstrainZoom();
	void SetZoomScale( float );
	float GetZoomFactor();
	void NudgeViewUp();
	void NudgeViewDown();
	void NudgeViewLeft();
	void NudgeViewRight();
	void NudgeViewIn();
	void NudgeViewOut();
	void NudgeViewOrbitUp();
	void NudgeViewOrbitDown();
	void NudgeViewOrbitLeft();
	void NudgeViewOrbitRight();
	bool InitKineticFlick();
	void ZeroKineticMotion();
	void ApplyKineticFlickDecay( float, float, QVector2D & );
	void UpdateAnimatedMotion();
	bool ShadowsEnabled();
	void EnableShadowMap( bool, int );
	void EnableFog( bool );
	void ApplyMainCameraMatrix();
	void ApplyShadowCameraMatrix();
	void DrawCameraFrustum( Camera_t *, float, float, const QColor & );
	bool GetShadowMapParams( QMatrix4x4 &, QVector3D &, QVector3D &, QVector3D &, QVector3D &,
		float &, float &, float &, QColor & );

protected:
	void KeyAction_OpenContextMenu();
	void KeyAction_FileSave();
	void KeyAction_FileSaveAs();
	void KeyAction_FileOpen();
	void KeyAction_FileNew();
	void KeyAction_FilePreview();
	void KeyAction_FileExport();
	void KeyAction_GameView();
	void KeyAction_Quit( PuzzleMakerQuitReason_t );
	void UpdateModifiers( QInputEvent * );
	void UpdateModifiers_KeyEvent( QKeyEvent *, bool );
	// Ordered as in the Win32 viewport vtable.
	virtual void initializeGL();
	virtual void resizeGL( int, int );
	virtual void paintGL();
	virtual bool event( QEvent * );
	virtual void enterEvent( QEvent * );
	virtual void leaveEvent( QEvent * );
	virtual void mousePressEvent( QMouseEvent * );
	virtual void mouseDoubleClickEvent( QMouseEvent * );
	virtual void mouseMoveEvent( QMouseEvent * );
	virtual void mouseReleaseEvent( QMouseEvent * );
	virtual void wheelEvent( QWheelEvent * );
	virtual void keyPressEvent( QKeyEvent * );
	virtual void keyReleaseEvent( QKeyEvent * );
	virtual void MousePressLMB( QMouseEvent * );
	virtual void MouseReleaseLMB( QMouseEvent * );
	virtual void MousePressMMB( QMouseEvent * );
	virtual void MouseReleaseMMB( QMouseEvent * );
	virtual void MousePressRMB( QMouseEvent * );
	virtual void MouseReleaseRMB( QMouseEvent * );
	virtual void contextMenuEvent( QContextMenuEvent * );

public:
	CQP2EditorViewport() = default;
	explicit CQP2EditorViewport( QWidget * );
	~CQP2EditorViewport();
	void FrameUpdate();
	void VertexShading( const IntVector3D &, Orientation_t, int &, int &, int &, int & );
	float GetZoomRatio();
	void ViewReset();
	void ResetMainCameraPivot();
	void MoveMainCameraPivot( const QVector3D & );
	void ResetTestChamber();
	void Reset();
	bool CancelPendingActions();
	bool CancelCurrentAction();
	bool ScreenCapture( const QString & );
	void ShowInGameUI();
	void HideInGameUI();
	void SetAutoSaving( bool );
	void DrawUIText();
	void SetZoomToMouseMode( int );
	void SetDiagonalNudgingEnabled( bool );
	void SetNudgeScreenSpaceEnabled( bool );
	void OutlineWipeSpeedChanged( int );
	void SetFull3DOutlineEnabled( bool );
	void SetShouldDrawCaratSolidHint( bool );
	void SetShouldDrawSelectionMeshes( bool );
	void SetShouldDrawItemsDebugInfo( bool );
	bool ShouldDrawItemsDebugInfo();
	void ToggleFog();
	void ToggleItemFog();
	void ToggleVerticalCue();
	void ToggleDropShadows();
	void ToggleProfileLines();
	void ToggleDrawItemsDebugInfo();
	void ToggleVisibleSelection();
	void MarkVoxelDataDirty();
	void ToggleAmbientShadingFloor();
	void ToggleAmbientShadingWalls();
	int GetZoomToMouseMode();
	CEditorItemBase *GetHoveringItem();
	bool IsSurfaceVisible( const IntVector3D &, Orientation_t, float * );
	void ExecuteKeyAction( KeyAction_t );
	void FilePublish();
	unsigned LoadOpenGLModel( const QString &name );
	ModelHandle_t LoadOpenGLModel( const QString &name, const QString &texture );
	unsigned LoadOpenGLTexture( const QString &name );
	void Draw2DBoxOutline( int, int, int, int, const QColor & );
	void Draw2DLine( int, int, int, int, const QColor & );
	void Draw2DLineThickAxisAligned( int, int, int, int, int, const QColor & );
	QVector3D ProjectMousePointToWorld( const QPoint &, float, bool );
	QVector3D ProjectPointToScreen( const QVector3D &, bool ) const;
	void Draw2DQuadFilled( int, int, int, int, QColor );
	void Draw2DTriangleFilled( int, int, int, int, int, int, const QColor & );
	bool ClearSelection();
	void SetSelectionPortalable( bool );
	void SetSelectionPortalableToggle( bool );
	void SetSelectionToSolid();
	void SetSelectionToVoid();
	void ExtrudeToSolid();
	void ExtrudeToVoid();
	void SelectionSolid();
	void SelectionVoid();
	void UndoActions();
	void RedoActions();
	void SelectAllVolume();
	void DeleteItemsInSelection();
	void PlaceItemDuplicateSelected();
	void ConnectSelectedTo();
	bool IsItemBeingCreated() const;
	void ReviseItemMoveInProgressToCopy();
	void ReviseItemCopyInProgressToStampCopy();
	void PlaceItemForHotKey( int );
	void PlaceItemAtMouseCursor( int index, int subType );
	void StartItemDragCreation( int x, int y, int index, int subType );
	void Draw2DTexturedQuad( int, int, int, int, unsigned, QColor );
	void DrawBackfaceOutline( const IntVector3D &, Orientation_t, const CEditorItemBase *, QColor );
#ifdef PUZZLEMAKER_TEST_ITEM_DRAW
	void TestBackfaceOutline( const IntVector3D &, Orientation_t, const CEditorItemBase *, QColor );
	void TestDisplayListModel( ModelHandle_t, const QColor &, const QVector3D &, const IntVector3D &,
		unsigned, unsigned, int, float );
#endif
	void DrawDisplayListModelScreenSpace( unsigned, unsigned, const QPoint & );
	void DrawDisplayList( unsigned, unsigned, const QColor &, const QVector3D &, const IntVector3D &,
		unsigned, unsigned, int, float, bool );
	void DrawDisplayListModel( ModelHandle_t, const QColor &, const QVector3D &, const IntVector3D &,
		unsigned, unsigned, int, float );
	int m_widgetWidth, m_widgetHeight;
	float m_cameraYaw, m_cameraPitch;
	float cameraDistance, minCameraDistance, maxCameraDistance;
	float m_zoomScale;
	Camera_t m_camera;
	Camera_t m_shadowCamera;
	Camera_t *m_currentCamera;
	RenderPass_t m_renderPass;
	unsigned m_allowedGeometry;
	Camera_t *GetCurrentCamera();
	bool IsGeometryEnabled( GeometryTypeFlag_t flags );
	void EnableGeometry( GeometryTypeFlag_t );
	void DisableGeometry( GeometryTypeFlag_t );
	bool ShouldDrawObscured();
	void StartRenderPass( RenderPass_t );
	void EndRenderPass();
	float ComputePixelWidthAtPoint( const QVector3D &, bool );
	unsigned m_iEnabledGeometryTypes;
	ViewportViewState_t m_nViewState;
	int m_dragState;
	int m_nHoverState;
	bool m_shiftHeld, m_controlHeld;
	bool m_bShowBackfaces, m_bExtrudeModifier;
	int m_pressX, m_pressY;
	int m_lastDragX, m_lastDragY;
	int m_freeMouseX, m_freeMouseY;
	QVector2D m_dragDelta, m_orbitVelocity, m_panVelocity, m_zoomVelocity;
	float m_targetYaw, m_targetPitch, m_targetDistance;
	bool m_easingOrbit, m_backgroundOrbit;
	int m_pickedConfig;
	float *m_frameInterval;
	double *m_pickTimer;
	float m_timerElapsed;
	// Owned by the Win32 viewport constructor and destructor.
	alignas(4) unsigned char m_faceHistory[sizeof( QVector<int> )];
	int m_gooTexture;
	// The Win32 constructor owns the two grid vectors, resource maps and UI.
	// Keep their storage non-owning in the C++ viewport used by the probes.
	using ResourceMap = CUtlMap<QString, unsigned>;
	alignas(4) unsigned char gridStorage[2][20];
	unsigned logoTexture;
	int gratingTexture;
	alignas(4) unsigned char modelStorage[28], textureStorage[28];
	ModelHandle_t gripSphere, gripDiamond, gripSquare, gripArrow;
	ModelHandle_t rotationGrip, rotation, rotation45, position4Way;
	ModelHandle_t handle5Way, handle6Way, grip6Way, gripResize;
	RenderName_t m_pressedFace;
	CEditorItemBase *m_connectionSource;
	int m_fogMode;
	bool m_itemFog;
	unsigned char fogPadding;
	bool m_verticalCue, m_ambientFloor, m_ambientWalls, m_dropShadows, m_profileLines;
	unsigned char shadingPadding;
	int m_zoomToMouseMode;
	bool m_diagonalNudge, m_screenSpaceNudge;
	unsigned char nudgeSettings[2];
	int m_outlineWipeSpeed;
	bool m_fullOutline;
	unsigned char outlinePadding[3];
	int m_profileWidth;
	int m_outlineSettings;
	bool m_caratSolidHint, m_selectionMeshes, m_itemDebugInfo;
	bool m_visibleSelection;
	int m_placementIndex;
	bool m_stampCopy, m_duplicatePending;
	unsigned char copyState[2];
	int m_previewSubType;
	ModelHandle_t m_previewModel;
	int m_previewIndex;
	float m_animationAngle, m_pulse;
	bool m_pulseFalling;
	bool m_autoSaving;
	unsigned char animationState[2];
	alignas(4) unsigned char uiStorage[0x5b8];
	int m_lastWidth, m_lastHeight;
	int GetTextureCount() const;
	int m_nCurWidth, m_nCurHeight;
	bool m_uiPressed, m_updateUI, m_menuOpen;
	bool m_backgroundMenu;
	QVector3D m_dragOrigin;
	int m_extrusionSteps;
	Orientation_t m_extrusionSide;
	IntVector3D m_extrusionDirection;
	float m_collisionHintTime;
	bool m_chooseDragAxis;
	CCarat m_resizeStart;
	CEditorItemBase *m_pHoveringItem;
	// Both vectors are owned by the Win32 viewport constructor and destructor.
	alignas(4) unsigned char pickingDetails[20];
	alignas(4) unsigned char sortedItemStorage[20];
	unsigned m_nForceBackfaceSurfaceRendering;
	bool m_doubleClick;
	bool m_moveCopy;
	float m_surfaceOffset;
	bool m_voxelDataDirty;
	// Use a byte of the original padding. A probe snapshot borrows the
	// live viewport's storage and must never destroy its contents.
	struct ResourceOwnership
	{
		bool owned = false;
		ResourceOwnership() = default;
		ResourceOwnership( const ResourceOwnership & ) : owned( false ) {}
		ResourceOwnership &operator=( const ResourceOwnership & ) = delete;
	} m_resources;
	unsigned char cursorPadding[2];
	// The Win32 viewport constructor and destructor own this QVector<QCursor>.
	alignas(4) unsigned char cursorStorage[20];
};
CQP2EditorViewport *GetViewport();
enum ViewportOperationState_t
{
	OPRT_READY = 0, VWPT_CONNECT = 2, VWPT_DRAG_ITEM_HANDLE, VWPT_DRAG_EXTRUDE, VWPT_DRAG_RESIZE,
	VWPT_CREATE_ITEM, VWPT_SELECT = 8,
	VWPT_PRESS_PIECE = 9, VWPT_PRESS_PIECE_LOCK = 10,
	VWPT_PRESS_ORBIT = 13, VWPT_PRESS_PAN, VWPT_PRESS_ZOOM, VWPT_EXTEND_SELECTION, VWPT_PALETTE_SUPPRESSED = 18
};
extern ViewportOperationState_t g_nOpState, g_nOpState_BeforeView;
QVector3D GetCenterOnPlane( const IntVector3D &pos, const IntVector3D &normal );

// Win32 views of the item factory and editor. The original objects own
// these instances. Only fields used by the exporter are exposed here.
enum AnimationSequence_t : int
{
	ANIM_IDLE, ANIM_EDITING_ACTIVATE, ANIM_EDITING_DEACTIVATE, ANIM_ICON_SHOW, ANIM_ICON_IDLE,
	ANIM_ICON_HIDE, ANIM_ICON_HEART_BREAK, ANIM_ICON_HEART_SUCCESS, ANIM_ICON_HEART_HAPPY_IDLE,
	ANIM_FALLING_IDLE, ANIM_FALLING_EDITING_ACTIVATE, ANIM_FALLING_EDITING_DEACTIVATE,
	ANIM_FALLING_TO_GROUND, ANIM_GROUND_TO_FALLING, ANIM_FALLING_TO_GROUND_EDITING,
	ANIM_GROUND_TO_FALLING_EDITING, ANIM_DISAPPEAR, ANIM_REAPPEAR, ANIM_COUNT
};

struct OverlayData_t
{
	QString m_strMaterial, m_strTargetName;
	IntVector3D m_ivCenter, m_ivDimensions;
	int m_nRotation;
};

class CKeyValues;
class CBaseRenderable;
class CEditorItemFactory
{
public:
	CEditorItemFactory();
	~CEditorItemFactory();
	struct Model
	{
		QString m_strModelName, m_strTextureName;
		ModelHandle_t m_modelHandle;
	};
	struct RenderableData_t
	{
		QString m_strType;
		Model m_model;
		int m_animToSequences[ANIM_COUNT];
	};
	struct OccupiedSubSurface { IntVector3D m_ivNormal, m_ivPos; };
	struct ItemConnectionPoint_t
	{
		QVector3D m_vPos;
		IntVector3D m_ivDir;
		QVector3D m_vSignageOffset;
		int m_nGroupID;
	};
	struct ItemConnectionTransformedStartPoint_t
	{
		QVector3D m_vPos;
		IntVector3D m_ivDir;
		QVector3D m_vSignageOffset;
		IntVector3D m_ivVoxelPos;
		Orientation_t m_planeSide;
	};
	struct ItemConnectionTransformedOffsetPoint_t
	{
		QVector3D m_vPos;
		IntVector3D m_ivDir, m_ivVoxelPos;
		Orientation_t m_planeSide;
	};
	struct ItemTransformedOffsetConnectionPoints_t
	{
		ItemConnectionTransformedStartPoint_t m_start;
		ItemConnectionTransformedOffsetPoint_t m_offset;
		int m_nGroupID;
		CEditorItemBase *m_pConnectedItem;
		bool IsValidPosition() const;
	};
	static_assert( sizeof( ItemTransformedOffsetConnectionPoints_t ) == 100, "Unexpected connection layout" );
	class OccupiedVoxel
	{
	public:
		void MarkEntirePosition( const IntVector3D & );
		void MarkEntireSurface( const IntVector3D & );
		void MarkSlice( const IntVector3D &, const IntVector3D & );
		void MarkPartialSlice( const IntVector3D &, const IntVector3D &, const IntVector3D &, int );
		bool Intersects( const OccupiedVoxel & ) const;
		bool IsCollisionAt( const IntVector3D &, Orientation_t, int ) const;
		IntVector3D m_ivPos;
		bool m_bOccupiesEntireVoxel = true, m_bIsAnchor = true, m_bIsEmbedded = false;
		unsigned m_fCollisionFlags = 0, m_fCollisionTypeFlags = 0;
		CUtlVector<OccupiedSubSurface> m_occupiedSurfaces;
	};
	struct ItemPropertyData
	{
		QString m_strSaveFileName, m_strExportName, m_strDataFileName, m_strDefaultValue;
		unsigned m_fUpdateFlags;
	};
	struct IOStrings { QString m_strActivate, m_strDeactivate; };
	struct EmbedSolid
	{
		IntVector3D m_ivCenter, m_ivDimensions;
		MaterialGridType_t m_grid;
	};
	using CreateFunc = CEditorItemBase *(CEditorItemFactory::*)();
	struct ItemSubType
	{
		ItemSubType();
		QString name;
		QVector<Model> models;
		QString paletteIcon;
		IntVector3D palettePos;
		int sequences[ANIM_COUNT];
		QString paletteName;
		QString sounds[6];
	};
	struct ItemData
	{
#if defined( PUZZLEMAKER_TEST_REFERENCE_FACTORY )
		// The original Win32 library owns a non-COMDAT constructor.
		ItemData();
#else
		ItemData() : m_pItemCreateFunc( nullptr ), m_strItemClass( "default" ),
			m_subTypeProperty( INVALID_ITEM_PROPERTY ), m_handleType( HANDLE_NONE ), m_invalidSurfaces( 0 ),
			m_nItemIndex( 0 ), m_desiredOrientation( DESIRES_ANYTHING ), m_canCopy( true ), m_canDelete( true ),
			m_bCanAnchorOnBarriers( false ), m_occupiesVoxel( true ), m_locked( false ), m_canAnchorOnGoo( false ),
			m_defaultProperties( DefLessFunc( ItemPropertyType_t ) ), m_ivExportOffset( 0, 0, 0 )
		{
			memset( m_iPropertyIndex, 0, sizeof( m_iPropertyIndex ) );
			m_outputStrings.SetCount( CONNECTION_TYPE_COUNT );
			m_inputStrings.SetCount( CONNECTION_TYPE_COUNT );
		}
#endif
		using SubType = ItemSubType;
		static_assert( sizeof( SubType ) == 248, "Win32 item subtype" );
		struct InstanceData_t { QString m_strName; ExportLimitData_t m_exportLimit; };
		CreateFunc m_pItemCreateFunc;
		QString m_strItemClass, m_strType;
		QVector<SubType> subtypes;
		ItemPropertyType_t m_subTypeProperty;
		HandleType_t m_handleType;
		unsigned m_invalidSurfaces;
		QColor m_color;
		unsigned m_nItemIndex;
		DesiredOrientation_t m_desiredOrientation;
		bool m_canCopy;
		bool m_canDelete;
		bool m_bCanAnchorOnBarriers;
		bool m_occupiesVoxel;
		bool m_locked;
		bool m_canAnchorOnGoo;
		unsigned char reserved[2];
		CUtlMap<ItemPropertyType_t, QString> m_defaultProperties;
		int m_iPropertyIndex[ITEM_PROPERTY_COUNT];
		QVector<InstanceData_t> m_instances;
		QString m_strTargetName;
		QVector<IOStrings> m_outputStrings, m_inputStrings;
		IntVector3D m_ivExportOffset;
		QVector<OccupiedVoxel> m_occupiedVoxels;
		QVector<EmbedSolid> m_embedSolids;
		QVector<OverlayData_t> m_overlays;
		QVector<QVector<ItemConnectionPoint_t>> m_connectionPriorities;
	};
	unsigned GetItemDataIndexFromType( const QString &type ) const;
	RenderableData_t *GetRenderableData( QString type );
	void SetRenderInfoForItemData( unsigned, int, int, ModelHandle_t );
	ModelHandle_t GetModelHandleFromIndex( int, int );
	void LoadRenderableModels();
	CBaseRenderable *CreateRenderable( const QString & );
	void GetAnchoredItemsInBound( const IntVector3D &, const IntVector3D &, QVector<CEditorItemBase *> * ) const;
	void GetItemsOfDataType( const QString &, QVector<CEditorItemBase *> & );
	CEditorItemBase *CreateItem( const QString &type, const IntVector3D &voxel, const IntVector3D &angles );
	CEditorItemConnection *ConnectionExists( CEditorItemBase *, CEditorItemBase * );
	CEditorItemConnection *CreateConnection( CEditorItemBase *, CEditorItemBase *, ConnectionType_t, bool, bool );
	void SetSelectedItem( CEditorItemBase * );
	void SelectItemsInCarat();
	CEditorItemBase *CopyItem( const CEditorItemBase * );
	bool AllItemsValid();
	bool HasPaintItems() const;
	void GetBackToFrontSortedItems( QVector<CEditorItemBase *> & );
	void FrameUpdate();
	CEditorItemBase *GetSelectedItem();
	bool DoesItemIntersectWithOtherItems( CEditorItemBase * ) const;
	bool DeleteItem( CEditorItemBase *, bool );
	bool DeleteItemAt( const IntVector3D & );
	void OnWorldMoved( const IntVector3D & );
	void MarkItemDeleted( CEditorItemBase * );
	void MarkItemNotDeleted( CEditorItemBase * );
	void DeleteConnection( CEditorItemConnection * );
	bool MarkConnectionDeleted( CEditorItemConnection * );
	bool MarkConnectionNotDeleted( CEditorItemConnection * );
	void Transmute( CEditorItemBase *, const QString & );
	CEditorItemBase *GetFirstItemAt( const IntVector3D &, const IntVector3D & ) const;
	void SetItemProperty( CEditorItemBase *, ItemPropertyType_t, const QString & );
	void SetSelectedItemProperty( ItemPropertyType_t, const QString & );
	const ItemData &GetItemDataFromIndex( int index ) const;
	void EmitSound( EditorSoundEvent_t );
	void EmitSound( const QString & );
	void QueueErrorCorrectedSound();
	void QueueErrorSound();
	const ItemPropertyData &GetItemPropertyData( ItemPropertyType_t type ) const;
	unsigned GetItemDataCount() const;
	int ItemCount() const;
	CEditorItemBase *GetItemAtIndex( int index ) const;
	void Init();
	void ClearData();
	void PrecacheSounds();
	void ItemsNeedUpdating() { if ( !m_bDisableItemsNeedUpdating ) m_bItemsNeedUpdating = true; }
	void EndConnectingItems( CEditorItemBase *, CEditorItemBase * );
	CEditorItemBase *CreateItemFromPalette( int, int, const IntVector3D & );
	CEditorItemBase *GetItemByID( unsigned );
	const ItemData &GetItemDataFromType( const QString & ) const;
	bool IsValidItemType( const QString & ) const;
	void GetItemsAt( const IntVector3D &, QVector<CEditorItemBase *> * ) const;
	int ConnectionCount() const;
	int GetConnectionIndex( CEditorItemConnection * );
	CEditorItemConnection *GetConnectionAtIndex( int ) const;
	bool CheckIfItemEmbeds( int, int, int ) const;
	void ExportWorldSolidsForItems( QString * );
	void ExportItemsToVMF( QString * );
	void AddLightInstanceItem( int, int, int, QVector<CEditorItemBase *> & );
	void WriteDataToKeyValues( CKeyValues * );
	void ReadDataFromKeyValues( CKeyValues * );

	CUtlMap<QString, CreateFunc> m_creators;
	unsigned m_nextItemID;
	CEditorItemBase *m_pSelectedItem;
	QVector<CEditorItemBase *> m_items;
	QVector<CEditorItemConnection *> m_connections;
	QVector<CEditorItemBase *> m_deletedItems;
	QVector<CEditorItemConnection *> m_deletedConnections;
	QVector<ItemData> m_itemData;
	QVector<RenderableData_t> m_renderables;
	QString m_sounds[EDITOR_SOUND_COUNT];
	bool m_errorQueued, m_correctionQueued;
	ItemPropertyData m_properties[ITEM_PROPERTY_COUNT];
	QString m_connectionNames[CONNECTION_TYPE_COUNT];
	bool m_bItemsNeedUpdating, m_bDisableItemsNeedUpdating, m_bConnectionsNeedUpdating;
	bool m_bWorldChanged;

private:
	void SetUpItemCreationFunctions();
	void SetUpItemPropertyData();
	void SetUpConnectionNames();
	void LoadItemData();
	void AddConnectionPoint( const QVector3D &, const IntVector3D &, const QVector3D &, int, int, ItemData & );
	void AddIndicatorItems( QVector<CEditorItemBase *> & );
	void CreateGooTriggers( const IntVector3D &, const IntVector3D &, ExportLimitData_t &, QString * );
	bool VerifyAllItems();
	void ItemsOnWorldChanged();
	void UpdateItems();
	void UpdateConnections();
	unsigned GetNextItemID();
	int GetItemIndex( CEditorItemBase * );
	ItemPropertyType_t GetPropertyTypeFromName( const QString & );
	ConnectionType_t GetConnectionTypeFromName( const QString & );
	CEditorItemBase *CreateItemFromItemIndex( int, const IntVector3D &, const IntVector3D & );
	CEditorItemBase *CreateBaseItem();
	CEditorItemBase *CreateAngledPanel();
	CEditorItemBase *CreateCatapult();
	CEditorItemBase *CreateCatapultTarget();
	CEditorItemBase *CreateCube();
	CEditorItemBase *CreateCubeDropper();
	CEditorItemBase *CreateExitDoor();
	CEditorItemBase *CreateEntranceDoor();
	CEditorItemBase *CreateBarrierHazard();
	CEditorItemBase *CreateGoo();
	CEditorItemBase *CreateLaserEmitter();
	CEditorItemBase *CreateLightBridge();
	CEditorItemBase *CreateLightStrip();
	CEditorItemBase *CreatePaintSplat();
	CEditorItemBase *CreatePaintDropper();
	CEditorItemBase *CreatePedestalButton();
	CEditorItemBase *CreateStairs();
	CEditorItemBase *CreateTBeam();
	CEditorItemBase *CreateBarrier();
	CEditorItemBase *CreateBarrierExtent();
	CEditorItemBase *CreateBarrierHazardExtent();
	CEditorItemBase *CreatePistonPlatform();
	CEditorItemBase *CreatePistonPlatformExtent();
	CEditorItemBase *CreateRailPlatform();
	CEditorItemBase *CreateRailPlatformExtent();
	CEditorItemBase *CreatePanelFlip();
	CEditorItemBase *CreateButtonFloor();
	CEditorItemBase *CreateTurret();
	CEditorItemBase *CreateCoopExitDoor();
	CEditorItemBase *CreateCoopEntranceDoor();
};
static_assert( sizeof( CEditorItemFactory ) == 3652, "Unexpected Win32 factory layout" );
extern CEditorItemFactory g_ItemManager;
struct CollisionEntry_t { CEditorItemBase *m_pItem; CEditorItemFactory::OccupiedVoxel *m_pVox; };

enum AnimationAction_t : int { ANIM_HIDE_AFTER_COMPLETE, ANIM_NO_ACTION };

class CQP2EditorMainWindow;
class IQEvent;
struct GLGlobalState;
class CPuzzleModel;
class CPuzzleTexture;
class IMaterial;
class CPuzzleMaker : public IPuzzleMaker
{
public:
	void Connect( IFileSystem *, IVEngineClient *, IMaterialSystem *, CGlobalVarsBase *,
		IMDLCache *, IVModelInfoClient *, IVModelRender *, IStudioRender *, vgui::ISurface *,
		vgui::IInput *, vgui::IVGUILocalize *, IProcessUtils *, ICvar *, IGameEventManager2 * ) override;
	void ApplySchemeSettings( vgui::IScheme * ) override;
	void Show( bool ) override;
	bool IsVisible() override;
	bool FrameUpdate( bool ) override;
	void RenderPuzzleMaker( FlashlightState_t *, CTextureReference *, CTextureReference *, VMatrix * ) override;
	void RenderPuzzleMakerGlow() override;
	void RenderPuzzleMakerUI( int, int ) override;
	bool ShouldRenderWorld() override;
	void UpdateSnapshot( ITexture * ) override;
	bool GetDepthShadowState( FlashlightState_t & ) override;
	void OnKeyCodeTyped( ButtonCode_t ) override;
	void OnKeyCodeReleased( ButtonCode_t ) override;
	void OnMousePressed( ButtonCode_t ) override;
	void OnMouseReleased( ButtonCode_t ) override;
	void OnMouseDoublePressed( ButtonCode_t ) override;
	void OnMouseWheeled( int ) override;
	void OnCursorMoved( int, int ) override;
	void NewPuzzle( bool ) override;
	void LoadPuzzle( const char * ) override;
	void SavePuzzle( bool ) override;
	void CompilePuzzle() override;
	void CancelCompile() override;
	bool IsCompiling() override;
	void SetActive( bool ) override;
	bool GetActive() const override;
	bool HasUnsavedChanges() override;
	bool HasUncompiledChanges() override;
	bool HasErrors() override;
	bool IsOverLimits() override;
	bool IsSaving() override;
	bool IsTakingScreenshotASyncNotAutoSave() const;
	bool TakeScreenshotSync( const QString & );
	void TakeScreenshotAsync( ScreenshotCallback_t, bool, bool ) override;
	const PuzzleFilesInfo_t & GetPuzzleInfo() const override;
	void SetPuzzleInfo( const PuzzleFilesInfo_t & ) override;
	bool CanShowInGameMenu() override;
	void RestartSounds() override;
	void StopSounds() override;
	float GetCurrentCompileProgress( int *, CUtlString *, PuzzleCompileSteps * ) override;
	void GetTagsForCurrentPuzzle( CUtlVector<const char *> & ) override;
	bool RequestQuitGame( PuzzleMakerQuitReason_t ) override;
	bool CanQuitGame() override;
	void QuitGame() override;
	void PostInit( CPuzzleMakerFrame * ) override;
	void LevelInitPreEntity() override;
	void LevelInitPostEntity() override;
	void LevelShutdownPostEntity() override;
	void Shutdown() override;
	void LoadPuzzle_Dev( const char * ) override;
	void SavePuzzle_Dev( const char * ) override;
	void ExportPuzzle_Dev( const char * ) override;
	void PublishPuzzle_Dev() override;
	void AutoSave_Dev() override;
	void UpdateSaveFileVersion( KeyValues *, const char * ) override;
	bool IsInCoopSession() override;
	CPuzzleMaker();
	virtual ~CPuzzleMaker();

	CQP2EditorMainWindow *GetMainWindow();
	wchar_t *FindLocalizedString( const char * );
	void ClientCmd( const char * );
	GLGlobalState &GLState();
	CPuzzleModel *GetOpenGLModel( unsigned );
	IMaterial *GetOpenGLTexture( unsigned );
	void PrecacheSounds();
	void PlaySound( const char * );
	unsigned LoadOpenGLTexture( const QString & );
	unsigned LoadOpenGLModel( const QString & );
	unsigned LoadCustomCursor( const char * );
	void SetMouseCursor( unsigned );
	void GetAnimationInfo( unsigned model, int sequence, float *rate, bool *looping );
	void GetTextSize( unsigned long font, const wchar_t *text, int &width, int &height );

private:
	friend struct EditorServiceProbe;
	bool IsVisible_Internal();
	void SetPuzzleName( const char * );
	QString GetSteamIDPath() const;
	void DoAutosave();
	void UpdateSaveAsync();
	void UpdateScreenshotAsync();
	bool UpdateQProcesses();
	void ProcessQtEventQueue();
	void EnableInput( bool );
	void EnableMatQueueMode( bool );
	void UpdateDepthShadowMap( FlashlightState_t *, CTextureReference *, CTextureReference *, VMatrix * );
	void RenderFlashlightPass( FlashlightState_t *, CTextureReference *, VMatrix * );
	int GetKeyboardModifiers();
	void QueueKeyEvent( int type, ButtonCode_t code );
	void QueueMouseEvent( int type, ButtonCode_t code );

	bool m_visible;
	bool m_active;
	float m_visibility;
	float m_zoomRatio;
	bool m_inputEnabled;
	int m_lastFrame;
	bool m_levelReady, m_quitting;
	int m_savedForceUser;
	CQP2EditorMainWindow *m_window;
	GLGlobalState *m_gl;
	CPuzzleMakerFrame *m_frame;
	unsigned char frameState[4];
	CTSQueue<IQEvent *> m_events;
	CUtlVector<CPuzzleModel *> m_models;
	CUtlVector<CPuzzleTexture *> m_textures;
	CTextureReference m_securityLight, m_flashlight;
	CMaterialReference m_depthMaterial, m_freezeFrame;
	bool m_renderWorld;
	int m_savedQueueMode;
	int m_cursorX, m_cursorY;
	bool m_screenshotPending, m_screenshotAutoSave;
	ScreenshotCallback_t m_screenshotCallback;
	bool m_saving;
	float m_saveStarted;
	bool m_previewing;
	unsigned char remainingState[7];
};
static_assert( sizeof( CPuzzleMaker ) == 176, "Win32 editor service layout" );
extern CPuzzleMaker g_PuzzleMaker;

class __single_inheritance CEditorItemBase;
template <typename Owner> struct EditorAnimation
{
	struct Event
	{
		int sequence;
		Owner *item;
		void (Owner::*callback)( AnimationAction_t );
		AnimationAction_t action;
	};
	CUtlVector<Event> queue;
	Event current;
	unsigned model;
	float cycle, rate;
	bool looping;

	void Start( const Event &event )
	{
		current = event;
		cycle = 0;
		g_PuzzleMaker.GetAnimationInfo( model, current.sequence, &rate, &looping );
	}

	void Advance( float dt )
	{
		// When another sequence is waiting, leave the loop at the nearest end.
		if ( queue.Count() && looping ) dt *= cycle < .5f ? -3.f : 3.f;

		const bool running = cycle > 0 && cycle < 1;
		cycle += dt * rate;
		if ( cycle > 0 && cycle < 1 ) return;
		if ( looping ) cycle -= 1;
		if ( running && current.item && current.callback )
			( current.item->*current.callback )( current.action );
		if ( queue.Count() )
		{
			const auto next = queue[0];
			queue.Remove( 0 );
			Start( next );
		}
	}
};
using ItemAnimation = EditorAnimation<CEditorItemBase>;

enum FacingMethod_t { FACE_SAME_AS_PARENT, FACE_CAMERA, FACE_CAMERA_XY_ONLY };
class __single_inheritance CBaseRenderable;

class CBaseRenderable
{
public:
	CBaseRenderable();
	explicit CBaseRenderable( CEditorItemFactory::RenderableData_t *data );
	CBaseRenderable( const CBaseRenderable &other );
	virtual ~CBaseRenderable();

	void Initialize( CEditorItemFactory::RenderableData_t *, CEditorItemBase *, FacingMethod_t );
	void SetWorldPosition( QVector3D );
	void SetAngles( IntVector3D );
	void SetVisible( bool );
	void Render();
	void SetAnimation( AnimationSequence_t, bool hideAfter );
	void QueueAnimation( AnimationSequence_t, bool hideAfter );
	AnimationSequence_t GetAnimation() const;
	void UpdateAnimation();
	void AnimationCallback( AnimationAction_t );

private:
	friend class CEditorItemBase;
	using Animation = EditorAnimation<CBaseRenderable>;
	Animation::Event MakeEvent( AnimationSequence_t, bool );

	CEditorItemFactory::RenderableData_t *m_pData = nullptr;
	unsigned m_nModel = 0;
	Animation m_animation;
	bool m_bVisible = false;
	FacingMethod_t m_eFacingMethod = FACE_CAMERA;
	CEditorItemBase *m_pParentItem = nullptr;
	QVector3D m_vPos = {};
	IntVector3D m_ivAngles;
};

static_assert( sizeof( CEditorItemFactory::RenderableData_t ) == 132 &&
	sizeof( CBaseRenderable ) == 100, "Unexpected Win32 editor renderable layout" );

template <typename K, typename V> class QMap : public CUtlMap<K,V> {};

class CEditorItemBase
{
public:
	CEditorItemBase();
	~CEditorItemBase();
	void Render();
	void RenderDebugInfo();
	void Initialize( unsigned, const IntVector3D &, const IntVector3D &, CEditorItemFactory::ItemData * );
	unsigned GetID() const;
	float GetCreationTime() const;
	void SetRenderColor( const QColor & );
	void SetNewItemType( CEditorItemFactory::ItemData * );
	void SetSubType( int );
	void UpdateAnimations();
	void SetItemAcrossFrom( const IntVector3D &, const IntVector3D & );
	IntVector3D GetVoxelAcrossFrom() const;
	void SetDroppedIn( bool );
	const QMap<ItemPropertyType_t, QString> &GetProperties() const;
	int GetOutputCount() const;
	bool IsConnectedTo( const CEditorItemBase * ) const;
	CEditorItemConnection *GetFirstConnectionOfType( const ConnectionType_t & );
	void GetSubItems( QVector<CEditorItemBase *> & ) const;
	void CreateSubItemsBase();
	bool CheckEmbedsHere( const IntVector3D & ) const;
	bool IsVoxelWithinExtents( const IntVector3D & );
	bool IsBoundIntersectingWithAnchorPoint( const IntVector3D &, const IntVector3D & );
	void WriteCollisionToDataModel();
	void UpdateCollisionTransforms();
	bool IsAnchoredOntoBarrier();
	void ReAnchorOntoBarrier();
	void GetInvalidPositions( QVector<IntVector3D> & );
	int GetSubType() const;
	const IntVector3D &GetVoxelPos() const;
	const IntVector3D &GetAngles() const;
	const IntVector3D &GetUp() const;
	const IntVector3D &GetForward() const;
	IntVector3D GetRight() const;
	const QVector3D &GetLocalPos() const;
	void SetLocalPos( const QVector3D &pos );
	void SetPos( const IntVector3D &, const QVector3D & );
	bool IsValid() const;
	bool IsMarkedAsDeleted() const;
	bool IsValidNormal( const IntVector3D & );
	bool IsDeletable() const;
	bool CanConnect();
	int GetOutputCountForType( ConnectionType_t ) const;
	bool CanTakeInputs( bool );
	bool CanGiveOutputs( bool );
	int GetInputCount() const;
	ModelHandle_t GetModel( int index ) const;
	AnimationSequence_t GetAnimation() const;
	const QVector<CEditorItemFactory::OccupiedVoxel> *GetTransformedCollisionVoxels();
	const QVector<QVector<CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t>> &GetTransformedConnectionPriorities();
	bool IsConnectionPointAvailable( int, int );
	ConnectionVisibility_t GetConnectionVisibility() const;
	bool IsCollidingWith( CEditorItemBase * );
	SelectState_t GetSelectState() const;
	void SetSelectState( SelectState_t );
	void SetConfigAction( int );
	void SetConnectionVisibility( ConnectionVisibility_t );
	void Rotate( int degrees );
	void SetVoxelPos( const IntVector3D &pos );
	void SetAngles( const IntVector3D &angles );
	void SetInvalidFlag( InvalidItemState_t state, bool invalid );
	bool GetInvalidFlag( InvalidItemState_t state ) const;
	void DeleteAllConnectionsOfType( const ConnectionType_t &type );
	QVector3D GetPos() const;
	const QVector<CEditorItemConnection *> &GetOutputs() const;
	const QVector<CEditorItemConnection *> &GetInputs() const;
	void SetHeartAnimation( AnimationSequence_t, bool );
	void QueueHeartAnimation( AnimationSequence_t, bool );
	void EmitSound( ItemSoundEvent_t );
	int GetInputCountForType( ConnectionType_t type ) const;
	int GetItemPropertyCount() const;
	QString GetPropertyValue( ItemPropertyType_t type ) const;
	void SetPropertyValue( ItemPropertyType_t type, const QString &value, bool notify );

	// Keep the Win32 virtual method order used by the original editor factory.
	virtual void Copy( const CEditorItemBase * );
	virtual void SetGroupValidPos( const IntVector3D &, const IntVector3D & );
	virtual void SetValidPos( const IntVector3D &, const IntVector3D & );
	virtual HandleType_t GetHandleType() const;
	virtual bool ItemSurfaceBetweenVoxels( const IntVector3D &, const IntVector3D &, float &distance, int ) const
	{
		distance = 0;
		return false;
	}
	virtual void MarkAsDeleted( bool );
	virtual QColor GetRenderColor() const;
	virtual bool ShouldHighlightValidPlacementSurface( const IntVector3D &, const IntVector3D & ) { return false; }
	virtual void AddInput( CEditorItemConnection *, bool );
	virtual void RemoveInput( CEditorItemConnection * );
	virtual void AddOutput( CEditorItemConnection * );
	virtual void RemoveOutput( CEditorItemConnection * );
	virtual CEditorItemBase *GetPartner() { return nullptr; }
	virtual void Validate();
	virtual void OnCreated() {}
	virtual bool IsFullyFormed() const { return true; }
	virtual void OnDeleted();
	virtual void OnUnDeleted();
	virtual void OnUpdate();
	virtual void OnPortalabilityChanged() {}
	virtual void OnWorldChanged();
	virtual void OnMoveStart();
	virtual void OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
		const IntVector3D &, const QVector3D &, const IntVector3D & );
	virtual void OnMoveEnd();
	virtual void RenderIcons();
	virtual void OnPreExport() {}
	virtual void OnPostExport() {}
	virtual void InvalidateTransforms() { m_bCollisionVoxelsNeedTransform = true; }
	virtual void Export( ExportLimitData_t &, QString * );
	virtual void SaveExtraData( CKeyValues * ) const;
	virtual void LoadExtraData( CKeyValues * );
	virtual void OnPropertyChanged( ItemPropertyType_t, const QString &, const QString & ) {}
	virtual bool CanSurfaceChangePortalability() const;
	void ExportWorldSolidsForItem( ExportLimitData_t &, QString * );
	virtual void ExportOverlays( ExportLimitData_t &, QString * );
	virtual void SetAnimation( AnimationSequence_t );
	virtual void QueueNextAnimation( AnimationSequence_t );
	virtual void QueueAnimation( AnimationSequence_t );
	virtual void AnimationEvent( AnimationAction_t ) {}
	virtual void ConnectItemToConnectionPoint( CEditorItemBase *, int, int );

private:
	friend struct ItemRenderProbe;
	void RenderBackFacingSurfaceHint();
	int GetConnectionPointCount();
	void UpdatePropertyConnectionCount();
protected:
	void SetupProperties();
	bool IsHovered() const;
	bool ShouldHighlightBase() const;
	IntVector3D TryToAnchor( const IntVector3D & );
	bool FindNearestBarrier( float * );
	void GetInvalidPositionsOfType( QVector<IntVector3D> & );
	void ValidateVoxelPlacement();
	void RecomputeDeployableCollisionVoxels();
	int GetSequenceFromAnimation( AnimationSequence_t );
	void TransformCollisionVoxelStandard( QVector<CEditorItemFactory::OccupiedVoxel> & );
	void SetTransformedCollisionVoxels( const QVector<CEditorItemFactory::OccupiedVoxel> &voxels );
	void SetTransformedConnectionPoints( const QVector<CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t> &, int );
	virtual void SetConfig( int );
	virtual void RenderOpaque();
	virtual void RenderTranslucent() {}
	virtual void RenderGhost() {}
	virtual void RenderCollision( bool );
	virtual void RenderEmbeddingVoxels();
	virtual void RenderPickingHelpers() {}
	virtual void CreateSubItems() {}
	friend class CItemCubeDropper;
	friend class CItemCube;
	friend class CItemPaintDropper;
	virtual void CopyItemData( const CEditorItemBase * );
	virtual void CheckValidStartingState();
	virtual void RecomputeCollisionVoxels();
	virtual void RecomputeConnectionPoints();
	virtual bool ShouldHighlight() const { return false; }

public:
	CEditorItemFactory::ItemData *m_pItemData;
	unsigned m_ID;
	SelectState_t m_selectState;
	unsigned char selection[4];
	int m_nConfig, m_nCurrentSubType;
	IntVector3D m_ivVoxelPos;
	QVector3D m_vecLocalPos;
	IntVector3D m_ivAng;
	IntVector3D m_ivUp, m_ivForward;
	QColor m_renderColor;
	QVector<CEditorItemConnection *> m_Inputs, m_Outputs;
	IntVector3D m_ivItemAcrossPos, m_ivItemAcrossAngles;
	unsigned m_fInvalidFlags;
	float m_flCreationTime;
	QMap<ItemPropertyType_t, QString> m_Properties;
	ItemAnimation m_animation;
	CBaseRenderable m_errorIcon, m_heart;
	QVector<QVector<CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t>> m_connectionPoints;
	bool m_bConnectionPointsNeedTransform;
	QVector<CEditorItemFactory::OccupiedVoxel> m_collisionVoxels;
	bool m_bCollisionVoxelsNeedTransform;
	QVector3D m_vFacingOffset;
	bool m_droppedIn;
	float m_moveStart;
	ConnectionVisibility_t m_connectionVisibility;
};

class QProcess;
class QStringList;
class CQP2EditorMainWindow
{
	friend class QEvent;
	friend class CPuzzleMaker;
public:
	CQP2EditorMainWindow() = default;
	explicit CQP2EditorMainWindow( QWidget * );
	const PuzzleFilesInfo_t &GetPuzzleInfo() const;
	void ResetPuzzleData();
	void Initialize();
	void UpdateMainTimer();
	bool IsBudgetBarEnabled();
	bool CanPlaySounds();
	bool ShouldShowBudgetNumbers();
	void SetCanPlaySounds( bool );
	void SetShouldShowBudgetNumbers( bool );
	void SetBudgetBarEnabled( bool );
	void AutoSaveFrequencyChanged( int );
	void UpdateWindowTitle();
	void SetPuzzleTitle( const QString & );
	void SetPuzzleDescription( const QString & );
	void SetPuzzleFileName( const QString & );
	void SetMapFileName( const QString & );
	void SetScreenShotName( const QString & );
	void SetSteamIDPath( const QString & );
	void SetTimeStampCreated( uint64 );
	void SetTimeStampModified( uint64 );
	void SetPuzzleFileID( unsigned );
	void SetPuzzleCoopState( bool );
	void ChamberModified();
	void ChamberUnModified();
	bool NewChamber( bool );
	void OpenChamberSlot();
	void NewChamberSlot();
	void SaveChamberSlot();
	bool SaveChamberAs();
	bool AutoSaveTimerUpdate();
	bool IsCompiling() const;
	float GetCurrentCompileProgress( int *, QString *, PuzzleCompileSteps * );
	void CompileCanceled();
	void CreatePublishingMessageBox();
	void DestroyPublishingMessageBox();
	void PublishToSteamFinished( int );
	void PublishToSteam();
	void ExportAndCompileForPreview();
	void ExportFileToVMF();
	void CheckForAutoSave();
	void ClearAutoSaveFlag();
	void CompileMapVis( int );
	void CompileMapLight( int );
	void CopyToGameMaps( int );
	void CompileFinished();
	void LaunchPublishTool();

protected:
	virtual void closeEvent( QEvent * );
	enum VMFExportType { PREVIEW, PUBLISH, EXPORT_VMF };
	void ExportAndCompileMap( VMFExportType );
	void ReadAndApplyWindowGeometryPreferences();
	void ReadOptionsFromRegistryAndApply();
	QString GetExportFileName( VMFExportType );
	bool CopyFileTo( const QString &, const QString & );
	void OpenChamber( const QString & );
	void WriteWindowGeometryPreferences();
	void WriteOptionsToRegistry();
	void InitializeTimer();
	void ResetAutoSaveTimer();
	void SetFileInfo( const QString & );
	QString GetSaveFileName();
	QString GetPuzzlePath();
	void UpdateRecentFileActions( QString );
	bool OKtoContinue();
	bool SaveChamber( bool );
	void SaveError();
	void CreateProgressDialog();
	void DestroyProgressDialog();
	void CreateProcess( QProcess **, const QString &, const QStringList &, const QString &, const char * );
	void DestroyProcess( QProcess **, const char *, int );

public:
	// Win32 layout shared with the viewport and compiler.
	// MSVC aligns the first field to 8 bytes after the closeEvent vtable pointer.
	int width, height;
	bool m_modified;
	PuzzleFilesInfo_t m_puzzle;
	VMFExportType m_exportType;
	CQP2EditorViewport *m_pViewport;
	QString m_exportFile;
	double *m_compileTimer;
	bool m_failed;
	int m_errorCode;
	QString m_failedProcess;
	PuzzleCompileSteps m_step;
	QString m_compilePath;
	int m_autoSaveFrequency;
	bool m_autoSaveEnabled, m_checkAutoSave, m_reservedSetting;
	unsigned char reserved;
	bool m_canPlaySounds, m_showBudgetNumbers, m_budgetBarEnabled;
	QString m_publishPath;
	bool m_compileCanceled;
	int m_lastCompileTime;
	QProcess *m_vbsp, *m_vvis, *m_vrad, *m_publish;
	double m_now, m_last;
};

struct ExportLimitDetailedData_t
{
	QVector<ExportLimitData_t> m_items;
	ExportLimitData_t m_world, m_antlines;
	void Reset();
	ExportLimitData_t &GetItemExportLimit( unsigned index );
	ExportLimitData_t &GetItemExportLimit( const QString &type );
};
extern ExportLimitDetailedData_t g_ExportLimitDetailedData;

inline void CEditorItemBase::ValidateVoxelPlacement()
{
	bool invalid = g_ItemManager.DoesItemIntersectWithOtherItems( this );
	if ( !invalid )
	{
		auto *voxels = GetTransformedCollisionVoxels();
		for ( int i = 0; i < voxels->Count() && !invalid; ++i )
		{
			const auto &voxel = (*voxels)[i];
			invalid = g_TestChamber.IsSolid( voxel.m_ivPos ) != voxel.m_bIsEmbedded;
		}
	}
	SetInvalidFlag( INVALID_POSITION, invalid );
}

inline void CEditorItemBase::RecomputeDeployableCollisionVoxels()
{
	QVector<CEditorItemFactory::OccupiedVoxel> voxels;
	TransformCollisionVoxelStandard( voxels );
	if ( !( GetPropertyValue( ITEM_PROPERTY_START_DEPLOYED ) == "1" ) )
		for ( int i = 0; i < voxels.Count(); ++i )
			voxels[i].m_fCollisionFlags &= ~2u;
	SetTransformedCollisionVoxels( voxels );
}

struct ItemTypeToTag_t
{
	QString strItemType, strTag;
	ItemPropertyType_t propertyType;
	QString strPropertyValue;
};
extern ItemTypeToTag_t g_ItemsToTags[39];

QString VMFQVector3D( const QString &name, const QVector3D &value, int tabs );
QString VMFIntVector3D( const QString &name, const IntVector3D &value, int tabs );
void VMFEntityGenericHeader( const QString &classname, const QString &target, ExportLimitData_t &limits, QString *out );
void VMFEntityInstanceHeader( const CEditorItemBase *item, int index, const QString &prefix, unsigned id,
	ExportLimitData_t &limits, QString *out );
QString VMFEntityOrigin( const CEditorItemBase *item );
QString VMFEntityAngles( const CEditorItemBase *item );
QString VMFEntityProperties( const CEditorItemBase *item );
QString VMFPedestalProperties( const CEditorItemBase *item );
QString VMFEntityOutputs( const CEditorItemBase *item );
const QString &VMFEntityFooter();
void VMFInstance( const CEditorItemBase *item, ExportLimitData_t &limits, QString *out, int index );
void VMFInstanceDefault( const CEditorItemBase *item, ExportLimitData_t &limits, QString *out, int index );
void VMFOverlay( const OverlayData_t &overlay, const IntVector3D &origin, const IntVector3D &normal,
	const IntVector3D &up, const QVector2D &repeat, ExportLimitData_t &limits, QString *out );
void AddTag( CUtlVector<const char *> &tags, const char *tag );
void EnumerateTagsForCurrentPuzzle( CUtlVector<const char *> &tags );

static_assert( sizeof( ItemAnimation ) == 52 && sizeof( CQP2EditorViewport ) == 2668 &&
	sizeof( CEditorItemFactory::ItemData ) == 460 && sizeof( CEditorItemBase ) == 516 &&
	sizeof( CEditorItemFactory::ItemPropertyData ) == 68 && sizeof( CEditorItemFactory::IOStrings ) == 32 &&
	sizeof( CQP2EditorMainWindow ) == 296 && sizeof( OverlayData_t ) == 60 &&
	sizeof( ItemTypeToTag_t ) == 52 && sizeof( ExportLimitDetailedData_t ) == 52, "Unexpected Win32 item layout" );

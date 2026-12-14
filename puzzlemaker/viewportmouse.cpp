#include "itemVMFExport.h"
#include "editoractions.h"
#include "itemcatapulttarget.h"
#include "editorevents.h"
#include "editoruimanager.h"
#include "editoruibordercontrols.h"
#include <math.h>
#include "editorwidgets.h"
#include "utils.h"
#include "tier0/platform.h"

// Use the VC10 CRT entry point for fractional wheel steps.
#pragma function( pow )

static_assert( offsetof( CQP2EditorViewport, m_pressX ) == 0x22c &&
	offsetof( CQP2EditorViewport, m_freeMouseX ) == 0x23c &&
	offsetof( CQP2EditorViewport, m_pickTimer ) == 0x27c &&
	offsetof( CQP2EditorViewport, m_placementIndex ) == 0x3c4 &&
	offsetof( CQP2EditorViewport, m_previewModel ) == 0x3d0 &&
	offsetof( CQP2EditorViewport, m_uiPressed ) == 0x9b4 &&
	offsetof( CQP2EditorViewport, m_menuOpen ) == 0x9b6 &&
	offsetof( CQP2EditorViewport, m_doubleClick ) == 0xa4c, "Win32 mouse state" );

bool CQP2EditorViewport::event( QEvent * )
{
	return false;
}

void CQP2EditorViewport::enterEvent( QEvent * )
{
	if ( g_nOpState != VWPT_PALETTE_SUPPRESSED ) m_previewModel = {};
}

void CQP2EditorViewport::leaveEvent( QEvent * )
{
	m_previewModel = {};
	m_nViewState = VIEW_READY;
}

void CQP2EditorViewport::contextMenuEvent( QContextMenuEvent * )
{
	KeyAction_OpenContextMenu();
}

void CQP2EditorViewport::mousePressEvent( QMouseEvent *event )
{
	UpdateModifiers( event );
	m_uiPressed = false;
	if ( ( event->buttons() & Qt::LeftButton ) && g_nOpState != VWPT_PRESS_PIECE_LOCK )
		CActionFactory::Get()->MarkUndoPointNow();

	if ( m_updateUI )
	{
		UI_MouseState_t state;
		GetMouseState( state, event );
		m_uiPressed = reinterpret_cast<CEditorUIManager *>( uiStorage )->MousePressEvent( state );
	}
	if ( m_uiPressed )
	{
		m_pressedFace = RENDER_NAME_UI;
		return;
	}

	m_pressX = event->pos().x();
	m_pressY = event->pos().y();
	*m_pickTimer = Plat_FloatTime();
	ZeroKineticMotion();
	// The held buttons determine which gesture owns a chord.
	if ( event->buttons() & Qt::MiddleButton ) MousePressMMB( event );
	else if ( event->buttons() & Qt::RightButton ) MousePressRMB( event );
	else if ( event->buttons() & Qt::LeftButton ) MousePressLMB( event );
}

void CQP2EditorViewport::mouseReleaseEvent( QMouseEvent *event )
{
	UpdateModifiers( event );
	m_uiPressed = false;
	if ( m_updateUI )
	{
		UI_MouseState_t state;
		GetMouseState( state, event );
		reinterpret_cast<CEditorUIManager *>( uiStorage )->MouseReleaseEvent( state );
	}
	// Release the changed button even if another button is still held.
	if ( event->button() & Qt::MiddleButton ) MouseReleaseMMB( event );
	else if ( event->button() & Qt::RightButton ) MouseReleaseRMB( event );
	else if ( event->button() & Qt::LeftButton ) MouseReleaseLMB( event );
}

void CQP2EditorViewport::mouseDoubleClickEvent( QMouseEvent *event )
{
	UpdateModifiers( event );
	if ( m_updateUI )
	{
		UI_MouseState_t state;
		GetMouseState( state, event );
		m_uiPressed = reinterpret_cast<CEditorUIManager *>( uiStorage )->MousePressEvent( state );
	}
	if ( m_uiPressed || !( event->buttons() & Qt::LeftButton ) ) return;
	m_doubleClick = true;
	if ( m_pressedFace == RENDER_NAME_NONE || m_pressedFace == RENDER_NAME_UI || m_pressedFace == RENDER_NAME_BACKGROUND )
		return;

	g_PuzzleMaker.SetMouseCursor( Cursors().at( 0 ).shape() );
	g_nOpState = VWPT_SELECT;
	m_dragState = 2;
	g_TestChamber.OnDoubleClicked();
	g_ItemManager.EmitSound( SOUND_DOUBLE_CLICK );
}

bool CQP2EditorViewport::CancelForViewPress()
{
	switch ( g_nOpState )
	{
	case 1: case VWPT_CONNECT: case VWPT_DRAG_ITEM_HANDLE: case VWPT_DRAG_EXTRUDE:
	case VWPT_PRESS_PIECE: case VWPT_PRESS_PIECE_LOCK: case 11: case 12:
		CancelCurrentAction();
		return true;
	default: return false;
	}
}

void CQP2EditorViewport::MousePressMMB( QMouseEvent * )
{
	if ( CancelForViewPress() ) return;
	if ( m_shiftHeld ) DragPanStart();
	else DragOrbitStart( true );
}

void CQP2EditorViewport::MousePressRMB( QMouseEvent *event )
{
	if ( CancelForViewPress() ) return;
	CActionFactory::Get()->MarkUndoPointNow();
	m_pressX = event->pos().x();
	m_pressY = event->pos().y();
	DragPanStart();
	m_backgroundOrbit = true;
}

void CQP2EditorViewport::MouseReleaseMMB( QMouseEvent *event )
{
	if ( g_nOpState == OPRT_READY ) return;
	InitKineticFlick();
	Hover( float( event->pos().x() ), float( event->pos().y() ), m_controlHeld );
}

static_assert( offsetof( CEditorItemFactory::ItemData, m_bCanAnchorOnBarriers ) == 0x52 &&
	offsetof( CEditorItemBase, m_vFacingOffset ) == 0x1ec, "Win32 item drag state" );

namespace
{
	bool Changed( const QVector3D &a, const QVector3D &b )
	{
		return a.v[0] != b.v[0] || a.v[1] != b.v[1] || a.v[2] != b.v[2];
	}

	void PlayHandleSound( HandleType_t handle )
	{
		switch ( handle )
		{
		case HANDLE_4_DIRECTIONS: g_ItemManager.EmitSound( SOUND_HANDLE_4_WAY ); break;
		case HANDLE_5_POSITIONS: g_ItemManager.EmitSound( SOUND_HANDLE_5_WAY ); break;
		case HANDLE_6_POSITIONS:
		case HANDLE_8_POSITIONS: g_ItemManager.EmitSound( SOUND_HANDLE_POSITION ); break;
		case HANDLE_36_DIRECTIONS: g_ItemManager.EmitSound( SOUND_HANDLE_ROTATE ); break;
		}
	}
}

void CQP2EditorViewport::MoveSelectedPiece( const QPoint &mouse )
{
	if ( GetFaceIDAtPositionUpdateCarat( mouse, true, true ) == RENDER_NAME_NONE ) return;
	MoveSelectedPieceToCarat();
}

void CQP2EditorViewport::MoveSelectedPieceToCarat()
{
	auto *item = g_ItemManager.GetSelectedItem();
	if ( !item ) return;

	const auto &carat = g_TestChamber.m_carat.GetCurrentCarat();
	const auto normal = FaceNormal( carat.m_planeSide );
	auto *action = new CMoveObject( item, true );
	const auto local = item->m_pItemData->m_bCanAnchorOnBarriers ?
		normal.ToQVector3D() * m_surfaceOffset : item->GetLocalPos();
	g_TestChamber.MovePiece( item, carat.m_ivVoxelPos, local, normal );
	action->SetEndData();
	CActionFactory::Get()->AddAction( action );
}

void CQP2EditorViewport::MoveItemHandle( const QPoint &mouse )
{
	const auto face = GetFaceIDAtPositionUpdateCarat( mouse, false, false );
	if ( face == RENDER_NAME_DEADZONE ) return;
	auto *item = g_ItemManager.GetSelectedItem();
	if ( !item ) return;
	if ( item->GetHandleType() == HANDLE_CATAPULT )
	{
		DragCatapultHandle( mouse );
		return;
	}

	const auto local = item->GetLocalPos();
	const auto angles = item->GetAngles();
	const auto facing = item->m_vFacingOffset;
	const auto *data = item->m_pItemData;
	auto *action = new CMoveObject( item, true );
	g_TestChamber.SetPieceConfigValue( item, face == RENDER_NAME_CENTER ? RENDER_NAME_CENTER : m_pickedConfig );
	if ( Changed( local, item->GetLocalPos() ) || angles != item->GetAngles() ||
		data != item->m_pItemData || Changed( facing, item->m_vFacingOffset ) )
		PlayHandleSound( item->GetHandleType() );
	action->SetEndData();
	CActionFactory::Get()->AddAction( action );
}

void CQP2EditorViewport::mouseMoveEvent( QMouseEvent *event )
{
	UpdateModifiers( event );
	if ( m_doubleClick ) return;
	const auto &mouse = event->pos();
	if ( g_nOpState == VWPT_CREATE_ITEM ) UpdateItemDragCreation( mouse.x(), mouse.y() );
	if ( m_updateUI )
	{
		auto &ui = *reinterpret_cast<CEditorUIManager *>( uiStorage );
		UI_MouseState_t state;
		GetMouseState( state, event );
		if ( AnyButtonDown( state ) && !m_uiPressed ) ui.UpdateMousePos( state.m_nX, state.m_nY );
		else ui.MouseMoveEvent( state );
	}
	if ( m_uiPressed ) return;

	switch ( g_nOpState )
	{
	case VWPT_SELECT:
	case VWPT_EXTEND_SELECTION:
		// Limit the full selection render to one sample per 15 ms during a drag.
		if ( ( Plat_FloatTime() - *m_pickTimer ) * 1000 >= 15 )
		{
			*m_pickTimer = Plat_FloatTime();
			GetFaceIDAtPositionUpdateCarat( mouse, false, true );
		}
		return;
	case VWPT_PRESS_PIECE:
	case VWPT_PRESS_PIECE_LOCK:
		MoveSelectedPiece( mouse );
		return;
	case VWPT_PALETTE_SUPPRESSED:
		if ( GetFaceIDAtPositionUpdateCarat( mouse, true, true ) == RENDER_NAME_BACKGROUND || !PlaceItemLandOnSurface() )
			UpdateDragSpeed( mouse );
		return;
	case VWPT_CONNECT:
		GetFaceIDAtPosition( mouse );
		reinterpret_cast<CEditorUIManager *>( uiStorage )->UpdateConnectionView( m_pHoveringItem );
		return;
	case VWPT_DRAG_ITEM_HANDLE:
		MoveItemHandle( mouse );
		return;
	case VWPT_DRAG_EXTRUDE:
		if ( CanDragExtrude() )
		{
			DragExtrudeHandle( mouse );
			if ( !m_extrusionDirection.isNull() ) SetDirectionalCursor( m_extrusionDirection );
			return;
		}
		break;
	case VWPT_DRAG_RESIZE:
		DragResizeHandle( mouse );
		return;
	}

	const auto &delta = UpdateDragSpeed( mouse );
	if ( !event->buttons() )
	{
		m_freeMouseX = mouse.x();
		m_freeMouseY = mouse.y();
		Hover( float( m_freeMouseX ), float( m_freeMouseY ), m_controlHeld );
	}
	else if ( g_nOpState == VWPT_PRESS_PAN ) DragPanUpdate( delta );
	else if ( g_nOpState == VWPT_PRESS_ORBIT )
	{
		if ( m_backgroundOrbit )
		{
			const float x = float( m_pressX - mouse.x() ), y = float( m_pressY - mouse.y() );
			if ( x * x + y * y > 9 ) m_backgroundOrbit = false;
		}
		DragOrbitUpdate( delta );
	}
	else if ( g_nOpState == VWPT_PRESS_ZOOM ) DragZoomUpdate( delta );
}

namespace
{
	float MouseDistanceSquared( const QPoint &mouse, int x, int y )
	{
		const float dx = float( mouse.x() - x ), dy = float( mouse.y() - y );
		return dx * dx + dy * dy;
	}
}

void CQP2EditorViewport::wheelEvent( QWheelEvent *event )
{
	UpdateModifiers( event );
	if ( g_nOpState == VWPT_PRESS_ORBIT || g_nOpState == VWPT_PRESS_PAN ) return;

	float step = event->delta() * ( 1.0f / 120 );
	if ( step > 1 ) step = 1;
	if ( step < -1 ) step = -1;
	const float previous = cameraDistance;
	const float requested = previous * float( pow( double( 0.85f ), double( step ) ) );
	cameraDistance = requested;
	ConstrainZoom();
	reinterpret_cast<CEditorUIManager *>( uiStorage )->GetBorderControls()->SetZoomed();

	// Automatic mode remembers the zoom target between nearby wheel events.
	static int lastX = 0, lastY = 0;
	static bool zoomToMouse = true;
	const auto &mouse = event->pos();
	if ( m_zoomToMouseMode == 1 )
	{
		if ( MouseDistanceSquared( mouse, lastX, lastY ) >= 20 * 20 ) zoomToMouse = step > 0;
		lastX = mouse.x();
		lastY = mouse.y();
	}
	else zoomToMouse = m_zoomToMouseMode != 0;

	// Control temporarily inverts the target. Avoid dividing by zero on an empty tick.
	if ( m_controlHeld != zoomToMouse && requested != previous )
	{
		const float change = requested - previous;
		const float pan = change * fabsf( ( cameraDistance - previous ) / change );
		Pan( ( mouse.x() - m_widgetWidth * 0.5f ) * pan * m_camera.pixelScale,
			( mouse.y() - m_widgetHeight * 0.5f ) * pan * m_camera.pixelScale );
	}
	ConstrainPan();
}

static_assert( offsetof( CQP2EditorViewport, m_connectionSource ) == 0x398 &&
	offsetof( CQP2EditorViewport, m_backgroundMenu ) == 0x9b7, "Win32 context menu state" );

bool CQP2EditorViewport::CloseMenus()
{
	m_menuOpen = false;
	return g_pUIManager->DisableMenus();
}

bool CQP2EditorViewport::CancelPendingActions()
{
	bool changed = CActionFactory::Get()->AbortPending();
	if ( changed ) g_ItemManager.ItemsNeedUpdating();
	if ( g_nOpState == VWPT_CONNECT )
	{
		g_ItemManager.EndConnectingItems( m_connectionSource, nullptr );
		reinterpret_cast<CEditorUIManager *>( uiStorage )->EndConnectionView();
		changed = true;
	}
	if ( g_nOpState == VWPT_PALETTE_SUPPRESSED || g_nOpState == VWPT_CREATE_ITEM )
	{
		m_previewModel = {};
		changed = true;
	}
	g_nOpState = OPRT_READY;
	return changed;
}

bool CQP2EditorViewport::CancelCurrentAction()
{
	bool changed = CancelPendingActions();
	changed |= CloseMenus();
	changed |= ClearSelection();
	return changed;
}

void CQP2EditorViewport::KeyAction_OpenContextMenu()
{
	if ( !m_menuOpen || !m_updateUI ) return;
	if ( g_nOpState == VWPT_PALETTE_SUPPRESSED || g_nOpState == VWPT_PRESS_PIECE_LOCK )
		CancelCurrentAction();
	g_pUIManager->ShowContextMenu( m_pHoveringItem ? m_pHoveringItem : g_ItemManager.GetSelectedItem(), m_backgroundMenu );
}

void CQP2EditorViewport::MouseReleaseRMB( QMouseEvent *event )
{
	if ( g_nOpState == OPRT_READY ) return;
	const auto &mouse = event->pos();
	const auto face = GetFaceIDAtPosition( mouse );
	auto &carat = g_TestChamber.m_carat;
	const auto current = carat.GetCurrentCarat(), anchor = carat.GetStartCarat();
	const auto low = carat.GetMins(), high = carat.GetMaxs();
	const bool surface = carat.IsSurfaceSelection();
	if ( InitKineticFlick() || MouseDistanceSquared( mouse, m_pressX, m_pressY ) > 49 )
	{
		m_menuOpen = false;
		return;
	}

	m_menuOpen = true;
	if ( g_nOpState == VWPT_PALETTE_SUPPRESSED || g_nOpState == VWPT_CREATE_ITEM ) CancelCurrentAction();
	m_backgroundMenu = face == RENDER_NAME_BACKGROUND && m_backgroundOrbit;
	if ( m_backgroundMenu )
	{
		m_backgroundOrbit = false;
		ClearSelectionIfFloatingItem();
		return;
	}

	const auto target = GetFaceIDAtPositionUpdateCarat( mouse, true, true );
	const auto &hit = carat.GetCurrentCarat();
	bool inside = IsPointWithinBounds( hit.m_ivVoxelPos, low, high );
	// A picked face can lie one cell outside a volume while its backing cell is inside.
	const IntVector3D one( 1, 1, 1 );
	if ( !inside && !surface && IsPointWithinBounds( hit.m_ivVoxelPos, low - one, high + one ) )
		inside = IsPointWithinBounds( hit.m_ivVoxelPos - FaceNormal( hit.m_planeSide ), low, high );

	if ( target == RENDER_NAME_MODEL || target == RENDER_NAME_NO_MOVE_MODEL )
		g_ItemManager.SetSelectedItem( m_pHoveringItem );
	else if ( target == RENDER_NAME_HANDLE_EXTRUDE ||
		( target == RENDER_NAME_SURFACE && g_TestChamber.IsAtCurrentCarat( carat.GetStartCarat().m_ivVoxelPos ) ) )
		g_ItemManager.SelectItemsInCarat();

	if ( inside )
	{
		g_TestChamber.MoveCarat( anchor.m_ivVoxelPos, Orientation_t( anchor.m_planeSide ),
			current.m_ivVoxelPos, Orientation_t( current.m_planeSide ) );
		g_nOpState = OPRT_READY;
	}
	else ClearSelectionIfFloatingItem();
}

static_assert( offsetof( CQP2EditorViewport, m_previewSubType ) == 0x3cc &&
	offsetof( CQP2EditorViewport, m_previewIndex ) == 0x3dc &&
	offsetof( CEditorItemBase, m_droppedIn ) == 0x1f8, "Win32 item placement state" );

void CQP2EditorViewport::ConnectSelectedTo()
{
	if ( !g_TestChamber.IsAtCurrentCarat( g_TestChamber.m_carat.GetStartCarat().m_ivVoxelPos ) ) return;
	m_connectionSource = g_ItemManager.GetSelectedItem();
	if ( !m_connectionSource ) return;
	reinterpret_cast<CEditorUIManager *>( uiStorage )->BeginConnectionView();
	g_nOpState = VWPT_CONNECT;
	g_PuzzleMaker.SetMouseCursor( 1 );
}

void CQP2EditorViewport::CreateConnectionPickTargetEnd( const QPoint &mouse )
{
	reinterpret_cast<CEditorUIManager *>( uiStorage )->EndConnectionView();
	g_PuzzleMaker.SetMouseCursor( Cursors().at( 0 ).shape() );
	g_nOpState = OPRT_READY;
	CEditorItemBase *target = nullptr;
	if ( int( GetFaceIDAtPositionUpdateCarat( mouse, true, true ) ) != -1 )
	{
		target = m_pHoveringItem;
		g_ItemManager.SetSelectedItem( target );
		if ( target && !UTIL_CanConnectItems( m_connectionSource, target, false ) ) target = nullptr;
	}
	g_ItemManager.EndConnectingItems( m_connectionSource, target );
	if ( target ) g_TestChamber.AddConnection( m_connectionSource, target, CONNECTION_STANDARD );
}

bool CQP2EditorViewport::IsItemBeingCreated() const
{
	const auto *item = g_ItemManager.GetSelectedItem();
	return item && !item->m_droppedIn;
}

void CQP2EditorViewport::PlaceItemForHotKey( int )
{
}

void CQP2EditorViewport::PlaceItemAtMouseCursor( int index, int subType )
{
	g_nOpState = VWPT_PALETTE_SUPPRESSED;
	m_previewModel = g_ItemManager.GetModelHandleFromIndex( index, subType );
	g_PuzzleMaker.SetMouseCursor( 3 );
	m_previewSubType = subType;
	m_placementIndex = index;
}

bool CQP2EditorViewport::PlaceItemLandOnSurface()
{
	return PlacePaletteItem( m_placementIndex, true );
}

bool CQP2EditorViewport::PlacePaletteItem( int index, bool lock )
{
	const auto &hit = g_TestChamber.m_carat.GetCurrentCarat();
	const auto &cell = hit.m_ivVoxelPos;
	const auto normal = FaceNormal( hit.m_planeSide );
	if ( g_ItemManager.GetFirstItemAt( cell, normal ) ) return false;

	m_previewModel = {};
	auto *item = g_ItemManager.CreateItemFromPalette( index, m_previewSubType, cell );
	if ( !item ) return false;
	item->SetGroupValidPos( cell, normal );
	// Click placement finalizes the pose immediately. A drag can still move it.
	if ( lock )
		item->OnMoved( item->GetVoxelPos(), item->GetLocalPos(), item->GetAngles(),
			item->GetVoxelPos(), item->GetLocalPos(), item->GetAngles() );

	auto *action = new CAddObject( true, item );
	g_ItemManager.SetSelectedItem( item );
	CActionFactory::Get()->AddAction( action );
	g_nOpState = lock ? VWPT_PRESS_PIECE_LOCK : VWPT_PRESS_PIECE;
	return true;
}

void CQP2EditorViewport::UpdateItemDragCreation( int x, int y )
{
	const QPoint mouse( x, y );
	const auto face = GetFaceIDAtPositionUpdateCarat( mouse, true, true );
	UpdateDragSpeed( mouse );
	const bool dragging = g_nOpState == VWPT_PRESS_PIECE || g_nOpState == VWPT_PRESS_PIECE_LOCK;
	if ( face == RENDER_NAME_BACKGROUND )
	{
		if ( !dragging ) m_previewModel = g_ItemManager.GetModelHandleFromIndex( m_previewIndex, m_previewSubType );
	}
	else if ( !dragging )
		PlacePaletteItem( m_previewIndex, false );
	else if ( face == RENDER_NAME_SURFACE )
		MoveSelectedPieceToCarat();
}

void CQP2EditorViewport::DragCatapultHandle( const QPoint &mouse )
{
	auto *selected = g_ItemManager.GetSelectedItem();
	if ( !selected ) return;
	CEditorItemBase *sender = nullptr, *target = nullptr;
	GetConnectionTypeItems( selected, &sender, &target, CONNECTION_CATAPULT_TARGET );
	if ( !sender || !target ) return;

	auto *plate = static_cast<CItemCatapult *>( sender );
	const auto point = GetDraggingPosition( mouse, m_dragOrigin, FaceNormal( ORIENTATION_Z_POS ) );
	auto handle = m_dragOrigin;
	handle.setZ( m_dragOrigin.z() + ( point.z() - m_dragOrigin.z() ) );
	float height = plate->ComputeCatapultApexHeightFromHandle( handle );
	plate->AdjustCatapultWithHeight( &height );
}

void CQP2EditorViewport::StartItemDragCreation( int x, int y, int index, int subType )
{
	m_previewIndex = index;
	m_previewSubType = subType;
	g_nOpState = VWPT_CREATE_ITEM;
	UpdateItemDragCreation( x, y );
	m_uiPressed = false;
}

void CQP2EditorViewport::CommitItemDragCreation()
{
	m_previewModel = {};
	m_previewIndex = m_previewSubType = -1;
	if ( g_nOpState == VWPT_PRESS_PIECE || g_nOpState == VWPT_PRESS_PIECE_LOCK )
	{
		g_nOpState = OPRT_READY;
		if ( auto *item = g_ItemManager.GetSelectedItem() ) item->OnMoveEnd();
	}
}

static_assert( offsetof( CQP2EditorViewport, m_faceHistory ) == 0x284 &&
	offsetof( CQP2EditorViewport, m_duplicatePending ) == 0x3c9 &&
	offsetof( CActionFactory, m_bMarkUndoAtFrameEnd ) == 0x8d, "Win32 left mouse state" );

void CQP2EditorViewport::MousePressLMB( QMouseEvent *event )
{
	m_doubleClick = false;
	auto &ui = *reinterpret_cast<CEditorUIManager *>( uiStorage );
	switch ( ui.GetActiveBorderControl( m_pressX, m_pressY ) )
	{
	case BORD_ORBIT: DragOrbitStart( false ); return;
	case BORD_PAN: DragPanStart(); return;
	case BORD_ZOOM: DragZoomStart(); return;
	}

	const auto &mouse = event->pos();
	if ( g_nOpState == VWPT_CONNECT ) { CreateConnectionPickTargetEnd( mouse ); return; }
	if ( g_nOpState == VWPT_PRESS_PIECE_LOCK ) return;

	const bool copy = m_controlHeld;
	auto face = GetFaceIDAtPosition( mouse );
	auto &history = *reinterpret_cast<QVector<int> *>( m_faceHistory );
	if ( ( m_bExtrudeModifier || face == RENDER_NAME_HANDLE_EXTRUDE ) && CanDragExtrude() )
		DragExtrudeHandleStart( mouse );
	else if ( face == RENDER_NAME_NO_MOVE_MODEL )
	{
		face = GetFaceIDAtPositionUpdateCarat( mouse, true, true );
		g_ItemManager.SetSelectedItem( m_pHoveringItem );
		g_nOpState = OPRT_READY;
	}
	else if ( !m_shiftHeld && ( face == RENDER_NAME_MODEL || face == RENDER_NAME_GHOST_MODEL ) )
	{
		face = GetFaceIDAtPositionUpdateCarat( mouse, true, true );
		g_ItemManager.SetSelectedItem( m_pHoveringItem );
		if ( m_pHoveringItem )
		{
			// A rejected copy leaves the original selected for the drag.
			if ( copy && m_pHoveringItem->m_pItemData->m_canCopy )
			{
				if ( auto *duplicate = g_ItemManager.CopyItem( m_pHoveringItem ) )
				{
					g_ItemManager.SetSelectedItem( duplicate );
					duplicate->OnMoveStart();
					m_moveCopy = true;
				}
			}
			g_PuzzleMaker.SetMouseCursor( Cursors().at( 2 ).shape() );
			m_pHoveringItem->OnMoveStart();
			g_nOpState = VWPT_PRESS_PIECE;
		}
	}
	else if ( face == RENDER_NAME_HANDLE_CARAT_MINS || face == RENDER_NAME_HANDLE_CARAT_MAXS )
		DragResizeHandleStart( face );
	else if ( face == RENDER_NAME_ITEM_HANDLE || face == RENDER_NAME_HANDLE_DIR )
	{
		m_dragState = 2;
		g_nOpState = VWPT_DRAG_ITEM_HANDLE;
		history.clear();
		history.append( face );
		if ( auto *item = g_ItemManager.GetSelectedItem() )
		{
			if ( !g_TestChamber.IsSolid( item->GetVoxelPos() - item->GetUp() ) ) ClearCarat();
			item->OnMoveStart();
			CEditorItemBase *sender = nullptr;
			if ( GetConnectionTypeItems( item, &sender, nullptr, CONNECTION_CATAPULT_TARGET ) && sender )
				m_dragOrigin = static_cast<CItemCatapult *>( sender )->GetCatapultHandlePosition();
		}
	}
	else if ( face == RENDER_NAME_BACKGROUND || g_nOpState == VWPT_PALETTE_SUPPRESSED )
		BeginDragOrOrbit();
	else if ( face != RENDER_NAME_UI )
	{
		face = GetFaceIDAtPositionUpdateCarat( mouse, !m_shiftHeld, true );
		g_ItemManager.SelectItemsInCarat();
		g_nOpState = VWPT_SELECT;
		g_PuzzleMaker.SetMouseCursor( Cursors().at( 4 ).shape() );
		if ( !m_shiftHeld ) history.clear();
		history.append( face );
		g_ItemManager.EmitSound( SOUND_SELECT );
	}
	m_pressedFace = face;
}

void CQP2EditorViewport::MouseReleaseLMB( QMouseEvent *event )
{
	CActionFactory::Get()->m_bMarkUndoAtFrameEnd = true;
	auto &carat = g_TestChamber.m_carat;
	switch ( g_nOpState )
	{
	case OPRT_READY: return;
	case VWPT_SELECT:
		g_ItemManager.SelectItemsInCarat();
		if ( !m_doubleClick && ( !carat.IsSurfaceSelection() || carat.GetMins() != carat.GetMaxs() ) )
			g_ItemManager.EmitSound( SOUND_SELECT );
		g_nOpState = OPRT_READY;
		break;
	case VWPT_DRAG_EXTRUDE:
		m_extrusionDirection = IntVector3D();
		g_nOpState = OPRT_READY;
		break;
	case VWPT_DRAG_RESIZE:
	{
		// Restore the snapshot before recording the new bounds as one selection change.
		const bool unchanged =
			( m_pressedFace == RENDER_NAME_HANDLE_CARAT_MINS && carat.GetMins() == m_resizeStart.GetMins() ) ||
			( m_pressedFace == RENDER_NAME_HANDLE_CARAT_MAXS && carat.GetMaxs() == m_resizeStart.GetMaxs() );
		const auto anchor = carat.GetStartCarat(), end = carat.GetCurrentCarat();
		carat = m_resizeStart;
		if ( !unchanged )
		{
			g_TestChamber.MoveCarat( anchor.m_ivVoxelPos, Orientation_t( anchor.m_planeSide ),
				end.m_ivVoxelPos, Orientation_t( end.m_planeSide ) );
			g_ItemManager.SelectItemsInCarat();
		}
		g_nOpState = OPRT_READY;
		break;
	}
	case VWPT_CREATE_ITEM:
		g_nOpState = OPRT_READY;
		CommitItemDragCreation();
		break;
	case VWPT_PRESS_PIECE:
	case VWPT_PRESS_PIECE_LOCK:
	case VWPT_DRAG_ITEM_HANDLE:
		g_nOpState = OPRT_READY;
		m_moveCopy = false;
		if ( auto *item = g_ItemManager.GetSelectedItem() ) item->OnMoveEnd();
		g_ItemManager.ItemsNeedUpdating();
		m_duplicatePending = false;
		break;
	}

	const auto &mouse = event->pos();
	if ( !InitKineticFlick() && !m_doubleClick && MouseDistanceSquared( mouse, m_pressX, m_pressY ) < 49 &&
		GetFaceIDAtPosition( mouse ) == RENDER_NAME_BACKGROUND && m_backgroundOrbit )
	{
		m_backgroundOrbit = false;
		ClearSelection();
	}
	Hover( float( mouse.x() ), float( mouse.y() ), m_controlHeld );
	ClearSelectionIfFloatingItem();
	m_doubleClick = false;
}

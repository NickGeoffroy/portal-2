#include "itemVMFExport.h"
#include "editoractions.h"
#include "editorevents.h"
#include "editoruimanager.h"
#include "editorwidgets.h"
#include "utils.h"

void CQP2EditorViewport::keyPressEvent( QKeyEvent *event )
{
	const bool wasControlHeld = m_controlHeld;
	UpdateModifiers_KeyEvent( event, true );

	// Only the transition into Control changes an active drag, even on key repeat.
	bool copyCursor = false;
	if ( ( g_nOpState == VWPT_PRESS_PIECE || g_nOpState == VWPT_PRESS_PIECE_LOCK ) &&
		!wasControlHeld && m_controlHeld && !m_shiftHeld && !m_bShowBackfaces )
	{
		if ( !m_moveCopy )
		{
			ReviseItemMoveInProgressToCopy();
			copyCursor = true;
		}
		else if ( !m_stampCopy )
		{
			ReviseItemCopyInProgressToStampCopy();
			copyCursor = true;
		}
	}

	const auto action = KeyBindings_GetKeyActionForKey( event->m_key, event->modifiers() );
	if ( action != KEYACTION_NONE ) ExecuteKeyAction( action );
	else Hover( float( m_freeMouseX ), float( m_freeMouseY ), m_controlHeld );
	if ( copyCursor ) g_PuzzleMaker.SetMouseCursor( Cursors().at( 3 ).shape() );
}

void CQP2EditorViewport::keyReleaseEvent( QKeyEvent *event )
{
	UpdateModifiers_KeyEvent( event, false );
	if ( !m_controlHeld ) m_stampCopy = false;
	Hover( float( m_freeMouseX ), float( m_freeMouseY ), m_controlHeld );
}

static_assert( offsetof( CQP2EditorViewport, m_fogMode ) == 0x39c &&
	offsetof( CQP2EditorViewport, m_verticalCue ) == 0x3a2 &&
	offsetof( CQP2EditorViewport, m_profileLines ) == 0x3a6 &&
	offsetof( CQP2EditorViewport, m_visibleSelection ) == 0x3c3 &&
	offsetof( CQP2EditorViewport, m_voxelDataDirty ) == 0xa54, "Win32 viewport display flags" );

bool CQP2EditorViewport::ShouldDrawItemsDebugInfo() { return m_itemDebugInfo; }
void CQP2EditorViewport::ToggleFog() { m_fogMode = m_fogMode != 1; }
void CQP2EditorViewport::ToggleItemFog() { m_itemFog = !m_itemFog; }
void CQP2EditorViewport::ToggleVerticalCue() { m_verticalCue = !m_verticalCue; }
void CQP2EditorViewport::ToggleDropShadows() { m_dropShadows = !m_dropShadows; }
void CQP2EditorViewport::ToggleProfileLines() { m_profileLines = !m_profileLines; }
void CQP2EditorViewport::ToggleDrawItemsDebugInfo() { m_itemDebugInfo = !m_itemDebugInfo; }
void CQP2EditorViewport::ToggleVisibleSelection() { m_visibleSelection = !m_visibleSelection; }
void CQP2EditorViewport::MarkVoxelDataDirty() { m_voxelDataDirty = true; }

void CQP2EditorViewport::ToggleAmbientShadingFloor()
{
	m_ambientFloor = !m_ambientFloor;
	MarkVoxelDataDirty();
}

void CQP2EditorViewport::ToggleAmbientShadingWalls()
{
	m_ambientWalls = !m_ambientWalls;
	MarkVoxelDataDirty();
}

namespace
{
	IntVector3D RightStep( float yaw, bool diagonal )
	{
		if ( diagonal )
		{
			if ( yaw > 40 && yaw < 50 ) return IntVector3D( 1, -1, 0 );
			if ( yaw > 130 && yaw < 140 ) return IntVector3D( -1, -1, 0 );
			if ( yaw > 220 && yaw < 230 ) return IntVector3D( -1, 1, 0 );
			if ( yaw > 310 && yaw < 320 ) return IntVector3D( 1, 1, 0 );
		}
		if ( yaw < 45 || yaw > 315 ) return IntVector3D( 1, 0, 0 );
		if ( yaw < 135 ) return IntVector3D( 0, -1, 0 );
		if ( yaw < 225 ) return IntVector3D( -1, 0, 0 );
		if ( yaw < 315 ) return IntVector3D( 0, 1, 0 );
		// At exactly 315 degrees the original cardinal ranges leave both axes zero.
		return IntVector3D();
	}

	IntVector3D TopStep( float yaw, float pitch, bool diagonal )
	{
		if ( pitch >= -45 && pitch <= 45 ) return IntVector3D( 0, 0, 1 );
		// In the underside view the first two diagonal sectors share the same step.
		if ( pitch < -45 && diagonal )
		{
			if ( ( yaw > 40 && yaw < 50 ) || ( yaw > 130 && yaw < 140 ) ) return IntVector3D( -1, -1, 0 );
			if ( yaw > 220 && yaw < 230 ) return IntVector3D( 1, 1, 0 );
			if ( yaw > 310 && yaw < 320 ) return IntVector3D( 1, -1, 0 );
		}
		const auto right = RightStep( yaw, diagonal );
		return IntVector3D( -right.y(), right.x(), 0 );
	}
}

void CQP2EditorViewport::NudgeCarat( const IntVector3D &delta, bool extend, bool moveStart )
{
	auto &carat = g_TestChamber.m_carat;
	if ( !carat.IsValid() ) return;
	const auto &current = carat.GetCurrentCarat();
	const auto &start = carat.GetStartCarat();
	auto end = current.m_ivVoxelPos + delta;
	auto anchor = start.m_ivVoxelPos + delta;
	if ( extend && moveStart )
	{
		// Moving both endpoints must preserve the dimensions of the selection.
		if ( !g_TestChamber.IsPositionInBound( end ) || !g_TestChamber.IsPositionInBound( anchor ) ) return;
	}
	else
	{
		const auto last = g_TestChamber.m_ivChamberSize - IntVector3D( 1, 1, 1 );
		ClampIntVector3D( IntVector3D(), end, last );
		ClampIntVector3D( IntVector3D(), anchor, last );
		if ( extend ) anchor = start.m_ivVoxelPos;
		else if ( moveStart ) end = current.m_ivVoxelPos;
		else anchor = end;
	}
	g_TestChamber.MoveCarat( anchor, Orientation_t( start.m_planeSide ), end, Orientation_t( current.m_planeSide ) );
}

void CQP2EditorViewport::NudgeCaratLeft( bool extend, bool moveStart )
{
	NudgeCarat( -RightStep( m_cameraYaw, m_diagonalNudge ), extend, moveStart );
}

void CQP2EditorViewport::NudgeCaratRight( bool extend, bool moveStart )
{
	NudgeCarat( RightStep( m_cameraYaw, m_diagonalNudge ), extend, moveStart );
}

void CQP2EditorViewport::NudgeCaratTop( bool extend, bool moveStart )
{
	NudgeCarat( TopStep( m_cameraYaw, m_cameraPitch, m_diagonalNudge ), extend, moveStart );
}

void CQP2EditorViewport::NudgeCaratBottom( bool extend, bool moveStart )
{
	NudgeCarat( -TopStep( m_cameraYaw, m_cameraPitch, m_diagonalNudge ), extend, moveStart );
}

void CQP2EditorViewport::KeyAction_FileSave()
{
	CancelCurrentAction();
	g_PuzzleMaker.SavePuzzle( false );
}

void CQP2EditorViewport::KeyAction_FileSaveAs()
{
	CancelCurrentAction();
	g_PuzzleMaker.ClientCmd( "puzzlemaker_save_chamber" );
}

void CQP2EditorViewport::KeyAction_FileOpen()
{
	CancelCurrentAction();
	g_PuzzleMaker.ClientCmd( "puzzlemaker_open_chamber" );
}

void CQP2EditorViewport::KeyAction_FileNew()
{
	CancelCurrentAction();
	g_PuzzleMaker.ClientCmd( "puzzlemaker_new_chamber" );
}

void CQP2EditorViewport::KeyAction_FilePreview()
{
	CancelCurrentAction();
	g_PuzzleMaker.ClientCmd( "puzzlemaker_compile_and_preview" );
}

void CQP2EditorViewport::FilePublish()
{
	CancelCurrentAction();
	g_PuzzleMaker.ClientCmd( "puzzlemaker_compile_and_publish" );
}

void CQP2EditorViewport::KeyAction_FileExport()
{
	CancelCurrentAction();
	// The Win32 shortcut has no export dialog. Keep the existing diagnostic.
	Warning( "TODO-WIP: UI (need to launch the appropriate VGui screen)\n" );
}

void CQP2EditorViewport::KeyAction_GameView()
{
	CancelCurrentAction();
	g_PuzzleMaker.ClientCmd( "puzzlemaker_show 0" );
	reinterpret_cast<CEditorUIManager *>( uiStorage )->SetBorderAlphaScale( 0 );
}

CQP2EditorMainWindow *GetMainWindow();

void CQP2EditorViewport::KeyAction_Quit( PuzzleMakerQuitReason_t reason )
{
	CancelCurrentAction();
	GetMainWindow()->ClearAutoSaveFlag();
	char command[260];
	V_snprintf( command, sizeof( command ), "puzzlemaker_quit %d", int( reason ) );
	g_PuzzleMaker.ClientCmd( command );
}

void CQP2EditorViewport::UndoActions()
{
	CloseMenus();
	if ( !CancelPendingActions() ) CActionFactory::Get()->UndoActions();
}

void CQP2EditorViewport::RedoActions()
{
	CloseMenus();
	CActionFactory::Get()->RedoActions();
}

void CQP2EditorViewport::SelectAllVolume()
{
	g_TestChamber.SetSelectionAllVolume();
}

void CQP2EditorViewport::DeleteItemsInSelection()
{
	auto *item = g_ItemManager.GetSelectedItem();
	if ( IsItemBeingCreated() ) CancelCurrentAction();
	else if ( item && item->IsDeletable() )
	{
		auto *actions = CActionFactory::Get();
		actions->AddAction( new CAddObject( false, item ) );
		item->EmitSound( ITEM_SOUND_DELETE );
		if ( item->IsMarkedAsDeleted() ) item->DeleteAllConnectionsOfType( CONNECTION_TYPE_ANY );
		actions->AddAction( new CSelectItem( item, SELECT_STATE_UNSELECTED ) );
	}
	else g_TestChamber.DeleteSelection( true );
	g_ItemManager.ItemsNeedUpdating();
}

void CQP2EditorViewport::PlaceItemDuplicateSelected()
{
	if ( m_duplicatePending ) return;
	m_duplicatePending = true;
	const auto *item = g_ItemManager.GetSelectedItem();
	if ( !item ) return;
	auto *copy = g_ItemManager.CopyItem( item );
	if ( !copy ) return;
	g_ItemManager.SetSelectedItem( copy );
	copy->OnMoveStart();
	g_PuzzleMaker.SetMouseCursor( Cursors().at( 3 ).shape() );
	g_nOpState = VWPT_PRESS_PIECE_LOCK;
	Hover( float( m_freeMouseX ), float( m_freeMouseY ), m_controlHeld );
}

void CQP2EditorViewport::ReviseItemCopyInProgressToStampCopy()
{
	const auto *item = g_ItemManager.GetSelectedItem();
	if ( !item ) return;
	auto *copy = g_ItemManager.CopyItem( item );
	if ( !copy ) return;
	g_ItemManager.SetSelectedItem( copy );
	copy->OnMoveStart();
	m_stampCopy = true;
}

void CQP2EditorViewport::ReviseItemMoveInProgressToCopy()
{
	auto *item = g_ItemManager.GetSelectedItem();
	if ( !item || !item->m_droppedIn || !item->m_pItemData->m_canCopy ) return;

	// Aborting the pending move restores the original. Keep its destination for the copy.
	const auto target = g_TestChamber.m_carat.GetCurrentCarat();
	const auto side = Orientation_t( target.m_planeSide );
	const auto angles = item->GetAngles();
	auto *actions = CActionFactory::Get();
	actions->AbortPending();
	auto *copy = g_ItemManager.CopyItem( item );
	if ( !copy ) return;
	copy->OnMoveStart();
	auto *move = new CMoveObject( copy, true );
	copy->SetGroupValidPos( target.m_ivVoxelPos, FaceNormal( side ) );
	copy->SetAngles( angles );
	move->SetEndData();
	actions->AddAction( move );
	g_TestChamber.MoveCarat( target.m_ivVoxelPos, side, target.m_ivVoxelPos, side );
	g_ItemManager.SetSelectedItem( copy );
	m_moveCopy = true;
}

void CQP2EditorViewport::ExecuteKeyAction( KeyAction_t action )
{
	if ( !IsItemBeingCreated() )
	{
		auto *actions = CActionFactory::Get();
		actions->MarkUndoPointNow();
		actions->m_bMarkUndoAtFrameEnd = true;
	}

	switch ( action )
	{
	case KEYACTION_FILE_SAVE: KeyAction_FileSave(); break;
	case KEYACTION_FILE_SAVE_AS: KeyAction_FileSaveAs(); break;
	case KEYACTION_FILE_OPEN: KeyAction_FileOpen(); break;
	case KEYACTION_FILE_NEW: KeyAction_FileNew(); break;
	case KEYACTION_PREVIEW: KeyAction_FilePreview(); break;
	case KEYACTION_EXPORT_AGAIN: KeyAction_FileExport(); break;
	case KEYACTION_QUIT: KeyAction_Quit( PUZZLEMAKER_QUIT_TO_MAINMENU ); break;
	case KEYACTION_UNDO: UndoActions(); break;
	case KEYACTION_REDO: RedoActions(); break;
	case KEYACTION_SELECT_ALL: SelectAllVolume(); break;
	case KEYACTION_CANCEL_CURRENT_ACTION: CancelCurrentAction(); break;
	case KEYACTION_GAME_VIEW: KeyAction_GameView(); break;
	case KEYACTION_CONTEXT_MENU: KeyAction_OpenContextMenu(); break;
	case KEYACTION_MAKE_SOLID: SelectionSolid(); break;
	case KEYACTION_MAKE_VOID: SelectionVoid(); break;
	case KEYACTION_PORTALABLE_TOGGLE: SetSelectionPortalableToggle( m_bShowBackfaces ); break;
	case KEYACTION_PORTALABLE_INVERT: SetSelectionPortalableToggle( true ); break;
	case KEYACTION_PORTALABLE_TRUE: SetSelectionPortalable( true ); break;
	case KEYACTION_PORTALABLE_FALSE: SetSelectionPortalable( false ); break;
	case KEYACTION_DELETE_SELECTED_ITEMS: DeleteItemsInSelection(); break;
	case KEYACTION_CONNECT_SELECTED_TO: ConnectSelectedTo(); break;
	case KEYACTION_CURSOR_LEFT: NudgeCaratLeft( m_shiftHeld, m_bShowBackfaces ); break;
	case KEYACTION_CURSOR_RIGHT: NudgeCaratRight( m_shiftHeld, m_bShowBackfaces ); break;
	case KEYACTION_CURSOR_UP:
		if ( m_screenSpaceNudge ) NudgeCaratTop( m_shiftHeld, m_bShowBackfaces );
		else NudgeCursorUpAlongFloor( m_shiftHeld );
		break;
	case KEYACTION_CURSOR_DOWN:
		if ( m_screenSpaceNudge ) NudgeCaratBottom( m_shiftHeld, m_bShowBackfaces );
		else NudgeCursorDownAlongFloor( m_shiftHeld );
		break;
	case KEYACTION_CURSOR_IN:
		if ( m_screenSpaceNudge ) NudgeCursorIn( m_shiftHeld );
		else NudgeCursorZPos( m_shiftHeld );
		break;
	case KEYACTION_CURSOR_OUT:
		if ( m_screenSpaceNudge ) NudgeCursorOut( m_shiftHeld );
		else NudgeCursorZNeg( m_shiftHeld );
		break;
	case KEYACTION_VIEW_RESET: ViewReset(); break;
	case KEYACTION_VIEW_UP: m_shiftHeld ? NudgeViewUp() : NudgeViewIn(); break;
	case KEYACTION_VIEW_DOWN: m_shiftHeld ? NudgeViewDown() : NudgeViewOut(); break;
	case KEYACTION_VIEW_LEFT: m_shiftHeld ? NudgeViewOrbitLeft() : NudgeViewLeft(); break;
	case KEYACTION_VIEW_RIGHT: m_shiftHeld ? NudgeViewOrbitRight() : NudgeViewRight(); break;
	case KEYACTION_VIEW_ORBIT_UP: NudgeViewOrbitUp(); break;
	case KEYACTION_VIEW_ORBIT_DOWN: NudgeViewOrbitDown(); break;
	case KEYACTION_VIEW_ORBIT_LEFT: NudgeViewOrbitLeft(); break;
	case KEYACTION_VIEW_ORBIT_RIGHT: NudgeViewOrbitRight(); break;
	case KEYACTION_ITEM_DUPLICATE: PlaceItemDuplicateSelected(); break;
	case KEYACTION_TOGGLE_VERTICAL_CUE: ToggleVerticalCue(); break;
	case KEYACTION_TOGGLE_DROP_SHADOWS: ToggleDropShadows(); break;
	case KEYACTION_TOGGLE_PROFILE_LINES: ToggleProfileLines(); break;
	case KEYACTION_TOGGLE_AMBIENT_FLOOR: ToggleAmbientShadingFloor(); break;
	case KEYACTION_TOGGLE_AMBIENT_WALLS: ToggleAmbientShadingWalls(); break;
	case KEYACTION_TOGGLE_FOG: m_controlHeld ? ToggleItemFog() : ToggleFog(); break;
	case KEYACTION_TOGGLE_DEBUG_INFO: ToggleDrawItemsDebugInfo(); break;
	case KEYACTION_TOGGLE_VISIBLE_SELECTION: ToggleVisibleSelection(); break;
	// The Win32 editor binds the ten numbered slots but dispatches no placement for them.
	default: break;
	}
}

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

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

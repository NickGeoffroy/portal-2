#include "itemVMFExport.h"
#include "editoractions.h"
#include "editorevents.h"
#include "editoruimanager.h"
#include "editorwidgets.h"
#include "utils.h"
#include "tier0/platform.h"

static_assert( offsetof( CQP2EditorViewport, m_pressX ) == 0x22c &&
	offsetof( CQP2EditorViewport, m_freeMouseX ) == 0x23c &&
	offsetof( CQP2EditorViewport, m_pickTimer ) == 0x27c &&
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
	case 1: case 2: case 3: case VWPT_DRAG_EXTRUDE:
	case VWPT_PRESS_PIECE: case VWPT_PRESS_PIECE_LOCK: case 11: case 12:
		CancelPendingActions();
		m_menuOpen = false;
		g_pUIManager->DisableMenus();
		ClearSelection();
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

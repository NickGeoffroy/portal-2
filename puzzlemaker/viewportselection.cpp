#include "itemVMFExport.h"
#include "editoractions.h"
#include "editorevents.h"
#include "editoruibordercontrols.h"
#include "editoruimanager.h"
#include "editorwidgets.h"
#include "utils.h"
#include <float.h>
#include <limits.h>

static_assert( offsetof( CQP2EditorViewport, m_shiftHeld ) == 0x228 &&
	offsetof( CQP2EditorViewport, m_lastDragX ) == 0x234 &&
	offsetof( CQP2EditorViewport, m_backgroundOrbit ) == 0x271 &&
	offsetof( CQP2EditorViewport, m_pressedFace ) == 0x394 &&
	offsetof( CQP2EditorViewport, m_stampCopy ) == 0x3c8 &&
	offsetof( CQP2EditorViewport, m_moveCopy ) == 0xa4d, "Win32 viewport interaction state" );
static_assert( offsetof( CQP2EditorViewport, m_dragOrigin ) == 0x9b8 &&
	offsetof( CQP2EditorViewport, m_extrusionSteps ) == 0x9c4 &&
	offsetof( CQP2EditorViewport, m_extrusionSide ) == 0x9c8 &&
	offsetof( CQP2EditorViewport, m_collisionHintTime ) == 0x9d8 &&
	offsetof( CQP2EditorViewport, m_chooseDragAxis ) == 0x9dc &&
	offsetof( CQP2EditorViewport, m_resizeStart ) == 0x9e0, "Win32 viewport handles" );

namespace
{
	IntVector3D FaceNormal( int side )
	{
		const int sign = side < ORIENTATION_X_NEG ? 1 : -1;
		return IntVector3D( side % 3 == 0 ? sign : 0, side % 3 == 1 ? sign : 0, side % 3 == 2 ? sign : 0 );
	}
}

void CQP2EditorViewport::ClearCarat()
{
	const IntVector3D invalid( -INT_MAX, -INT_MAX, -INT_MAX );
	const auto side = Orientation_t( g_TestChamber.m_carat.GetCurrentCarat().m_planeSide );
	g_TestChamber.MoveCarat( invalid, side, invalid, side );
}

bool CQP2EditorViewport::ClearSelection()
{
	const bool active = g_TestChamber.IsPositionInBound( g_TestChamber.m_carat.GetCurrentCarat().m_ivVoxelPos );
	ClearCarat();
	g_ItemManager.SelectItemsInCarat();
	return active;
}

void CQP2EditorViewport::ClearSelectionIfFloatingItem()
{
	const auto *item = g_ItemManager.GetSelectedItem();
	auto &carat = g_TestChamber.m_carat;
	if ( !carat.IsSurfaceSelection() || !item || g_TestChamber.IsSolid( item->GetVoxelPos() - item->GetUp() ) )
		return;

	auto supported = []( const CaratData_t &end ) {
		return g_TestChamber.IsSolid( end.m_ivVoxelPos - FaceNormal( end.m_planeSide ) );
	};
	if ( !supported( carat.GetCurrentCarat() ) || !supported( carat.GetStartCarat() ) ) ClearCarat();
}

void CQP2EditorViewport::SetSelectionPortalable( bool enabled )
{
	if ( g_TestChamber.m_carat.IsSurfaceSelection() ) g_TestChamber.SetSelectionSurfacePortalable( enabled );
	else g_TestChamber.SetSelectionVolumePortalable( enabled );
}

void CQP2EditorViewport::SetSelectionPortalableToggle( bool invert )
{
	const bool volume = !g_TestChamber.m_carat.IsSurfaceSelection();
	const float factor = g_TestChamber.SelectionPortalabilityFactor( volume );
	if ( !invert ) SetSelectionPortalable( factor == 0 );
	else if ( volume ) g_TestChamber.SetSelectionVolumePortalableInvert();
	else g_TestChamber.SetSelectionSurfacePortalableInvert();
}

void CQP2EditorViewport::SetSelectionToSolid()
{
	auto &carat = g_TestChamber.m_carat;
	g_TestChamber.SetSelectionTo( carat.GetMins(), carat.GetMaxs(), true, true, false );
	g_TestChamber.FixUpWorldSize();
	g_ItemManager.ItemsNeedUpdating();

	// Filling the outermost layer can change the chamber bounds and the selection.
	auto low = carat.GetMins(), high = carat.GetMaxs();
	const auto last = g_TestChamber.m_ivChamberSize - IntVector3D( 1, 1, 1 );
	ClampIntVector3D( IntVector3D(), low, last );
	ClampIntVector3D( IntVector3D(), high, last );
	g_TestChamber.MoveCarat( low, ORIENTATION_Z_POS, high, ORIENTATION_Z_NEG );
}

void CQP2EditorViewport::SetSelectionToVoid()
{
	g_TestChamber.DeleteSelection( false );
}

void CQP2EditorViewport::ExtrudeToSolid()
{
	CActionFactory::Get()->BeginBatch( EXTRUSION_BATCH );
	if ( !g_TestChamber.ExtrudeSolid() ) m_collisionHintTime = 2;
	CActionFactory::Get()->EndBatch( true );
}

void CQP2EditorViewport::ExtrudeToVoid()
{
	CActionFactory::Get()->BeginBatch( EXTRUSION_BATCH );
	if ( !g_TestChamber.ExtrudeVoid() ) m_collisionHintTime = 2;
	CActionFactory::Get()->EndBatch( true );
}

void CQP2EditorViewport::SelectionSolid()
{
	if ( g_TestChamber.IsSelectingEverything() ) return;
	g_ItemManager.EmitSound( SOUND_EXTRUDE_SOLID );
	if ( g_TestChamber.m_carat.IsSurfaceSelection() ) ExtrudeToSolid();
	else SetSelectionToSolid();
}

void CQP2EditorViewport::SelectionVoid()
{
	g_ItemManager.EmitSound( SOUND_EXTRUDE_VOID );
	if ( g_TestChamber.m_carat.IsSurfaceSelection() ) ExtrudeToVoid();
	else SetSelectionToVoid();
}

void CQP2EditorViewport::UpdateModifiers( QInputEvent *event )
{
	m_controlHeld = ( event->m_modifiers & Qt::ControlModifier ) != 0;
	m_shiftHeld = ( event->m_modifiers & Qt::ShiftModifier ) != 0;
	m_bShowBackfaces = ( event->m_modifiers & Qt::AltModifier ) != 0;
	if ( m_bExtrudeModifier )
		event->m_modifiers = Qt::KeyboardModifiers( event->m_modifiers | Qt::MetaModifier );
}

void CQP2EditorViewport::UpdateModifiers_KeyEvent( QKeyEvent *event, bool down )
{
	if ( event->m_key == Qt::Key_Space ) m_bExtrudeModifier = down;
	UpdateModifiers( event );
}

void CQP2EditorViewport::GetMouseState( UI_MouseState_t &state, QMouseEvent *event )
{
	state.m_nX = event->pos().x();
	state.m_nY = event->pos().y();
	state.m_Buttons[UI_MOUSE_LEFT] = ( event->buttons() & Qt::LeftButton ) != 0;
	state.m_Buttons[UI_MOUSE_RIGHT] = ( event->buttons() & Qt::RightButton ) != 0;
	state.m_Buttons[UI_MOUSE_MID] = ( event->buttons() & Qt::MiddleButton ) != 0;
}

const QVector2D &CQP2EditorViewport::UpdateDragSpeed( const QPoint &mouse )
{
	m_dragDelta = QVector2D( float( mouse.x() - m_lastDragX ), float( mouse.y() - m_lastDragY ) );
	m_lastDragX = mouse.x();
	m_lastDragY = mouse.y();
	return m_dragDelta;
}

void CQP2EditorViewport::ZeroDragSpeed()
{
	m_dragDelta = QVector2D();
}

void CQP2EditorViewport::BeginDragOrOrbit()
{
	g_PuzzleMaker.SetMouseCursor( Cursors().at( 10 ).shape() );
	if ( m_shiftHeld ) DragPanStart();
	else
	{
		DragOrbitStart( true );
		m_backgroundOrbit = true;
	}
}

bool CQP2EditorViewport::IsExtrudableDirection( const QVector3D &direction ) const
{
	const QVector3D forward( m_camera.cameraX, m_camera.cameraY, m_camera.cameraVertical );
	return fabsf( QVector3D::dotProduct( forward, direction ) ) < 0.97f;
}

bool CQP2EditorViewport::CanDragExtrude()
{
	auto &carat = g_TestChamber.m_carat;
	if ( carat.IsSurfaceSelection() &&
		!IsExtrudableDirection( FaceNormal( carat.GetCurrentCarat().m_planeSide ).ToQVector3D() ) )
		return false;
	if ( !carat.IsValid() ) return false;
	switch ( g_nOpState )
	{
	case 2:
	case VWPT_PRESS_PIECE:
	case VWPT_PRESS_PIECE_LOCK:
	case VWPT_PALETTE_SUPPRESSED:
	case 19:
	case 20: return false;
	default: return true;
	}
}

bool CQP2EditorViewport::ShouldDrawCarat()
{
	if ( g_PuzzleMaker.IsTakingScreenshotASyncNotAutoSave() || !g_TestChamber.m_carat.IsValid() ) return false;
	if ( !( m_iEnabledGeometryTypes & ( 8 | 32 ) ) ) return false;
	switch ( g_nOpState )
	{
	case 3:
	case VWPT_PRESS_PIECE:
	case VWPT_PRESS_PIECE_LOCK:
	case 12: return false;
	default: break;
	}
	return CanDragExtrude() && !( ( m_iEnabledGeometryTypes & 32 ) && g_nOpState == 8 );
}

CEditorItemBase *CQP2EditorViewport::GetHoveringItem()
{
	if ( !m_pHoveringItem || g_nOpState != OPRT_READY ) return nullptr;
	return m_bExtrudeModifier && CanDragExtrude() ? nullptr : m_pHoveringItem;
}

void CQP2EditorViewport::Hover( float x, float y, bool copy )
{
	auto &ui = *reinterpret_cast<CEditorUIManager *>( uiStorage );
	auto cursor = [this]( int index ) { g_PuzzleMaker.SetMouseCursor( Cursors().at( index ).shape() ); };
	if ( m_updateUI && ui.IsMouseOverUI() ) { cursor( 0 ); return; }
	if ( g_nOpState == VWPT_PRESS_PIECE || g_nOpState == VWPT_PRESS_PIECE_LOCK ) { cursor( 1 ); return; }

	m_dragState = 0;
	m_nHoverState = RENDER_NAME_NONE;
	const QPoint mouse{ int( x ), int( y ) };
	switch ( ui.GetActiveBorderControl( mouse.x(), mouse.y() ) )
	{
	case BORD_ORBIT: m_nViewState = VIEW_ORBIT; cursor( 9 ); return;
	case BORD_PAN: m_nViewState = VIEW_PAN; cursor( 7 ); return;
	case BORD_ZOOM: m_nViewState = VIEW_ZOOM; cursor( 6 ); return;
	case BORD_TOOLBAR: m_nViewState = VIEW_TOOLBAR; cursor( 0 ); return;
	case BORD_ITEM_PALETTE: m_nViewState = VIEW_ITEM_PALETTE; return;
	case BORD_MENU: m_nViewState = VIEW_MENU; cursor( 0 ); return;
	default: break;
	}

	const auto face = GetFaceIDAtPosition( mouse );
	m_nHoverState = face;
	auto &carat = g_TestChamber.m_carat;
	const IntVector3D outside( -1, -1, -1 );
	if ( ( carat.GetStartCarat().m_ivVoxelPos != outside || carat.GetCurrentCarat().m_ivVoxelPos != outside ) &&
		m_bExtrudeModifier && CanDragExtrude() )
	{
		if ( g_nOpState != VWPT_DRAG_EXTRUDE ) SetExtrudeCursor();
		return;
	}
	if ( face == RENDER_NAME_HANDLE_EXTRUDE && CanDragExtrude() ) { SetExtrudeCursor(); return; }
	if ( int( face ) == -1 )
	{
		cursor( m_shiftHeld ? 7 : 9 );
		m_nViewState = VIEW_ORBIT_BACKGROUND;
		return;
	}

	auto canCopy = [&]() {
		return copy && m_pHoveringItem && m_pHoveringItem->m_pItemData && m_pHoveringItem->m_pItemData->m_canCopy;
	};
	switch ( face )
	{
	case RENDER_NAME_MODEL:
	case RENDER_NAME_GHOST_MODEL:
		if ( m_bShowBackfaces ) cursor( canCopy() ? 3 : 2 );
		else if ( m_shiftHeld ) cursor( 4 );
		else cursor( canCopy() && !m_moveCopy && !m_stampCopy ? 3 : 1 );
		break;
	case RENDER_NAME_ITEM_HANDLE: cursor( 5 ); break;
	case RENDER_NAME_HANDLE_DIR: cursor( 11 ); break;
	case RENDER_NAME_HANDLE_CARAT_MINS:
	case RENDER_NAME_HANDLE_CARAT_MAXS: cursor( 1 ); break;
	default:
		if ( m_shiftHeld ) cursor( 4 );
		else if ( g_TestChamber.IsAtCurrentCarat( carat.GetStartCarat().m_ivVoxelPos ) &&
			g_ItemManager.GetFirstItemAt( carat.GetCurrentCarat().m_ivVoxelPos, IntVector3D() ) && canCopy() )
			cursor( 3 );
		else cursor( 0 );
	}
	m_nViewState = VIEW_READY;
}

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

IntVector3D CQP2EditorViewport::GetMostFacingPlaneNormal() const
{
	const QVector3D forward( m_camera.cameraX, m_camera.cameraY, m_camera.cameraVertical );
	float best = 1;
	IntVector3D result;
	for ( int i = 0; i < ORIENTATION_COUNT; ++i )
	{
		const auto normal = FaceNormal( i );
		const float dot = QVector3D::dotProduct( forward, normal.ToQVector3D() );
		if ( dot < best ) { best = dot; result = normal; }
	}
	return result;
}

namespace
{
	// Keep handle projection in single precision. Extra precision in a dot
	// product can change which axis wins when the cursor is centered.
	QVector3D ProjectHandle( const CQP2EditorViewport &view, const QVector3D &point )
	{
		const auto &camera = view.m_camera;
		const auto offset = point - camera.position;
		const float x = offset.v[0], y = offset.v[1], z = offset.v[2];
		const float inverseDepth = 1.0f / ( x * camera.cameraX + y * camera.cameraY + z * camera.cameraVertical );
		const float pixels = 1.0f / camera.pixelScale;
		const float *right = camera.cameraRight.v, *up = camera.cameraUp.v;
		const float dx = x * right[0] + y * right[1] + z * right[2];
		const float dy = x * up[0] + y * up[1] + z * up[2];
		return QVector3D( view.m_widgetWidth / 2 + dx * inverseDepth * pixels,
			view.m_widgetHeight / 2 - dy * inverseDepth * pixels, 0 );
	}
}

int CQP2EditorViewport::GetProjectedExtrusionAxes( const QVector3D &origin, QVector<QVector3D> &axes ) const
{
	axes.SetCount( 3 );
	float shortest = FLT_MAX;
	int index = 0;
	for ( int i = 0; i < 3; ++i )
	{
		const auto end = ProjectHandle( *this, m_dragOrigin + FaceNormal( i ).ToQVector3D() );
		const auto delta = end - origin;
		const float length = delta.lengthSquared();
		if ( length < shortest ) { shortest = length; index = i; }
		axes[i] = delta.normalized();
	}
	return index;
}

Orientation_t CQP2EditorViewport::GetExcludedExtrusionSide( const QVector<QVector3D> &axes, int shortest ) const
{
	// Ignore a foreshortened axis when its projection overlaps another axis.
	if ( !IsExtrudableDirection( FaceNormal( shortest ).ToQVector3D() ) ) return Orientation_t( shortest );
	for ( int i = 0; i < axes.Count(); ++i )
	{
		if ( i == shortest ) continue;
		if ( fabsf( AngleBetween( axes[i], axes[shortest] ) ) < 10 ||
			fabsf( AngleBetween( axes[i], axes[shortest] * -1.0f ) ) < 10 )
			return Orientation_t( shortest );
	}
	return INVALID_ORIENTATION;
}

Orientation_t CQP2EditorViewport::GetExtrusionSideFromProjectedAxes( const QPoint &mouse ) const
{
	const auto origin = ProjectHandle( *this, m_dragOrigin );
	QVector<QVector3D> axes;
	const int shortest = GetProjectedExtrusionAxes( origin, axes );
	const auto excluded = GetExcludedExtrusionSide( axes, shortest );
	const auto direction = ( QVector3D( float( mouse.x() ), float( mouse.y() ), 0 ) - origin ).normalized();
	float best = -1;
	Orientation_t side = INVALID_ORIENTATION;
	for ( int i = 0; i < axes.Count(); ++i )
	{
		if ( i == excluded ) continue;
		const float dot = QVector3D::dotProduct( direction, axes[i] );
		if ( dot > best ) { best = dot; side = Orientation_t( i ); }
		if ( -dot > best ) { best = -dot; side = Orientation_t( i + 3 ); }
	}
	return side;
}

void CQP2EditorViewport::DragExtrudeHandleStart( const QPoint &mouse )
{
	auto &carat = g_TestChamber.m_carat;
	if ( !carat.IsSurfaceSelection() ) g_PuzzleMaker.SetMouseCursor( Cursors().at( 2 ).shape() );
	m_dragState = 2;
	g_nOpState = VWPT_DRAG_EXTRUDE;
	if ( m_bExtrudeModifier )
		m_dragOrigin = GetMouseOnPlaneModelSpace( mouse, carat.GetCurrentCarat().m_ivVoxelPos.ToQVector3D(),
			GetMostFacingPlaneNormal().ToQVector3D() );
	else
		m_dragOrigin = ProjectMousePointToWorld( mouse, 0, false );
	m_extrusionSteps = 0;
	m_extrusionSide = Orientation_t( carat.GetCurrentCarat().m_planeSide );
	m_extrusionDirection = IntVector3D();
	m_collisionHintTime = 0;
	m_chooseDragAxis = true;
}

void CQP2EditorViewport::DragResizeHandleStart( int handle )
{
	g_PuzzleMaker.SetMouseCursor( Cursors().at( 2 ).shape() );
	m_dragState = 2;
	g_nOpState = VWPT_DRAG_RESIZE;
	auto &carat = g_TestChamber.m_carat;
	m_dragOrigin = handle == RENDER_NAME_HANDLE_CARAT_MINS ? carat.GetMins().ToQVector3D() :
		carat.GetMaxs().ToQVector3D() + QVector3D( 1, 1, 1 );
	m_extrusionSide = INVALID_ORIENTATION;
	m_collisionHintTime = 0;
	m_resizeStart = carat;
}

namespace
{
	int DragSteps( const QVector3D &offset, const IntVector3D &axis )
	{
		const float distance = QVector3D::dotProduct( offset, axis.ToQVector3D() );
		return int( distance >= 0 ? distance + 0.5f : distance - 0.5f );
	}
}

void CQP2EditorViewport::DragResizeHandle( const QPoint &mouse )
{
	auto &carat = g_TestChamber.m_carat;
	if ( carat.GetMins() == m_resizeStart.GetMins() && carat.GetMaxs() == m_resizeStart.GetMaxs() )
		m_extrusionSide = INVALID_ORIENTATION;
	if ( m_extrusionSide == INVALID_ORIENTATION ) m_extrusionSide = GetExtrusionSideFromProjectedAxes( mouse );
	if ( m_extrusionSide == INVALID_ORIENTATION ) return;

	auto delta = FaceNormal( m_extrusionSide );
	const auto point = GetDraggingPosition( mouse, m_dragOrigin, delta );
	delta *= DragSteps( point - m_dragOrigin, delta );
	auto low = m_resizeStart.GetMins(), high = m_resizeStart.GetMaxs();
	if ( m_pressedFace == RENDER_NAME_HANDLE_CARAT_MINS )
	{
		low += delta;
		ClampIntVector3D( IntVector3D(), low, high );
	}
	else
	{
		high += delta;
		ClampIntVector3D( low, high, g_TestChamber.m_ivChamberSize - IntVector3D( 1, 1, 1 ) );
	}
	carat.SetStartCarat( { low, ORIENTATION_Z_POS } );
	carat.SetCurrentCarat( { high, ORIENTATION_Z_NEG } );
}

void CQP2EditorViewport::DragExtrudeHandle( const QPoint &mouse )
{
	const bool surface = g_TestChamber.m_carat.IsSurfaceSelection();
	if ( !surface && m_chooseDragAxis ) m_extrusionSide = GetExtrusionSideFromProjectedAxes( mouse );
	if ( unsigned( m_extrusionSide ) >= ORIENTATION_COUNT ) return;
	const auto axis = FaceNormal( m_extrusionSide );
	const auto point = GetDraggingPosition( mouse, m_dragOrigin, axis );
	const int target = DragSteps( point - m_dragOrigin, axis );
	const int previous = m_extrusionSteps;
	const auto pivot = m_camera.pivot;
	while ( target != m_extrusionSteps )
	{
		const int step = target > m_extrusionSteps ? 1 : -1;
		m_collisionHintTime = 2;
		if ( ( step > 0 && m_extrusionSteps < 0 ) || ( step < 0 && m_extrusionSteps > 0 ) )
		{
			// Returning toward the origin replays the inverse of the last successful step.
			CActionFactory::Get()->Undo_Extrusion();
			g_ItemManager.m_bWorldChanged = true;
			g_ItemManager.ItemsNeedUpdating();
		}
		else
		{
			m_extrusionDirection = surface || step > 0 ? axis : -axis;
			if ( surface )
			{
				if ( !( step > 0 ? g_TestChamber.ExtrudeSolid() : g_TestChamber.ExtrudeVoid() ) ) break;
			}
			else if ( !g_TestChamber.ExtrudeVolume( m_extrusionDirection ) ) break;
		}
		m_extrusionSteps += step;
		m_collisionHintTime = 0;
	}
	if ( m_extrusionSteps != previous )
	{
		g_ItemManager.EmitSound( m_extrusionSteps > previous ? SOUND_EXTRUDE_SOLID : SOUND_EXTRUDE_VOID );
		m_chooseDragAxis = false;
	}
	m_dragOrigin = m_dragOrigin + ( m_camera.pivot - pivot );
}

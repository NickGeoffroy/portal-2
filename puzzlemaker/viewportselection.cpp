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

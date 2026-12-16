#include "editoractions.h"
#include "utils.h"

CQP2EditorMainWindow *GetMainWindow();

void CVoxelTestChamber::ExtrudeSolid( const IntVector3D &low, const IntVector3D &high, const IntVector3D &delta )
{
	const Orientation_t side = NormalSurface( delta );
	for ( int x = low.x(); x <= high.x(); ++x )
	for ( int y = low.y(); y <= high.y(); ++y )
	for ( int z = low.z(); z <= high.z(); ++z )
	{
		const IntVector3D pos( x, y, z );
		if ( IsSolid( pos - delta ) ) SetVoxelTo( pos, true, false );
		PreservePortalability( pos, pos + delta, side );
	}
}

void CVoxelTestChamber::ExtrudeVoid( const IntVector3D &low, const IntVector3D &high,
	const IntVector3D &delta, bool includeSolid )
{
	const Orientation_t side = NormalSurface( -delta );
	for ( int x = low.x(); x <= high.x(); ++x )
	for ( int y = low.y(); y <= high.y(); ++y )
	for ( int z = low.z(); z <= high.z(); ++z )
	{
		const IntVector3D pos( x, y, z );
		if ( !includeSolid && IsSolid( pos ) ) continue;
		SetVoxelTo( pos + delta, false, false );
		PreservePortalability( pos, pos + delta, side );
	}
}

void CVoxelTestChamber::ExtrudeVolume( const IntVector3D &low, const IntVector3D &high,
	const IntVector3D &delta, bool wholeWorld )
{
	IntVector3D frontLow, frontHigh, backLow, backHigh;
	GetVolumePlanes( low, high, delta, &frontLow, &frontHigh, &backLow, &backHigh );
	// Open the leading face before copying, then rebuild the trailing face
	// from the cells that stayed behind.
	ExtrudeVoid( frontLow, frontHigh, delta, false );
	CopyVolume( low, high, delta );
	MoveItems( low, high, delta, wholeWorld, nullptr );
	ExtrudeVoid( backLow - delta, backHigh - delta, delta, false );
	ExtrudeSolid( backLow, backHigh, delta );
}

void CVoxelTestChamber::FinishExtrusion()
{
	g_ItemManager.m_bWorldChanged = true;
	g_ItemManager.ItemsNeedUpdating();
	CActionFactory::Get()->EndBatch( true );
}

bool CVoxelTestChamber::ExtrudeSolid()
{
	if ( !CanExtrudeSolid() ) return false;
	const IntVector3D &low = m_carat.GetMins(), &high = m_carat.GetMaxs();
	const IntVector3D normal = SurfaceNormal( Orientation_t( m_carat.GetCurrentCarat().m_planeSide ) );
	CActionFactory::Get()->BeginBatch( EXTRUSION_BATCH );
	MoveItems( low, high, normal, false, nullptr );
	ExtrudeSolid( low, high, normal );
	ShiftCarat( normal );
	FixUpWorldSize();
	FinishExtrusion();
	return true;
}

bool CVoxelTestChamber::ExtrudeVoid()
{
	IntVector3D normal = SurfaceNormal( Orientation_t( m_carat.GetCurrentCarat().m_planeSide ) );
	if ( !CanExtrudeVoid( m_carat.GetMins(), m_carat.GetMaxs(), normal ) ) return false;
	const bool includeSolid = m_carat.IsSurfaceSelection() && IsSelectionAllSolid();
	CActionFactory::Get()->BeginBatch( EXTRUSION_BATCH );
	ExpandWorldSize( m_carat.GetCurrentCarat().m_ivVoxelPos, normal );
	const IntVector3D low = m_carat.GetMins(), high = m_carat.GetMaxs();
	ShiftCarat( -normal );
	ExtrudeVoid( low, high, -normal, includeSolid );
	MoveItems( low, high, -normal, false, &normal );
	FinishExtrusion();
	return true;
}

bool CVoxelTestChamber::ExtrudeVolume( const IntVector3D &delta )
{
	IntVector3D low = m_carat.GetMins(), high = m_carat.GetMaxs();
	if ( !CanExtrudeVolume( low, high, delta ) ) return false;
	IntVector3D front;
	GetVolumePlanes( low, high, delta, &front, nullptr, nullptr, nullptr );
	GetMainWindow();
	CActionFactory::Get()->BeginBatch( EXTRUSION_BATCH );
	if ( ExpandWorldSize( front, -delta ) )
	{
		low = m_carat.GetMins();
		high = m_carat.GetMaxs();
	}
	ExtrudeVolume( low, high, delta, false );
	ShiftCarat( delta );
	FixUpWorldSize();
	FinishExtrusion();
	return true;
}

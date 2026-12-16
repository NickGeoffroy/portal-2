#include "editoractions.h"
#include "utils.h"

CQP2EditorMainWindow *GetMainWindow();

void CVoxelTestChamber::ChangeChamberSize( const IntVector3D &delta )
{
	const IntVector3D oldSize = m_ivChamberSize;
	CActionFactory::Get()->AddAction( new CSetChamberSize( oldSize + delta ) );
	if ( IsPositiveNormal( delta ) )
	{
		IntVector3D layer = delta;
		layer *= IntVector3D::dotProduct( oldSize, delta );
		SetSelectionTo( layer, oldSize, true, false, false );
	}
}

bool CVoxelTestChamber::ExpandWorldSize( const IntVector3D &pos, const IntVector3D &normal )
{
	const bool shiftOrigin = IsPositiveNormal( normal );
	const IntVector3D axis = shiftOrigin ? normal : -normal;
	const int extent = IntVector3D::dotProduct( m_ivChamberSize, axis );
	if ( extent >= ChamberSize - 1 || IntVector3D::dotProduct( pos, axis ) != ( shiftOrigin ? 0 : extent - 1 ) )
		return false;

	const IntVector3D oldSize = m_ivChamberSize;
	ChangeChamberSize( axis );
	if ( shiftOrigin )
	{
		// Inserting a layer at zero shifts the entire editor coordinate system.
		ExtrudeVolume( IntVector3D( 0, 0, 0 ), oldSize - IntVector3D( 1, 1, 1 ), axis, true );
		ShiftCarat( axis );
		g_ItemManager.OnWorldMoved( axis );
		GetViewport()->MoveMainCameraPivot( axis.ToQVector3D() );
	}
	return true;
}

void CVoxelTestChamber::FixUpWorldSize()
{
	CQP2EditorViewport *viewport = GetMainWindow()->m_pViewport;
	for ( int i = 0; i < ORIENTATION_COUNT; ++i )
	{
		const Orientation_t side = Orientation_t( i );
		const IntVector3D normal = SurfaceNormal( side );
		// SetChamberSize clamps each axis to one cell. A completely solid
		// chamber cannot shrink any further once it reaches that limit.
		while ( GetCurrentMaxSizeOnAxis( normal ) > 1 && IsSideAllSolid( side ) )
		{
			if ( side < ORIENTATION_X_NEG )
			{
				ShiftCarat( -normal );
				ExtrudeVolume( normal, m_ivChamberSize - IntVector3D( 1, 1, 1 ), -normal, true );
				ChangeChamberSize( -normal );
				g_ItemManager.OnWorldMoved( -normal );
				viewport->MoveMainCameraPivot( ( -normal ).ToQVector3D() );
			}
			else
				ChangeChamberSize( normal );
		}
	}
}

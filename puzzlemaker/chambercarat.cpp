#include "editoractions.h"

void CVoxelTestChamber::MoveCarat( const IntVector3D &start, Orientation_t startSide,
	const IntVector3D &current, Orientation_t currentSide )
{
	// Undo always restores the editor's active selection.
	CCarat &active = g_TestChamber.m_carat;
	CActionFactory::Get()->AddAction( new CMoveCarat( active.GetStartCarat(), active.GetCurrentCarat(),
		{ start, startSide }, { current, currentSide } ) );
}

void CVoxelTestChamber::ShiftCarat( const IntVector3D &delta )
{
	const CaratData_t &start = m_carat.GetStartCarat(), &current = m_carat.GetCurrentCarat();
	MoveCarat( start.m_ivVoxelPos + delta, Orientation_t( start.m_planeSide ),
		current.m_ivVoxelPos + delta, Orientation_t( current.m_planeSide ) );
}

void CVoxelTestChamber::SetSelectionAllVolume()
{
	g_TestChamber.MoveCarat( IntVector3D( 0, 0, 0 ), ORIENTATION_X_POS,
		m_ivChamberSize - IntVector3D( 1, 1, 1 ), ORIENTATION_X_NEG );
	g_ItemManager.SelectItemsInCarat();
}

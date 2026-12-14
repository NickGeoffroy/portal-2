#include "render_utils.h"
#include "utils.h"

static_assert( offsetof( VoxelData_t, dark ) == 11 && offsetof( VoxelData_t, material ) == 14 &&
	offsetof( VoxelData_t, drawDecorators ) == 17, "Win32 voxel decoration layout" );

void CQP2EditorViewport::Reset()
{
	ViewReset();
	ClearSelection();
}

void CQP2EditorViewport::ResetTestChamber()
{
	g_TestChamber.NewChamber();
	// The outermost layer is a border. Each axis consumes two successive random numbers.
	const int extent = CVoxelTestChamber::ChamberSize - 1;
	for ( int x = 0; x < extent; ++x )
	for ( int y = 0; y < extent; ++y )
	for ( int z = 0; z < extent; ++z )
	{
		auto &voxel = g_TestChamber.voxels[x][y][z];
		for ( int axis = 0; axis < 3; ++axis )
		{
			voxel.material[axis] = static_cast<unsigned char>( RandMaterial( false ) );
			voxel.dark[axis] = RandDK();
		}
	}
	ClearSelection();
	ViewReset();
}

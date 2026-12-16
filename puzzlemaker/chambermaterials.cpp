#include "itemVMFExport.h"

QString CVoxelTestChamber::GetSurfaceMaterial( Orientation_t side, bool portalable, MaterialGridType_t grid )
{
	const bool floor = side == ORIENTATION_Z_POS, ceiling = side == ORIENTATION_Z_NEG;
	if ( portalable )
	{
		if ( grid == GRID_CHECKERED ) return QString( "tile/white_floor_tile002b" );
		if ( floor ) return QString( "tile/white_floor_tile002a" );
		if ( ceiling ) return QString( "tile/white_wall_tile003f" );
		switch ( grid )
		{
		case GRID_1X1: return QString( "tile/white_wall_tile003h" );
		case GRID_2X2: return QString( "tile/white_wall_tile003c" );
		case GRID_SMALL: return QString( "tile/white_wall_tile003f" );
		default: return QString( "tile/white_wall_tile003a" );
		}
	}

	if ( floor || ceiling ) return QString( "metal/black_floor_metal_001c" );
	switch ( grid )
	{
	case GRID_2X1: return QString( "metal/black_wall_metal_002e" );
	case GRID_2X2: return QString( "metal/black_wall_metal_002a" );
	case GRID_SMALL: return QString( "metal/black_wall_metal_002b" );
	default: return QString( "metal/black_wall_metal_002c" );
	}
}

unsigned CVoxelTestChamber::AddAdditionalFace( const IntVector3D &pos, Orientation_t side )
{
	const unsigned id = GetNextExportID();
	additionalFaces.AddToTail( { id, pos, side } );
	return id;
}

void CVoxelTestChamber::GetAllFaceIDsForSurface( const IntVector3D &pos, Orientation_t side, QVector<unsigned> &ids )
{
	// Overlays may span several voxels. Append this face and its fragments in creation order.
	ids.AddToTail( GetExportIDForVoxelSurface( pos.x(), pos.y(), pos.z(), side ) );
	for ( int i = 0; i < additionalFaces.Count(); ++i )
	{
		const auto &face = additionalFaces[i];
		if ( face.side == side && face.position == pos ) ids.AddToTail( face.id );
	}
}

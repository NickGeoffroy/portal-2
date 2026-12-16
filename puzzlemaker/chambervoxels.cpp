#include "itemVMFExport.h"

static_assert( offsetof( VoxelData_t, vertexShading ) == 18 && offsetof( VoxelData_t, surfaces ) == 24 &&
	offsetof( CVoxelTestChamber, voxels ) == 0x60 && offsetof( CVoxelTestChamber, m_ivChamberSize ) == 0x413484,
	"Win32 chamber grid layout" );

VoxelData_t &CVoxelTestChamber::GetVoxel( int x, int y, int z )
{
	return voxels[x][y][z];
}

VoxelData_t &CVoxelTestChamber::GetVoxel( const IntVector3D &pos )
{
	return GetVoxel( pos.x(), pos.y(), pos.z() );
}

static int ChamberExtent( int size )
{
	// Keep the last layer available for faces on the edge of the chamber.
	return size < 1 ? 1 : size >= CVoxelTestChamber::ChamberSize ? CVoxelTestChamber::ChamberSize - 1 : size;
}

void CVoxelTestChamber::SetChamberSize( const IntVector3D &size )
{
	m_ivChamberSize.Init( ChamberExtent( size.x() ), ChamberExtent( size.y() ), ChamberExtent( size.z() ) );
}

bool CVoxelTestChamber::IsPositionInBound( const IntVector3D &pos )
{
	return pos >= IntVector3D( 0, 0, 0 ) && pos < m_ivChamberSize;
}

bool CVoxelTestChamber::IsBoxInBound( const IntVector3D &low, const IntVector3D &high )
{
	return low >= IntVector3D( 0, 0, 0 ) && high < m_ivChamberSize;
}

bool CVoxelTestChamber::IsSolid( const IntVector3D &pos )
{
	return !IsPositionInBound( pos ) || GetVoxel( pos ).m_bSolid;
}

bool CVoxelTestChamber::IsGoo( const IntVector3D &pos )
{
	return IsPositionInBound( pos ) && GetVoxel( pos ).m_gooState != GOO_NONE;
}

void CVoxelTestChamber::SetSolid( const IntVector3D &pos, bool solid )
{
	if ( !IsPositionInBound( pos ) ) return;
	GetVoxel( pos ).m_bSolid = solid;
	GetViewport()->MarkVoxelDataDirty();
}

void CVoxelTestChamber::ClearAllGoo()
{
	for ( int x = 0; x < m_ivChamberSize.x(); ++x )
	for ( int y = 0; y < m_ivChamberSize.y(); ++y )
	for ( int z = 0; z < m_ivChamberSize.z(); ++z )
		voxels[x][y][z].m_gooState = GOO_NONE;
}

bool CVoxelTestChamber::HasSurface( const IntVector3D &pos, Orientation_t side )
{
	return unsigned( side ) < ORIENTATION_COUNT && ( GetVoxel( pos ).drawDecorators & ( 1 << side ) ) != 0;
}

VoxelSurface_t *CVoxelTestChamber::GetSurface( const IntVector3D &pos, Orientation_t side )
{
	return unsigned( side ) < ORIENTATION_COUNT ? GetVoxel( pos ).surfaces[side] : nullptr;
}

void CVoxelTestChamber::GetCachedVertexShading( const IntVector3D &pos, Orientation_t side,
	int &a, int &b, int &c, int &d )
{
	const unsigned packed = unsigned( side ) < ORIENTATION_COUNT ? GetVoxel( pos ).vertexShading[side] : 0;
	a = packed & 3;
	b = ( packed >> 2 ) & 3;
	c = ( packed >> 4 ) & 3;
	d = packed >> 6;
}

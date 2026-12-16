#include "itemVMFExport.h"

static_assert( sizeof( ExtraVoxelData_t ) == 4 &&
	offsetof( CVoxelTestChamber, m_extraVoxelData ) == 0xcdfe0 &&
	offsetof( CVoxelTestChamber, markedVoxels ) == 0x41345c, "Win32 collision grid layout" );

const ExtraVoxelData_t &CVoxelTestChamber::GetVoxelExtraData( int x, int y, int z ) const
{
	return m_extraVoxelData[x + GridOrigin][y + GridOrigin][z + GridOrigin];
}

const ExtraVoxelData_t &CVoxelTestChamber::GetVoxelExtraData( const IntVector3D &pos ) const
{
	return GetVoxelExtraData( pos.x(), pos.y(), pos.z() );
}

void CVoxelTestChamber::AddCollisionEntry( const IntVector3D &pos, const CollisionEntry_t &entry )
{
	const IntVector3D index = pos + IntVector3D( GridOrigin, GridOrigin, GridOrigin );
	if ( unsigned( index.x() ) >= GridSize || unsigned( index.y() ) >= GridSize ||
		unsigned( index.z() ) >= GridSize ) return;

	auto &entries = m_extraVoxelData[index.x()][index.y()][index.z()].entries;
	if ( !entries ) entries = new QVector<CollisionEntry_t>;
	entries->AddToTail( entry );
	markedVoxels.AddToTail( index );
}

void CVoxelTestChamber::ClearAllCollisioEntries()
{
	// Each insertion records the biased index, including repeated hits on a cell.
	for ( int i = 0; i < markedVoxels.Count(); ++i )
	{
		const IntVector3D &index = markedVoxels[i];
		auto &entries = m_extraVoxelData[index.x()][index.y()][index.z()].entries;
		delete entries;
		entries = nullptr;
	}
	markedVoxels.Purge();
}

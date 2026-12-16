#include "itemVMFExport.h"
#include "tier0/platform.h"
#include <stdlib.h>

void CVoxelTestChamber::InitializeAxes()
{
	for ( int x = 0; x < m_ivChamberSize.x(); ++x )
	for ( int y = 0; y < m_ivChamberSize.y(); ++y )
	for ( int z = 0; z < m_ivChamberSize.z(); ++z )
		voxels[x][y][z].m_bSolid = z % 3 == 0 && ( ( x == 0 ) != ( y == 0 ) );
}

void CVoxelTestChamber::InitializeRandom()
{
	const unsigned ms = static_cast<unsigned>( static_cast<__int64>( Plat_FloatTime() * 1000.0 ) );
	srand( ms + static_cast<unsigned>( reinterpret_cast<uintptr_t>( this ) ) );
	for ( int x = 0; x < m_ivChamberSize.x(); ++x )
	for ( int y = 0; y < m_ivChamberSize.y(); ++y )
	for ( int z = 0; z < m_ivChamberSize.z(); ++z )
		voxels[x][y][z].m_bSolid = rand() * ( 1.0f / RAND_MAX ) < 0.1;
}

void CVoxelTestChamber::InitializeBox()
{
	Msg( "[PORTAL2 PUZZLEMAKER]  CVoxelTestChamber::InitializeBox() %d %d %d\n",
		m_ivChamberSize.x(), m_ivChamberSize.y(), m_ivChamberSize.z() );

	for ( int x = 0; x < m_ivChamberSize.x(); ++x )
	for ( int y = 0; y < m_ivChamberSize.y(); ++y )
	for ( int z = 0; z < m_ivChamberSize.z(); ++z )
		voxels[x][y][z].m_bSolid = ( x < 4 && y < 4 && z < 2 ) ||
			( x >= 1 && x < 3 && y == 7 && z >= 1 && z < 5 ) ||
			( x >= 7 && x < 10 && y >= 6 && y < 12 && z >= 2 && z < 6 );

	// These two features use fixed storage coordinates even in a smaller chamber.
	voxels[0][0][2].m_bSolid = true;
	if ( m_ivChamberSize.z() > 6 )
	{
		for ( int x = 6; x < 22; ++x )
		for ( int y = 0; y < 4; ++y )
			voxels[x][y][6].m_bSolid = true;
	}
}

QString CVoxelTestChamber::voxelMap()
{
	QString map( "\n" );
	for ( int x = 0; x < m_ivChamberSize.x(); ++x )
	{
		for ( int y = 0; y < m_ivChamberSize.y(); ++y )
			map.Append( voxels[x][y][0].m_bSolid ? "*" : " " );
		map.Append( "\n" );
	}
	return map;
}

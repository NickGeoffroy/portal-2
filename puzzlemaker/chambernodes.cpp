#include "chambersurface.h"
#include "antline_routing.h"

bool VoxelSurface_t::HasAntLineNodes() const
{
	return nodes.Count() > 0;
}

bool CEditorItemFactory::OccupiedVoxel::IsCollisionAt( const IntVector3D &pos, Orientation_t side, int flags ) const
{
	if ( !( m_fCollisionFlags & flags ) ) return false;
	if ( m_bOccupiesEntireVoxel ) return true;
	const IntVector3D normal = AntLineRouting::Normal( side );
	for ( int i = 0; i < m_occupiedSurfaces.Count(); ++i )
	{
		const auto &patch = m_occupiedSurfaces[i];
		if ( patch.m_ivNormal == normal && patch.m_ivPos == pos ) return true;
	}
	return false;
}

static int NodeIndex( const QVector3D &offset, const IntVector3D &axis )
{
	const float coordinate = QVector3D::dotProduct( offset, axis.ToQVector3D() ) * AntLineGrid::Size - 0.5f;
	return int( coordinate + ( coordinate < 0 ? -0.5f : 0.5f ) );
}

static QVector3D FractionalPosition( const QVector3D &point )
{
	return point - IntVector3D::ApproximateQVector3D_Truncate( point ).ToQVector3D();
}

AntLineNode_t *CVoxelTestChamber::GetAntLineNode( const IntVector3D &pos, Orientation_t side, const QVector3D &point )
{
	if ( !IsPositionInBound( pos ) ) return nullptr;
	VoxelSurface_t *surface = GetSurface( pos, side );
	if ( !surface || !surface->HasAntLineNodes() ) return nullptr;
	const AntLineGrid grid( side );
	const QVector3D offset = FractionalPosition( point );
	const int x = NodeIndex( offset, grid.u ), y = NodeIndex( offset, grid.v );
	if ( unsigned( x ) >= grid.Size || unsigned( y ) >= grid.Size ) return nullptr;
	return &surface->nodes[x][y];
}

bool CVoxelTestChamber::IsValidAntLinePosition( const IntVector3D &pos, Orientation_t side, const QVector3D &point )
{
	if ( unsigned( side ) >= ORIENTATION_COUNT || IsGoo( pos ) ) return false;
	const auto *entries = CollisionEntries( pos );
	if ( !entries ) return true;

	// Each occupied patch covers two nodes along each tangent axis.
	const AntLineGrid grid( side );
	const QVector3D offset = FractionalPosition( point );
	IntVector3D u = grid.u, v = grid.v;
	u *= NodeIndex( offset, grid.u ) / 2;
	v *= NodeIndex( offset, grid.v ) / 2;
	IntVector3D patch = u + v;
	if ( side >= ORIENTATION_X_NEG )
	{
		IntVector3D normal = SurfaceNormal( side );
		normal *= 3;
		patch -= normal;
	}
	const int collideAntLines = 4;
	for ( int i = 0; i < entries->Count(); ++i )
	{
		const auto *voxel = ( *entries )[i].m_pVox;
		if ( voxel && voxel->IsCollisionAt( patch, side, collideAntLines ) ) return false;
	}
	return true;
}

bool CVoxelTestChamber::IsValidAntLineNode( AntLineNode_t *node )
{
	if ( !node || !node->m_pParentSurface ) return false;
	const auto *surface = static_cast<const VoxelSurface_t *>( node->m_pParentSurface );
	// The owner points into the full storage grid, including the shared boundary.
	const uintptr_t offset = reinterpret_cast<uintptr_t>( surface->voxel ) - reinterpret_cast<uintptr_t>( voxels );
	if ( offset >= sizeof( voxels ) || offset % sizeof( VoxelData_t ) ) return false;
	const int index = int( offset / sizeof( VoxelData_t ) );
	const IntVector3D pos( index / ( ChamberSize * ChamberSize ), index / ChamberSize % ChamberSize,
		index % ChamberSize );
	return IsValidAntLinePosition( pos, surface->m_side, node->m_vPos );
}

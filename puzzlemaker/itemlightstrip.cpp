#include "itemlightstrip.h"
#include "itemstripgeometry.h"

CItemLightStrip::CItemLightStrip()
{
	auto pos = m_ivForward.ToQVector3D();
	for ( float &component : pos.v ) component *= -.125f;
	SetLocalPos( pos );
}

CItemLightStrip::~CItemLightStrip() = default;

void CItemLightStrip::RecomputeCollisionVoxels()
{
	// Surface coordinates always increase along the positive world axes.
	auto forward = PositiveAxis( m_ivForward );
	auto right = PositiveAxis( GetRight() );
	auto origin = m_ivUp;
	origin *= IntVector3D::dotProduct( m_ivUp, IntVector3D( 1, 1, 1 ) ) > 0 ? 0 : -3;

	float center = StripCenter( GetLocalPos(), forward );

	QVector<CEditorItemFactory::OccupiedVoxel> voxels;
	voxels.SetCount( 1 );
	auto &voxel = voxels[0];
	voxel.m_ivPos = m_ivVoxelPos;
	voxel.m_fCollisionFlags = 5;
	voxel.m_fCollisionTypeFlags = 1;
	for ( int row = 0; row < 4; ++row )
	{
		// Near a row boundary the strip covers both adjacent rows.
		if ( !StripCoversRow( center, row ) ) continue;
		voxel.m_bOccupiesEntireVoxel = false;
		for ( int col = 0; col < 4; ++col )
		{
			auto x = forward, y = right;
			x *= row;
			y *= col;
			voxel.m_occupiedSurfaces.AddToTail( { m_ivUp, origin + x + y } );
		}
	}
	SetTransformedCollisionVoxels( voxels );
}

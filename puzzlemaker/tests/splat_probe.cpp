#include "../itempaintdropper.h"
#include "../itemlightstrip.h"
#include <stdio.h>
#include <stdlib.h>

void SetTestCollision( int flags );
const QVector3D &CEditorItemBase::GetLocalPos() const { return m_vecLocalPos; }
void CEditorItemBase::SetLocalPos( const QVector3D &pos ) { m_vecLocalPos = pos; }

static const IntVector3D axes[] = { {1,0,0}, {0,1,0}, {-1,0,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };

class LightProbe : public CItemLightStrip
{
public:
	using CItemLightStrip::RecomputeCollisionVoxels;
};

void TestLightStrip()
{
	LightProbe light;
	const auto &pos = light.GetLocalPos();
	printf( "light offset %g %g %g\n", pos.v[0], pos.v[1], pos.v[2] );
	light.m_ivVoxelPos.Init( 3, 5, 2 );
	light.RecomputeCollisionVoxels();
	for ( const auto &up : axes )
	for ( const auto &forward : axes )
	{
		if ( IntVector3D::dotProduct( up, forward ) ) continue;
		light.m_ivUp = up;
		light.m_ivForward = forward;
		for ( int i = -22; i <= 22; ++i )
		{
			float d = i * .025f;
			light.SetLocalPos( {{ d * forward.x(), d * forward.y(), d * forward.z() }} );
			light.RecomputeCollisionVoxels();
		}
	}
}

void TestSplat( CEditorItemFactory::ItemData &data, QString *values )
{
	CItemPaintSplat splat, copy;
	splat.m_ID = 505;
	splat.m_pItemData = &data;
	splat.m_ivVoxelPos.Init( 1, 2, 0 );
	splat.m_vecLocalPos = splat.GetVoxelPos().ToQVector3D();
	splat.m_ivAng.Init( 0, 90, 0 );
	splat.m_vFacingOffset = {};
	splat.m_selectState = SELECT_STATE_UNSELECTED;
	CEditorItemConnection c;
	c.SetType( CONNECTION_STANDARD );
	splat.AddOutput( &c );
	printf( "unlinked splat %d %d\n", splat.IsFullyFormed(), splat.GetPartner() == nullptr );
	splat.CreateSubItems();
	auto *dropper = static_cast<CItemPaintDropper *>( splat.GetPartner() );
	printf( "linked splat %d %d\n", splat.IsFullyFormed(), dropper->GetPartner() == &splat );
	copy.m_ID = 506;
	copy.m_ivVoxelPos.Init( 1, 2, 3 );
	copy.m_ivUp.Init( 1, 0, 0 );
	copy.CreateSubItems();
	copy.Copy( &splat );
	printf( "copy splat %d %d\n", copy.GetVoxelPos() == splat.GetVoxelPos(), copy.GetPartner() != dropper );
	delete static_cast<CItemPaintDropper *>( copy.GetPartner() );
	splat.RenderOpaque();
	splat.RecomputeCollisionVoxels();
	for ( int i = 0; i < ITEM_PROPERTY_COUNT; ++i )
	{
		values[i] = QString( "0" );
		splat.OnPropertyChanged( ItemPropertyType_t( i ), QString( "0" ), QString( "1" ) );
		splat.OnPropertyChanged( ItemPropertyType_t( i ), QString( "1" ), QString( "1" ) );
	}
	for ( int enabled = 0; enabled <= 1; ++enabled )
	{
		splat.OnDeleted();
		values[ITEM_PROPERTY_DROPPER_ENABLED].Format( "%d", enabled );
		splat.OnUnDeleted();
		for ( int flags = 0; flags < 8; ++flags )
		{
			SetTestCollision( flags );
			splat.Validate();
		}
		SetTestCollision( 0 );
		for ( const auto &up : axes )
		{
			dropper->m_ivUp = up;
			dropper->m_ivVoxelPos.Init( 1, 2, 3 );
			splat.OnMoveStart();
			for ( const auto &normal : axes )
			{
				splat.m_ivUp = normal;
				for ( int distance = 0; distance <= 3; ++distance )
				for ( int side = 0; side <= 1; ++side )
				for ( int height = 0; height <= 3; height += 3 )
				{
					splat.m_ivVoxelPos.Init( 1 + distance * up.x() + side * up.y(),
						2 + distance * up.y() + side * up.x(), height );
					printf( "in range %d\n", splat.ShouldHighlightValidPlacementSurface( splat.GetVoxelPos(), normal ) );
					splat.Validate();
				}
				splat.m_ivVoxelPos.Init( 1 + 3 * up.x(), 2 + 3 * up.y(), 0 );
				for ( int state = 8; state <= 10; ++state )
				{
					g_nOpState = ViewportOperationState_t( state );
					splat.OnMoved( {}, {}, {}, {}, {}, {} );
					splat.SetGroupValidPos( splat.GetVoxelPos(), normal );
				}
			}
			splat.OnMoveEnd();
			splat.OnWorldChanged();
		}
		for ( int type = 0; type < 4; ++type )
		{
			values[ITEM_PROPERTY_PAINT_TYPE].Format( "%d", type );
			ExportLimitData_t estimate = {}, written = {};
			QString output;
			splat.OnPreExport();
			splat.Export( estimate, nullptr );
			splat.Export( written, &output );
			if ( memcmp( &estimate, &written, sizeof( written ) ) ) abort();
			printf( "splat %d %d %d %d\n%s", written.m_nEntityCount, written.m_nBrushCount,
				written.m_nBrushSideCount, written.m_nOverlayCount, output.Get() );
		}
	}
	delete dropper;
}

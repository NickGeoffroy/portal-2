#include "../itembuttons.h"
#include <stdio.h>
#include <stdlib.h>

#define TEST_ITEM_RENDERABLES
#include "item_base_probe.h"

static bool portalable;
void SetTestPortalable( bool value ) { portalable = value; }
class TestButtonLine : public CEditorItemConnectionAntLine
{
public:
	void SetPanel( IndicatorPanelType_t type ) { m_receiverPanel.m_indicatorPanelType = type; }
};
static TestButtonLine lines[3];

bool CVoxelTestChamber::IsPortalableSide( const IntVector3D &pos, Orientation_t side )
{
	printf( "surface %d %d %d side %d portalable %d\n", pos.x(), pos.y(), pos.z(), side, portalable );
	return portalable;
}

void VectorMatrix( const IntVector3D &forward, const IntVector3D &up, QMatrix4x4 &matrix )
{
	const QVector3D axes[] = { forward.ToQVector3D(), IntVector3D::crossProduct( up, forward ).ToQVector3D(), up.ToQVector3D() };
	for ( int i = 0; i < 3; ++i )
		for ( int j = 0; j < 3; ++j ) matrix.m[i][j] = axes[j].v[i];
}

int GetBrushSideCountFromSolid( CExportSolid * ) { return 6; }

void GeneratePedestalSolid( const IntVector3D &origin, const IntVector3D &normal,
	const IntVector3D &axis, const IntVector3D &size, CExportSolid &solid )
{
	printf( "base %d %d %d normal %d %d %d axis %d %d %d size %d %d %d\n",
		origin.x(), origin.y(), origin.z(), normal.x(), normal.y(), normal.z(),
		axis.x(), axis.y(), axis.z(), size.x(), size.y(), size.z() );
	solid.GenerateRectangularSolid( origin.ToQVector3D(), normal.ToQVector3D(), axis.ToQVector3D(), size.ToQVector3D(), false );
}

// Dispatch through the same virtual slots used by the game.
__declspec(noinline) void CompareExport( CEditorItemBase &item )
{
	item.OnPreExport();
	ExportLimitData_t estimate = {}, written = {};
	item.Export( estimate, nullptr );
	QString out;
	item.Export( written, &out );
	if ( estimate.m_nEntityCount != written.m_nEntityCount || estimate.m_nBrushCount != written.m_nBrushCount ||
		estimate.m_nBrushSideCount != written.m_nBrushSideCount || estimate.m_nOverlayCount != written.m_nOverlayCount )
		abort();
	printf( "counts %d %d %d %d\n%s", written.m_nEntityCount, written.m_nBrushCount,
		written.m_nBrushSideCount, written.m_nOverlayCount, out.Get() );
}

void TestButtons( CEditorItemFactory::ItemData &data, CEditorItemBase &target, QString *values )
{
	CItemButtonFloor floor;
	CItemPedestalButton pedestal;
	data.m_strTargetName = QString( "button" );
	data.m_instances.RemoveAll();
	for ( int i = 0; i < ITEM_PROPERTY_COUNT; ++i ) data.m_iPropertyIndex[i] = 0;
	data.m_iPropertyIndex[ITEM_PROPERTY_BUTTON_TYPE] = 1;
	data.m_iPropertyIndex[ITEM_PROPERTY_TIMER_DELAY] = 2;
	data.m_iPropertyIndex[ITEM_PROPERTY_TIMER_SOUND] = 3;
	for ( int i = 0; i < 3; ++i )
	{
		lines[i].SetReceiver( &target );
		lines[i].SetPanel( IndicatorPanelType_t( i ) );
		lines[i].SetType( CONNECTION_STANDARD );
	}
	CEditorItemBase *items[] = { &floor, &pedestal };
	for ( auto *item : items )
	{
		item->m_pItemData = &data;
		item->m_ID = 77;
		item->m_ivVoxelPos.Init( -3, 5, 1 );
		item->m_vecLocalPos = item->m_ivVoxelPos.ToQVector3D();
		item->m_vFacingOffset = QVector3D{{ 0, 0, 0 }};
		CompareExport( *item );
	}
	data.m_instances.SetCount( 6 );
	for ( int i = 0; i < 6; ++i )
	{
		data.m_instances[i].m_strName.Format( "test/button%d.vmf", i );
		data.m_instances[i].m_exportLimit = ExportLimitData_t{ i + 1, i, 6 * i, 0 };
	}
	const IntVector3D axes[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
	for ( int dir = 0; dir < 6; ++dir )
	{
		floor.m_ivUp = pedestal.m_ivUp = axes[dir];
		for ( int type = 0; type < 3; ++type )
		{
			values[ITEM_PROPERTY_BUTTON_TYPE].Format( "%d", type );
			for ( int surface = 0; surface < 2; ++surface )
			{
				portalable = surface != 0;
				floor.m_Outputs.RemoveAll();
				if ( surface ) floor.m_Outputs.AddToTail( lines );
				CompareExport( floor );
			}
		}

		for ( int facing = 0; facing < 6; ++facing )
		{
			if ( facing % 3 == dir % 3 ) continue;
			pedestal.m_ivForward = axes[facing];
			for ( int mask = 0; mask < 8; ++mask )
			{
				pedestal.m_Outputs.RemoveAll();
				for ( int i = 0; i < 3; ++i )
					if ( mask & ( 1 << i ) ) pedestal.m_Outputs.AddToTail( lines + i );
				values[ITEM_PROPERTY_TIMER_DELAY] = QString( mask & 1 ? "5" : "0" );
				CompareExport( pedestal );
				printf( "overlay %u\n", pedestal.m_nOverlayFace );
			}
		}
	}
}

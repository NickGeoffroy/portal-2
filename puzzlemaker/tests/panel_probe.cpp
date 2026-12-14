#include "../itempanels.h"
#include <stdio.h>

void TestInputs( CEditorItemBase & );
void CompareExport( CEditorItemBase & );
void SetTestPortalable( bool );
void SetTestCollision( int );
void GeneratePedestalSolid( const IntVector3D &, const IntVector3D &, const IntVector3D &,
	const IntVector3D &, CExportSolid & );

void glLoadName( unsigned value ) { printf( "load name %u\n", value ); }
const QString &GetSpecialHammerCharacter()
{
	static const QString separator( "|" );
	return separator;
}

QString CVoxelTestChamber::GetSurfaceMaterial( Orientation_t side, bool portalable, MaterialGridType_t grid )
{
	QString material;
	material.Format( "test/panel_%d_%d_%d", side, portalable, grid );
	return material;
}

const IntVector3D &GetForwardForEmbeddingHullPlane( const IntVector3D &normal )
{
	static const IntVector3D x( 1, 0, 0 ), z( 0, 0, 1 );
	return normal.z() ? x : z;
}

void GenerateEmbeddingHullSolid( const IntVector3D &origin, const IntVector3D &normal,
	const IntVector3D &axis, const IntVector3D &size, const QString &material,
	const IntVector3D &behind, CExportSolid &solid )
{
	printf( "hull %d %d %d %s\n", behind.x(), behind.y(), behind.z(), material.Get() );
	GeneratePedestalSolid( origin, normal, axis, size, solid );
}

void GenerateFlipPanelBrush( const IntVector3D &origin, const IntVector3D &normal,
	const IntVector3D &axis, const IntVector3D &size, const IntVector3D &behind, CExportSolid &solid )
{
	printf( "flip %d %d %d\n", behind.x(), behind.y(), behind.z() );
	GeneratePedestalSolid( origin, normal, axis, size, solid );
}

static void CheckPanelSurface( CItemAngledPanel &panel )
{
	auto pos = panel.GetVoxelPos(), above = pos + IntVector3D( 0, 0, 1 );
	for ( int i = 0; i < 4; ++i )
	{
		float distance = 123;
		bool hit = panel.ItemSurfaceBetweenVoxels( above, i & 1 ? pos : above, distance, i >> 1 );
		printf( "panel surface %d %g\n", hit, distance );
	}
	panel.RenderPickingHelpers();
}

void TestPanels( CEditorItemFactory::ItemData &data, QString *values )
{
	CItemAngledPanel panel;
	CItemPanelFlip flip;
	panel.m_ID = 701;
	flip.m_ID = 702;
	panel.m_pItemData = flip.m_pItemData = &data;
	panel.m_ivVoxelPos = flip.m_ivVoxelPos = IntVector3D( 2, 4, 3 );
	panel.m_vecLocalPos = flip.m_vecLocalPos = {{ 2, 4, 3 }};
	panel.m_vFacingOffset = flip.m_vFacingOffset = {};
	panel.m_ivAng = flip.m_ivAng = IntVector3D( 90, 0, 180 );
	data.m_strTargetName = QString( "testpanel" );
	data.m_instances[0].m_strName = QString( "test/panel.vmf" );
	TestInputs( panel );
	printf( "portalability %d\n", panel.CanSurfaceChangePortalability() );
	for ( int i = 0; i < 3; ++i )
	{
		g_TestChamber.voxels[2][4][3].m_gooState = VoxelGooState_t( i );
		panel.Validate();
		flip.OnUpdate();
	}
	g_TestChamber.voxels[2][4][3].m_gooState = GOO_NONE;
	flip.RecomputeCollisionVoxels();
	g_ItemManager.SetSelectedItem( &flip );
	const IntVector3D axes[] = { {1,0,0}, {0,1,0}, {-1,0,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
	for ( const auto &up : axes )
	for ( const auto &forward : axes )
	{
		if ( IntVector3D::dotProduct( up, forward ) ) continue;
		panel.m_ivUp = flip.m_ivUp = up;
		panel.m_ivForward = flip.m_ivForward = forward;
		for ( int surface = 0; surface < 2; ++surface )
		{
			SetTestPortalable( surface != 0 );
			panel.OnCreated();
			panel.OnMoved( {}, {}, {}, {}, {}, {} );
			panel.OnPortalabilityChanged();
			panel.OnPropertyChanged( ITEM_PROPERTY_PORTALABLE, QString(), QString() );
			for ( int angle = 0; angle < ANGLED_PANEL_TYPE_COUNT; ++angle )
			{
				values[ITEM_PROPERTY_ANGLED_PANEL_TYPE].Format( "%d", angle );
				panel.OnPropertyChanged( ITEM_PROPERTY_ANGLED_PANEL_TYPE, QString(), values[ITEM_PROPERTY_ANGLED_PANEL_TYPE] );
				for ( int deployed = 0; deployed < 2; ++deployed )
				{
					values[ITEM_PROPERTY_START_DEPLOYED].Format( "%d", deployed );
					panel.RenderOpaque();
					panel.RecomputeCollisionVoxels();
					data.m_bCanAnchorOnBarriers = deployed != 0;
					for ( int solid = 0; solid <= 1; ++solid )
					{
						SetTestCollision( solid * 2 );
						CheckPanelSurface( panel );
					}
				}
			}
			data.m_strType = QString( "ITEM_PANEL_ANGLED" );
			CompareExport( panel );
			data.m_strType = QString( "ITEM_PANEL_CLEAR" );
			CompareExport( panel );
			data.m_strType = QString( "ITEM_PANEL_FLIP" );
			CompareExport( flip );
		}
	}
	g_ItemManager.SetSelectedItem( nullptr );
	SetTestCollision( 0 );
	data.m_instances.RemoveAll();
	CompareExport( flip );
	data.m_strType = QString( "ITEM_PANEL_ANGLED" );
	CompareExport( panel );
}

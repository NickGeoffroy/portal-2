#include "itempanels.h"
#include "brushcreation.h"

CItemPanelFlip::CItemPanelFlip() : m_bShowTarget( false ) {}
CItemPanelFlip::~CItemPanelFlip() = default;

void CItemPanelFlip::OnUpdate()
{
	CEditorItemBase::OnUpdate();
	if ( !g_TestChamber.IsFullySubmerged( GetVoxelPos() ) ) SetInvalidFlag( INVALID_SUBMERGED_IN_GOO, false );
}

bool CItemPanelFlip::IsPanelOnPortableSurface()
{
	return g_TestChamber.IsPortalableSide( GetVoxelPos(), NormalSurface( m_ivUp ) );
}

void CItemPanelFlip::RecomputeCollisionVoxels()
{
	QVector<CEditorItemFactory::OccupiedVoxel> voxels;
	TransformCollisionVoxelStandard( voxels );
	for ( int i = 0; i < voxels.Count(); ++i )
	{
		voxels[i].m_fCollisionFlags = ~0x82u;
		voxels[i].m_fCollisionTypeFlags = 1;
	}
	SetTransformedCollisionVoxels( voxels );
}

void CItemPanelFlip::Export( ExportLimitData_t &limits, QString *out )
{
	if ( !m_pItemData->m_instances.Count() ) return;
	VMFEntityInstanceHeader( this, 0, m_pItemData->m_strTargetName, GetID(), limits, out );
	if ( out )
	{
		*out += VMFEntityOrigin( this );
		*out += VMFEntityAngles( this );
		*out += VMFEntityProperties( this );
		*out += IsPanelOnPortableSurface() ? "\t\"replace02\" \"$start_deployed 1\"\n" :
			"\t\"replace02\" \"$start_deployed 0\"\n";
		*out += VMFEntityFooter();
	}

	auto behind = m_ivVoxelPos - m_ivUp;
	auto origin = PanelSurfaceOrigin( behind, m_ivUp );
	auto halfThickness = m_ivUp;
	halfThickness *= 4;
	CExportSolid solid = {};
	GenerateFlipPanelBrush( origin, m_ivUp, GetForwardForEmbeddingHullPlane( m_ivUp ),
		IntVector3D( 124, 124, 8 ), behind, solid );

	QString name;
	name.Format( "%s%u-flipping_panel", m_pItemData->m_strTargetName.Get(), GetID() );
	VMFEntityGenericHeader( QString( "func_door_rotating" ), name, limits, out );
	if ( out )
	{
		int flags = 0;
		if ( !m_ivUp.z() ) flags = 32;
		else if ( m_ivForward.y() ) flags = 96;
		else if ( m_ivForward.x() ) flags = 160;
		QString fields;
		fields.Format( "\t\"speed\" \"380\"\n\t\"noise1\" \"World.a3JumpIntroRotatingPanelTravel\"\n"
			"\t\"noise2\" \"World.a3JumpIntroRotatingPanelArrive\"\n\t\"wait\" \"-1\"\n"
			"\t\"distance\" \"180\"\n\t\"spawnflags\" \"%d\"\n", flags );
		*out += fields;
		*out += VMFIntVector3D( QString( "origin" ), origin - halfThickness, 1 );
	}
	solid.Export( limits, out );
	if ( out ) *out += "}\n";
}

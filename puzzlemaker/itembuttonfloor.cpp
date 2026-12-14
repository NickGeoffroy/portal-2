#include "itembuttons.h"

Orientation_t NormalSurface( const IntVector3D &normal );

// The instance list interleaves portalable and non-portalable versions
// of the standard, cube and sphere buttons.
int g_PortalableButtonInstanceIndex[] = { 0, 2, 4 };
int g_NonPortalableButtonInstanceIndex[] = { 1, 3, 5 };

CItemButtonFloor::CItemButtonFloor() = default;
CItemButtonFloor::~CItemButtonFloor() = default;

bool CItemButtonFloor::IsButtonOnPortalableSurface()
{
	return g_TestChamber.IsPortalableSide( GetVoxelPos(), NormalSurface( m_ivUp ) );
}

void CItemButtonFloor::Export( ExportLimitData_t &limits, QString *out )
{
	if ( !m_pItemData->m_instances.Count() ) return;
	const int type = V_atoi( GetPropertyValue( ITEM_PROPERTY_BUTTON_TYPE ).Get() );
	if ( type < 0 || type >= ARRAYSIZE( g_PortalableButtonInstanceIndex ) ) return;
	const int index = IsButtonOnPortalableSurface() ? g_PortalableButtonInstanceIndex[type]
		: g_NonPortalableButtonInstanceIndex[type];
	VMFInstanceDefault( this, limits, out, index );
}

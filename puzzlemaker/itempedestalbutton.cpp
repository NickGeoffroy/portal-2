#include "itembuttons.h"
#include "brushcreation.h"

void VectorMatrix( const IntVector3D &forward, const IntVector3D &up, QMatrix4x4 &matrix );

CItemPedestalButton::CItemPedestalButton() : m_nOverlayFace( 0 ) {}
CItemPedestalButton::~CItemPedestalButton() = default;

void CItemPedestalButton::OnPreExport()
{
	bool playSound = false;
	const auto &outputs = GetOutputs();
	for ( int i = 0; i < outputs.Count(); ++i )
	{
		const auto *line = static_cast<const CEditorItemConnectionAntLine *>( outputs[i] );
		if ( line->GetEndPanelIndicatorType() == INDICATOR_PANEL_TIMER ) playSound = true;
	}
	SetPropertyValue( ITEM_PROPERTY_TIMER_SOUND, QString( playSound ? "1" : "0" ), false );
}

void CItemPedestalButton::ExportPedestal( ExportLimitData_t &limits, QString *out )
{
	// Rotate the base about the voxel center before translating to world space.
	QMatrix4x4 matrix = { { {1,0,0,0}, {0,1,0,0}, {0,0,1,0}, {0,0,0,1} } };
	VectorMatrix( m_ivForward, m_ivUp, matrix );
	const IntVector3D center( 64, 64, 64 );
	IntVector3D origin = matrix * ( IntVector3D( 16, 64, 8 ) - center );
	IntVector3D corner( m_ivVoxelPos );
	corner *= 128;
	origin += center;
	origin += corner;

	CExportSolid solid = {};
	GeneratePedestalSolid( origin, m_ivUp, matrix * IntVector3D( 0, 1, 0 ), IntVector3D( 32, 96, 8 ), solid );
	VMFEntityGenericHeader( QString( "func_detail" ), QString(), limits, out );
	solid.Export( limits, out );
	if ( out ) *out += "}\n";
	m_nOverlayFace = solid.planes[0].m_uiFaceID;
}

void CItemPedestalButton::Export( ExportLimitData_t &limits, QString *out )
{
	if ( !m_pItemData->m_instances.Count() ) return;
	VMFEntityInstanceHeader( this, 0, m_pItemData->m_strTargetName, GetID(), limits, out );
	if ( out )
	{
		*out += VMFEntityOrigin( this );
		*out += VMFEntityAngles( this );
		if ( GetOutputs().Count() ) *out += VMFEntityOutputs( this );
		*out += VMFPedestalProperties( this );
		*out += VMFEntityFooter();
	}
	ExportPedestal( limits, out );
}

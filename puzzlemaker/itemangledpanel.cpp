#include "itempanels.h"
#include "brushcreation.h"
#include "tier1/strtools.h"

void glLoadName( unsigned );
void glPushName( unsigned );
void glPopName();
void glBegin( int, int );
void glEnd();
void glVertex3f( float, float, float );
const QString &GetSpecialHammerCharacter();

int g_PortalablePanelModelIndex[] = { 0, 1, 2, 3 };
int g_NonPortalablePanelModelIndex[] = { 4, 5, 6, 7 };
int g_GhostedPanelModelIndex[] = { 8, 9, 10, 11 };

CItemAngledPanel::CItemAngledPanel() = default;
CItemAngledPanel::~CItemAngledPanel() = default;

bool CItemAngledPanel::IsPanelOnPortableSurface()
{
	return g_TestChamber.IsPortalableSide( GetVoxelPos(), NormalSurface( m_ivUp ) );
}

bool CItemAngledPanel::CanSurfaceChangePortalability() const { return false; }

void CItemAngledPanel::SetPortalable( bool value )
{
	SetPropertyValue( ITEM_PROPERTY_PORTALABLE, QString( value ? "1" : "0" ), false );
}

void CItemAngledPanel::OnCreated() { SetPortalable( IsPanelOnPortableSurface() ); }
void CItemAngledPanel::OnPortalabilityChanged() { SetPortalable( IsPanelOnPortableSurface() ); }
void CItemAngledPanel::OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
	const IntVector3D &, const QVector3D &, const IntVector3D & )
{
	SetPortalable( IsPanelOnPortableSurface() );
}

void CItemAngledPanel::Validate()
{
	CEditorItemBase::Validate();
	if ( !g_TestChamber.IsFullySubmerged( GetVoxelPos() ) ) SetInvalidFlag( INVALID_SUBMERGED_IN_GOO, false );
}

void CItemAngledPanel::AddInput( CEditorItemConnection *connection, bool loading )
{
	CEditorItemBase::AddInput( connection, loading );
	if ( !loading && GetInputCount() == 1 )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_DEPLOYED, QString( "0" ) );
}

void CItemAngledPanel::RemoveInput( CEditorItemConnection *connection )
{
	CEditorItemBase::RemoveInput( connection );
	if ( !GetInputCount() )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_DEPLOYED, QString( "1" ) );
}

void CItemAngledPanel::RecomputeCollisionVoxels() { RecomputeDeployableCollisionVoxels(); }

void CItemAngledPanel::SetAnimationName()
{
	int type = V_atoi( GetPropertyValue( ITEM_PROPERTY_ANGLED_PANEL_TYPE ).Get() );
	const char *animation = "ramp_45_deg_open";
	if ( type == ANGLED_PANEL_90 ) animation = "ramp_90_deg_open";
	else if ( type == ANGLED_PANEL_60 ) animation = "ramp_60_deg_open";
	else if ( type == ANGLED_PANEL_30 ) animation = "ramp_30_deg_open";
	SetPropertyValue( ITEM_PROPERTY_ANGLED_PANEL_ANIMATION, QString( animation ), false );
}

void CItemAngledPanel::OnPropertyChanged( ItemPropertyType_t property, const QString &, const QString & )
{
	if ( property == ITEM_PROPERTY_ANGLED_PANEL_TYPE ) SetAnimationName();
}

int CItemAngledPanel::GetModelIndex()
{
	int type = V_atoi( GetPropertyValue( ITEM_PROPERTY_ANGLED_PANEL_TYPE ).Get() );
	if ( type < 0 || type >= ANGLED_PANEL_TYPE_COUNT ) type = ANGLED_PANEL_45;
	if ( GetPropertyValue( ITEM_PROPERTY_START_DEPLOYED ) == "0" ) return g_GhostedPanelModelIndex[type];
	return GetPropertyValue( ITEM_PROPERTY_PORTALABLE ) == "1" ?
		g_PortalablePanelModelIndex[type] : g_NonPortalablePanelModelIndex[type];
}

void CItemAngledPanel::RenderOpaque()
{
	auto color = GetRenderColor();
	GetViewport()->DrawDisplayListModel( GetModel( GetModelIndex() ), color, GetPos(), m_ivAng, 9, m_ID, 0, 0.f );
}

bool CItemAngledPanel::ValidSurface() const
{
	int type = V_atoi( GetPropertyValue( ITEM_PROPERTY_ANGLED_PANEL_TYPE ).Get() );
	return m_ivForward.z() == -1 && !g_TestChamber.IsSolid( m_ivVoxelPos + IntVector3D( 0, 0, 1 ) ) &&
		type == ANGLED_PANEL_90;
}

bool CItemAngledPanel::ItemSurfaceBetweenVoxels( const IntVector3D &, const IntVector3D &b, float &, int mask ) const
{
	return ValidSurface() && m_ivVoxelPos == b && ( mask & 1 );
}

void CItemAngledPanel::RenderPickingHelpers()
{
	auto *selected = g_ItemManager.GetSelectedItem();
	if ( !selected || !selected->m_pItemData || !selected->m_pItemData->m_bCanAnchorOnBarriers || !ValidSurface() ) return;

	// The horizontal face belongs to the cell immediately above the panel.
	auto above = m_ivVoxelPos + IntVector3D( 0, 0, 1 );
	auto center = above.ToQVector3D(), up = m_ivUp.ToQVector3D(), right = GetRight().ToQVector3D();
	center.v[0] += .5f;
	center.v[1] += .5f;
	glLoadName( 13 );
	glPushName( ORIENTATION_Z_POS );
	glPushName( above.x() );
	glPushName( above.y() );
	glPushName( above.z() );
	glBegin( 0x44415551, 1 );
	const int signs[][2] = { {1,1}, {1,-1}, {-1,-1}, {-1,1} };
	for ( const auto &sign : signs )
	{
		QVector3D p;
		for ( int i = 0; i < 3; ++i )
			p.v[i] = center.v[i] + .5f * ( sign[0] * up.v[i] + sign[1] * right.v[i] );
		glVertex3f( p.v[0], p.v[1], p.v[2] );
	}
	glEnd();
	for ( int i = 0; i < 4; ++i ) glPopName();
}

void CItemAngledPanel::CreateAngledPanelBrush( ExportLimitData_t &limits, QString *out )
{
	auto side = NormalSurface( m_ivUp );
	auto behind = m_ivVoxelPos - m_ivUp;
	auto origin = PanelSurfaceOrigin( behind, m_ivUp );
	auto material = g_TestChamber.GetSurfaceMaterial( side, IsPanelOnPortableSurface(), GRID_DEFAULT );
	CExportSolid solid = {};
	GenerateEmbeddingHullSolid( origin, m_ivUp, GetForwardForEmbeddingHullPlane( m_ivUp ),
		IntVector3D( 128, 128, 2 ), material, behind, solid );

	QString top, arms;
	top.Format( "%s%u_panel_top", m_pItemData->m_strTargetName.Get(), GetID() );
	arms.Format( "%s%u-model_arms", m_pItemData->m_strTargetName.Get(), GetID() );
	VMFEntityGenericHeader( QString( "func_brush" ), top, limits, out );
	if ( out )
	{
		*out += "\t\"_minlight\" \"0\"\n\t\"disableshadowdepth\" \"0\"\n\t\"drawinfastreflection\" \"0\"\n"
			"\t\"shadowdepthnocache\" \"0\"\n\t\"disablereceiveshadows\" \"0\"\n\t\"disableshadows\" \"0\"\n"
			"\t\"InputFilter\" \"0\"\n\t\"invert_exclusion\" \"0\"\n\t\"renderamt\" \"255\"\n"
			"\t\"rendercolor\" \"255 255 255\"\n\t\"renderfx\" \"0\"\n\t\"rendermode\" \"0\"\n"
			"\t\"solidbsp\" \"1\"\n\t\"Solidity\" \"0\"\n\t\"spawnflags\" \"2\"\n"
			"\t\"StartDisabled\" \"0\"\n\t\"vrad_brush_cast_shadows\" \"0\"\n\t\"parentname\" \"";
		*out += arms;
		*out += "\"\n";
		*out += VMFIntVector3D( QString( "origin" ), origin, 1 );
	}
	solid.Export( limits, out );
	if ( out ) *out += "}\n";

	VMFEntityGenericHeader( QString( "logic_auto" ), QString(), limits, out );
	if ( !out ) return;
	*out += "\t\"spawnflags\" \"1\"\n";
	*out += VMFIntVector3D( QString( "origin" ), origin, 1 );
	const auto &separator = GetSpecialHammerCharacter();
	*out += "\tconnections\n{\n\t\t\"OnMapSpawn\" \"";
	*out += top;
	*out += separator;
	*out += "SetParentAttachmentMaintainOffset";
	*out += separator;
	*out += "panel_attach";
	*out += separator;
	*out += "0.1";
	*out += separator;
	*out += "-1\"\n}\n}\n";
}

void CItemAngledPanel::Export( ExportLimitData_t &limits, QString *out )
{
	VMFInstanceDefault( this, limits, out, 0 );
	if ( m_pItemData->m_strType == "ITEM_PANEL_ANGLED" ) CreateAngledPanelBrush( limits, out );
}

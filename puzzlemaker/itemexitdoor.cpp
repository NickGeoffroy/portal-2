#include "itemexitdoor.h"
#include "itembuttons.h"
#include "editoractions.h"
#include "platformpicking.h"
#include "tier1/KeyValues.h"
#include "vstdlib/random.h"

void GetXYonPlane( Orientation_t, IntVector3D &, IntVector3D & );
void glPushMatrix();
void glPopMatrix();
void glEnable( int );
void glDisable( int );
void glBindTexture( int, int );
void glTexCoord2f( float, float );
void glColor4ub( unsigned char, unsigned char, unsigned char, unsigned char );

CItemBaseDoor::CItemBaseDoor() : m_nInstanceID( -1 ), m_pOtherDoor( nullptr ), m_bEnabled( true ) {}
CItemExitDoorBase::CItemExitDoorBase() : m_bStartsOpen( true ), m_bInvalidateSignagePoints( true ), m_signs{}
{
	for ( auto &sign : m_signs ) sign.m_nGroupID = -1;
}
CItemExitDoorBase::~CItemExitDoorBase() = default;

int CItemBaseDoor::GetInstanceID() const { return m_nInstanceID; }
bool CItemBaseDoor::IsEnabled() const { return m_bEnabled; }
bool CItemBaseDoor::IsFullyFormed() const { return m_pOtherDoor != nullptr; }
int CItemExitDoor::GetNumDoorInstances() const { return m_pItemData->m_instances.Count() - 2; }
int CItemCoopExitDoor::GetNumDoorInstances() const { return m_pItemData->m_instances.Count() - 2; }
int CItemEntranceDoor::GetNumDoorInstances() const { return m_pItemData->m_instances.Count() - 5; }

static int FrameIndex( const CEditorItemBase *door, int count )
{
	return count + ( g_TestChamber.IsPortalableSide( door->GetVoxelPos(), NormalSurface( door->GetUp() ) ) ? 0 : 1 );
}
int CItemExitDoorBase::GetFrameIndex() const { return FrameIndex( this, GetNumDoorInstances() ); }
int CItemEntranceDoor::GetFrameIndex() const { return FrameIndex( this, GetNumDoorInstances() ); }

void CItemBaseDoor::GetNewInstanceID() { m_nInstanceID = RandomInt( 0, GetNumDoorInstances() - 1 ); }
void CItemBaseDoor::OnCreated() { GetNewInstanceID(); }
void CItemBaseDoor::LoadExtraData( CKeyValues *kv )
{
	CEditorItemBase::LoadExtraData( kv );
	auto *data = reinterpret_cast<KeyValues *>( kv );
	int id = data->GetInt( "DoorInstanceID", -1 );
	if ( id != -1 ) m_nInstanceID = id;
	m_bEnabled = data->GetInt( "Enabled", 1 ) != 0;
}
void CItemBaseDoor::SaveExtraData( CKeyValues *kv ) const
{
	CEditorItemBase::SaveExtraData( kv );
	auto *data = reinterpret_cast<KeyValues *>( kv );
	data->SetFloat( "DoorInstanceID", float( m_nInstanceID ) );
	data->SetInt( "Enabled", m_bEnabled );
}

void CItemBaseDoor::AddOutput( CEditorItemConnection *c )
{
	CEditorItemBase::AddOutput( c );
	if ( c->GetType() != CONNECTION_BARRIER_ANCHOR_TO_EXTENT ) return;
	m_pOtherDoor = static_cast<CItemBaseDoor *>( c->GetReceiver() );
	m_pOtherDoor->m_pOtherDoor = this;
}

void CItemBaseDoor::CreateSubItems()
{
	if ( m_pOtherDoor ) return;
	m_pOtherDoor = static_cast<CItemBaseDoor *>( g_ItemManager.CreateItem( QString( GetOtherDoorName() ), m_ivVoxelPos, m_ivAng ) );
	if ( !m_pOtherDoor ) return;
	m_pOtherDoor->m_bEnabled = false;
	m_pOtherDoor->m_pOtherDoor = this;
	m_pOtherDoor->InvalidateTransforms();
	auto *link = g_ItemManager.CreateConnection( this, m_pOtherDoor, CONNECTION_BARRIER_ANCHOR_TO_EXTENT, false, true );
	CActionFactory::Get()->AddAction( new CPlaceConnection( link, true ) );
}

void CItemBaseDoor::TransferConnections()
{
	auto locked = GetPropertyValue( ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED );
	auto open = GetPropertyValue( ITEM_PROPERTY_START_OPEN );
	// The callbacks mutate the door's lists. Keep the pair link on its original door.
	QVector<CEditorItemConnection *> links;
	for ( int i = 0; i < m_Inputs.Count(); ++i )
		if ( m_Inputs[i]->GetType() == CONNECTION_STANDARD ) links.AddToTail( m_Inputs[i] );
	for ( int i = links.Count() - 1; i >= 0; --i )
	{
		RemoveInput( links[i] );
		links[i]->SetReceiver( m_pOtherDoor );
		m_pOtherDoor->AddInput( links[i], false );
	}
	links.RemoveAll();
	for ( int i = 0; i < m_Outputs.Count(); ++i )
		if ( m_Outputs[i]->GetType() == CONNECTION_STANDARD ) links.AddToTail( m_Outputs[i] );
	for ( int i = links.Count() - 1; i >= 0; --i )
	{
		RemoveOutput( links[i] );
		links[i]->SetSender( m_pOtherDoor );
		m_pOtherDoor->AddOutput( links[i] );
	}
	if ( locked.Length() )
		m_pOtherDoor->SetPropertyValue( ITEM_PROPERTY_START_OPEN, QString( locked == "0" ? "1" : "0" ), false );
	else if ( open.Length() )
		m_pOtherDoor->SetPropertyValue( ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED, QString( open == "0" ? "1" : "0" ), false );
}

void CItemBaseDoor::OnPropertyChanged( ItemPropertyType_t property, const QString &, const QString &value )
{
	if ( property == ITEM_PROPERTY_DOOR_IS_COOP )
	{
		m_bEnabled = !m_bEnabled;
		if ( m_pOtherDoor )
		{
			m_pOtherDoor->m_bEnabled = !m_pOtherDoor->m_bEnabled;
			m_pOtherDoor->m_ivVoxelPos = m_ivVoxelPos;
			m_pOtherDoor->SetAngles( m_ivAng );
			m_pOtherDoor->InvalidateTransforms();
			m_pOtherDoor->m_bConnectionPointsNeedTransform = true;
			TransferConnections();
		}
		m_bConnectionPointsNeedTransform = true;
		InvalidateTransforms();
		if ( !g_ItemManager.m_bDisableItemsNeedUpdating ) g_ItemManager.m_bItemsNeedUpdating = true;
		g_ItemManager.m_bConnectionsNeedUpdating = true;
		g_TestChamber.AntLineNeedsUpdate();
	}
	else if ( m_pOtherDoor && ( property == ITEM_PROPERTY_START_OPEN || property == ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED ) )
	{
		auto counterpart = property == ITEM_PROPERTY_START_OPEN ? ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED : ITEM_PROPERTY_START_OPEN;
		m_pOtherDoor->SetPropertyValue( counterpart, QString( value == "1" ? "0" : "1" ), false );
	}
}

void CItemExitDoor::AddInput( CEditorItemConnection *c, bool loading )
{
	CEditorItemBase::AddInput( c, loading );
	if ( !loading && GetInputCountForType( CONNECTION_STANDARD ) == 1 )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_OPEN, QString( "0" ) );
}
void CItemExitDoor::RemoveInput( CEditorItemConnection *c )
{
	CEditorItemBase::RemoveInput( c );
	if ( !GetInputCountForType( CONNECTION_STANDARD ) )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_OPEN, QString( "1" ) );
}
void CItemCoopExitDoor::AddInput( CEditorItemConnection *c, bool loading )
{
	CEditorItemBase::AddInput( c, loading );
	if ( !loading && GetInputCountForType( CONNECTION_STANDARD ) == 1 )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED, QString( "1" ) );
}
void CItemCoopExitDoor::RemoveInput( CEditorItemConnection *c )
{
	CEditorItemBase::RemoveInput( c );
	if ( !GetInputCountForType( CONNECTION_STANDARD ) )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED, QString( "0" ) );
}

void CItemBaseDoor::Validate()
{
	if ( m_bEnabled ) CEditorItemBase::Validate();
	else m_fInvalidFlags = 0;
}
void CItemBaseDoor::RecomputeCollisionVoxels()
{
	if ( m_bEnabled ) CEditorItemBase::RecomputeCollisionVoxels();
	else SetTransformedCollisionVoxels( QVector<CEditorItemFactory::OccupiedVoxel>() );
}
void CItemBaseDoor::RecomputeConnectionPoints()
{
	if ( m_bEnabled ) CEditorItemBase::RecomputeConnectionPoints();
}
void CItemExitDoorBase::InvalidateTransforms()
{
	CEditorItemBase::InvalidateTransforms();
	m_bInvalidateSignagePoints = true;
}
void CItemExitDoorBase::OnWorldChanged()
{
	CEditorItemBase::OnWorldChanged();
	m_bInvalidateSignagePoints = true;
}
void CItemExitDoorBase::ConnectItemToConnectionPoint( CEditorItemBase *item, int group, int point )
{
	CEditorItemBase::ConnectItemToConnectionPoint( item, group, point );
	m_bInvalidateSignagePoints = true;
}
void CItemBaseDoor::RenderOpaque() { if ( m_bEnabled ) CEditorItemBase::RenderOpaque(); }
void CItemExitDoorBase::RenderOpaque()
{
	if ( !IsEnabled() ) return;
	bool open = GetPropertyValue( ITEM_PROPERTY_START_OPEN ) == "1" ||
		GetPropertyValue( ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED ) == "0";
	auto angles = m_ivAng + IntVector3D::ApproximateQVector3D_Round( m_vFacingOffset );
	GetViewport()->DrawDisplayListModel( GetModel( open ? 1 : 0 ), GetRenderColor(), GetPos(), angles, 9,
		m_ID, m_animation.current.sequence, m_animation.cycle );
	DrawExitSignage();
}

void CItemBaseDoor::Export( ExportLimitData_t &limits, QString *out )
{
	if ( m_bEnabled ) CEditorItemBase::Export( limits, out );
}

void CItemBaseDoor::ExportInstance( ExportLimitData_t &limits, QString *out, bool entrance )
{
	VMFEntityInstanceHeader( this, GetInstanceID(), m_pItemData->m_strTargetName, GetID(), limits, out );
	if ( !out ) return;
	*out += VMFEntityOrigin( this );
	*out += VMFEntityAngles( this );
	// The internal door pair link must not become an entity output.
	if ( !GetOutputs().Count() ) *out += VMFEntityOutputs( this );
	*out += VMFEntityProperties( this );
	*out += entrance ? "\t\"replace01\" \"$no_player_start " : "\t\"replace03\" \"$no_player_start ";
	*out += g_bIsDevPreview ? "0\"\n" : "1\"\n";
	*out += VMFEntityFooter();
}

void CItemExitDoorBase::Export( ExportLimitData_t &limits, QString *out )
{
	if ( !IsEnabled() || !m_pItemData->m_instances.Count() ) return;
	ExportInstance( limits, out, false );
	ExportDoorSignage( limits, out );
	VMFInstance( this, limits, out, GetFrameIndex() );
}
void CItemEntranceDoor::Export( ExportLimitData_t &limits, QString *out )
{
	if ( !IsEnabled() || !m_pItemData->m_instances.Count() ) return;
	ExportInstance( limits, out, true );
	VMFInstance( this, limits, out, GetFrameIndex() );
	VMFInstanceElevators( limits, out );
}
void CItemCoopEntranceDoor::Export( ExportLimitData_t &limits, QString *out )
{
	if ( !IsEnabled() ) return;
	CItemBaseDoor::Export( limits, out );
	VMFInstanceElevators( limits, out );
}

static void ExportElevatorInstances( CItemBaseDoor *door, ExportLimitData_t &limits, QString *out, bool coop )
{
	int count = door->m_pItemData->m_instances.Count();
	if ( !coop )
	{
		VMFEntityInstanceHeader( door, count - 3, QString(), 0, limits, out );
		if ( out )
		{
			*out += "\t\"fixup_style\" \"0\"\n\t\"origin\" \"-2000 2000 0\"\n\t\"replace01\" \"$no_player_start ";
			*out += g_bIsDevPreview ? "0\"\n" : "1\"\n";
			*out += VMFEntityFooter();
		}
	}
	VMFEntityInstanceHeader( door, count - 2, QString(), 0, limits, out );
	if ( out )
	{
		*out += "\t\"fixup_style\" \"0\"\n\t\"origin\" \"-2000 -2000 0\"\n";
		*out += VMFEntityFooter();
	}
	VMFEntityInstanceHeader( door, count - 1, QString(), 0, limits, out );
	if ( out )
	{
		*out += "\t\"fixup_style\" \"0\"\n\t\"replace01\" \"$arrival_video ???\"\n\t\"replace02\" \"$departure_video ???\"\n";
		*out += coop ? "\t\"origin\" \"-3000 -3000 0\"\n" : "\t\"origin\" \"-2500 -2500 0\"\n";
		*out += VMFEntityFooter();
	}
}
void CItemBaseDoor::VMFInstanceElevators( ExportLimitData_t &limits, QString *out )
{
	ExportElevatorInstances( this, limits, out, false );
}
void CItemCoopEntranceDoor::VMFInstanceElevators( ExportLimitData_t &limits, QString *out )
{
	ExportElevatorInstances( this, limits, out, true );
}

bool CItemExitDoorBase::IsConnectionReady()
{
	for ( int i = 0; i < m_Inputs.Count(); ++i )
		if ( m_Inputs[i]->GetType() == CONNECTION_STANDARD &&
			!static_cast<CEditorItemConnectionAntLine *>( m_Inputs[i] )->IsReady() ) return false;
	return true;
}

void CItemExitDoorBase::FindExitSignagePoints()
{
	if ( !m_bInvalidateSignagePoints || !IsConnectionReady() ) return;
	m_bInvalidateSignagePoints = false;
	for ( auto &sign : m_signs ) sign.m_nGroupID = -1;
	const auto &priorities = GetTransformedConnectionPriorities();
	QVector<const CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t *> available;
	for ( int p = 0; p < priorities.Count(); ++p )
	{
		const auto &points = priorities[p];
		for ( int i = 0; i < points.Count(); ++i )
		{
			if ( !IsConnectionPointAvailable( p, i ) ) continue;
			const auto &pt = points[i];
			const auto &start = pt.m_start;
			if ( start.m_planeSide == ORIENTATION_Z_POS || start.m_planeSide == ORIENTATION_Z_NEG ||
				pt.m_pConnectedItem || pt.m_nGroupID < 0 ) continue;
			if ( g_TestChamber.IsValidAntLinePosition( start.m_ivVoxelPos, start.m_planeSide, start.m_vPos ) )
				available.AddToTail( &pt );
		}
	}
	// Both signs must fit the same group. Prefer the lowest numbered group.
	for ( int i = 0; i < available.Count(); ++i )
	{
		const auto &first = *available[i];
		if ( m_signs[0].m_nGroupID >= 0 && first.m_nGroupID >= m_signs[0].m_nGroupID ) continue;
		for ( int j = i + 1; j < available.Count(); ++j )
			if ( available[j]->m_nGroupID == first.m_nGroupID )
			{
				m_signs[0] = first;
				m_signs[1] = *available[j];
				break;
			}
	}
}

namespace
{
	IntVector3D DoorNormal( Orientation_t plane )
	{
		static const IntVector3D normals[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
		return normals[plane];
	}

	QVector3D SignCenter( const CEditorItemFactory::ItemConnectionTransformedStartPoint_t &start )
	{
		auto pos = start.m_vPos;
		for ( int i = 0; i < 3; ++i ) pos.v[i] += ( start.m_vSignageOffset.v[i] - pos.v[i] ) * .5f;
		return pos;
	}

	const int texture2D = 0x44325854;
	void BeginSigns()
	{
		glPushMatrix();
		glEnable( texture2D );
		glLoadName( 0 );
		glColor4ub( 255, 255, 255, 255 );
	}

	void DrawSign( DoorSignage_t type, const QVector3D &pos, const IntVector3D &x, const IntVector3D &y, float radius )
	{
		glBindTexture( texture2D, GetAntLineTextureManager()->GetDoorSignageTexture( type ) );
		glBegin( 0x44415551, 1 );
		auto dx = x.ToQVector3D(), dy = y.ToQVector3D();
		for ( int i = 0; i < 4; ++i )
		{
			float u = i >= 2 ? 1.f : 0.f;
			float v = i == 0 || i == 3 ? 1.f : 0.f;
			glTexCoord2f( u, v );
			auto vertex = pos;
			for ( int k = 0; k < 3; ++k )
				vertex.v[k] += radius * ( ( u ? dx.v[k] : -dx.v[k] ) + ( v ? dy.v[k] : -dy.v[k] ) );
			glVertex3f( vertex.v[0], vertex.v[1], vertex.v[2] );
		}
		glEnd();
	}
}

void CItemExitDoorBase::ExportDoorSignage( ExportLimitData_t &limits, QString *out )
{
	FindExitSignagePoints();
	for ( int i = 0; i < 2; ++i )
	{
		if ( m_signs[i].m_nGroupID < 0 ) continue;
		const auto &start = m_signs[i].m_start;
		OverlayData_t overlay = {};
		overlay.m_strTargetName = QString( i ? "exitdoor_arrow" : "exitdoor_stickman" );
		overlay.m_strMaterial = GetAntLineTextureManager()->GetDoorSignageMaterial( DoorSignage_t( i ) );
		overlay.m_ivDimensions.Init( 32, 32, 0 );
		auto center = SignCenter( start );
		for ( float &value : center.v ) value *= 128;
		IntVector3D x, y;
		if ( i ) y = -start.m_ivDir;
		else GetXYonPlane( start.m_planeSide, x, y );
		VMFOverlay( overlay, IntVector3D::ApproximateQVector3D_Round( center ), DoorNormal( start.m_planeSide ),
			y, {{1,1}}, limits, out );
	}
}

void CItemExitDoorBase::DrawExitSignage()
{
	if ( !( GetViewport()->m_iEnabledGeometryTypes & 8 ) ) return;
	FindExitSignagePoints();
	BeginSigns();
	for ( int i = 0; i < 2; ++i )
	{
		if ( m_signs[i].m_nGroupID < 0 ) continue;
		const auto &start = m_signs[i].m_start;
		if ( !g_TestChamber.IsValidAntLinePosition( start.m_ivVoxelPos, start.m_planeSide, start.m_vPos ) ) continue;
		auto normal = DoorNormal( start.m_planeSide );
		IntVector3D x, y;
		if ( i )
		{
			y = -start.m_ivDir;
			x = IntVector3D::crossProduct( y, normal );
		}
		else GetXYonPlane( start.m_planeSide, x, y );
		auto center = SignCenter( start );
		auto n = normal.ToQVector3D();
		for ( int j = 0; j < 3; ++j ) center.v[j] += n.v[j] * .02f;
		DrawSign( DoorSignage_t( i ), center, x, y, .1125f );
	}
	glDisable( texture2D );
	glPopMatrix();
}

void CItemCoopExitDoor::DrawExitSignage()
{
	if ( !( GetViewport()->m_iEnabledGeometryTypes & 8 ) ) return;
	BeginSigns();
	IntVector3D x, y;
	GetXYonPlane( NormalSurface( m_ivUp ), x, y );
	auto center = m_ivVoxelPos.ToQVector3D();
	auto normal = m_ivUp.ToQVector3D(), forward = m_ivForward.ToQVector3D(), right = GetRight().ToQVector3D();
	for ( int i = 0; i < 3; ++i )
		center.v[i] += .5f - .48f * normal.v[i] + .625f * forward.v[i] - .125f * right.v[i];
	DrawSign( DOOR_SIGNAGE_COOP_ORANGE, center, x, y, .11875f );
	for ( int i = 0; i < 3; ++i ) center.v[i] += .25f * right.v[i];
	DrawSign( DOOR_SIGNAGE_COOP_BLUE, center, x, y, .11875f );
	glDisable( texture2D );
	glPopMatrix();
}

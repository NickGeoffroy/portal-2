#include "itemcubedropper.h"
#include "editoractions.h"
#include "tier1/strtools.h"

CItemCubeDropper::CItemCubeDropper() : m_pCube( nullptr ), m_bVisible( true ) {}
CItemCubeDropper::~CItemCubeDropper() = default;

void CItemCubeDropper::AddInput( CEditorItemConnection *connection, bool notify )
{
	CEditorItemBase::AddInput( connection, notify );
	if ( connection->GetType() == CONNECTION_BOX_DROPPER )
		m_pCube = connection->GetSender();
}

bool CItemCubeDropper::IsFullyFormed() const { return m_pCube != nullptr; }
CEditorItemBase *CItemCubeDropper::GetPartner() { return m_pCube; }

void CItemCubeDropper::Copy( const CEditorItemBase *from )
{
	CEditorItemBase::Copy( from );
	if ( m_pCube ) m_pCube->CopyItemData( static_cast<const CItemCubeDropper *>( from )->m_pCube );
}

void CItemCubeDropper::CopyItemData( const CEditorItemBase *from )
{
	CEditorItemBase::CopyItemData( from );
	const auto *dropper = static_cast<const CItemCubeDropper *>( from );
	m_bVisible = dropper->m_bVisible;
	m_bEnabled = dropper->m_bEnabled;
}

void CItemCubeDropper::SetValidPos( const IntVector3D &pos, const IntVector3D &normal )
{
	if ( normal != IntVector3D( 0, 0, -1 ) && GetViewport()->m_camera.cameraVertical < 0 &&
		m_selectState == SELECT_STATE_SOLE_SELECTION ) return;
	CEditorItemBase::SetValidPos( pos, normal );
}

void CItemCubeDropper::OnMoveStart()
{
	CEditorItemBase::OnMoveStart();
	GetViewport()->m_nForceBackfaceSurfaceRendering |= 1 << ORIENTATION_Z_NEG;
}

void CItemCubeDropper::OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
	const IntVector3D &, const QVector3D &, const IntVector3D & )
{
	if ( !m_pCube ) return;
	IntVector3D pos;
	g_TestChamber.PieceAcrossFrom( this, &pos, -1, true );
	auto *move = new CMoveObject( m_pCube, false );
	m_pCube->SetValidPos( pos, -m_ivUp );
	move->SetEndData();
	CActionFactory::Get()->AddAction( move );
}

void CItemCubeDropper::OnMoveEnd()
{
	CEditorItemBase::OnMoveEnd();
	GetViewport()->m_nForceBackfaceSurfaceRendering = 0;
}

void CItemCubeDropper::RenderOpaque() { if ( m_bVisible ) CEditorItemBase::RenderOpaque(); }
void CItemCubeDropper::RenderIcons() { if ( m_bVisible ) CEditorItemBase::RenderIcons(); }

void CItemCubeDropper::Validate()
{
	if ( m_bEnabled ) CEditorItemBase::Validate();
	else m_fInvalidFlags = 0;
}

void CItemCubeDropper::AnimationEvent( AnimationAction_t action )
{
	if ( action == ANIM_HIDE_AFTER_COMPLETE ) m_bVisible = false;
}

void CItemCubeDropper::CheckValidStartingState()
{
	int count = GetInputCountForType( CONNECTION_STANDARD );
	SetInvalidFlag( INVALID_NO_CONNECTIONS, false );
	if ( count == 0 && ( !( GetPropertyValue( ITEM_PROPERTY_AUTO_RESPAWN_CUBE ) == "1" ) ||
		!( GetPropertyValue( ITEM_PROPERTY_AUTO_DROP_CUBE ) == "1" ) ) )
		SetInvalidFlag( INVALID_NO_CONNECTIONS, true );
}

void CItemCubeDropper::LoadExtraData( CKeyValues *data )
{
	CEditorItemBase::LoadExtraData( data );
	m_bVisible = m_bEnabled = GetPropertyValue( ITEM_PROPERTY_DROPPER_ENABLED ) == "1";
	InvalidateTransforms();
}

static void ToggleAutoProperties( CEditorItemBase *item )
{
	const ItemPropertyType_t properties[] = { ITEM_PROPERTY_AUTO_DROP_CUBE, ITEM_PROPERTY_AUTO_RESPAWN_CUBE };
	for ( auto property : properties )
		item->SetPropertyValue( property, QString( item->GetPropertyValue( property ) == "1" ? "0" : "1" ), false );
}

void CItemCubeDropper::OnPreExport()
{
	ToggleAutoProperties( this );
	const bool sphere = V_atoi( GetPropertyValue( ITEM_PROPERTY_CUBE_TYPE ).Get() ) == 4;
	SetPropertyValue( ITEM_PROPERTY_DROPPER_FALL_STRAIGHT_DOWN, QString( sphere ? "0" : "1" ), false );
}

void CItemCubeDropper::OnPostExport() { ToggleAutoProperties( this ); }

void CItemCubeDropper::Export( ExportLimitData_t &limits, QString *out )
{
	if ( !m_bEnabled ) return;
	const int type = V_atoi( GetPropertyValue( ITEM_PROPERTY_CUBE_TYPE ).Get() );
	const int instanceType = type == 4 ? 6 : ( type >= 0 && type <= 3 ? type : 0 );
	QString value;
	value.Format( "%d", instanceType );
	SetPropertyValue( ITEM_PROPERTY_CUBE_TYPE, value, false );
	VMFInstanceDefault( this, limits, out, 0 );
	value.Format( "%d", type );
	SetPropertyValue( ITEM_PROPERTY_CUBE_TYPE, value, false );
}

void CItemCubeDropper::OnPropertyChanged( ItemPropertyType_t property, const QString &, const QString &value )
{
	if ( property == ITEM_PROPERTY_DROPPER_ENABLED )
	{
		m_bEnabled = value == "1";
		g_ItemManager.EmitSound( m_bEnabled ? SOUND_DROPPER_ENABLED : SOUND_DROPPER_DISABLED );
		int sequence = GetSequenceFromAnimation( m_bEnabled ? ANIM_REAPPEAR : ANIM_DISAPPEAR );
		m_animation.queue.Purge();
		m_animation.Start( { sequence, this, m_bEnabled ? nullptr : &CEditorItemBase::AnimationEvent, ANIM_HIDE_AFTER_COMPLETE } );
		if ( m_bEnabled ) m_bVisible = true;
		DeleteAllConnectionsOfType( CONNECTION_STANDARD );
		InvalidateTransforms();
	}
	const bool notify = property == ITEM_PROPERTY_DROPPER_ENABLED || property == ITEM_PROPERTY_CUBE_TYPE;
	if ( !notify && property != ITEM_PROPERTY_AUTO_DROP_CUBE && property != ITEM_PROPERTY_AUTO_RESPAWN_CUBE ) return;
	if ( m_pCube && !( m_pCube->GetPropertyValue( property ) == value ) )
		m_pCube->SetPropertyValue( property, value, notify );
}

void CItemCubeDropper::CreateSubItems()
{
	IntVector3D pos;
	g_TestChamber.PieceAcrossFrom( this, &pos, 0, false );
	auto *cube = g_ItemManager.CreateItem( QString( "ITEM_CUBE" ), pos, IntVector3D() );
	if ( !cube ) return;
	if ( pos == GetVoxelPos() )
	{
		g_TestChamber.PieceAcrossFrom( cube, &pos, -1, false );
		SetValidPos( pos, GetUp() );
	}
	auto *connection = g_ItemManager.CreateConnection( cube, this, CONNECTION_BOX_DROPPER, false, true );
	cube->SetPropertyValue( ITEM_PROPERTY_CUBE_TYPE, GetPropertyValue( ITEM_PROPERTY_CUBE_TYPE ), true );
	auto *added = new CAddObject( true, cube );
	auto *placed = new CPlaceConnection( connection, true );
	CActionFactory::Get()->AddAction( added );
	CActionFactory::Get()->AddAction( placed );
	cube->Validate();
	const ItemPropertyType_t properties[] = { ITEM_PROPERTY_AUTO_DROP_CUBE, ITEM_PROPERTY_AUTO_RESPAWN_CUBE,
		ITEM_PROPERTY_DROPPER_ENABLED };
	for ( auto property : properties )
		cube->SetPropertyValue( property, GetPropertyValue( property ), property == ITEM_PROPERTY_DROPPER_ENABLED );
}

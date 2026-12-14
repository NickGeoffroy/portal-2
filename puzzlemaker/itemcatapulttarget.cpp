#include "itemcatapulttarget.h"
#include "editoractions.h"

CItemCatapultTarget::CItemCatapultTarget() : m_pCatapult( nullptr ) {}
CItemCatapultTarget::~CItemCatapultTarget() = default;

void CItemCatapultTarget::AddInput( CEditorItemConnection *connection, bool notify )
{
	if ( connection->GetType() == CONNECTION_CATAPULT_TARGET )
		m_pCatapult = static_cast<CItemCatapult *>( connection->GetSender() );
	CEditorItemBase::AddInput( connection, notify );
}

bool CItemCatapultTarget::IsFullyFormed() const { return m_pCatapult != nullptr; }
CEditorItemBase *CItemCatapultTarget::GetPartner() { return m_pCatapult; }

void CItemCatapultTarget::OnDeleted()
{
	CEditorItemBase::OnDeleted();
	if ( m_pCatapult )
		CActionFactory::Get()->AddAction( new CAddObject( false, m_pCatapult ) );
}

void CItemCatapultTarget::OnMoveStart()
{
	CEditorItemBase::OnMoveStart();
	if ( m_pCatapult )
		m_pCatapult->m_flPreviousCatapultHeight = m_pCatapult->m_flCatapultHeight;
}

void CItemCatapultTarget::OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
	const IntVector3D &, const QVector3D &, const IntVector3D & )
{
	if ( m_pCatapult )
		m_pCatapult->AdjustCatapultWithHeight( nullptr );
}

void CItemCatapultTarget::OnMoveEnd()
{
	CEditorItemBase::OnMoveEnd();
	if ( !m_pCatapult ) return;
	const bool vertical = GetUp().z() != 0 &&
		( ( GetUp().z() == m_pCatapult->GetUp().z() && GetVoxelPos() == m_pCatapult->GetVoxelPos() ) ||
			IsSurfaceOppositeToItem( GetVoxelPos(), GetUp(), m_pCatapult ) );
	SetPropertyValue( ITEM_PROPERTY_VERTICAL_ALIGNMENT, QString( vertical ? "1" : "0" ), true );
	CActionFactory::Get()->AddAction( new CAdjustCatapultHeight( m_pCatapult,
		m_pCatapult->m_flPreviousCatapultHeight, m_pCatapult->m_flCatapultHeight ) );
}

void CItemCatapultTarget::OnPropertyChanged( ItemPropertyType_t property, const QString &, const QString &value )
{
	if ( property != ITEM_PROPERTY_VERTICAL_ALIGNMENT || !m_pCatapult ) return;
	if ( value == "1" )
		m_pCatapult->MoveTarget();
	m_pCatapult->SetPropertyValue( property, value, false );
}

void CItemCatapultTarget::Validate()
{
	CEditorItemBase::Validate();
	SetInvalidFlag( INVALID_SUBMERGED_IN_GOO, false );
	if ( !m_pCatapult ) return;
	SetInvalidFlag( INVALID_POSITION_NOT_ALLIGNED, m_pCatapult->GetUp().z() == -1 &&
		!IsSurfaceOppositeToItem( GetVoxelPos(), GetUp(), m_pCatapult ) );
	SetInvalidFlag( INVALID_POSITION, GetInvalidFlag( INVALID_POSITION ) ||
		( GetUp().z() == 0 && GetUp() == m_pCatapult->GetUp() ) );
}

void CItemCatapultTarget::Export( ExportLimitData_t &limits, QString *out )
{
	if ( m_pCatapult && GetPropertyValue( ITEM_PROPERTY_VERTICAL_ALIGNMENT ) == "1" && GetUp().z() == -1 )
	{
		const float start = GetCenterOnPlane( m_pCatapult->GetVoxelPos(), m_pCatapult->GetUp() ).v[2];
		const float end = GetCenterOnPlane( GetVoxelPos(), GetUp() ).v[2];
		const float handle = m_pCatapult->GetCatapultHandlePosition().v[2];
		if ( end - start > handle - start ) return;
	}
	CEditorItemBase::Export( limits, out );
}

void CItemCatapultTarget::CreateCatapult()
{
	delete m_pCatapult;
	m_pCatapult = static_cast<CItemCatapult *>( g_ItemManager.CreateItem(
		QString( "ITEM_CATAPULT" ), m_ivVoxelPos, IntVector3D( 0, 0, 0 ) ) );
	if ( !m_pCatapult ) return;

	CAddObject *added = new CAddObject( true, m_pCatapult );
	CEditorItemConnection *connection = g_ItemManager.CreateConnection(
		m_pCatapult, this, CONNECTION_CATAPULT_TARGET, false, true );
	CPlaceConnection *placed = new CPlaceConnection( connection, true );
	CActionFactory::Get()->AddAction( added );
	CActionFactory::Get()->AddAction( placed );
	g_ItemManager.SetSelectedItem( m_pCatapult );
	g_nOpState = VWPT_PRESS_PIECE_LOCK;
}

void CItemCatapultTarget::CopyItemData( const CEditorItemBase *from )
{
	CEditorItemBase::CopyItemData( from );
	CreateCatapult();
	if ( !m_pCatapult ) return;
	m_pCatapult->SetVoxelPos( m_ivVoxelPos );
	m_pCatapult->SetAngles( m_ivAng );
	m_pCatapult->InvalidateTransforms();
	const CItemCatapult *source = static_cast<const CItemCatapultTarget *>( from )->m_pCatapult;
	if ( source )
		m_pCatapult->m_flCatapultHeight = source->m_flCatapultHeight;
}

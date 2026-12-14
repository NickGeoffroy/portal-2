#include "itempaintdropper.h"
#include "editoractions.h"

void VectorAngles( const IntVector3D &, const IntVector3D &, IntVector3D & );

CItemPaintSplat::CItemPaintSplat() : m_pDropper( nullptr ),
	m_ivPreviousDropperPos( 0, 0, 0 ), m_ivPreviousDropperUp( 0, 0, 1 ) {}
CItemPaintSplat::~CItemPaintSplat() = default;
bool CItemPaintSplat::IsFullyFormed() const { return m_pDropper != nullptr; }
CEditorItemBase *CItemPaintSplat::GetPartner() { return m_pDropper; }

void CItemPaintSplat::Copy( const CEditorItemBase *from )
{
	CEditorItemBase::Copy( from );
	auto *source = static_cast<const CItemPaintSplat *>( from );
	if ( m_pDropper && source->m_pDropper ) m_pDropper->CopyItemData( source->m_pDropper );
}

void CItemPaintSplat::CopyItemData( const CEditorItemBase *from )
{
	CEditorItemBase::CopyItemData( from );
	RememberDropper();
}

void CItemPaintSplat::CreateSubItems()
{
	IntVector3D pos, angles;
	g_TestChamber.PieceAcrossFrom( this, &pos, 32, false );
	VectorAngles( GetForward(), -GetUp(), angles );
	m_pDropper = static_cast<CItemPaintDropper *>( g_ItemManager.CreateItem( QString( "ITEM_DROPPER_PAINT" ), pos, angles ) );
	if ( !m_pDropper ) return;
	auto *connection = g_ItemManager.CreateConnection( this, m_pDropper, CONNECTION_PAINT_DROPPER, false, true );
	if ( pos == GetVoxelPos() )
	{
		g_TestChamber.PieceAcrossFrom( m_pDropper, &pos, 32, false );
		SetValidPos( pos, GetUp() );
	}
	auto *added = new CAddObject( true, m_pDropper );
	auto *placed = new CPlaceConnection( connection, true );
	CActionFactory::Get()->AddAction( added );
	CActionFactory::Get()->AddAction( placed );
	m_pDropper->Validate();
	if ( !m_ivUp.z() ) SetPropertyValue( ITEM_PROPERTY_DROPPER_ENABLED, QString( "0" ), true );
}

void CItemPaintSplat::AddOutput( CEditorItemConnection *c )
{
	CEditorItemBase::AddOutput( c );
	if ( c->GetType() == CONNECTION_PAINT_DROPPER )
	{
		m_pDropper = static_cast<CItemPaintDropper *>( c->GetReceiver() );
		RememberDropper();
	}
}

void CItemPaintSplat::OnDeleted()
{
	CEditorItemBase::OnDeleted();
	if ( !m_pDropper ) return;
	m_pDropper->m_bEnabled = false;
	m_pDropper->DeleteAllConnectionsOfType( CONNECTION_STANDARD );
	CActionFactory::Get()->AddAction( new CAddObject( false, m_pDropper ) );
}

void CItemPaintSplat::OnUnDeleted()
{
	CEditorItemBase::OnUnDeleted();
	if ( m_pDropper ) m_pDropper->m_bEnabled = GetPropertyValue( ITEM_PROPERTY_DROPPER_ENABLED ) == "1";
}

void CItemPaintSplat::OnPropertyChanged( ItemPropertyType_t property, const QString &, const QString &value )
{
	if ( m_pDropper && !( m_pDropper->GetPropertyValue( property ) == value ) )
		m_pDropper->SetPropertyValue( property, value, true );
}

void CItemPaintSplat::RememberDropper()
{
	if ( !m_pDropper ) return;
	m_ivPreviousDropperPos = m_pDropper->GetVoxelPos();
	m_ivPreviousDropperUp = m_pDropper->GetUp();
}

void CItemPaintSplat::OnMoveStart() { CEditorItemBase::OnMoveStart(); RememberDropper(); }
void CItemPaintSplat::OnMoveEnd() { CEditorItemBase::OnMoveEnd(); RememberDropper(); }
void CItemPaintSplat::OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
	const IntVector3D &, const QVector3D &, const IntVector3D & )
{
	if ( m_pDropper && m_pDropper->m_bEnabled ) m_pDropper->RecomputeBlobSpeed();
}

void CItemPaintSplat::OnWorldChanged()
{
	CEditorItemBase::OnWorldChanged();
	if ( !m_pDropper || !m_pDropper->m_bEnabled ) return;
	m_pDropper->RecomputeBlobSpeed();
	RememberDropper();
}

bool CItemPaintSplat::IsSurfaceInValidWallPaintDropperRange( const IntVector3D &pos, const IntVector3D &normal )
{
	const auto &up = m_ivPreviousDropperUp;
	if ( !m_pDropper || !m_pDropper->m_bEnabled || up.z() ) return false;
	auto start = GetCenterOnPlane( m_ivPreviousDropperPos, up );
	auto end = GetCenterOnPlane( pos, normal );
	float x = end.v[0] - start.v[0], y = end.v[1] - start.v[1];
	return end.v[2] < start.v[2] && x * up.x() + y * up.y() > 1 && x * up.y() == y * up.x();
}

bool CItemPaintSplat::ShouldHighlightValidPlacementSurface( const IntVector3D &pos, const IntVector3D &normal )
{
	return IsSurfaceInValidWallPaintDropperRange( pos, normal );
}

void CItemPaintSplat::GetPredictedDropperPosition( IntVector3D &pos, IntVector3D &normal )
{
	bool dragging = g_nOpState == VWPT_PRESS_PIECE || g_nOpState == VWPT_PRESS_PIECE_LOCK;
	if ( dragging && IsSurfaceInValidWallPaintDropperRange( m_ivVoxelPos, m_ivUp ) )
	{
		pos = m_ivPreviousDropperPos;
		normal = m_ivPreviousDropperUp;
	}
	else if ( dragging && m_ivUp.z() )
	{
		g_TestChamber.PieceAcrossFrom( this, &pos, 0, false );
		normal = -m_ivUp;
	}
	else
	{
		pos = m_pDropper->GetVoxelPos();
		normal = m_pDropper->GetUp();
	}
}

void CItemPaintSplat::MoveDropper()
{
	auto *move = new CMoveObject( m_pDropper, false );
	IntVector3D pos, normal;
	GetPredictedDropperPosition( pos, normal );
	m_pDropper->SetValidPos( pos, normal );
	move->SetEndData();
	CActionFactory::Get()->AddAction( move );
}

void CItemPaintSplat::SetGroupValidPos( const IntVector3D &pos, const IntVector3D &normal )
{
	SetValidPos( pos, normal );
	if ( !m_pDropper ) return;
	m_pDropper->m_ivPreviousSplatPos = m_ivVoxelPos;
	m_pDropper->m_ivPreviousSplatUp = m_ivUp;
	MoveDropper();
	m_pDropper->Validate();
	m_pDropper->RecomputeBlobSpeed();
}

void CItemPaintSplat::Validate()
{
	ValidateVoxelPlacement();
	SetInvalidFlag( INVALID_POSITION_NOT_ALLIGNED, m_pDropper && m_pDropper->m_bEnabled && !m_ivUp.z() &&
		!IsSurfaceInValidWallPaintDropperRange( m_ivVoxelPos, m_ivUp ) );
}

void CItemPaintSplat::RecomputeCollisionVoxels()
{
	QVector<CEditorItemFactory::OccupiedVoxel> voxels;
	TransformCollisionVoxelStandard( voxels );
	for ( int i = 0; i < voxels.Count(); ++i )
		voxels[i].m_fCollisionFlags = voxels[i].m_fCollisionTypeFlags = 0;
	SetTransformedCollisionVoxels( voxels );
}

void CItemPaintSplat::RenderOpaque()
{
	GetViewport()->DrawDisplayListModel( GetModel( 0 ), GetRenderColor(), GetPos(), m_ivAng, 9, m_ID, 0, 0.f );
}

void CItemPaintSplat::OnPreExport() { SetPaintExportType( this ); }

void CItemPaintSplat::Export( ExportLimitData_t &limits, QString *out )
{
	if ( m_pDropper && !m_pDropper->m_bEnabled ) VMFInstanceDefault( this, limits, out, 0 );
}

#include "itembarrier.h"
#include "platformpicking.h"

CItemBarrierExtent::CItemBarrierExtent() : m_pAnchor( nullptr ) {}
CItemBarrierExtent::~CItemBarrierExtent() = default;
bool CItemBarrierExtent::IsFullyFormed() const { return m_pAnchor != nullptr; }

void CItemBarrierExtent::AddInput( CEditorItemConnection *c, bool loading )
{
	CEditorItemBase::AddInput( c, loading );
	if ( c->GetType() == CONNECTION_BARRIER_ANCHOR_TO_EXTENT )
		m_pAnchor = static_cast<CItemBarrierAnchor *>( c->GetSender() );
}

static void CenterCarat( CEditorItemBase *item )
{
	auto side = NormalSurface( item->GetUp() );
	g_TestChamber.MoveCarat( item->GetVoxelPos(), side, item->GetVoxelPos(), side );
}

void CItemBarrierExtent::OnMoveStart() { CenterCarat( this ); }

void CItemBarrierExtent::OnMoved( const IntVector3D &a, const QVector3D &b, const IntVector3D &c,
	const IntVector3D &d, const QVector3D &e, const IntVector3D &f )
{
	CEditorItemBase::OnMoved( a, b, c, d, e, f );
	g_ItemManager.m_bWorldChanged = true;
}

void CItemBarrierExtent::OnMoveEnd()
{
	CEditorItemBase::OnMoveEnd();
	if ( !m_pAnchor ) return;
	g_ItemManager.SetSelectedItem( m_pAnchor );
	CenterCarat( m_pAnchor );
}

void CItemBarrierExtent::SetValidPos( const IntVector3D &target, const IntVector3D & )
{
	if ( !m_pAnchor ) return;
	auto delta = target - m_pAnchor->GetVoxelPos();
	if ( IntVector3D::dotProduct( delta, m_ivUp ) || IntVector3D::dotProduct( delta, GetRight() ) ||
		IntVector3D::dotProduct( delta, m_ivForward ) < 0 ) return;
	m_ivVoxelPos = target;
}

void CItemBarrierExtent::OnUpdate()
{
	SetInvalidFlag( INVALID_POSITION, false );
	SetInvalidFlag( INVALID_SUBMERGED_IN_GOO, false );
}

void CItemBarrierExtent::RenderModel()
{
	if ( !m_pAnchor || ( m_selectState != SELECT_STATE_SOLE_SELECTION &&
		m_pAnchor->GetSelectState() != SELECT_STATE_SOLE_SELECTION ) ) return;
	auto pos = GetPos(), forward = m_ivForward.ToQVector3D(), up = m_ivUp.ToQVector3D();
	for ( int i = 0; i < 3; ++i ) pos.v[i] -= .25f * ( forward.v[i] + up.v[i] );
	IntVector3D angles;
	VectorAngles( -m_ivForward, m_ivUp, angles );
	QColor color{ ( unsigned( GetRenderAlphaForItem( this ) ) << 24 ) | 0xffffffu };
	GetViewport()->DrawDisplayListModel( GetModel( 0 ), color, pos, angles, 12, m_ID, 0, 0.f );
}

void CItemBarrierExtent::RenderOpaque()
{
	if ( GetViewport()->m_iEnabledGeometryTypes & 32 ) RenderModel();
}
void CItemBarrierExtent::RenderTranslucent() { RenderModel(); }
void CItemBarrierExtent::RenderGhost() { RenderModel(); }

void CItemBarrierExtent::RenderPickingHelpers()
{
	if ( m_selectState != SELECT_STATE_SOLE_SELECTION || !m_pAnchor ||
		( g_nOpState != VWPT_PRESS_PIECE && g_nOpState != VWPT_PRESS_PIECE_LOCK ) ) return;
	DrawPlatformPickingRegions( m_ivVoxelPos, m_ivUp, m_ivForward, m_pAnchor->GetLocalPos(), .25f );
}

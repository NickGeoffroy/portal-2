#include "itemrailplatform.h"
#include "editoractions.h"
#include "platformpicking.h"

CItemRailPlatformExtent::CItemRailPlatformExtent() : m_pPlatform( nullptr ), m_bEnd( false ) {}
CItemRailPlatformExtent::~CItemRailPlatformExtent() = default;
bool CItemRailPlatformExtent::IsFullyFormed() const { return m_pPlatform != nullptr; }

void CItemRailPlatformExtent::AddInput( CEditorItemConnection *c, bool loading )
{
	CEditorItemBase::AddInput( c, loading );
	if ( c->GetType() == CONNECTION_BARRIER_ANCHOR_TO_EXTENT )
		m_pPlatform = static_cast<CItemRailPlatform *>( c->GetSender() );
}

static void CenterCarat( CEditorItemBase *item )
{
	auto side = NormalSurface( item->GetUp() );
	g_TestChamber.MoveCarat( item->GetVoxelPos(), side, item->GetVoxelPos(), side );
}

void CItemRailPlatformExtent::OnMoveStart() { CenterCarat( this ); }

void CItemRailPlatformExtent::OnMoved( const IntVector3D &a, const QVector3D &b, const IntVector3D &c,
	const IntVector3D &d, const QVector3D &e, const IntVector3D &f )
{
	CEditorItemBase::OnMoved( a, b, c, d, e, f );
	if ( m_pPlatform ) m_pPlatform->InvalidateTransforms();
}

void CItemRailPlatformExtent::OnMoveEnd()
{
	if ( !m_pPlatform ) return;
	g_ItemManager.SetSelectedItem( m_pPlatform );
	CenterCarat( m_pPlatform );
}

bool CItemRailPlatformExtent::InvalidVoxel( const IntVector3D &pos ) const
{
	return g_TestChamber.IsSolid( pos ) || !g_TestChamber.IsSolid( pos - m_ivUp );
}

void CItemRailPlatformExtent::SetValidPos( const IntVector3D &target, const IntVector3D & )
{
	if ( !m_pPlatform ) return;
	auto base = m_pPlatform->GetVoxelPos();
	auto step = target - base;
	if ( IntVector3D::dotProduct( step, m_ivUp ) ||
		IntVector3D::dotProduct( step, m_ivForward ) < 0 || IntVector3D::dotProduct( step, GetRight() ) ) return;
	auto valid = base;
	// Stop at the first obstruction even when the mouse skips intervening cells.
	if ( !step.isNull() )
	{
		step.normalizeInPlace();
		auto pos = base;
		for ( int i = 0; i < CVoxelTestChamber::ChamberSize; ++i, pos += step )
		{
			if ( InvalidVoxel( pos ) ) break;
			valid = pos;
			if ( pos == target ) break;
		}
	}
	m_ivVoxelPos = valid;
}

void CItemRailPlatformExtent::OnWorldChanged()
{
	CEditorItemBase::OnWorldChanged();
	if ( CActionFactory::Get()->m_bIgnoreNewActions ) return;
	auto *move = new CMoveObject( this, true );
	auto pos = m_ivVoxelPos;
	SetValidPos( pos, IntVector3D() );
	move->SetEndData();
	CActionFactory::Get()->AddAction( move );
}

void CItemRailPlatformExtent::Validate()
{
	CEditorItemBase::Validate();
	SetInvalidFlag( INVALID_POSITION, false );
	SetInvalidFlag( INVALID_SUBMERGED_IN_GOO, false );
}

void CItemRailPlatformExtent::RenderModel()
{
	if ( !m_pPlatform || !m_pPlatform->AnyPartOfPlatformSelected() ) return;
	auto axis = m_pPlatform->GetExtendedAxis();
	int direction = IntVector3D::dotProduct( axis, m_ivForward );
	if ( !axis.isNull() && ( direction == 0 || ( direction < 0 &&
		m_pPlatform->GetPropertyValue( ITEM_PROPERTY_RAIL_OSCILLATE ) == "0" ) ) ) return;

	bool atBase = m_ivVoxelPos == m_pPlatform->GetVoxelPos();
	if ( atBase && g_TestChamber.IsSolid( m_ivVoxelPos + m_ivForward ) ) return;
	auto pos = GetPos(), forward = m_ivForward.ToQVector3D();
	if ( !atBase )
		for ( int i = 0; i < 3; ++i ) pos.v[i] -= .5f * forward.v[i];
	IntVector3D angles;
	VectorAngles( -m_ivForward, m_ivUp, angles );
	QColor color{ ( unsigned( GetRenderAlphaForItem( this ) ) << 24 ) | 0xffffffu };
	GetViewport()->DrawDisplayListModel( GetModel( 0 ), color, pos, angles, 12, m_ID, 0, 0.f );
}

void CItemRailPlatformExtent::RenderOpaque()
{
	if ( GetViewport()->m_iEnabledGeometryTypes & 32 ) RenderModel();
}
void CItemRailPlatformExtent::RenderTranslucent() { RenderModel(); }
void CItemRailPlatformExtent::RenderGhost() { RenderModel(); }

void CItemRailPlatformExtent::RenderPickingHelpers()
{
	if ( m_selectState != SELECT_STATE_SOLE_SELECTION || !m_pPlatform ||
		( g_nOpState != VWPT_PRESS_PIECE && g_nOpState != VWPT_PRESS_PIECE_LOCK ) ) return;
	DrawPlatformPickingRegions( m_ivVoxelPos, m_ivUp, m_ivForward, m_pPlatform->GetLocalPos(), .25f );
}

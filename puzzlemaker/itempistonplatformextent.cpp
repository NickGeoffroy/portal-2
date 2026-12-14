#include "itempistonplatform.h"
#include "editoractions.h"
#include "platformpicking.h"
#include "tier1/KeyValues.h"

const float g_flPlatformHandleOffset = -.2f;

CItemPistonPlatformExtent::CItemPistonPlatformExtent() : m_pPlatform( nullptr ), m_bEnd( false ) {}
CItemPistonPlatformExtent::~CItemPistonPlatformExtent() = default;
bool CItemPistonPlatformExtent::IsFullyFormed() const { return m_pPlatform != nullptr; }

void CItemPistonPlatformExtent::AddInput( CEditorItemConnection *c, bool loading )
{
	CEditorItemBase::AddInput( c, loading );
	if ( c->GetType() == CONNECTION_BARRIER_ANCHOR_TO_EXTENT )
		m_pPlatform = static_cast<CItemPistonPlatform *>( c->GetSender() );
}

static void CenterCarat( CEditorItemBase *item )
{
	auto side = NormalSurface( item->GetUp() );
	g_TestChamber.MoveCarat( item->GetVoxelPos(), side, item->GetVoxelPos(), side );
}

void CItemPistonPlatformExtent::OnMoveStart() { CenterCarat( this ); }

void CItemPistonPlatformExtent::OnMoved( const IntVector3D &a, const QVector3D &b, const IntVector3D &c,
	const IntVector3D &d, const QVector3D &e, const IntVector3D &f )
{
	CEditorItemBase::OnMoved( a, b, c, d, e, f );
	if ( m_pPlatform ) m_pPlatform->InvalidateTransforms();
}

void CItemPistonPlatformExtent::OnMoveEnd()
{
	if ( !m_pPlatform ) return;
	g_ItemManager.SetSelectedItem( m_pPlatform );
	CenterCarat( m_pPlatform );
}

bool CItemPistonPlatformExtent::InvalidVoxel( IntVector3D pos ) const
{
	int distance = IntVector3D::dotProduct( pos - m_pPlatform->GetVoxelPos(), m_ivUp );
	return g_TestChamber.IsSolid( pos ) || ( m_bEnd && g_TestChamber.IsSolid( pos + m_ivUp ) ) ||
		distance > ( m_bEnd ? 3 : 4 );
}

void CItemPistonPlatformExtent::SetValidPos( const IntVector3D &target, const IntVector3D & )
{
	if ( !m_pPlatform ) return;
	auto base = m_pPlatform->GetVoxelPos();
	auto step = target - base;
	if ( IntVector3D::dotProduct( step, m_ivForward ) || IntVector3D::dotProduct( step, GetRight() ) ) return;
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

void CItemPistonPlatformExtent::OnWorldChanged()
{
	CEditorItemBase::OnWorldChanged();
	if ( CActionFactory::Get()->m_bIgnoreNewActions ) return;
	auto *move = new CMoveObject( this, true );
	auto pos = m_ivVoxelPos;
	SetValidPos( pos, IntVector3D() );
	move->SetEndData();
	CActionFactory::Get()->AddAction( move );
}

void CItemPistonPlatformExtent::Validate()
{
	CEditorItemBase::Validate();
	SetInvalidFlag( INVALID_POSITION, false );
	SetInvalidFlag( INVALID_SUBMERGED_IN_GOO, false );
}

void CItemPistonPlatformExtent::SaveExtraData( CKeyValues *data ) const
{
	CEditorItemBase::SaveExtraData( data );
	reinterpret_cast<KeyValues *>( data )->SetInt( "EndHandle", m_bEnd );
}

void CItemPistonPlatformExtent::LoadExtraData( CKeyValues *data )
{
	CEditorItemBase::LoadExtraData( data );
	m_bEnd = reinterpret_cast<KeyValues *>( data )->GetInt( "EndHandle", 0 ) != 0;
}

void CItemPistonPlatformExtent::RenderModel()
{
	if ( !m_pPlatform || !m_pPlatform->AnyPartOfPlatformSelected() ) return;
	bool descending = m_pPlatform->IsEndBelowStart();
	auto pos = m_ivVoxelPos.ToQVector3D(), up = m_ivUp.ToQVector3D();
	auto right = GetRight().ToQVector3D(), forward = m_ivForward.ToQVector3D();
	float height = m_bEnd ? ( descending ? -.75f : .75f ) : g_flPlatformHandleOffset;
	for ( int i = 0; i < 3; ++i )
	{
		pos.v[i] += m_vecLocalPos.v[i];
		if ( descending ) pos.v[i] += ( forward.v[i] + right.v[i] ) * .25f;
		pos.v[i] += height * up.v[i];
	}
	IntVector3D angles = m_ivAng;
	if ( m_bEnd ) VectorAngles( m_ivForward, descending ? -m_ivUp : m_ivUp, angles );
	QColor color{ ( unsigned( GetRenderAlphaForItem( this ) ) << 24 ) | 0xffffffu };
	GetViewport()->DrawDisplayListModel( GetModel( m_bEnd ? 1 : 0 ), color, pos, angles, 12, m_ID, 0, 0.f );
}

void CItemPistonPlatformExtent::RenderOpaque()
{
	if ( GetViewport()->m_iEnabledGeometryTypes & 32 ) RenderModel();
}
void CItemPistonPlatformExtent::RenderTranslucent() { RenderModel(); }
void CItemPistonPlatformExtent::RenderGhost() { RenderModel(); }

void CItemPistonPlatformExtent::RenderPickingHelpers()
{
	if ( m_selectState != SELECT_STATE_SOLE_SELECTION || !m_pPlatform ||
		( g_nOpState != VWPT_PRESS_PIECE && g_nOpState != VWPT_PRESS_PIECE_LOCK ) ) return;
	float shift = m_bEnd && !m_pPlatform->IsEndBelowStart() ? .25f : -.25f;
	DrawPlatformPickingRegions( m_ivVoxelPos, m_ivUp, m_ivUp, m_pPlatform->GetLocalPos(), shift );
}

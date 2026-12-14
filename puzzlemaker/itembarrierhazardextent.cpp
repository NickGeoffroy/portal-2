#include "itembarrierhazard.h"
#include "barrierhelpers.h"
#include "editoractions.h"
#include "platformpicking.h"

CItemBarrierHazardExtent::CItemBarrierHazardExtent() : m_pHazard( nullptr ), m_vRenderPos{} {}
CItemBarrierHazardExtent::~CItemBarrierHazardExtent() = default;
bool CItemBarrierHazardExtent::IsFullyFormed() const { return m_pHazard != nullptr; }

void CItemBarrierHazardExtent::AddInput( CEditorItemConnection *c, bool loading )
{
	CEditorItemBase::AddInput( c, loading );
	if ( c->GetType() == CONNECTION_BARRIER_ANCHOR_TO_EXTENT )
		m_pHazard = static_cast<CItemBarrierHazard *>( c->GetSender() );
	UpdateRenderPos();
}

static void CenterCarat( CEditorItemBase *item )
{
	auto side = NormalSurface( item->GetUp() );
	g_TestChamber.MoveCarat( item->GetVoxelPos(), side, item->GetVoxelPos(), side );
}

void CItemBarrierHazardExtent::OnMoveStart() { CenterCarat( this ); }

void CItemBarrierHazardExtent::OnMoved( const IntVector3D &a, const QVector3D &b, const IntVector3D &c,
	const IntVector3D &d, const QVector3D &e, const IntVector3D &f )
{
	CEditorItemBase::OnMoved( a, b, c, d, e, f );
	if ( m_pHazard ) m_pHazard->InvalidateTransforms();
	UpdateRenderPos();
}

void CItemBarrierHazardExtent::OnMoveEnd()
{
	if ( !m_pHazard ) return;
	g_ItemManager.SetSelectedItem( m_pHazard );
	CenterCarat( m_pHazard );
}

void CItemBarrierHazardExtent::SetValidPos( const IntVector3D &target, const IntVector3D & )
{
	if ( !m_pHazard ) return;
	const auto origin = m_pHazard->GetVoxelPos();
	auto pos = origin;
	auto step = IntVector3D::dotProduct( target - pos, m_ivForward ) > 0 ? m_ivForward : -m_ivForward;
	for ( int i = 0; i < CVoxelTestChamber::ChamberSize && IntVector3D::dotProduct( target - pos, m_ivForward ); ++i )
		if ( !GetPosInAdjacentLine( pos, step, GetRight(), pos ) ) break;

	if ( m_selectState == SELECT_STATE_SOLE_SELECTION &&
		( g_nOpState == VWPT_PRESS_PIECE || g_nOpState == VWPT_PRESS_PIECE_LOCK ) &&
		( IntVector3D::dotProduct( pos - origin, m_pHazard->GetForward() ) ||
		  IntVector3D::dotProduct( pos - origin, m_ivForward ) < 0 ) ) return;
	m_ivVoxelPos += Scale( m_ivForward, IntVector3D::dotProduct( pos - m_ivVoxelPos, m_ivForward ) );
	m_pHazard->InvalidateTransforms();
}

void CItemBarrierHazardExtent::OnWorldChanged()
{
	CEditorItemBase::OnWorldChanged();
	UpdateRenderPos();
	auto *move = new CMoveObject( this, true );
	move->SetStartData();
	SetValidPos( m_ivVoxelPos, {} );
	move->SetEndData();
	CActionFactory::Get()->AddAction( move );
}

void CItemBarrierHazardExtent::OnUpdate()
{
	SetInvalidFlag( INVALID_POSITION, false );
	UpdateRenderPos();
}

QVector3D CItemBarrierHazardExtent::GetRenderPos() { return m_vRenderPos; }

void CItemBarrierHazardExtent::UpdateRenderPos()
{
	if ( !m_pHazard ) return;
	const auto origin = m_pHazard->GetVoxelPos();
	IntVector3D bottom, top;
	m_pHazard->GetExtentsInLine( origin, bottom, top );
	m_vRenderPos = ( bottom + top ).ToQVector3D();
	for ( float &value : m_vRenderPos.v ) value *= .5f;
	m_vRenderPos = Shift( m_vRenderPos, m_ivForward, IntVector3D::dotProduct( m_ivVoxelPos - origin, m_ivForward ) );
}

void CItemBarrierHazardExtent::RenderModel()
{
	if ( !m_pHazard || !m_pHazard->ShouldRenderHandles() ) return;
	auto pos = Shift( Shift( OffsetPosition( m_vRenderPos, m_pHazard->GetLocalPos() ), m_ivUp, .16f ), m_ivForward, -.5f );
	IntVector3D angles;
	VectorAngles( -m_ivForward, m_ivUp, angles );
	QColor color{ ( unsigned( GetRenderAlphaForItem( this ) ) << 24 ) | 0xffffffu };
	GetViewport()->DrawDisplayListModel( GetModel( 0 ), color, pos, angles, 12, m_ID, 0, 0.f );
}

void CItemBarrierHazardExtent::RenderOpaque()
{
	if ( GetViewport()->m_iEnabledGeometryTypes & 32 ) RenderModel();
}
void CItemBarrierHazardExtent::RenderTranslucent() { RenderModel(); }
void CItemBarrierHazardExtent::RenderGhost() { RenderModel(); }

void CItemBarrierHazardExtent::RenderPickingHelpers()
{
	if ( m_selectState != SELECT_STATE_SOLE_SELECTION || !m_pHazard ||
		( g_nOpState != VWPT_PRESS_PIECE && g_nOpState != VWPT_PRESS_PIECE_LOCK ) ) return;
	auto voxel = IntVector3D::ApproximateQVector3D_Truncate( m_vRenderPos );
	auto axis = m_ivForward;
	auto motion = axis.ToQVector3D(), across = GetRight().ToQVector3D();
	auto center = Shift( OffsetPosition( m_vRenderPos, m_pHazard->GetLocalPos() ), axis, .25f );
	for ( float &value : center.v ) value += .5f;
	glLoadName( 13 );
	glDepthFunc( 0x59574c41 );
	for ( int direction = 0; direction < 3; ++direction )
	{
		IntVector3D pick = voxel;
		if ( direction == 1 ) pick += axis;
		if ( direction == 2 ) pick -= axis;
		glPushName( NormalSurface( m_ivUp ) );
		glPushName( pick.x() );
		glPushName( pick.y() );
		glPushName( pick.z() );
		glBegin( 0x44415551, 2 );
		qglColor( QColor{ 0xffffffffu } );
		float outer = direction == 0 ? .6f : direction == 1 ? 101.f : -101.f;
		float inner = direction == 1 ? .6f : -.6f;
		const int order[] = { 0, 1, 2, 3, 0, 3, 2, 1 };
		for ( int corner : order )
		{
			float height = corner == 0 || corner == 3 ? outer : inner;
			float width = ( corner < 2 ) != ( direction == 2 ) ? 100.f : -100.f;
			QVector3D point;
			for ( int i = 0; i < 3; ++i )
				point.v[i] = center.v[i] + height * motion.v[i] + width * across.v[i];
			glVertex3f( point.v[0], point.v[1], point.v[2] );
		}
		glEnd();
		for ( int i = 0; i < 4; ++i ) glPopName();
	}
	glDepthFunc( 0x5353454c );
}

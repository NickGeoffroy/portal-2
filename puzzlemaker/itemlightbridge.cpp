#include "itemlightbridge.h"
#include "itemstripgeometry.h"

Orientation_t NormalSurface( const IntVector3D & );
extern int g_glLineWidth;
void glBegin( int, int );
void glEnd();
void glDepthMask( bool );
void glPushName( unsigned );
void glPopName();
void qglColor( const QColor & );
void glVertex3f( float, float, float );
void DrawLine( const QVector3D &, const QVector3D &, const QColor &, const QColor &, bool );

CItemLightBridge::CItemLightBridge() : m_ivAcrossPos( m_ivVoxelPos ) {}
CItemLightBridge::~CItemLightBridge() = default;

void CItemLightBridge::OnDeleted()
{
	g_ItemManager.m_bWorldChanged = true;
	CEditorItemBase::OnDeleted();
}

void CItemLightBridge::OnUnDeleted()
{
	g_ItemManager.m_bWorldChanged = true;
	CEditorItemBase::OnUnDeleted();
}

void CItemLightBridge::OnMoved( const IntVector3D &a, const QVector3D &b, const IntVector3D &c,
	const IntVector3D &d, const QVector3D &e, const IntVector3D &f )
{
	g_ItemManager.m_bWorldChanged = true;
	CEditorItemBase::OnMoved( a, b, c, d, e, f );
}

void CItemLightBridge::OnUpdate()
{
	InvalidateTransforms();
	CEditorItemBase::OnUpdate();
	g_TestChamber.PieceAcrossFrom( this, &m_ivAcrossPos, 32, false );
}

void CItemLightBridge::OnWorldChanged()
{
	InvalidateTransforms();
	CEditorItemBase::OnWorldChanged();
	g_TestChamber.PieceAcrossFrom( this, &m_ivAcrossPos, 32, false );
}

void CItemLightBridge::Validate()
{
	CEditorItemBase::Validate();
	if ( !g_TestChamber.IsGoo( m_ivVoxelPos ) ) SetInvalidFlag( INVALID_SUBMERGED_IN_GOO, false );
}

void CItemLightBridge::AddInput( CEditorItemConnection *connection, bool loading )
{
	CEditorItemBase::AddInput( connection, loading );
	if ( !loading && GetInputCount() == 1 )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_ENABLED, QString( "0" ) );
}

void CItemLightBridge::RemoveInput( CEditorItemConnection *connection )
{
	CEditorItemBase::RemoveInput( connection );
	if ( !GetInputCount() )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_ENABLED, QString( "1" ) );
}

float CItemLightBridge::GetSurfaceOffset() const
{
	if ( !m_vecLocalPos.v[2] ) return .5f;
	float offset = .5f - fabsf( m_vecLocalPos.v[2] );
	return m_ivForward.z() < 0 ? -offset : offset;
}

bool CItemLightBridge::ItemSurfaceBetweenVoxels( const IntVector3D &a, const IntVector3D &b,
	float &offset, int mask ) const
{
	if ( !( mask & 16 ) || !m_ivForward.z() ) return false;
	if ( IntVector3D::dotProduct( a - m_ivVoxelPos, m_ivUp ) < 0 ||
		IntVector3D::dotProduct( b - m_ivAcrossPos, m_ivUp ) > 0 ) return false;
	auto right = GetRight();
	if ( IntVector3D::dotProduct( a - m_ivVoxelPos, right ) ||
		IntVector3D::dotProduct( b - m_ivVoxelPos, right ) ) return false;

	offset = GetSurfaceOffset();
	int z = m_ivVoxelPos.z(), adjacent = z + ( m_vecLocalPos.v[2] > 0 ? 1 : -1 );
	return ( a.z() == adjacent && b.z() == z ) || ( a.z() == z && b.z() == adjacent );
}

void CItemLightBridge::RecomputeCollisionVoxels()
{
	g_TestChamber.PieceAcrossFrom( this, &m_ivAcrossPos, 32, false );
	auto axis = PositiveAxis( m_ivForward );
	float center = StripCenter( GetLocalPos(), axis );
	IntVector3D slices[4];
	int count = 0;
	for ( int row = 0; row < 4; ++row )
	{
		if ( !StripCoversRow( center, row ) ) continue;
		slices[count] = axis;
		slices[count++] *= row;
	}

	// The emitter and the first span occupy the same voxel with distinct collision masks.
	int length = abs( IntVector3D::dotProduct( m_ivAcrossPos - m_ivVoxelPos, m_ivUp ) );
	QVector<CEditorItemFactory::OccupiedVoxel> voxels;
	voxels.SetCount( length + 2 );
	auto &emitter = voxels[0];
	emitter.m_ivPos = m_ivVoxelPos;
	emitter.m_fCollisionFlags = ~0u;
	emitter.m_fCollisionTypeFlags = 1;
	for ( int j = 0; j < count; ++j )
		emitter.MarkPartialSlice( slices[j], m_ivForward, m_ivUp, 1 );

	auto pos = m_ivVoxelPos;
	for ( int i = 0; i <= length; ++i, pos += m_ivUp )
	{
		auto &span = voxels[i+1];
		span.m_ivPos = pos;
		span.m_bIsAnchor = false;
		for ( int j = 0; j < count; ++j ) span.MarkSlice( slices[j], m_ivForward );
	}
	SetTransformedCollisionVoxels( voxels );
}

static void DrawBridgeSegment( const QVector3D (&p)[4], bool enabled, bool highlight, bool last )
{
	const int quads = 0x44415551, lines = 0x454e494c;
	if ( enabled )
	{
		glBegin( quads, 2 );
		qglColor( QColor{ highlight ? 0x78e4e467u : 0x3ce4e467u } );
		// Both faces must be pickable.
		const int order[] = { 0, 1, 2, 3, 0, 3, 2, 1 };
		for ( int i : order ) glVertex3f( p[i].v[0], p[i].v[1], p[i].v[2] );
		glEnd();
	}
	unsigned alpha = highlight ? 200 : 100;
	QColor edge{ ( alpha << 24 ) | ( enabled ? 0xb7b762u : 0xa19e71u ) };
	g_glLineWidth = enabled ? 1 : 2;
	glBegin( enabled ? lines : quads, 2 );
	DrawLine( p[0], p[3], edge, edge, true );
	DrawLine( p[1], p[2], edge, edge, true );
	glEnd();
	if ( last )
	{
		QColor end{ highlight ? 0xaaffffffu : 0x55ffffffu };
		g_glLineWidth = 7;
		glBegin( quads, 1 );
		DrawLine( p[0], p[1], end, end, true );
		glEnd();
	}
}

void CItemLightBridge::RenderBridgeSurface() const
{
	auto *view = GetViewport();
	float facing = view->m_camera.cameraX * m_ivForward.x() + view->m_camera.cameraY * m_ivForward.y() +
		view->m_camera.cameraVertical * m_ivForward.z();
	auto normal = facing > 0 ? -m_ivForward : m_ivForward;
	auto *selected = g_ItemManager.GetSelectedItem();
	bool enabled = GetPropertyValue( ITEM_PROPERTY_START_ENABLED ) == "1";
	bool placing = selected && selected->m_pItemData && selected->m_pItemData->m_bCanAnchorOnBarriers &&
		m_ivForward.z() && selected->IsValidNormal( normal ) &&
		( g_nOpState == VWPT_PRESS_PIECE || g_nOpState == VWPT_PRESS_PIECE_LOCK ) && enabled;
	if ( ( view->m_iEnabledGeometryTypes & 32 ) && !placing ) return;

	glDepthMask( false );
	IntVector3D across;
	g_TestChamber.PieceAcrossFrom( this, &across, 32, false );
	auto right = GetRight().ToQVector3D(), up = m_ivUp.ToQVector3D();
	auto pos = m_ivVoxelPos;
	const auto stop = across + m_ivUp;
	for ( int step = 0; pos != stop && step < CVoxelTestChamber::GridSize; ++step, pos += m_ivUp )
	{
		IntVector3D end;
		g_TestChamber.PieceAcrossFrom( this, &end, 32, false );
		auto center = pos.ToQVector3D();
		QVector3D corners[4];
		for ( int i = 0; i < 3; ++i )
		{
			float mid = center.v[i] + .5f + m_vecLocalPos.v[i];
			float front = mid + .5f * up.v[i], back = mid - .5f * up.v[i];
			float width = .25f * right.v[i];
			corners[0].v[i] = front + width;
			corners[1].v[i] = front - width;
			corners[2].v[i] = back - width;
			corners[3].v[i] = back + width;
		}

		// Picking encodes the visible face, voxel coordinates and signed map-unit offset.
		auto pick = pos;
		if ( normal.z() == 1 && m_vecLocalPos.v[2] > 0 ) pick += normal;
		glPushName( NormalSurface( normal ) );
		glPushName( pick.x() );
		glPushName( pick.y() );
		glPushName( pick.z() );
		glPushName( int( GetSurfaceOffset() * 128 ) );
		DrawBridgeSegment( corners, enabled, m_selectState != SELECT_STATE_UNSELECTED || placing, pos == end );
		for ( int i = 0; i < 5; ++i ) glPopName();
	}
	glDepthMask( true );
}

void CItemLightBridge::RenderTranslucent() { RenderBridgeSurface(); }
void CItemLightBridge::RenderPickingHelpers() { RenderBridgeSurface(); }

#include "itempistonplatform.h"
#include "editoractions.h"

void AngleVectors( const IntVector3D &, IntVector3D *, IntVector3D *, IntVector3D * );
void glLoadName( unsigned );
void glPushName( unsigned );
void glPopName();
void glBegin( int, int );
void glEnd();
void glVertex3f( float, float, float );
extern int g_glLineWidth;
void DrawLine( const QVector3D &, const QVector3D &, const QColor &, const QColor &, bool );

void CItemPistonPlatformExtent::SetEnd( bool value ) { m_bEnd = value; }
bool CItemPistonPlatformExtent::IsEnd() { return m_bEnd; }

CItemPistonPlatform::CItemPistonPlatform() : m_bIsMoving( false ), m_nStartOffset( 0 ), m_nEndOffset( 0 ),
	m_pStartHandle( nullptr ), m_pEndHandle( nullptr ) {}
CItemPistonPlatform::~CItemPistonPlatform() = default;
bool CItemPistonPlatform::IsFullyFormed() const { return m_pStartHandle && m_pEndHandle; }

void CItemPistonPlatform::CreateSubItems()
{
	delete m_pStartHandle;
	delete m_pEndHandle;
	m_pStartHandle = m_pEndHandle = nullptr;
	for ( int i = 0; i < 2; ++i )
	{
		auto &handle = i ? m_pEndHandle : m_pStartHandle;
		handle = static_cast<CItemPistonPlatformExtent *>( g_ItemManager.CreateItem(
			QString( "ITEM_PISTON_PLATFORM_EXTENT" ), m_ivVoxelPos, IntVector3D() ) );
		if ( !handle ) return;
		handle->SetEnd( i != 0 );
		handle->SetAngles( m_ivAng );
		auto *added = new CAddObject( true, handle );
		auto *connection = g_ItemManager.CreateConnection( this, handle, CONNECTION_BARRIER_ANCHOR_TO_EXTENT, false, true );
		auto *placed = new CPlaceConnection( connection, true );
		CActionFactory::Get()->AddAction( added );
		CActionFactory::Get()->AddAction( placed );
	}
	m_pStartHandle->SetValidPos( m_ivVoxelPos + m_ivUp, m_ivUp );
	m_pEndHandle->SetValidPos( m_ivVoxelPos + m_ivUp + m_ivUp, m_ivUp );
	UpdateExtentPosition( 0, 0, false );
	UpdateExtentDistances( m_nStartOffset, m_nEndOffset, m_ivVoxelPos, m_ivUp );
}

void CItemPistonPlatform::OnDeleted()
{
	CEditorItemBase::OnDeleted();
	if ( m_pStartHandle ) CActionFactory::Get()->AddAction( new CAddObject( false, m_pStartHandle ) );
	if ( m_pEndHandle ) CActionFactory::Get()->AddAction( new CAddObject( false, m_pEndHandle ) );
}

void CItemPistonPlatform::AddOutput( CEditorItemConnection *c )
{
	CEditorItemBase::AddOutput( c );
	if ( c->GetType() == CONNECTION_BARRIER_ANCHOR_TO_EXTENT )
	{
		auto *handle = static_cast<CItemPistonPlatformExtent *>( c->GetReceiver() );
		if ( handle->IsEnd() ) m_pEndHandle = handle;
		else m_pStartHandle = handle;
	}
	if ( !IsFullyFormed() ) return;
	UpdateExtentDistances( m_nStartOffset, m_nEndOffset, m_ivVoxelPos, m_ivUp );
	InvalidateTransforms();
}

void CItemPistonPlatform::UpdateExtentDistances( int &start, int &end, const IntVector3D &pos, const IntVector3D &up ) const
{
	if ( !IsFullyFormed() ) return;
	start = IntVector3D::dotProduct( m_pStartHandle->GetVoxelPos() - pos, up );
	end = IntVector3D::dotProduct( m_pEndHandle->GetVoxelPos() - pos, up );
}

void CItemPistonPlatform::UpdateExtentPosition( int start, int end, bool record )
{
	if ( !IsFullyFormed() ) return;
	auto *first = record ? new CMoveObject( m_pStartHandle, true ) : nullptr;
	auto *last = record ? new CMoveObject( m_pEndHandle, true ) : nullptr;
	m_pStartHandle->SetAngles( m_ivAng );
	m_pEndHandle->SetAngles( m_ivAng );
	auto a = m_ivUp, b = m_ivUp;
	a *= start;
	b *= end;
	m_pStartHandle->SetValidPos( m_ivVoxelPos + a, m_ivUp );
	m_pEndHandle->SetValidPos( m_ivVoxelPos + b, m_ivUp );
	if ( record )
	{
		first->SetEndData();
		last->SetEndData();
		CActionFactory::Get()->AddAction( first );
		CActionFactory::Get()->AddAction( last );
	}
	InvalidateTransforms();
}

void CItemPistonPlatform::CopyItemData( const CEditorItemBase *from )
{
	CEditorItemBase::CopyItemData( from );
	auto *source = static_cast<const CItemPistonPlatform *>( from );
	source->UpdateExtentDistances( m_nStartOffset, m_nEndOffset, source->m_ivVoxelPos, source->m_ivUp );
	UpdateExtentPosition( m_nStartOffset, m_nEndOffset, false );
}

void CItemPistonPlatform::OnMoveStart()
{
	CEditorItemBase::OnMoveStart();
	m_bIsMoving = true;
	UpdateExtentDistances( m_nStartOffset, m_nEndOffset, m_ivVoxelPos, m_ivUp );
}

void CItemPistonPlatform::OnMoved( const IntVector3D &pos, const QVector3D &local, const IntVector3D &angles,
	const IntVector3D &newPos, const QVector3D &newLocal, const IntVector3D &newAngles )
{
	int start = m_nStartOffset, end = m_nEndOffset;
	if ( !m_bIsMoving )
	{
		auto up = m_ivUp;
		AngleVectors( angles, nullptr, nullptr, &up );
		UpdateExtentDistances( start, end, pos, up );
	}
	CEditorItemBase::OnMoved( pos, local, angles, newPos, newLocal, newAngles );
	if ( !CActionFactory::Get()->m_bIgnoreNewActions ) UpdateExtentPosition( start, end, true );
}

void CItemPistonPlatform::OnMoveEnd()
{
	CEditorItemBase::OnMoveEnd();
	m_bIsMoving = false;
}

bool CItemPistonPlatform::IsEndBelowStart() const
{
	return IsFullyFormed() && IntVector3D::dotProduct( m_pEndHandle->GetVoxelPos() - m_pStartHandle->GetVoxelPos(), m_ivUp ) < 0;
}

bool CItemPistonPlatform::AnyPartOfPlatformSelected() const
{
	return m_selectState == SELECT_STATE_SOLE_SELECTION || ( IsFullyFormed() &&
		( m_pStartHandle->GetSelectState() == SELECT_STATE_SOLE_SELECTION ||
		  m_pEndHandle->GetSelectState() == SELECT_STATE_SOLE_SELECTION ) );
}

bool CItemPistonPlatform::ShouldHighlight() const { return AnyPartOfPlatformSelected(); }

bool CItemPistonPlatform::ItemSurfaceBetweenVoxels( const IntVector3D &, const IntVector3D &b, float &, int mask ) const
{
	return m_pStartHandle && m_pStartHandle->GetVoxelPos() - IntVector3D( 0, 0, 1 ) == b && ( mask & 1 );
}

void CItemPistonPlatform::GetMinAndMaxHeight( int &low, int &high )
{
	int start = 0, end = 0;
	UpdateExtentDistances( start, end, m_ivVoxelPos, m_ivUp );
	// The upward arrow occupies the cell below its destination.
	if ( IsFullyFormed() && end >= start ) ++end;
	low = MIN( start, end );
	high = MAX( start, end );
}

void CItemPistonPlatform::OnPreExport()
{
	int low, high;
	GetMinAndMaxHeight( low, high );
	QString value;
	value.Format( "%d", low );
	SetPropertyValue( ITEM_PROPERTY_PISTON_LIFT_BOTTOM_LEVEL, value, true );
	value.Format( "%d", high );
	SetPropertyValue( ITEM_PROPERTY_PISTON_LIFT_TOP_LEVEL, value, true );
	SetPropertyValue( ITEM_PROPERTY_PISTON_LIFT_START_UP, QString( IsEndBelowStart() ? "1" : "0" ), true );
	SetPropertyValue( ITEM_PROPERTY_PISTON_ALLOW_AUTO_TRIGGER, QString( m_ivUp == IntVector3D( 0, 0, 1 ) ? "1" : "0" ), true );
}

void CItemPistonPlatform::Validate()
{
	CEditorItemBase::Validate();
	SetInvalidFlag( INVALID_POSITION, GetInvalidFlag( INVALID_POSITION ) || g_TestChamber.IsSolid( m_ivVoxelPos + m_ivUp ) );
	auto *cells = GetTransformedCollisionVoxels();
	bool submerged = true;
	for ( int i = 0; i < cells->Count() && submerged; ++i )
	{
		const auto &cell = (*cells)[i];
		if ( !cell.m_bIsEmbedded ) submerged = g_TestChamber.IsGoo( cell.m_ivPos + m_ivUp );
	}
	SetInvalidFlag( INVALID_SUBMERGED_IN_GOO, submerged );
}

void CItemPistonPlatform::RecomputeCollisionVoxels()
{
	int low, high;
	GetMinAndMaxHeight( low, high );
	QVector<CEditorItemFactory::OccupiedVoxel> cells;
	TransformCollisionVoxelStandard( cells );
	auto &base = cells[cells.AddToTail()];
	base.m_ivPos = m_ivVoxelPos;
	base.m_fCollisionFlags = 0x61;
	base.m_fCollisionTypeFlags = 1;
	auto &surface = cells[cells.AddToTail()];
	surface.m_ivPos = m_ivVoxelPos;
	surface.m_fCollisionFlags = 4;
	surface.m_bIsAnchor = false;
	surface.MarkEntireSurface( m_ivUp );
	auto pos = m_ivVoxelPos;
	for ( int level = 1; level <= high; ++level, pos += m_ivUp )
	{
		auto &cell = cells[cells.AddToTail()];
		cell.m_ivPos = pos;
		cell.m_bIsAnchor = false;
		cell.m_fCollisionFlags = level <= low ? 0x63 : 0x61;
		cell.m_fCollisionTypeFlags = 1;
	}
	SetTransformedCollisionVoxels( cells );
}

void CItemPistonPlatform::RenderOpaque()
{
	CEditorItemBase::RenderOpaque();
	if ( !IsFullyFormed() ) return;
	auto *view = GetViewport();
	auto up = m_ivUp.ToQVector3D(), base = m_ivVoxelPos.ToQVector3D();
	auto top = m_pStartHandle->GetVoxelPos().ToQVector3D();
	int height = IntVector3D::dotProduct( m_pStartHandle->GetVoxelPos() - m_ivVoxelPos, m_ivUp );
	bool simplified = ( view->m_iEnabledGeometryTypes & 16 ) != 0;
	if ( height > 0 )
	{
		if ( simplified ) return;
		for ( int i = 0; i < 3; ++i ) top.v[i] -= .22f * up.v[i];
		if ( height > 1 )
			view->DrawDisplayListModel( GetModel( 6 ), GetRenderColor(), top, m_ivAng, 4, m_ID, 0, 0.f );
	}
	view->DrawDisplayListModel( GetModel( 4 ), GetRenderColor(), top, m_ivAng, height > 0 ? 4 : 9, m_ID, 0, 0.f );
	if ( simplified ) return;
	// Each telescoping section overlaps the preceding one.
	for ( int section = 0; section < height && section < 3; ++section )
	{
		auto pos = base;
		for ( int i = 0; i < 3; ++i )
		{
			pos.v[i] += up.v[i] * ( section + 1 );
			pos.v[i] += up.v[i] * .3f;
			pos.v[i] -= up.v[i] * .05f * section;
			if ( section == height - 1 ) pos.v[i] -= up.v[i] * .25f * section;
		}
		view->DrawDisplayListModel( GetModel( section + 1 ), GetRenderColor(), pos, m_ivAng, 4, m_ID, 0, 0.f );
	}
	auto target = m_pEndHandle->GetVoxelPos();
	if ( !IsEndBelowStart() ) target += m_pStartHandle->GetUp();
	view->DrawDisplayListModel( GetModel( 5 ), QColor{ 0xffffffffu }, target.ToQVector3D(), m_ivAng, 0, m_ID, 0, 0.f );
}

void CItemPistonPlatform::RenderHandles()
{
	if ( !IsFullyFormed() ) return;
	bool selected = AnyPartOfPlatformSelected(), descending = IsEndBelowStart();
	glLoadName( 0 );
	QColor color{ ( GetViewport()->m_iEnabledGeometryTypes & 4 ) ? 0x64ffffffu : 0xffffffffu };
	if ( !selected ) color.rgba = 0x80ffffffu;
	auto start = m_pStartHandle->GetVoxelPos().ToQVector3D();
	auto end = m_pEndHandle->GetVoxelPos().ToQVector3D();
	auto up = m_pEndHandle->GetUp().ToQVector3D();
	auto right = GetRight().ToQVector3D(), forward = GetForward().ToQVector3D();
	float grip = descending ? -( g_flPlatformHandleOffset + .55f ) : g_flPlatformHandleOffset + .15f;
	for ( int i = 0; i < 3; ++i )
	{
		float offset = GetLocalPos().v[i];
		if ( descending ) offset += ( right.v[i] + forward.v[i] ) * .25f;
		start.v[i] = start.v[i] + grip * up.v[i] + .5f + offset;
		end.v[i] = end.v[i] + ( descending ? -.25f : .25f ) * up.v[i] + .5f + offset;
	}
	g_glLineWidth = 4;
	glBegin( 0x44415551, selected ? 1 : 5 );
	DrawLine( start, end, color, color, true );
	if ( !selected )
	{
		for ( int j = 0; j < 2; ++j )
		for ( int sign = 1; sign >= -1; sign -= 2 )
		{
			auto a = j ? end : start, b = a;
			for ( int i = 0; i < 3; ++i )
			{
				float delta = .1f * ( forward.v[i] + sign * right.v[i] );
				a.v[i] += delta;
				b.v[i] -= delta;
			}
			DrawLine( a, b, color, color, true );
		}
	}
	glEnd();
}

void CItemPistonPlatform::RenderGhost()
{
	if ( ( GetViewport()->m_iEnabledGeometryTypes & 8 ) && AnyPartOfPlatformSelected() ) RenderHandles();
}

void CItemPistonPlatform::RenderTranslucent()
{
	if ( GetViewport()->m_iEnabledGeometryTypes & 8 ) RenderHandles();
}

void CItemPistonPlatform::RenderPickingHelpers()
{
	auto *selected = g_ItemManager.GetSelectedItem();
	if ( !m_pStartHandle || !selected || !selected->m_pItemData || !selected->m_pItemData->m_bCanAnchorOnBarriers ) return;
	auto pos = m_pStartHandle->GetVoxelPos();
	auto center = pos.ToQVector3D(), right = GetRight().ToQVector3D(), forward = m_ivForward.ToQVector3D();
	center.v[0] += .5f;
	center.v[1] += .5f;
	glLoadName( 13 );
	glPushName( ORIENTATION_Z_POS );
	glPushName( pos.x() );
	glPushName( pos.y() );
	glPushName( pos.z() );
	glBegin( 0x44415551, 1 );
	const int signs[][2] = { {1,1}, {1,-1}, {-1,-1}, {-1,1} };
	for ( const auto &sign : signs )
	{
		QVector3D point;
		for ( int i = 0; i < 3; ++i )
			point.v[i] = center.v[i] + .5f * ( sign[0] * forward.v[i] + sign[1] * right.v[i] );
		glVertex3f( point.v[0], point.v[1], point.v[2] );
	}
	glEnd();
	for ( int i = 0; i < 4; ++i ) glPopName();
}

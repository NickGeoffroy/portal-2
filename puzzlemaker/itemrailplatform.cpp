#include "itemrailplatform.h"
#include "editoractions.h"
#include "itemstripgeometry.h"
#include "platformpicking.h"

IntVector3D GetMins( const IntVector3D &, const IntVector3D & );
IntVector3D GetMaxs( const IntVector3D &, const IntVector3D & );

CItemRailPlatform::CItemRailPlatform() : m_pHandles{}, m_nOffsets{}, m_bIsMoving( false ) {}
CItemRailPlatform::~CItemRailPlatform() = default;

bool CItemRailPlatform::IsFullyFormed() const
{
	for ( auto *handle : m_pHandles ) if ( !handle ) return false;
	return true;
}

bool CItemRailPlatform::HasExtents() const
{
	for ( auto *handle : m_pHandles ) if ( !handle || handle->IsMarkedAsDeleted() ) return false;
	return true;
}

void CItemRailPlatform::CreateSubItems()
{
	for ( int i = 0; i < 4; ++i )
	{
		auto *handle = g_ItemManager.CreateItem( QString( "ITEM_RAIL_PLATFORM_EXTENT" ), m_ivVoxelPos, IntVector3D() );
		if ( !handle ) return;
		handle->SetAngles( m_ivAng );
		handle->Rotate( i * 90 );
		auto *added = new CAddObject( true, handle );
		auto *connection = g_ItemManager.CreateConnection( this, handle, CONNECTION_BARRIER_ANCHOR_TO_EXTENT, false, true );
		auto *placed = new CPlaceConnection( connection, true );
		CActionFactory::Get()->AddAction( added );
		CActionFactory::Get()->AddAction( placed );
	}
}

void CItemRailPlatform::OnDeleted()
{
	CEditorItemBase::OnDeleted();
	for ( auto *handle : m_pHandles )
		if ( handle ) CActionFactory::Get()->AddAction( new CAddObject( false, handle ) );
}

void CItemRailPlatform::AddOutput( CEditorItemConnection *c )
{
	CEditorItemBase::AddOutput( c );
	if ( c->GetType() != CONNECTION_BARRIER_ANCHOR_TO_EXTENT ) return;
	for ( auto &handle : m_pHandles )
	{
		if ( handle ) continue;
		handle = static_cast<CItemRailPlatformExtent *>( c->GetReceiver() );
		break;
	}
	UpdateExtentDistances( m_nOffsets, m_ivVoxelPos );
	InvalidateTransforms();
}

void CItemRailPlatform::UpdateExtentDistances( int *offsets, const IntVector3D &pos ) const
{
	if ( !HasExtents() ) return;
	for ( int i = 0; i < 4; ++i )
		offsets[i] = IntVector3D::dotProduct( m_pHandles[i]->GetVoxelPos() - pos, m_pHandles[i]->GetForward() );
}

void CItemRailPlatform::UpdateExtentPosition( int *offsets, bool record )
{
	if ( !HasExtents() ) return;
	for ( int i = 0; i < 4; ++i )
	{
		auto *handle = m_pHandles[i];
		auto *action = record ? new CMoveObject( handle, false ) : nullptr;
		handle->SetAngles( m_ivAng );
		handle->Rotate( i * 90 );
		auto delta = handle->GetForward();
		delta *= offsets[i];
		handle->SetValidPos( m_ivVoxelPos + delta, m_ivUp );
		if ( action )
		{
			action->SetEndData();
			CActionFactory::Get()->AddAction( action );
		}
	}
	InvalidateTransforms();
}

void CItemRailPlatform::CopyItemData( const CEditorItemBase *from )
{
	CEditorItemBase::CopyItemData( from );
	auto *source = static_cast<const CItemRailPlatform *>( from );
	source->UpdateExtentDistances( m_nOffsets, source->m_ivVoxelPos );
	UpdateExtentPosition( m_nOffsets, false );
}

void CItemRailPlatform::OnMoveStart()
{
	CEditorItemBase::OnMoveStart();
	m_bIsMoving = true;
	UpdateExtentDistances( m_nOffsets, m_ivVoxelPos );
}

void CItemRailPlatform::OnMoved( const IntVector3D &pos, const QVector3D &local, const IntVector3D &angles,
	const IntVector3D &newPos, const QVector3D &newLocal, const IntVector3D &newAngles )
{
	int offsets[4];
	for ( int i = 0; i < 4; ++i ) offsets[i] = m_nOffsets[i];
	if ( !m_bIsMoving ) UpdateExtentDistances( offsets, pos );
	CEditorItemBase::OnMoved( pos, local, angles, newPos, newLocal, newAngles );
	if ( !CActionFactory::Get()->m_bIgnoreNewActions ) UpdateExtentPosition( offsets, true );
}

void CItemRailPlatform::OnMoveEnd()
{
	CEditorItemBase::OnMoveEnd();
	m_bIsMoving = false;
}

void CItemRailPlatform::OnPropertyChanged( ItemPropertyType_t property, const QString &before, const QString &after )
{
	if ( property == ITEM_PROPERTY_RAIL_OSCILLATE && before == "1" && after == "0" )
	{
		for ( int &offset : m_nOffsets ) offset = 0;
		UpdateExtentPosition( m_nOffsets, true );
	}
}

void CItemRailPlatform::SetConfig( int config )
{
	if ( config % 9 ) return;
	UpdateExtentDistances( m_nOffsets, m_ivVoxelPos );
	CEditorItemBase::SetConfig( config );
	int offsets[4];
	for ( int i = 0; i < 4; ++i ) offsets[i] = m_nOffsets[i];
	int turns = ( config / 9 % 4 + 4 ) % 4;
	for ( int i = 0; i < 4; ++i ) m_nOffsets[i] = offsets[( i + turns ) % 4];
	if ( !CActionFactory::Get()->m_bIgnoreNewActions ) UpdateExtentPosition( m_nOffsets, true );
}

IntVector3D CItemRailPlatform::GetExtendedAxis() const
{
	if ( HasExtents() )
		for ( auto *handle : m_pHandles )
		{
			auto delta = handle->GetVoxelPos() - m_ivVoxelPos;
			if ( delta.isNull() ) continue;
			delta.normalizeInPlace();
			return delta;
		}
	return IntVector3D();
}

void CItemRailPlatform::GetMinsMaxs( IntVector3D &low, IntVector3D &high ) const
{
	// Export uses the cached span even when a handle is marked for deletion.
	if ( !IsFullyFormed() ) return;
	for ( int i = 0; i < 4; ++i )
	{
		if ( !m_nOffsets[i] ) continue;
		const auto &a = m_pHandles[i]->GetVoxelPos(), &b = m_pHandles[( i + 2 ) % 4]->GetVoxelPos();
		low = GetMins( a, b );
		high = GetMaxs( a, b );
		return;
	}
}

bool CItemRailPlatform::AnyPartOfPlatformSelected() const
{
	if ( m_selectState == SELECT_STATE_SOLE_SELECTION ) return true;
	if ( HasExtents() )
		for ( auto *handle : m_pHandles )
			if ( handle->GetSelectState() == SELECT_STATE_SOLE_SELECTION ) return true;
	return false;
}

bool CItemRailPlatform::ShouldHighlight() const { return HasExtents() && AnyPartOfPlatformSelected(); }

bool CItemRailPlatform::ItemSurfaceBetweenVoxels( const IntVector3D &, const IntVector3D &b, float &, int mask ) const
{
	return ( mask & 1 ) && b == m_ivVoxelPos && m_ivForward.z() == -1;
}

void CItemRailPlatform::Validate()
{
	CEditorItemBase::Validate();
	if ( !GetInputCountForType( CONNECTION_STANDARD ) &&
		( GetPropertyValue( ITEM_PROPERTY_RAIL_OSCILLATE ) == "0" || GetPropertyValue( ITEM_PROPERTY_RAIL_START_ACTIVE ) == "0" ) )
		SetInvalidFlag( INVALID_NO_CONNECTIONS, true );
	auto *cells = GetTransformedCollisionVoxels();
	bool submerged = true;
	for ( int i = 0; i < cells->Count() && submerged; ++i )
	{
		const auto &cell = (*cells)[i];
		if ( !cell.m_bIsEmbedded ) submerged = g_TestChamber.IsGoo( cell.m_ivPos + IntVector3D( 0, 0, 1 ) );
	}
	SetInvalidFlag( INVALID_SUBMERGED_IN_GOO, submerged );
}

// A handle can be temporarily off its axis while the parent is moving.
static int TrackLength( CItemRailPlatformExtent *handle, const IntVector3D &base )
{
	auto delta = handle->GetVoxelPos() - base;
	if ( IntVector3D::dotProduct( delta, handle->GetUp() ) || IntVector3D::dotProduct( delta, handle->GetRight() ) ) return -1;
	return IntVector3D::dotProduct( delta, handle->GetForward() );
}

void CItemRailPlatform::RenderOpaque()
{
	CEditorItemBase::RenderOpaque();
	auto *view = GetViewport();
	if ( ( view->m_iEnabledGeometryTypes & 16 ) || !HasExtents() ) return;
	auto axis = GetExtendedAxis();
	auto forward = axis.isNull() ? m_ivForward : PositiveAxis( IntVector3D::crossProduct( axis, m_ivUp ) );
	IntVector3D angles;
	VectorAngles( forward, m_ivUp, angles );
	auto draw = [&]( const IntVector3D &voxel, const QVector3D &pos ) {
		view->DrawDisplayListModel( GetModel( g_TestChamber.IsGoo( voxel ) ? 2 : 1 ), GetRenderColor(), pos, angles, 4, m_ID, 0, 0.f );
	};
	draw( m_ivVoxelPos, GetPos() );
	for ( auto *handle : m_pHandles )
	{
		auto pos = handle->GetVoxelPos();
		for ( int n = TrackLength( handle, m_ivVoxelPos ); n > 0; --n, pos -= handle->GetForward() )
			draw( pos, pos.ToQVector3D() );
	}
}

void CItemRailPlatform::RenderPickingHelpers()
{
	auto *selected = g_ItemManager.GetSelectedItem();
	if ( !selected || !selected->m_pItemData || !selected->m_pItemData->m_bCanAnchorOnBarriers || m_ivForward.z() != -1 ) return;
	auto above = m_ivVoxelPos + IntVector3D( 0, 0, 1 );
	auto center = above.ToQVector3D(), up = m_ivUp.ToQVector3D(), right = GetRight().ToQVector3D();
	center.v[0] += .5f;
	center.v[1] += .5f;
	glLoadName( 13 );
	glPushName( ORIENTATION_Z_POS );
	glPushName( above.x() );
	glPushName( above.y() );
	glPushName( above.z() );
	glBegin( 0x44415551, 1 );
	const int signs[][2] = { {1,1}, {1,-1}, {-1,-1}, {-1,1} };
	for ( const auto &sign : signs )
	{
		QVector3D p;
		for ( int i = 0; i < 3; ++i )
			p.v[i] = center.v[i] + ( .2f + .5f * sign[0] ) * up.v[i] + .5f * sign[1] * right.v[i];
		glVertex3f( p.v[0], p.v[1], p.v[2] );
	}
	glEnd();
	for ( int i = 0; i < 4; ++i ) glPopName();
}

void CItemRailPlatform::RecomputeCollisionVoxels()
{
	QVector<CEditorItemFactory::OccupiedVoxel> cells;
	CEditorItemFactory::OccupiedVoxel surface;
	surface.m_bIsAnchor = false;
	surface.m_fCollisionFlags = 4;
	auto add = [&]( const IntVector3D &pos, bool anchor ) {
		auto &track = cells[cells.AddToTail()];
		track.m_ivPos = pos;
		track.m_bIsAnchor = anchor;
		track.m_fCollisionFlags = track.m_fCollisionTypeFlags = ~4u;
		auto &support = cells[cells.AddToTail()];
		support.m_ivPos = pos - m_ivUp;
		support.m_bIsAnchor = false;
		support.m_bIsEmbedded = true;
		support.m_fCollisionFlags = support.m_fCollisionTypeFlags = ~0u;
		surface.m_ivPos = pos;
		surface.MarkEntireSurface( m_ivUp );
		cells[cells.AddToTail()] = surface;
	};
	add( m_ivVoxelPos, true );
	if ( HasExtents() )
		for ( auto *handle : m_pHandles )
		{
			auto pos = handle->GetVoxelPos();
			for ( int n = TrackLength( handle, m_ivVoxelPos ); n > 0; --n, pos -= handle->GetForward() )
				add( pos, false );
		}
	SetTransformedCollisionVoxels( cells );
}

void CItemRailPlatform::AddTransformedConnectionPoints(
	QVector<CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t> &points, const IntVector3D &voxel,
	const QVector3D &tangent, const QVector3D &up, const IntVector3D &axis )
{
	auto center = GetCenterOnPlane( voxel, m_ivUp ), outward = axis.ToQVector3D();
	for ( int i = 0; i < 4; ++i )
	{
		auto &point = points[points.AddToTail()];
		point.m_nGroupID = 0;
		point.m_pConnectedItem = nullptr;
		auto &start = point.m_start;
		start.m_ivDir = -axis;
		start.m_ivVoxelPos = voxel + axis;
		start.m_planeSide = NormalSurface( m_ivUp );
		for ( int j = 0; j < 3; ++j )
		{
			start.m_vPos.v[j] = center.v[j] + outward.v[j] * .5625f + tangent.v[j] * ( i * .25f - .4375f );
			start.m_vSignageOffset.v[j] = start.m_vPos.v[j] + ( tangent.v[j] + outward.v[j] ) * .125f;
		}
		// Wrap the connection onto the adjacent wall or over a ledge.
		bool wall = g_TestChamber.IsSolid( start.m_ivVoxelPos );
		if ( wall || !g_TestChamber.IsSolid( start.m_ivVoxelPos - m_ivUp ) )
		{
			start.m_planeSide = NormalSurface( wall ? -axis : axis );
			start.m_ivDir = wall ? -m_ivUp : m_ivUp;
			start.m_ivVoxelPos = wall ? voxel : start.m_ivVoxelPos - m_ivUp;
			for ( int j = 0; j < 3; ++j )
			{
				float height = wall ? up.v[j] : -up.v[j];
				start.m_vPos.v[j] += ( height - outward.v[j] ) * .0625f;
				start.m_vSignageOffset.v[j] = start.m_vPos.v[j] + ( tangent.v[j] + height ) * .125f;
			}
		}
		auto &offset = point.m_offset;
		offset.m_ivDir = start.m_ivDir;
		offset.m_ivVoxelPos = start.m_ivVoxelPos;
		offset.m_planeSide = start.m_planeSide;
		auto dir = start.m_ivDir.ToQVector3D();
		for ( int j = 0; j < 3; ++j ) offset.m_vPos.v[j] = start.m_vPos.v[j] - dir.v[j] * .375f;
	}
}

void CItemRailPlatform::RecomputeConnectionPoints()
{
	QVector<CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t> points;
	auto up = m_ivUp.ToQVector3D();
	if ( HasExtents() )
		for ( auto *handle : m_pHandles )
		{
			int count = TrackLength( handle, m_ivVoxelPos );
			if ( count < 0 ) continue;
			auto pos = handle->GetVoxelPos(), forward = handle->GetForward();
			auto right = IntVector3D::crossProduct( forward, m_ivUp );
			AddTransformedConnectionPoints( points, pos, right.ToQVector3D(), up, forward );
			for ( ; count > 0; --count, pos -= forward )
			{
				AddTransformedConnectionPoints( points, pos, forward.ToQVector3D(), up, right );
				AddTransformedConnectionPoints( points, pos, forward.ToQVector3D(), up, -right );
			}
		}
	SetTransformedConnectionPoints( points, 0 );
}

void CItemRailPlatform::OnPreExport()
{
	UpdateExtentDistances( m_nOffsets, m_ivVoxelPos );
	IntVector3D low, high;
	GetMinsMaxs( low, high );
	auto axis = high - low;
	if ( axis.isNull() ) return;
	axis.normalizeInPlace();
	float length = float( IntVector3D::dotProduct( high - low, axis ) );
	float start = IntVector3D::dotProduct( m_ivVoxelPos - low, axis ) / length;
	// Measure from the nearer endpoint, breaking ties towards the upper endpoint.
	if ( start >= .5f )
	{
		start = 1.f - start;
		axis = -axis;
	}
	QString value;
	value.Format( "%g", start );
	SetPropertyValue( ITEM_PROPERTY_RAIL_STARTING_POSITION, value, true );
	value.Format( "%g", length * 128.f );
	SetPropertyValue( ITEM_PROPERTY_RAIL_TRAVEL_DISTANCE, value, true );
	const char *direction = axis == m_ivForward ? "0 0 0" : axis == -m_ivForward ? "0 180 0" :
		axis == GetRight() ? "0 270 0" : "0 90 0";
	SetPropertyValue( ITEM_PROPERTY_RAIL_TRAVEL_DIRECTION, QString( direction ), true );
}

void CItemRailPlatform::ExportRail( int index, const QString &prefix, const IntVector3D &pos,
	const IntVector3D &angles, ExportLimitData_t &limits, QString *out, bool properties ) const
{
	VMFEntityInstanceHeader( this, index, prefix, GetID(), limits, out );
	if ( !out ) return;
	auto origin = pos.ToQVector3D(), offset = m_pItemData->m_ivExportOffset.ToQVector3D();
	for ( int i = 0; i < 3; ++i ) origin.v[i] = origin.v[i] * 128 + offset.v[i];
	*out += VMFQVector3D( QString( "origin" ), origin, 1 );
	*out += VMFIntVector3D( QString( "angles" ), angles, 1 );
	if ( properties ) *out += VMFEntityProperties( this );
	*out += VMFEntityFooter();
}

void CItemRailPlatform::Export( ExportLimitData_t &limits, QString *out )
{
	IntVector3D low, high, angles;
	VectorAngles( PositiveAxis( GetExtendedAxis() ), m_ivUp, angles );
	GetMinsMaxs( low, high );
	int lift = GetPropertyValue( ITEM_PROPERTY_RAIL_OSCILLATE ) == "1" ? 5 : 4;
	if ( low == high )
	{
		ExportRail( lift, QString( "raillift" ), m_ivVoxelPos, m_ivAng, limits, out, false );
		ExportRail( 6, QString(), m_ivVoxelPos, m_ivAng, limits, out, false );
		return;
	}
	auto step = high - low;
	step.normalizeInPlace();
	for ( auto pos = low; ; pos += step )
	{
		if ( pos == low || pos == high )
		{
			auto other = pos == low ? high : low;
			bool enclosed = IntVector3D::dotProduct( other - pos, m_ivForward ) <= 0;
			const IntVector3D normals[] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
			for ( const auto &normal : normals )
				if ( normal != -m_ivForward && !g_TestChamber.IsSolid( pos + normal ) ) enclosed = false;
			if ( enclosed ) ExportRail( 0, QString(), pos, m_ivAng, limits, out, false );
		}
		ExportRail( pos == low ? 1 : pos == high ? 3 : 2, QString(), pos, angles, limits, out, false );
		if ( pos == m_ivVoxelPos ) ExportRail( lift, QString( "raillift" ), pos, m_ivAng, limits, out, true );
		if ( pos == high ) break;
	}
}

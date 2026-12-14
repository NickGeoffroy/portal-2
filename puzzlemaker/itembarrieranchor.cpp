#include "itembarrier.h"
#include "brushcreation.h"
#include "barrierhelpers.h"
#include "editoractions.h"
#include "platformpicking.h"
#include "batchgeometry.h"

IntVector3D GetMins( const IntVector3D &, const IntVector3D & );
IntVector3D GetMaxs( const IntVector3D &, const IntVector3D & );
void ClampIntVector3D( const IntVector3D &, IntVector3D &, const IntVector3D & );
void glDepthMask( bool );
extern int g_glLineWidth;
void DrawLine( const QVector3D &, const QVector3D &, const QColor &, const QColor &, bool );

namespace
{
	QVector3D Center( const IntVector3D &pos )
	{
		return {{ pos.x() + .5f, pos.y() + .5f, pos.z() + .5f }};
	}

	template<class F>
	void VisitCells( const IntVector3D &lo, const IntVector3D &hi, F visit )
	{
		for ( int x = lo.x(); x <= hi.x(); ++x )
			for ( int y = lo.y(); y <= hi.y(); ++y )
				for ( int z = lo.z(); z <= hi.z(); ++z )
					visit( IntVector3D( x, y, z ) );
	}

	using Barriers = QVector<CEditorItemBase *>;

	// Overlapping barriers share a face. Only the lowest valid item ID draws or exports it.
	bool OwnsFace( const Barriers &items, const CItemBarrierAnchor *anchor, const IntVector3D &pos, bool preview = false )
	{
		if ( g_TestChamber.IsSolid( pos ) ) return false;
		unsigned owner = 0x7fffffffu;
		for ( int i = 0; i < items.Count(); ++i )
		{
			auto *other = static_cast<CItemBarrierAnchor *>( items[i] );
			if ( ( other->IsValid() || ( preview && other == anchor ) ) &&
				other->VoxelWithinExtents( pos ) && other->GetForward() == anchor->GetForward() )
				owner = MIN( owner, other->GetID() );
		}
		return owner == anchor->GetID() || ( preview && owner == 0x7fffffffu );
	}
}

CItemBarrierAnchor::CItemBarrierAnchor() : m_pHandles{} {}
CItemBarrierAnchor::~CItemBarrierAnchor() = default;
bool CItemBarrierAnchor::IsGlass() const { return GetSubType() == 0; }
VoxelSideBarrierState_t CItemBarrierAnchor::GetBarrierType() const { return VoxelSideBarrierState_t( GetSubType() ); }
bool CItemBarrierAnchor::IsFullyFormed() const { return m_pHandles[0] && m_pHandles[1] && m_pHandles[2]; }
bool CItemBarrierAnchor::HasExtents() const
{
	for ( auto *handle : m_pHandles ) if ( !handle || handle->IsMarkedAsDeleted() ) return false;
	return true;
}

void CItemBarrierAnchor::AddOutput( CEditorItemConnection *c )
{
	CEditorItemBase::AddOutput( c );
	if ( c->GetType() != CONNECTION_BARRIER_ANCHOR_TO_EXTENT ) return;
	for ( auto &handle : m_pHandles )
	{
		if ( handle ) continue;
		handle = static_cast<CItemBarrierExtent *>( c->GetReceiver() );
		break;
	}
}

void CItemBarrierAnchor::CreateSubItems()
{
	for ( int i = 0; i < 3; ++i )
	{
		auto *handle = static_cast<CItemBarrierExtent *>( g_ItemManager.CreateItem(
			QString( "ITEM_BARRIER_EXTENT" ), m_ivVoxelPos, IntVector3D() ) );
		if ( !handle ) return;
		m_pHandles[i] = handle;
		IntVector3D angles;
		VectorAngles( -m_ivUp, m_ivForward, angles );
		handle->SetAngles( angles );
		handle->Rotate( ( i + 1 ) * 90 );
		auto *added = new CAddObject( true, handle );
		auto *connection = g_ItemManager.CreateConnection( this, handle, CONNECTION_BARRIER_ANCHOR_TO_EXTENT, false, true );
		auto *placed = new CPlaceConnection( connection, true );
		CActionFactory::Get()->AddAction( added );
		CActionFactory::Get()->AddAction( placed );
	}
}

void CItemBarrierAnchor::OnDeleted()
{
	CEditorItemBase::OnDeleted();
	for ( auto *handle : m_pHandles )
		if ( handle ) CActionFactory::Get()->AddAction( new CAddObject( false, handle ) );
	g_ItemManager.m_bWorldChanged = true;
}

void CItemBarrierAnchor::OnWorldChanged()
{
	CEditorItemBase::OnWorldChanged();
	InvalidateTransforms();
}

void CItemBarrierAnchor::GetExtentDistances( int *distances, const IntVector3D &origin ) const
{
	for ( int i = 0; i < 3; ++i )
	{
		auto *handle = m_pHandles[i];
		int distance = handle ? IntVector3D::dotProduct( handle->GetVoxelPos() - origin, handle->GetForward() ) : 0;
		distances[i] = MAX( 0, distance );
	}
}

void CItemBarrierAnchor::UpdateExtentPositions( int *distances, bool record )
{
	if ( !HasExtents() ) return;
	for ( int i = 0; i < 3; ++i )
	{
		auto *handle = m_pHandles[i];
		auto *move = record ? new CMoveObject( handle, false ) : nullptr;
		if ( move ) move->SetStartData();
		IntVector3D angles;
		VectorAngles( -m_ivUp, m_ivForward, angles );
		handle->SetAngles( angles );
		handle->Rotate( ( i + 1 ) * 90 );
		handle->SetValidPos( m_ivVoxelPos + Scale( handle->GetForward(), distances[i] ), m_ivUp );
		if ( move )
		{
			move->SetEndData();
			CActionFactory::Get()->AddAction( move );
		}
	}
}

void CItemBarrierAnchor::CopyItemData( const CEditorItemBase *from )
{
	CEditorItemBase::CopyItemData( from );
	int distances[3];
	static_cast<const CItemBarrierAnchor *>( from )->GetExtentDistances( distances, from->GetVoxelPos() );
	UpdateExtentPositions( distances, false );
}

void CItemBarrierAnchor::SetConfig( int config )
{
	int distances[3];
	GetExtentDistances( distances, m_ivVoxelPos );
	Rotate( config * 10 );
	UpdateExtentPositions( distances, true );
}

void CItemBarrierAnchor::OnMoved( const IntVector3D &pos, const QVector3D &local, const IntVector3D &angles,
	const IntVector3D &newPos, const QVector3D &newLocal, const IntVector3D &newAngles )
{
	int distances[3];
	GetExtentDistances( distances, pos );
	CEditorItemBase::OnMoved( pos, local, angles, newPos, newLocal, newAngles );
	if ( !CActionFactory::Get()->m_bIgnoreNewActions )
	{
		UpdateExtentPositions( distances, true );
		InvalidateTransforms();
		Validate();
	}
	g_ItemManager.m_bWorldChanged = true;
}

int CItemBarrierAnchor::GetHandleIndexWithForward( const IntVector3D &axis ) const
{
	for ( int i = 0; i < 3; ++i )
		if ( m_pHandles[i] && m_pHandles[i]->GetForward() == axis ) return i;
	return 0;
}

void CItemBarrierAnchor::UpdateExtentBounds()
{
	if ( !HasExtents() )
	{
		m_ivMins = m_ivMaxs = m_ivVoxelPos;
		return;
	}
	int distances[3];
	GetExtentDistances( distances, m_ivVoxelPos );
	auto right = GetRight();
	auto a = m_ivVoxelPos + Scale( right, distances[GetHandleIndexWithForward( right )] );
	auto b = m_ivVoxelPos + Scale( -right, distances[GetHandleIndexWithForward( -right )] ) +
		Scale( m_ivUp, distances[GetHandleIndexWithForward( m_ivUp )] );
	m_ivMins = GetMins( a, b );
	m_ivMaxs = GetMaxs( a, b );
	ClampIntVector3D( IntVector3D(), m_ivMins, g_TestChamber.m_ivChamberSize );
	ClampIntVector3D( IntVector3D(), m_ivMaxs, g_TestChamber.m_ivChamberSize );
}

void CItemBarrierAnchor::GetBarrierExtents( IntVector3D &low, IntVector3D &high ) const
{
	low = m_ivMins;
	high = m_ivMaxs;
}

bool CItemBarrierAnchor::VoxelWithinExtents( const IntVector3D &pos ) const
{
	return HasExtents() && pos.x() >= m_ivMins.x() && pos.x() <= m_ivMaxs.x() &&
		pos.y() >= m_ivMins.y() && pos.y() <= m_ivMaxs.y() && pos.z() >= m_ivMins.z() && pos.z() <= m_ivMaxs.z();
}

bool CItemBarrierAnchor::AnyPartOfBarrierSelected() const
{
	if ( m_selectState == SELECT_STATE_SOLE_SELECTION ) return true;
	for ( auto *h : m_pHandles ) if ( h && h->GetSelectState() == SELECT_STATE_SOLE_SELECTION ) return true;
	return false;
}
bool CItemBarrierAnchor::ShouldHighlight() const { return AnyPartOfBarrierSelected(); }
float CItemBarrierAnchor::GetOffset() const { return m_ivForward.z() > 0 ? .08f : -.08f; }

bool CItemBarrierAnchor::ItemSurfaceBetweenVoxels( const IntVector3D &a, const IntVector3D &b, float &distance, int mask ) const
{
	if ( !( mask & ( IsGlass() ? 32 : 64 ) ) ) return false;
	if ( !( ( b == a - m_ivForward && VoxelWithinExtents( a ) ) ||
		( a == b - m_ivForward && VoxelWithinExtents( b ) ) ) ) return false;
	distance = GetOffset();
	return true;
}

void CItemBarrierAnchor::Validate()
{
	CEditorItemBase::Validate();
	if ( !GetInvalidFlag( INVALID_SUBMERGED_IN_GOO ) || m_ivForward.z() != -1 ) return;
	auto *cells = GetTransformedCollisionVoxels();
	bool submerged = false;
	for ( int i = 0; i < cells->Count() && !submerged; ++i )
	{
		const auto &cell = (*cells)[i];
		if ( !cell.m_bIsEmbedded && g_TestChamber.IsGoo( cell.m_ivPos ) )
			submerged = g_TestChamber.IsFullySubmerged( cell.m_ivPos );
	}
	SetInvalidFlag( INVALID_SUBMERGED_IN_GOO, submerged );
}

void CItemBarrierAnchor::RecomputeCollisionVoxels()
{
	UpdateExtentBounds();
	QVector<CEditorItemFactory::OccupiedVoxel> cells;
	bool glass = IsGlass();
	auto add = [&]( const IntVector3D &pos ) {
		auto &cell = cells[cells.AddToTail()];
		cell.MarkEntireSurface( m_ivForward );
		cell.m_ivPos = pos;
		cell.m_bIsAnchor = false;
		cell.m_fCollisionFlags = glass ? 65 : 33;
		cell.m_fCollisionTypeFlags = glass ? 32 : 64;
	};
	if ( HasExtents() )
		VisitCells( m_ivMins, m_ivMaxs, [&]( const IntVector3D &pos ) { if ( !g_TestChamber.IsSolid( pos ) ) add( pos ); } );
	else add( m_ivVoxelPos );
	cells[cells.AddToTail()].m_ivPos = m_ivVoxelPos;
	SetTransformedCollisionVoxels( cells );
}

void CItemBarrierAnchor::ExportIndividualBrush( const IntVector3D &pos, ExportLimitData_t &limits, QString *out )
{
	bool glass = GetBarrierType() == 0;
	VMFEntityGenericHeader( QString( glass ? "func_detail" : "func_brush" ), QString(), limits, out );
	if ( !glass && out )
	{
		*out += BarrierBrushProperties();
		auto center = Shift( Center( m_ivVoxelPos ), m_ivForward, .95f );
		for ( float &value : center.v ) value *= 128;
		*out += VMFIntVector3D( QString( "origin" ), IntVector3D::ApproximateQVector3D_Round( center ), 1 );
	}
	auto origin = Scale( pos, 128 ) + IntVector3D( 64, 64, 64 ) - Scale( m_ivForward, 63 );
	CExportSolid solid;
	GenerateBarrierSolid( origin, m_ivForward, GetForwardForEmbeddingHullPlane( m_ivForward ), {{128,128,.5f}},
		QString( glass ? "glass/glasswindow007a_less_shiny" : "metal/metalgrate018" ), solid, glass ? ALIGN_GLASS : ALIGN_GRATING );
	solid.Export( limits, out );
	if ( out ) *out += "}\n";
}

void CItemBarrierAnchor::ExportSurfaceBrushes( ExportLimitData_t &limits, QString *out )
{
	Barriers items;
	g_ItemManager.GetItemsOfDataType( QString( "ITEM_BARRIER" ), items );
	VisitCells( m_ivMins, m_ivMaxs, [&]( const IntVector3D &pos ) {
		if ( OwnsFace( items, this, pos ) ) ExportIndividualBrush( pos, limits, out );
	} );
}

void CItemBarrierAnchor::Export( ExportLimitData_t &limits, QString *out )
{
	if ( m_pItemData->m_instances.Count() )
		VisitCells( m_ivMins, m_ivMaxs, [&]( const IntVector3D &pos ) {
			if ( g_TestChamber.IsSolid( pos ) ) return;
			VMFEntityInstanceHeader( this, 0, m_pItemData->m_strTargetName, GetID(), limits, out );
			if ( !out ) return;
			*out += VMFIntVector3D( QString( "origin" ), Scale( pos, 128 ) + m_pItemData->m_ivExportOffset, 1 );
			*out += VMFEntityAngles( this );
			if ( GetOutputs().Count() ) *out += VMFEntityOutputs( this );
			*out += VMFEntityProperties( this );
			*out += VMFEntityFooter();
		} );
	ExportSurfaceBrushes( limits, out );
}

void CItemBarrierAnchor::ExportAllFrames( QString *out )
{
	Barriers items;
	g_ItemManager.GetItemsOfDataType( QString( "ITEM_BARRIER" ), items );
	// Edges are shared by perpendicular barriers in the same cell.
	struct EdgeCell { IntVector3D pos; unsigned used = 0; };
	QVector<EdgeCell> edges;
	auto face = [&]( const IntVector3D &pos, const IntVector3D &normal, int type = -1 ) {
		if ( g_TestChamber.IsSolid( pos ) ) return false;
		for ( int j = 0; j < items.Count(); ++j )
		{
			auto *part = static_cast<CItemBarrierAnchor *>( items[j] );
			if ( part->IsValid() && part->VoxelWithinExtents( pos ) && part->GetForward() == normal &&
				( type == -1 || part->GetBarrierType() == type ) ) return true;
		}
		return false;
	};
	for ( int i = 0; i < items.Count(); ++i )
	{
		auto *anchor = static_cast<CItemBarrierAnchor *>( items[i] );
		auto *data = anchor->m_pItemData;
		auto &limits = g_ExportLimitDetailedData.GetItemExportLimit( data->m_nItemIndex );
		const auto &f = anchor->m_ivForward;
		int type = anchor->GetBarrierType();
		auto low = anchor->m_ivMins, high = anchor->m_ivMaxs;
		auto light = anchor->m_ivVoxelPos;
		auto distance = [&]( const IntVector3D &p ) { return ( Scale( p, 2 ) - low - high ).lengthSquared(); };
		VisitCells( low, high, [&]( const IntVector3D &pos ) {
			if ( g_TestChamber.IsSolid( pos ) ) return;
			if ( distance( pos ) < distance( light ) ) light = pos;
			if ( !OwnsFace( items, anchor, pos ) ) return;
			int n = 0;
			while ( n < edges.Count() && edges[n].pos != pos ) ++n;
			if ( n == edges.Count() ) edges[edges.AddToTail()].pos = pos;
			auto &used = edges[n].used;
			auto edge = []( const IntVector3D &a, const IntVector3D &b ) {
				int x = NormalSurface( a ), y = NormalSurface( b );
				return 1u << ( MIN( x, y ) * 6 + MAX( x, y ) );
			};
			auto up = anchor->m_ivUp;
			for ( int k = 0; k < 4; ++k, up = IntVector3D::crossProduct( f, up ) )
			{
				unsigned bit = edge( up, -f );
				if ( used & bit ) continue;
				auto side = IntVector3D::crossProduct( f, up );
				IntVector3D angles;
				VectorAngles( up, f, angles );
				auto emit = [&]( int index ) {
					VMFEntityInstanceHeader( anchor, index, data->m_strTargetName, anchor->GetID(), limits, out );
					if ( !out ) return;
					*out += VMFIntVector3D( QString( "origin" ), Scale( pos, 128 ) + data->m_ivExportOffset, 1 );
					*out += VMFIntVector3D( QString( "angles" ), angles, 1 );
					*out += VMFEntityFooter();
				};
				bool joined = face( pos + up, f, type ) && !face( pos, -up );
				// An interior seam can need a cap, but only full frames occupy an edge.
				for ( int part = 0; part < 2; ++part )
				{
					int end = ( part == 0 ) == joined ? 1 : -1;
					auto dir = Scale( side, end );
					bool occupied = ( used & ( edge( up, dir ) | edge( -f, dir ) ) ) != 0;
					bool along = face( pos + dir, f, type );
					if ( joined )
					{
						if ( !occupied && along && g_TestChamber.IsSolid( pos + up + dir ) )
						{
							emit( end > 0 ? 8 : 4 );
							break;
						}
						continue;
					}
					bool straight = along && !face( pos, -dir ) && ( !face( pos + f, -up ) ||
						( face( pos + dir, -up ) && !g_TestChamber.IsSolid( pos + dir + f ) ) );
					emit( ( end > 0 ? 5 : 1 ) + ( occupied ? 2 : straight ? 1 : 0 ) );
				}
				if ( !joined ) used |= bit;
			}
		} );
		QString target;
		target.Format( "%s%u-lighting", data->m_strTargetName.Get(), anchor->GetID() );
		VMFEntityGenericHeader( QString( "info_lighting" ), target, limits, out );
		if ( !out ) continue;
		auto origin = Shift( Center( light ), f, -.45f );
		for ( float &v : origin.v ) v *= 128;
		*out += VMFQVector3D( QString( "origin" ), origin, 1 );
		*out += VMFEntityFooter();
	}
}

void CItemBarrierAnchor::RenderLines( bool ghost )
{
	if ( !HasExtents() || !AnyPartOfBarrierSelected() ) return;
	auto right = GetRight();
	auto offset = m_vecLocalPos;
	offset = Shift( offset, m_ivForward, -.45f );
	auto endpoint = [&]( const IntVector3D &dir ) {
		auto *h = m_pHandles[GetHandleIndexWithForward( dir )];
		return Shift( Center( h->GetVoxelPos() ), h->GetForward(), .5f );
	};
	auto draw = [&]( int mode, int width, QColor color ) {
		g_glLineWidth = width;
		glBegin( mode, 2 );
		auto line = [&]( QVector3D a, QVector3D b ) {
			for ( int i = 0; i < 3; ++i )
			{
				a.v[i] += offset.v[i];
				b.v[i] += offset.v[i];
			}
			DrawLine( a, b, color, color, true );
		};
		line( endpoint( right ), endpoint( -right ) );
		line( Shift( Center( m_ivVoxelPos ), m_ivUp, -.5f ), endpoint( m_ivUp ) );
		glEnd();
	};
	glLoadName( 0 );
	bool glass = IsGlass();
	if ( ghost ) draw( 0x44415551, 2, { glass ? 0x46ead8b2u : 0x46b7f1ffu } );
	else
	{
		draw( 0x44415551, 4, { glass ? 0x73edbe61u : 0x7c64e0f3u } );
		draw( 0x454e494c, 1, { glass ? 0xe1f6efe0u : 0xe1e0eff6u } );
	}
}

static void Vertices( const QVector3D (&quad)[4] )
{
	for ( auto &v : quad ) glVertex3f( v.v[0], v.v[1], v.v[2] );
}

static float CameraDot( const IntVector3D &normal )
{
	auto *v = GetViewport();
	return normal.x() * v->m_camera.cameraX + normal.y() * v->m_camera.cameraY + normal.z() * v->m_camera.cameraVertical;
}

void CItemBarrierAnchor::RenderFrames()
{
	Barriers items;
	g_ItemManager.GetItemsOfDataType( QString( "ITEM_BARRIER" ), items );
	glLoadName( 4 );
	bool picking = ( GetViewport()->m_iEnabledGeometryTypes & 32 ) != 0;
	if ( picking ) qglColor( { 0xffffffffu } );
	CBatchGeometryQuadPrivate batch;
	const IntVector3D directions[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
	VisitCells( m_ivMins, m_ivMaxs, [&]( const IntVector3D &pos ) {
		if ( !OwnsFace( items, this, pos, true ) ) return;
		for ( auto &dir : directions )
		{
			if ( IntVector3D::dotProduct( dir, m_ivForward ) ) continue;
			auto next = pos + dir;
			bool joined = false, crossing = false;
			for ( int i = 0; i < items.Count(); ++i )
			{
				auto *other = static_cast<CItemBarrierAnchor *>( items[i] );
				if ( !other->IsValid() && other != this ) continue;
				bool adjacent = other->VoxelWithinExtents( next );
				if ( adjacent && other->GetForward() == m_ivForward && other->GetSubType() == GetSubType() ) joined = true;
				if ( VoxelWithinExtents( next ) && ( ( other->VoxelWithinExtents( pos ) && other->GetForward() == -dir ) ||
					( adjacent && other->GetForward() == dir ) ) ) crossing = true;
			}
			if ( joined && !crossing && g_TestChamber.IsSolid( pos ) == g_TestChamber.IsSolid( next ) ) continue;

			auto along = IntVector3D::crossProduct( dir, m_ivForward );
			auto center = Shift( Center( pos ), m_ivForward, -.42f );
			auto corner = [&]( float side, float depth, float end ) {
				return Shift( Shift( Shift( center, dir, side ), m_ivForward, depth ), along, end );
			};
			auto a = corner( .45f, 0, -.5f ), b = corner( .45f, 0, .5f );
			auto c = corner( .5f, -.05f, -.5f ), d = corner( .5f, -.05f, .5f );
			auto e = corner( .5f, .05f, -.5f ), f = corner( .5f, .05f, .5f );
			const QVector3D faces[][4] = { {a,c,d,b}, {b,f,e,a}, {f,d,c,e} };
			if ( picking )
			{
				glPushName( GetID() );
				glPushName( pos.x() );
				glPushName( pos.y() );
				glPushName( pos.z() );
				glPushName( 0 );
				glPushName( NormalSurface( -dir ) );
				glBegin( 0x44415551, 3 );
				for ( auto &face : faces ) Vertices( face );
				glEnd();
				for ( int i = 0; i < 6; ++i ) glPopName();
			}
			else
			{
				bool glass = IsGlass();
				int axis = dir.x() ? 0 : dir.y() ? 1 : 2;
				auto gray = []( unsigned shade ) { return QColor{ 0xff000000u | shade * 0x010101u }; };
				QColor light{ glass ? 0xffffffffu : 0x96969696u };
				auto mid = gray( ( glass ? 190 : 100 ) + 30 * axis );
				auto dark = gray( ( glass ? 150 : 75 ) + 15 * axis );
				batch.AddQuad( faces[0], light, mid );
				batch.AddQuad( faces[1], mid, dark );
				batch.AddQuad( faces[2], dark, mid );
			}
		}
	} );
	batch.Draw();
}

void CItemBarrierAnchor::RenderSurface()
{
	auto *view = GetViewport();
	bool picking = ( view->m_iEnabledGeometryTypes & 32 ) != 0;
	auto *selected = g_ItemManager.GetSelectedItem();
	float dot = CameraDot( m_ivForward );
	auto normal = dot > 0 ? -m_ivForward : m_ivForward;
	bool placing = selected && selected->m_pItemData && selected->m_pItemData->m_bCanAnchorOnBarriers &&
		selected->IsValidNormal( normal ) && selected != this &&
		( g_nOpState == VWPT_PRESS_PIECE || g_nOpState == VWPT_PRESS_PIECE_LOCK );
	if ( picking && !placing ) return;
	Barriers items;
	g_ItemManager.GetItemsOfDataType( QString( "ITEM_BARRIER" ), items );
	QColor color{ 0xffffffffu };
	if ( picking ) qglColor( color );
	else if ( IsGlass() )
	{
		unsigned alpha = AnyPartOfBarrierSelected() || placing ? 120 : 36;
		float intensity = .75f + .25f * ( dot < 0 ? -dot : dot );
		color.rgba = ( alpha << 24 ) | ( int( 240 * intensity ) << 16 ) |
			( int( 164 * intensity ) << 8 ) | int( 58 * intensity );
	}
	glDepthMask( false );
	glLoadName( 13 );
	CBatchGeometrySurfaceTexturePrivate textured;
	CBatchGeometryQuadPrivate plain;
	auto right = GetRight();
	VisitCells( m_ivMins, m_ivMaxs, [&]( const IntVector3D &pos ) {
		if ( !OwnsFace( items, this, pos, true ) ) return;
		auto center = Shift( Center( pos ), m_ivForward, -.42f );
		auto a = Shift( center, right, .5f ), b = Shift( center, right, -.5f );
		QVector3D front[] = { Shift( a, m_ivUp, .5f ), Shift( a, m_ivUp, -.5f ),
			Shift( b, m_ivUp, -.5f ), Shift( b, m_ivUp, .5f ) };
		QVector3D back[] = { front[0], front[3], front[2], front[1] };
		if ( picking )
		{
			auto cell = normal == m_ivForward ? pos : pos + normal;
			glPushName( NormalSurface( normal ) );
			glPushName( cell.x() );
			glPushName( cell.y() );
			glPushName( cell.z() );
			glPushName( int( GetOffset() * 128 ) );
			glBegin( 0x44415551, 2 );
			Vertices( front );
			Vertices( back );
			glEnd();
			for ( int i = 0; i < 5; ++i ) glPopName();
		}
		else if ( IsGlass() )
		{
			plain.AddQuad( front, color, color );
			plain.AddQuad( back, color, color );
		}
		else
		{
			const float uv[][2] = { {0,0}, {1,0}, {1,1}, {0,1} };
			const float reverse[][2] = { {0,0}, {0,1}, {1,1}, {1,0} };
			textured.AddQuad( front, color, color, uv, view->gratingTexture );
			textured.AddQuad( back, color, color, reverse, view->gratingTexture );
		}
	} );
	plain.Draw();
	textured.Draw();
	glDepthMask( true );
}

void CItemBarrierAnchor::RenderOpaque()
{
	auto pos = Shift( GetPos(), m_ivForward, -.45f );
	GetViewport()->DrawDisplayListModel( GetModel( 0 ), GetRenderColor(), pos, m_ivAng, 9, m_ID, 0, 0.f );
	RenderFrames();
}

void CItemBarrierAnchor::RenderGhost()
{
	if ( GetViewport()->m_iEnabledGeometryTypes & 8 ) RenderLines( true );
}

void CItemBarrierAnchor::RenderTranslucent()
{
	if ( !( GetViewport()->m_iEnabledGeometryTypes & 8 ) ) return;
	RenderSurface();
	RenderLines( false );
}

void CItemBarrierAnchor::RenderPickingHelpers() { RenderSurface(); }

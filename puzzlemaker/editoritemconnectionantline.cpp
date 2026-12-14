#include "antline_routing.h"
#include "mathlib/vector.h"

void VectorAngles( const IntVector3D &, const IntVector3D &, IntVector3D & );
QVector3D GetCenterOnPlane( const IntVector3D &, Orientation_t );
Orientation_t GetOppositeSide( Orientation_t );
void DrawConnectionLine( CEditorItemBase *, CEditorItemBase *, const QColor & );
void glPushMatrix();
void glPopMatrix();
void glEnable( int );
void glDisable( int );
void glBindTexture( int, int );
void glTexCoord2f( float, float );
void glColor4ub( unsigned char, unsigned char, unsigned char, unsigned char );
void glBegin( int, int );
void glVertex3f( float, float, float );
void glEnd();

namespace
{
	using AntLineRouting::Normal;
	using Point = CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t;
	using Priorities = QVector<QVector<Point>>;
	using Start = CEditorItemFactory::ItemConnectionTransformedStartPoint_t;

	Vector Vec( const QVector3D &p ) { return Vector( p.v[0], p.v[1], p.v[2] ); }
	Vector Vec( const IntVector3D &p ) { return Vector( p.x(), p.y(), p.z() ); }
	QVector3D Pos( const Vector &v ) { return {{ v.x, v.y, v.z }}; }

	bool Near( const QVector3D &a, const QVector3D &b )
	{
		for ( int i = 0; i < 3; ++i )
			if ( fabsf( a.v[i] - b.v[i] ) > .01f ) return false;
		return true;
	}

	template <typename T> AntLineNode_t *Node( const T &point )
	{
		return g_TestChamber.GetAntLineNode( point.m_ivVoxelPos, point.m_planeSide, point.m_vPos );
	}

	struct Endpoint
	{
		const Start *start = nullptr;
		int priority, index;
		void Set( const Start &s, int p, int i ) { start = &s; priority = p; index = i; }
		void InitPanel( SignagePanel_t &panel, IndicatorSignageType_t sign, IndicatorPanelType_t indicator ) const
		{
			if ( !start ) return;
			panel.Init( sign, indicator, start->m_vPos, start->m_vSignageOffset, start->m_ivVoxelPos,
				start->m_planeSide, start->m_ivDir );
		}
	};

	Endpoint FindSign( CEditorItemBase *item, const Priorities &groups )
	{
		Endpoint result;
		for ( int p = 0; p < groups.Count(); ++p )
			for ( int i = 0; i < groups[p].Count(); ++i )
			{
				const auto &s = groups[p][i].m_start;
				if ( item->IsConnectionPointAvailable( p, i ) &&
					g_TestChamber.IsValidAntLinePosition( s.m_ivVoxelPos, s.m_planeSide, s.m_vPos ) )
				{
					result.Set( s, p, i );
					return result;
				}
			}
		return result;
	}

	// Work backwards from the receiver. Reserve the short, fixed part at
	// each sender so tracing the winning path reaches the item itself.
	bool ReserveSender( const Point &pt )
	{
		auto *node = Node( pt.m_start );
		auto *offset = Node( pt.m_offset );
		if ( !node || !offset ) return false;
		auto dir = NormalSurface( -pt.m_start.m_ivDir );
		int index = AntLineRouting::NeighborIndex( *node, dir );
		if ( index < 0 && node != offset ) return false;
		auto reverse = GetOppositeSide( dir );
		while ( node != offset )
		{
			if ( !node || !g_TestChamber.IsValidAntLineNode( node ) ) return false;
			node->m_bProcessed = true;
			node->m_nCost = 0;
			node->m_fromDir = reverse;
			node->m_pFrom = node->m_neighborNodes[index];
			node = node->m_pFrom;
		}
		return true;
	}

	AntLineNode_t *SeedReceiver( const Point &pt )
	{
		auto *start = Node( pt.m_start );
		auto *offset = Node( pt.m_offset );
		if ( !start || !offset ) return nullptr;
		auto dir = NormalSurface( -pt.m_start.m_ivDir );
		int index = AntLineRouting::NeighborIndex( *start, dir );
		start->m_nCost = 0;
		if ( index < 0 && start != offset ) return nullptr;
		for ( auto *node = start; node != offset; node = node->m_neighborNodes[index] )
		{
			if ( !node || !g_TestChamber.IsValidAntLineNode( node ) ) return nullptr;
			if ( node->m_bProcessed ) return node->m_neighborNodes[index] == offset ? start : nullptr;
		}
		for ( auto *node = start; node != offset; )
		{
			node->m_bProcessed = true;
			node->m_fromDir = dir;
			auto *next = node->m_neighborNodes[index];
			next->m_pFrom = node;
			next->m_nCost = node->m_nCost + 1;
			node = next;
		}
		offset->m_fromDir = NormalSurface( -pt.m_offset.m_ivDir );
		return offset;
	}
}

int GetAntLineDirectionIndexToNeighborFromDir( AntLineNode_t *node, Orientation_t dir )
{
	return AntLineRouting::NeighborIndex( *node, dir );
}

bool CanCrossNode( const IntVector3D &dir, AntLineNode_t *a, AntLineNode_t *b )
{
	return AntLineRouting::CanCross( dir, *a, *b );
}

CEditorItemConnectionAntLine::CEditorItemConnectionAntLine() : m_bHighlight( false )
{
	SetType( CONNECTION_STANDARD );
	ResetAntLine();
}

CEditorItemConnectionAntLine::~CEditorItemConnectionAntLine() = default;
void CEditorItemConnectionAntLine::Highlight( bool on ) { m_bHighlight = on; }
void CEditorItemConnectionAntLine::OnUpdate() { ResetAntLine(); }
bool CEditorItemConnectionAntLine::ShouldFrameUpdate() const { return !m_bDoneFloodMap; }

void CEditorItemConnectionAntLine::ResetAntLine()
{
	m_AntLinePath.Purge();
	m_nCurrentPriority = 0;
	m_bNeedsRecomputeAntLine = true;
	m_bDoneFloodMap = false;
}

ConnectionVisibility_t CEditorItemConnectionAntLine::GetConnectionVisibility() const
{
	auto a = GetSender()->GetConnectionVisibility();
	auto b = GetReceiver()->GetConnectionVisibility();
	return a > b ? a : b;
}

IndicatorPanelType_t CEditorItemConnectionAntLine::GetEndPanelIndicatorType() const
{
	return m_receiverPanel.m_indicatorPanelType;
}

IndicatorPanelType_t CEditorItemConnectionAntLine::GetIndicatorPanelType()
{
	auto *receiver = GetReceiver();
	const auto &type = receiver->m_pItemData->m_strType;
	auto delay = GetSender()->GetPropertyValue( ITEM_PROPERTY_TIMER_DELAY );
	if ( delay.Length() && !( delay == "0" ) )
	{
		if ( type == "ITEM_DROPPER_CUBE" && receiver->GetInputCountForType( CONNECTION_STANDARD ) == 1 )
			return INDICATOR_PANEL_NONE;
		return INDICATOR_PANEL_TIMER;
	}
	if ( receiver->GetInputCountForType( GetType() ) >= 2 || type == "ITEM_EXIT_DOOR" || type == "ITEM_COOP_EXIT_DOOR" )
		return INDICATOR_PANEL_UNCHECKED;
	return INDICATOR_PANEL_NONE;
}

void CEditorItemConnectionAntLine::RecomputeAntLine()
{
	g_TestChamber.ResetAntLineTempData();
	m_queueVector.Purge();
	m_nCurrentQueueIndex = INT_MAX;
	m_nIteration = 0;
	m_bDoneFloodMap = m_bNeedsRecomputeAntLine = false;
	auto *sender = GetSender(), *receiver = GetReceiver();
	auto visibility = GetConnectionVisibility();
	bool hidden = sender->IsCollidingWith( receiver ) || visibility == CONNECTION_VISIBILITY_NONE;
	const Priorities *from = nullptr, *to = nullptr;
	if ( !hidden )
	{
		from = &sender->GetTransformedConnectionPriorities();
		to = &receiver->GetTransformedConnectionPriorities();
	}

	bool available = false;
	if ( !hidden && visibility == CONNECTION_VISIBILITY_ANTLINE )
	{
		for ( int p = 0; p < from->Count(); ++p )
			for ( int i = 0; i < (*from)[p].Count(); ++i )
			{
				const auto &pt = (*from)[p][i];
				if ( sender->IsConnectionPointAvailable( p, i ) && pt.IsValidPosition() && ReserveSender( pt ) )
					available = true;
			}
	}
	if ( available )
	{
		for ( ; m_nCurrentPriority < to->Count(); ++m_nCurrentPriority )
		{
			const auto &group = (*to)[m_nCurrentPriority];
			for ( int i = 0; i < group.Count(); ++i )
			{
				if ( !receiver->IsConnectionPointAvailable( m_nCurrentPriority, i ) || !group[i].IsValidPosition() ) continue;
				auto *node = SeedReceiver( group[i] );
				if ( !node ) continue;
				int cost = node->m_nCost;
				while ( m_queueVector.Count() <= cost ) m_queueVector.AddToTail();
				m_queueVector[cost].AddToTail( node );
				if ( cost < m_nCurrentQueueIndex ) m_nCurrentQueueIndex = cost;
			}
			if ( m_queueVector.Count() ) return;
		}
	}

	m_bDoneFloodMap = true;
	m_AntLinePath.Purge();
	m_RenderPath.Purge();
	m_senderPanel.Reset();
	m_receiverPanel.Reset();
	if ( hidden ) return;
	auto end = FindSign( receiver, *to );
	auto start = FindSign( sender, *from );
	if ( !end.start && !start.start ) return;
	auto panel = GetIndicatorPanelType();
	auto sign = GetAntLineTextureManager()->GetIndicatorSignageType();
	if ( end.start )
	{
		end.InitPanel( m_receiverPanel, sign, panel );
		receiver->ConnectItemToConnectionPoint( sender, end.priority, end.index );
	}
	if ( start.start )
	{
		start.InitPanel( m_senderPanel, sign, INDICATOR_PANEL_NONE );
		sender->ConnectItemToConnectionPoint( receiver, start.priority, start.index );
	}
}

void CEditorItemConnectionAntLine::FloodMap()
{
	AntLineRouting::FloodMap( m_queueVector, m_nCurrentQueueIndex, m_nIteration, m_bDoneFloodMap );
}

void CEditorItemConnectionAntLine::FrameUpdate()
{
	if ( !g_TestChamber.m_bDoneGeneratingAntLineMap || !g_TestChamber.m_bDoneNeighboringSurfaces ) return;
	if ( m_bNeedsRecomputeAntLine ) RecomputeAntLine();
	if ( m_bDoneFloodMap ) return;
	while ( !m_bDoneFloodMap && g_TestChamber.CanUpdateAntLine() ) FloodMap();
	if ( !m_bDoneFloodMap ) return;
	g_TestChamber.m_nMaxCost = m_queueVector.Count() - 1;
	ComputeAntLinePath();
	ComputeRenderPath();
}

void CEditorItemConnectionAntLine::AddAntLinePathSegment( const QVector3D &start, const QVector3D &end,
	Orientation_t side, IndicatorDotType_t type )
{
	Vector along = Vec( end ) - Vec( start );
	if ( Near( start, end ) )
	{
		IntVector3D x, y;
		GetXYonPlane( side, x, y );
		along = Vec( x );
	}
	else VectorNormalize( along );
	// The nodes are dot centers, so extend the strip by half a dot at each end.
	along *= .0625f;
	m_AntLinePath.AddToHead( AntLinePath_t{ Pos( Vec( start ) - along ), Pos( Vec( end ) + along ), side, type } );
}

void CEditorItemConnectionAntLine::ComputeAntLinePath()
{
	m_AntLinePath.Purge();
	auto *sender = GetSender(), *receiver = GetReceiver();
	const auto &from = sender->GetTransformedConnectionPriorities();
	Endpoint start, end;
	int best = m_queueVector.Count();
	for ( int p = 0; p < from.Count() && !start.start; ++p )
		for ( int i = 0; i < from[p].Count(); ++i )
		{
			const auto &pt = from[p][i];
			if ( !sender->IsConnectionPointAvailable( p, i ) || !pt.IsValidPosition() ) continue;
			auto *node = Node( pt.m_offset );
			if ( node && node->m_bProcessed && node->m_nCost < best )
			{
				best = node->m_nCost;
				start.Set( pt.m_start, p, i );
			}
		}

	auto *first = start.start ? Node( *start.start ) : nullptr;
	if ( !first )
	{
		++m_nCurrentPriority;
		m_bNeedsRecomputeAntLine = true;
		m_bDoneFloodMap = false;
		return;
	}
	m_senderPanel.Reset();
	m_receiverPanel.Reset();
	const auto &to = receiver->GetTransformedConnectionPriorities();
	auto *last = first;
	AntLineNode_t *previous = nullptr;
	while ( last->m_pFrom )
	{
		if ( last->m_pFrom == previous ) return;
		if ( last->m_pFrom == last )
		{
			last->m_pFrom = nullptr;
			break;
		}
		previous = last;
		last = last->m_pFrom;
	}
	for ( int p = 0; p < to.Count() && !end.start; ++p )
		for ( int i = 0; i < to[p].Count() && !end.start; ++i )
			if ( receiver->IsConnectionPointAvailable( p, i ) && Near( to[p][i].m_start.m_vPos, last->m_vPos ) )
				end.Set( to[p][i].m_start, p, i );
	if ( !end.start ) return;

	// Each straight run occupies one axis. A corner occupies both. A fold
	// onto the next face ends the strip without adding a corner dot.
	previous = nullptr;
	for ( auto *node = first; node; )
	{
		const auto side = node->m_pParentSurface->m_side;
		const auto dir = node->m_fromDir;
		if ( !previous || ( dir != previous->m_fromDir && dir != previous->m_pParentSurface->m_side &&
			dir != GetOppositeSide( previous->m_pParentSurface->m_side ) ) )
		{
			AddAntLinePathSegment( node->m_vPos, node->m_vPos, side, INDICATOR_DOT_CORNER );
			node->m_bAntLineX = node->m_bAntLineY = true;
			previous = node;
			node = node->m_pFrom;
			continue;
		}
		IntVector3D x, y;
		GetXYonPlane( side, x, y );
		bool alongX = IntVector3D::dotProduct( x, Normal( dir ) ) != 0;
		bool alongY = IntVector3D::dotProduct( y, Normal( dir ) ) != 0;
		auto *begin = node;
		do
		{
			node->m_bAntLineX = alongX;
			node->m_bAntLineY = alongY;
			previous = node;
			node = node->m_pFrom;
		} while ( node && node->m_pParentSurface->m_side == side && node->m_fromDir == dir );
		AddAntLinePathSegment( begin->m_vPos, previous->m_vPos, side, INDICATOR_DOT_FULL );
	}

	end.InitPanel( m_receiverPanel, INDICATOR_SIGNAGE_NONE, GetIndicatorPanelType() );
	sender->ConnectItemToConnectionPoint( receiver, start.priority, start.index );
	receiver->ConnectItemToConnectionPoint( sender, end.priority, end.index );
}

void CEditorItemConnectionAntLine::ComputeRenderPath()
{
	m_RenderPath.Purge();
	for ( int i = 0; i < m_AntLinePath.Count(); ++i ) m_RenderPath.AddToTail( m_AntLinePath[i] );
}

void CEditorItemConnectionAntLine::OnWorldMoved( const IntVector3D &offset )
{
	auto move = [&]( QVector3D &v ) { v = Pos( Vec( v ) + Vec( offset ) ); };
	for ( int i = 0; i < m_RenderPath.Count(); ++i )
	{
		move( m_RenderPath[i].m_vStart );
		move( m_RenderPath[i].m_vEnd );
	}
	for ( int i = 0; i < 4; ++i )
	{
		move( m_senderPanel.m_panelQuad[i] );
		move( m_senderPanel.m_signageQuad[i] );
		move( m_receiverPanel.m_panelQuad[i] );
		move( m_receiverPanel.m_signageQuad[i] );
	}
}

void SignagePanel_t::Reset()
{
	m_indicatorSignageType = INDICATOR_SIGNAGE_NONE;
	m_indicatorPanelType = INDICATOR_PANEL_NONE;
	m_SignagePlane = m_panelPlane = INVALID_ORIENTATION;
}

namespace
{
	void SignQuad( QVector3D *quad, const Vector &center, const IntVector3D &x, const IntVector3D &y )
	{
		Vector u = Vec( x ) * .1125f, v = Vec( y ) * .1125f;
		quad[0] = Pos( center - u + v );
		quad[1] = Pos( center - u - v );
		quad[2] = Pos( center + u - v );
		quad[3] = Pos( center + u + v );
	}
}

void SignagePanel_t::Init( IndicatorSignageType_t sign, IndicatorPanelType_t panel, const QVector3D &start,
	const QVector3D &offset, const IntVector3D &voxel, Orientation_t plane, const IntVector3D &dir )
{
	m_indicatorSignageType = sign;
	m_indicatorPanelType = panel;
	m_ivPanelVoxelPos = voxel;
	m_panelPlane = m_SignagePlane = plane;
	IntVector3D x, y;
	GetXYonPlane( plane, x, y );
	auto a = Vec( start ), b = Vec( offset );
	if ( panel != INDICATOR_PANEL_NONE )
	{
		SignQuad( m_panelQuad, ( a + b ) * .5f, x, y );
		const auto axis = -dir;
		const auto along = Vec( axis );
		const auto center = Vec( GetCenterOnPlane( voxel, plane ) );
		a += along * .25f;
		b += along * .25f;
		// If the sign extends beyond the voxel, wrap it onto the adjoining face.
		if ( DotProduct( b - center, along ) + .5f > 1.f )
		{
			auto normal = Normal( plane );
			int turn = g_TestChamber.IsSolid( voxel + axis ) ? 1 :
				( g_TestChamber.IsSolid( voxel + axis - normal ) ? 0 : -1 );
			if ( turn )
			{
				auto edge = [&]( const QVector3D &point, float inset )
				{
					auto v = Vec( point );
					return v + along * ( .5f - DotProduct( v - center, along ) ) + Vec( normal ) * ( inset * turn );
				};
				a = edge( start, .0625f );
				b = edge( offset, .125f );
				m_SignagePlane = NormalSurface( turn == 1 ? -axis : axis );
			}
		}
		if ( !g_TestChamber.IsValidAntLinePosition( voxel, m_SignagePlane, Pos( a ) ) ||
			!g_TestChamber.IsValidAntLinePosition( voxel, m_SignagePlane, Pos( b ) ) )
		{
			m_indicatorSignageType = INDICATOR_SIGNAGE_NONE;
			return;
		}
		GetXYonPlane( m_SignagePlane, x, y );
	}
	SignQuad( m_signageQuad, ( a + b ) * .5f, x, y );
}

CEditorItemBase *CEditorItemConnectionAntLine::CreateIndicatorPanelItem()
{
	const auto &p = m_receiverPanel;
	if ( p.m_indicatorPanelType == INDICATOR_PANEL_NONE ) return nullptr;
	bool timer = p.m_indicatorPanelType == INDICATOR_PANEL_TIMER;
	auto normal = Normal( p.m_panelPlane );
	auto center = ( Vec( p.m_panelQuad[0] ) + Vec( p.m_panelQuad[2] ) ) * .5f;
	auto local = center - Vec( GetCenterOnPlane( p.m_ivPanelVoxelPos, normal ) );
	IntVector3D x, y, angles;
	GetXYonPlane( p.m_panelPlane, x, y );
	VectorAngles( y, normal, angles );
	QString name( timer ? "ITEM_INDICATOR_PANEL_TIMER" : "ITEM_INDICATOR_PANEL" );
	auto *item = g_ItemManager.CreateItem( name, p.m_ivPanelVoxelPos, angles );
	if ( !item ) return nullptr;
	item->SetLocalPos( Pos( local ) );
	item->SetPropertyValue( ITEM_PROPERTY_IS_PANEL_TIMER, QString( timer ? "1" : "0" ), true );
	if ( timer ) item->SetPropertyValue( ITEM_PROPERTY_TIMER_DELAY, GetSender()->GetPropertyValue( ITEM_PROPERTY_TIMER_DELAY ), true );
	return item;
}

namespace
{
	const int texture2D = 0x44325854;
	const int quads = 0x44415551;

	void Vertex( float u, float v, const Vector &pos )
	{
		glTexCoord2f( u, v );
		glVertex3f( pos.x, pos.y, pos.z );
	}

	void DrawPanel( unsigned texture, const QVector3D *quad, Orientation_t plane )
	{
		auto lift = Vec( Normal( plane ) ) * .02f;
		glBindTexture( texture2D, texture );
		glBegin( quads, 1 );
		Vertex( 0, 1, Vec( quad[0] ) + lift );
		Vertex( 0, 0, Vec( quad[1] ) + lift );
		Vertex( 1, 0, Vec( quad[2] ) + lift );
		Vertex( 1, 1, Vec( quad[3] ) + lift );
		glEnd();
	}
}

void CEditorItemConnectionAntLine::DrawSignage( const SignagePanel_t &panel )
{
	glPushMatrix();
	glEnable( texture2D );
	glColor4ub( 255, 255, 255, 255 );
	auto *manager = GetAntLineTextureManager();
	if ( panel.m_indicatorPanelType != INDICATOR_PANEL_NONE )
		DrawPanel( manager->GetIndicatorPanelTexture( panel.m_indicatorPanelType ), panel.m_panelQuad, panel.m_panelPlane );
	if ( panel.m_indicatorSignageType != INDICATOR_SIGNAGE_NONE )
		DrawPanel( manager->GetIndicatorSignageTexture( panel.m_indicatorSignageType ), panel.m_signageQuad, panel.m_SignagePlane );
	glDisable( texture2D );
	glPopMatrix();
}

void CEditorItemConnectionAntLine::DrawAntLine( const AntLinePath_t &path, const QColor &color )
{
	unsigned c = color.rgba;
	glColor4ub( c & 255, ( c >> 8 ) & 255, ( c >> 16 ) & 255, c >> 24 );
	auto normal = Vec( Normal( path.m_surfaceSide ) );
	auto a = Vec( path.m_vStart ), b = Vec( path.m_vEnd );
	auto dir = b - a;
	float count = float( int( dir.Length() * 8.f + .5f ) );
	VectorNormalize( dir );
	auto half = CrossProduct( normal, dir ) * .0625f;
	a += normal * .01f;
	b += normal * .01f;
	glPushMatrix();
	glEnable( texture2D );
	auto strip = [&]( IndicatorDotType_t type, const Vector &first, const Vector &last )
	{
		glBindTexture( texture2D, GetAntLineTextureManager()->GetIndicatorDotTexture( type ) );
		glBegin( quads, 1 );
		Vertex( 0, count, first - half );
		Vertex( 1, count, first + half );
		Vertex( 1, 0, last + half );
		Vertex( 0, 0, last - half );
		glEnd();
	};
	strip( path.m_indicatorDotType, b, a );
	strip( INDICATOR_DOT_HOLLOW, a, b );
	glDisable( texture2D );
	glPopMatrix();
}

void CEditorItemConnectionAntLine::Render()
{
	if ( !( GetViewport()->m_iEnabledGeometryTypes & 8 ) ) return;
	QColor color = { m_bHighlight ? 0xe10094ffu : 0xe1ffee4du };
	if ( !m_RenderPath.Count() && m_senderPanel.m_indicatorSignageType == INDICATOR_SIGNAGE_NONE &&
		m_receiverPanel.m_indicatorSignageType == INDICATOR_SIGNAGE_NONE &&
		m_receiverPanel.m_indicatorPanelType == INDICATOR_PANEL_NONE &&
		( GetSender()->GetSelectState() || GetReceiver()->GetSelectState() ) )
	{
		DrawConnectionLine( GetSender(), GetReceiver(), color );
		return;
	}
	for ( int i = 0; i < m_RenderPath.Count(); ++i ) DrawAntLine( m_RenderPath[i], color );
	DrawSignage( m_senderPanel );
	DrawSignage( m_receiverPanel );
}

void CEditorItemConnectionAntLine::ExportIndicatorDotOverlay( const AntLinePath_t &path,
	const QString &target, ExportLimitData_t &limits, QString *out )
{
	auto start = Vec( path.m_vStart ) * 128.f;
	auto delta = Vec( path.m_vEnd ) * 128.f - start;
	float length = delta.Length();
	OverlayData_t data = {};
	data.m_strTargetName = target;
	data.m_strMaterial = GetAntLineTextureManager()->GetIndicatorDotMaterial( path.m_indicatorDotType );
	data.m_ivDimensions.Init( 16, int( length ), 0 );
	QVector2D repeat = {{ path.m_indicatorDotType == INDICATOR_DOT_FULL ? .25f : 1.f, length / 16.f }};
	auto center = IntVector3D::FromQVector3D( Pos( start + delta * .5f ) );
	VectorNormalize( delta );
	VMFOverlay( data, center, Normal( path.m_surfaceSide ), IntVector3D::FromQVector3D( Pos( delta ) ), repeat, limits, out );
}

void CEditorItemConnectionAntLine::ExportIndicatorSignageOverlay( const SignagePanel_t &panel,
	const QString &target, ExportLimitData_t &limits, QString *out )
{
	if ( panel.m_indicatorSignageType == INDICATOR_SIGNAGE_NONE ) return;
	OverlayData_t data = {};
	data.m_strTargetName = target;
	data.m_strMaterial = GetAntLineTextureManager()->GetIndicatorSignageMaterial( panel.m_indicatorSignageType );
	data.m_ivDimensions.Init( 32, 32, 0 );
	const auto *quad = panel.m_signageQuad;
	auto center = IntVector3D::ApproximateQVector3D_Round( Pos( ( Vec( quad[0] ) + Vec( quad[2] ) ) * 64.f ) );
	auto up = Vec( quad[0] ) - Vec( quad[1] );
	VectorNormalize( up );
	VMFOverlay( data, center, Normal( panel.m_SignagePlane ), IntVector3D::FromQVector3D( Pos( up ) ), {{1,1}}, limits, out );
}

void CEditorItemConnectionAntLine::Export( ExportLimitData_t &limits, QString *out )
{
	QString target;
	target.Format( "@%s%u_indicator", GetSender()->m_pItemData->m_strTargetName.Get(), GetSender()->GetID() );
	for ( int i = 0; i < m_AntLinePath.Count(); ++i )
		ExportIndicatorDotOverlay( m_AntLinePath[i], target, limits, out );
	ExportIndicatorSignageOverlay( m_senderPanel, target, limits, out );
	ExportIndicatorSignageOverlay( m_receiverPanel, target, limits, out );
}

#include "itembarrierhazard.h"
#include "brushcreation.h"
#include "barrierhelpers.h"
#include "editoractions.h"
#include "platformpicking.h"
#include "itemstripgeometry.h"
#include "tier1/strtools.h"

void glDepthMask( bool );
extern int g_glLineWidth;
void DrawLine( const QVector3D &, const QVector3D &, const QColor &, const QColor &, bool );
QVector3D AddCenterVoxelOffset( const QVector3D & );
QString CreateConnectionString( const QString &, const QString &, const QString & );

CItemBarrierHazard::CItemBarrierHazard() : m_nUpDist( 0 ), m_nDownDist( 0 ), m_bIsMoving( false ),
	m_eHazardType( 0 ), m_pUpExtent( nullptr ), m_pDownExtent( nullptr )
{
	m_nConfig = 4;
}
CItemBarrierHazard::~CItemBarrierHazard() = default;
bool CItemBarrierHazard::IsFullyFormed() const { return m_pUpExtent && m_pDownExtent; }
IntVector3D CItemBarrierHazard::GetAbsRight() { return PositiveAxis( GetRight() ); }

void CItemBarrierHazard::SetHazardType( const QString &type ) { m_eHazardType = V_atoi( type.Get() ); }
void CItemBarrierHazard::OnCreated()
{
	auto index = m_Properties.Find( ITEM_PROPERTY_BARRIER_HAZARD_TYPE );
	if ( m_Properties.IsValidIndex( index ) ) SetHazardType( m_Properties[index] );
}
void CItemBarrierHazard::LoadExtraData( CKeyValues *kv )
{
	OnCreated();
	CEditorItemBase::LoadExtraData( kv );
}
void CItemBarrierHazard::OnPropertyChanged( ItemPropertyType_t property, const QString &, const QString &value )
{
	if ( property == ITEM_PROPERTY_BARRIER_HAZARD_TYPE ) SetHazardType( value );
}
void CItemBarrierHazard::RemoveInput( CEditorItemConnection *c )
{
	CEditorItemBase::RemoveInput( c );
	if ( !GetInputCount() ) g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_ENABLED, QString( "1" ) );
}
void CItemBarrierHazard::Validate()
{
	CEditorItemBase::Validate();
	if ( IsFullyFormed() && !m_ivForward.z() )
		SetInvalidFlag( INVALID_SUBMERGED_IN_GOO, GetInvalidFlag( INVALID_SUBMERGED_IN_GOO ) ||
			g_TestChamber.IsGoo( m_pUpExtent->GetVoxelPos() ) );
}

bool CItemBarrierHazard::AnyPartOfBarrierHazardSelected() const
{
	return m_selectState == SELECT_STATE_SOLE_SELECTION ||
		( m_pUpExtent && m_pUpExtent->GetSelectState() == SELECT_STATE_SOLE_SELECTION ) ||
		( m_pDownExtent && m_pDownExtent->GetSelectState() == SELECT_STATE_SOLE_SELECTION );
}
bool CItemBarrierHazard::ShouldHighlight() const { return AnyPartOfBarrierHazardSelected(); }
bool CItemBarrierHazard::ShouldRenderHandles() { return IsFullyFormed() && AnyPartOfBarrierHazardSelected(); }

void CItemBarrierHazard::OnDeleted()
{
	CEditorItemBase::OnDeleted();
	if ( m_pUpExtent ) CActionFactory::Get()->AddAction( new CAddObject( false, m_pUpExtent ) );
	if ( m_pDownExtent ) CActionFactory::Get()->AddAction( new CAddObject( false, m_pDownExtent ) );
}

void CItemBarrierHazard::AddOutput( CEditorItemConnection *c )
{
	CEditorItemBase::AddOutput( c );
	if ( c->GetType() != CONNECTION_BARRIER_ANCHOR_TO_EXTENT ) return;
	auto *handle = static_cast<CItemBarrierHazardExtent *>( c->GetReceiver() );
	if ( !m_pUpExtent && IntVector3D::dotProduct( handle->GetForward(), GetAbsRight() ) < 0 )
		m_pUpExtent = handle;
	else if ( !m_pDownExtent ) m_pDownExtent = handle;
	if ( IsFullyFormed() ) UpdateExtentDistances( m_nUpDist, m_nDownDist, m_ivVoxelPos );
}

void CItemBarrierHazard::CreateSubItems()
{
	for ( int i = 0; i < 2; ++i )
	{
		auto *handle = static_cast<CItemBarrierHazardExtent *>( g_ItemManager.CreateItem(
			QString( "ITEM_BARRIER_HAZARD_EXTENT" ), g_TestChamber.m_carat.GetCurrentCarat().m_ivVoxelPos, IntVector3D() ) );
		if ( !handle ) return;
		( i ? m_pDownExtent : m_pUpExtent ) = handle;
		IntVector3D angles;
		VectorAngles( i ? -GetRight() : GetRight(), m_ivForward, angles );
		handle->SetAngles( angles );
		auto *added = new CAddObject( true, handle );
		auto *connection = g_ItemManager.CreateConnection( this, handle, CONNECTION_BARRIER_ANCHOR_TO_EXTENT, false, true );
		auto *placed = new CPlaceConnection( connection, true );
		CActionFactory::Get()->AddAction( added );
		CActionFactory::Get()->AddAction( placed );
	}
	UpdateExtentPositions( 0, 0, false );
	UpdateExtentDistances( m_nUpDist, m_nDownDist, m_ivVoxelPos );
}

void CItemBarrierHazard::UpdateExtentDistances( int &up, int &down, const IntVector3D &origin ) const
{
	up = down = 0;
	if ( !IsFullyFormed() ) return;
	up = abs( IntVector3D::dotProduct( m_pUpExtent->GetVoxelPos() - origin, GetRight() ) );
	down = abs( IntVector3D::dotProduct( m_pDownExtent->GetVoxelPos() - origin, GetRight() ) );
}

void CItemBarrierHazard::UpdateExtentPositions( int up, int down, bool record )
{
	if ( !IsFullyFormed() ) return;
	auto *first = record ? new CMoveObject( m_pUpExtent, true ) : nullptr;
	auto *second = record ? new CMoveObject( m_pDownExtent, true ) : nullptr;
	auto axis = GetAbsRight();
	auto a = m_ivVoxelPos - Scale( axis, up ), b = m_ivVoxelPos + Scale( axis, down );
	IntVector3D angles;
	VectorAngles( -axis, m_ivForward, angles );
	m_pUpExtent->SetAngles( angles );
	m_pUpExtent->SetPos( a, {} );
	VectorAngles( axis, m_ivForward, angles );
	m_pDownExtent->SetAngles( angles );
	m_pDownExtent->SetPos( b, {} );
	m_pDownExtent->SetValidPos( b, {} );
	m_pUpExtent->SetValidPos( a, {} );
	if ( record )
	{
		first->SetEndData();
		second->SetEndData();
		CActionFactory::Get()->AddAction( first );
		CActionFactory::Get()->AddAction( second );
	}
	InvalidateTransforms();
}

void CItemBarrierHazard::SetConfig( int config )
{
	int up, down;
	UpdateExtentDistances( up, down, m_ivVoxelPos );
	CEditorItemBase::SetConfig( config );
	UpdateExtentPositions( up, down, true );
}
void CItemBarrierHazard::SetValidPos( const IntVector3D &pos, const IntVector3D &normal )
{
	CEditorItemBase::SetValidPos( pos, normal );
	if ( m_pUpExtent ) m_pUpExtent->UpdateRenderPos();
	if ( m_pDownExtent ) m_pDownExtent->UpdateRenderPos();
}
void CItemBarrierHazard::OnMoveStart()
{
	CEditorItemBase::OnMoveStart();
	UpdateExtentDistances( m_nUpDist, m_nDownDist, m_ivVoxelPos );
	m_bIsMoving = true;
}
void CItemBarrierHazard::OnMoveEnd()
{
	CEditorItemBase::OnMoveEnd();
	m_bIsMoving = false;
}
void CItemBarrierHazard::OnMoved( const IntVector3D &pos, const QVector3D &local, const IntVector3D &angles,
	const IntVector3D &newPos, const QVector3D &newLocal, const IntVector3D &newAngles )
{
	int up = m_nUpDist, down = m_nDownDist;
	if ( !m_bIsMoving ) UpdateExtentDistances( up, down, pos );
	CEditorItemBase::OnMoved( pos, local, angles, newPos, newLocal, newAngles );
	if ( !CActionFactory::Get()->m_bIgnoreNewActions ) UpdateExtentPositions( up, down, true );
	if ( m_pUpExtent ) m_pUpExtent->UpdateRenderPos();
	if ( m_pDownExtent ) m_pDownExtent->UpdateRenderPos();
}
void CItemBarrierHazard::CopyItemData( const CEditorItemBase *from )
{
	CEditorItemBase::CopyItemData( from );
	auto *source = static_cast<const CItemBarrierHazard *>( from );
	m_eHazardType = source->m_eHazardType;
	int up, down;
	source->UpdateExtentDistances( up, down, source->GetVoxelPos() );
	UpdateExtentPositions( up, down, false );
}

void CItemBarrierHazard::GetExtentsInLine( const IntVector3D &pos, IntVector3D &bottom, IntVector3D &top )
{
	auto trace = [&]( const IntVector3D &step )
	{
		auto end = pos;
		auto cursor = pos;
		for ( int i = 0; i < CVoxelTestChamber::ChamberSize && !g_TestChamber.IsSolid( cursor ); ++i )
		{
			end = cursor;
			cursor += step;
		}
		return end;
	};
	bottom = pos == m_ivVoxelPos ? pos : trace( -m_ivUp );
	top = trace( m_ivUp );
}

void CItemBarrierHazard::GetAllExtents( QVector<ExtentsInLine_t> &rows )
{
	int up, down;
	UpdateExtentDistances( up, down, m_ivVoxelPos );
	auto axis = GetAbsRight(), pos = m_ivVoxelPos;
	for ( int i = 0; i < up; ++i )
		if ( !GetPosInAdjacentLine( pos, -axis, m_ivUp, pos ) ) break;
	int width = IsFullyFormed() ? abs( IntVector3D::dotProduct(
		m_pDownExtent->GetVoxelPos() - m_pUpExtent->GetVoxelPos(), axis ) ) : 0;
	for ( int i = 0; i <= width; ++i )
	{
		auto &row = rows[rows.AddToTail()];
		GetExtentsInLine( pos, row.m_ivBottom, row.m_ivTop );
		if ( i < width && !GetPosInAdjacentLine( pos, axis, m_ivUp, pos ) ) break;
	}
}

bool CItemBarrierHazard::IsPosOnExtents( const IntVector3D &pos, IntVector3D &normal )
{
	auto axis = GetAbsRight();
	auto cursor = IsFullyFormed() ? m_pUpExtent->GetVoxelPos() : m_ivVoxelPos;
	int width = IsFullyFormed() ? abs( IntVector3D::dotProduct( m_pDownExtent->GetVoxelPos() - cursor, axis ) ) : 0;
	for ( int i = 0; i <= width; ++i )
	{
		IntVector3D bottom, top;
		GetExtentsInLine( cursor, bottom, top );
		if ( ( pos == bottom && normal == m_ivUp ) || ( pos == top && normal == -m_ivUp ) ) return true;
		if ( i < width && !GetPosInAdjacentLine( cursor, axis, m_ivUp, cursor ) ) break;
	}
	return false;
}

void CItemBarrierHazard::RecomputeCollisionVoxels()
{
	QVector<ExtentsInLine_t> rows;
	GetAllExtents( rows );
	QVector<CEditorItemFactory::OccupiedVoxel> cells;
	auto axis = PositiveAxis( m_ivForward );
	float center = StripCenter( GetLocalPos(), axis );
	for ( int i = 0; i < rows.Count(); ++i )
	{
		const auto &row = rows[i];
		for ( auto pos = row.m_ivBottom; ; pos += m_ivUp )
		{
			bool end = pos == row.m_ivBottom || pos == row.m_ivTop;
			auto dir = pos == row.m_ivBottom ? m_ivUp : -m_ivUp;
			int edge = end ? cells.AddToTail() : -1;
			auto &field = cells[cells.AddToTail()];
			field.m_ivPos = pos;
			field.m_bIsAnchor = false;
			field.m_fCollisionFlags = 33;
			field.m_fCollisionTypeFlags = 8;
			if ( end )
			{
				auto &model = cells[edge];
				model.m_ivPos = pos;
				model.m_bIsAnchor = pos == m_ivVoxelPos;
				model.m_fCollisionFlags = ~0u;
				model.m_fCollisionTypeFlags = 1;
			}
			for ( int slice = 0; slice < 4; ++slice )
			{
				if ( !StripCoversRow( center, slice ) ) continue;
				auto offset = Scale( axis, slice );
				if ( end ) cells[edge].MarkPartialSlice( offset, m_ivForward, dir, 1 );
				field.MarkPartialSlice( offset, m_ivForward, end ? -dir : m_ivUp, end ? 3 : 4 );
			}
			if ( pos == row.m_ivTop ) break;
		}
	}
	SetTransformedCollisionVoxels( cells );
}

namespace
{
	const int quads = 0x44415551, lines = 0x454e494c;

	void Vertex( const QVector3D &v ) { glVertex3f( v.v[0], v.v[1], v.v[2] ); }

	void FieldStrip( const QVector3D &a, const QVector3D &b, const IntVector3D &axis, float left, float right, unsigned color )
	{
		QVector3D corners[] = { Shift( a, axis, left ), Shift( a, axis, right ), Shift( b, axis, right ), Shift( b, axis, left ) };
		glBegin( quads, 2 );
		qglColor( QColor{ color } );
		const int order[] = { 0, 1, 2, 3, 0, 3, 2, 1 };
		for ( int i : order ) Vertex( corners[i] );
		glEnd();
	}
}

void CItemBarrierHazard::RenderHandleLines( bool ghost )
{
	if ( !ShouldRenderHandles() ) return;
	glLoadName( 0 );
	auto center = [&]( CItemBarrierHazardExtent *h )
	{
		return AddCenterVoxelOffset( OffsetPosition( h->GetRenderPos(), m_vecLocalPos ) );
	};
	auto a = Shift( center( m_pUpExtent ), m_pUpExtent->GetForward(), .3f );
	auto b = Shift( center( m_pDownExtent ), m_pDownExtent->GetForward(), .3f );
	auto line = [&]( int mode, int width, unsigned color )
	{
		g_glLineWidth = width;
		glBegin( mode, 1 );
		DrawLine( a, b, QColor{ color }, QColor{ color }, true );
		glEnd();
	};
	unsigned ghostColor = m_eHazardType ? 0x46b3b8e9u : 0x46ead8b2u;
	if ( ghost ) line( quads, 2, ghostColor );
	else
	{
		line( quads, 4, m_eHazardType ? 0x73626fecu : 0x73edbe61u );
		line( lines, 1, m_eHazardType ? 0xe1e7e7fdu : 0xe1f6efe0u );
	}
	int up, down;
	UpdateExtentDistances( up, down, m_ivVoxelPos );
	auto mid = Shift( center( m_pUpExtent ), GetAbsRight(), float( up ) );
	a = Shift( mid, m_ivUp, -.25f );
	b = Shift( mid, m_ivUp, .25f );
	line( lines, 1, ghost ? ghostColor : m_eHazardType ? 0x91b3b8e9u : 0xb9ead8b2u );
}

void CItemBarrierHazard::RenderPlanes( bool ghost )
{
	if ( GetViewport()->m_iEnabledGeometryTypes & 32 ) return;
	glDepthMask( false );
	bool enabled = GetPropertyValue( ITEM_PROPERTY_START_ENABLED ) == "1";
	auto center = [&]( const IntVector3D &v ) { return AddCenterVoxelOffset( OffsetPosition( v.ToQVector3D(), m_vecLocalPos ) ); };
	if ( enabled )
	{
		auto pos = center( m_ivVoxelPos );
		glBegin( quads, 2 );
		const int sides[] = { 1, -1, -1, 1 };
		for ( int i = 0; i < 4; ++i )
		{
			int side = sides[i];
			float width = ( i & 1 ) ? -.45f : .45f;
			unsigned rgb = m_eHazardType ? 0xffu : 0xcc8d3au;
			qglColor( QColor{ rgb | ( side > 0 ? 0u : 0xb4000000u ) } );
			auto edge = Shift( pos, m_ivUp, side * .45f );
			Vertex( Shift( edge, GetRight(), width ) );
			Vertex( Shift( edge, GetRight(), -width ) );
		}
		glEnd();
	}
	QVector<ExtentsInLine_t> rows;
	GetAllExtents( rows );
	auto axis = GetAbsRight();
	for ( int i = 0; i < rows.Count(); ++i )
	{
		auto a = Shift( center( rows[i].m_ivBottom ), m_ivUp, -.48f );
		auto b = Shift( center( rows[i].m_ivTop ), m_ivUp, .48f );
		auto outline = [&]( int mode, int width, unsigned color )
		{
			g_glLineWidth = width;
			glBegin( mode, 2 );
			for ( int side = -1; side <= 1; side += 2 )
				DrawLine( Shift( a, axis, side * .45f ), Shift( b, axis, side * .45f ), QColor{ color }, QColor{ color }, true );
			glEnd();
		};
		if ( ShouldRenderHandles() )
		{
			unsigned edge = ( ghost ? 0x17000000u : 0x4b000000u ) | ( m_eHazardType ? 0x4040ffu : 0xf0a43au );
			if ( !i ) FieldStrip( a, b, axis, -.45f, -.3375f, edge );
			if ( i == rows.Count() - 1 ) FieldStrip( a, b, axis, .45f, .3375f, edge );
		}
		if ( enabled )
		{
			FieldStrip( a, b, axis, -.45f, .45f, m_eHazardType ? 0x182060ffu : 0x18f0a43au );
			outline( lines, 1, m_eHazardType ? 0x3c2040ffu : 0x3cfff0c1u );
			outline( quads, 5, m_eHazardType ? 0x1e8b66ffu : 0x1e8b663bu );
		}
		else
		{
			unsigned color = ShouldHighlight() ? 0xf0ac9c8eu : 0x80ae9384u;
			outline( quads, 2, m_eHazardType ? color | 0xffu : color );
		}
	}
	RenderHandleLines( false );
	glDepthMask( true );
}

void CItemBarrierHazard::RenderGhost()
{
	if ( !ShouldRenderHandles() ) return;
	RenderHandleLines( true );
	RenderPlanes( true );
}
void CItemBarrierHazard::RenderTranslucent()
{
	RenderPlanes( false );
	QVector<ExtentsInLine_t> rows;
	GetAllExtents( rows );
	QColor color{ ( GetRenderColor().rgba & 0xffffffu ) | 0x64000000u };
	IntVector3D opposite;
	VectorAngles( m_ivForward, -m_ivUp, opposite );
	for ( int i = 0; i < rows.Count(); ++i )
	{
		const auto &row = rows[i];
		if ( row.m_ivBottom != m_ivVoxelPos )
			GetViewport()->DrawDisplayListModel( GetModel( 0 ), color, OffsetPosition( row.m_ivBottom.ToQVector3D(), m_vecLocalPos ),
				m_ivAng, 4, m_ID, m_animation.current.sequence, m_animation.cycle );
		GetViewport()->DrawDisplayListModel( GetModel( 0 ), color, OffsetPosition( row.m_ivTop.ToQVector3D(), m_vecLocalPos ),
			opposite, 4, m_ID, 0, 0.f );
	}
}

void CItemBarrierHazard::CreateHazardModel( const QString &name, const QVector3D &pos, const IntVector3D &angles,
	ExportLimitData_t &limits, QString *out )
{
	VMFEntityInstanceHeader( this, 1, name, GetID(), limits, out );
	if ( !out ) return;
	*out += VMFQVector3D( QString( "origin" ), pos, 1 );
	*out += VMFIntVector3D( QString( "angles" ), angles, 1 );
	*out += m_eHazardType ? "\t\"replace01\" \"$skin 2\"\n" : "\t\"replace01\" \"$skin 0\"\n";
	*out += VMFEntityFooter();
}

void CItemBarrierHazard::CreateFizzlerEntities( const QString &name, const IntVector3D &a, const IntVector3D &b,
	const IntVector3D &up, const IntVector3D &forward, const IntVector3D &side, ExportLimitData_t &limits, QString *out )
{
	int length = IntVector3D::dotProduct( b - a, up );
	auto center = a + Scale( up, length / 2 );
	VMFEntityGenericHeader( QString( "trigger_portal_cleanser" ), name, limits, out );
	if ( out )
	{
		*out += "\t\"drawinfastreflection\" \"0\"\n\t\"spawnflags\" \"4105\"\n\t\"StartDisabled\" \"0\"\n"
			"\t\"UseScanline\" \"1\"\n\t\"Visible\" \"1\"\n";
		*out += VMFIntVector3D( QString( "origin" ), center, 1 );
	}
	if ( length > 128 )
	{
		auto normal = NormalSurface( up );
		bool flip = normal != ORIENTATION_Z_POS && normal != ORIENTATION_X_NEG && normal != ORIENTATION_Y_NEG;
		CExportSolid first, middle, last;
		GenerateFizzlerSolid( a + Scale( up, 32 ) + forward, forward, side, {64,128,2},
			QString( flip ? "EFFECTS/FIZZLER_L" : "EFFECTS/FIZZLER_R" ), first );
		GenerateFizzlerSolid( center + forward, forward, side, {length - 128,128,2}, QString( "EFFECTS/FIZZLER_CENTER" ), middle );
		GenerateFizzlerSolid( b - Scale( up, 32 ) + forward, forward, side, {64,128,2},
			QString( flip ? "EFFECTS/FIZZLER_R" : "EFFECTS/FIZZLER_L" ), last );
		first.Export( limits, out );
		middle.Export( limits, out );
		last.Export( limits, out );
	}
	else
	{
		CExportSolid solid;
		GenerateFizzlerSolid( center + forward, forward, side, {length,128,2}, QString( "EFFECTS/FIZZLER" ), solid );
		solid.Export( limits, out );
	}
	if ( out ) *out += "}\n";
}

void CItemBarrierHazard::CreateLaserFieldEntities( const QString &name, const IntVector3D &a, const IntVector3D &b,
	const IntVector3D &up, const IntVector3D &forward, const IntVector3D &side, ExportLimitData_t &limits, QString *out )
{
	int length = IntVector3D::dotProduct( b - a, up );
	auto center = a + Scale( up, length / 2 );
	CExportSolid field, trigger;
	GenerateLaserFieldSolid( center + forward, forward, side, {length,128,2}, QString( "effects/laserplane" ), field, false );
	GenerateLaserFieldSolid( center + forward, forward, side, {length,128,2}, QString( "tools/toolstrigger" ), trigger, true );
	VMFEntityGenericHeader( QString( "trigger_hurt" ), name, limits, out );
	if ( out )
	{
		*out += "\t\"damage\" \"500\"\n\t\"damagecap\" \"500\"\n\t\"damagemodel\" \"0\"\n"
			"\t\"damagetype\" \"256\"\n\t\"nodmgforce\" \"1\"\n\t\"spawnflags\" \"1\"\n\t\"StartDisabled\" \"0\"\n";
		*out += VMFIntVector3D( QString( "origin" ), center, 1 );
	}
	trigger.Export( limits, out );
	if ( out ) *out += "}\n";
	VMFEntityGenericHeader( QString( "func_brush" ), name, limits, out );
	if ( out )
	{
		*out += BarrierBrushProperties();
		*out += VMFIntVector3D( QString( "origin" ), center, 1 );
	}
	field.Export( limits, out );
	if ( out ) *out += "}\n";
}

void CItemBarrierHazard::CreateHazardEntities( const QString &name, const IntVector3D &bottom, const IntVector3D &top,
	const IntVector3D &up, const IntVector3D &forward, const IntVector3D &side, ExportLimitData_t &limits, QString *out )
{
	auto endpoint = [&]( const IntVector3D &pos, float offset )
	{
		auto p = Shift( AddCenterVoxelOffset( OffsetPosition( pos.ToQVector3D(), m_vecLocalPos ) ), up, offset );
		for ( float &value : p.v ) value *= 128;
		return IntVector3D::ApproximateQVector3D_Round( p );
	};
	auto a = endpoint( bottom, -.5f ), b = endpoint( top, .5f );
	if ( m_eHazardType ) CreateLaserFieldEntities( name, a, b, up, forward, side, limits, out );
	else CreateFizzlerEntities( name, a, b, up, forward, side, limits, out );
}

void CItemBarrierHazard::Export( ExportLimitData_t &limits, QString *out )
{
	const auto &data = *m_pItemData;
	VMFEntityInstanceHeader( this, 0, data.m_strTargetName, GetID(), limits, out );
	QString start, end, brush;
	start.Format( "%s%u_modelStart", data.m_strTargetName.Get(), GetID() );
	end.Format( "%s%u_modelEnd", data.m_strTargetName.Get(), GetID() );
	brush.Format( "%s%u_brush", data.m_strTargetName.Get(), GetID() );
	if ( out )
	{
		*out += VMFEntityOrigin( this );
		*out += VMFEntityAngles( this );
		*out += "\tconnections\n\t{\n";
		auto connect = [&]( const QString &target, ConnectionType_t type )
		{
			const auto &events = data.m_outputStrings[CONNECTION_HAZARD];
			const auto &actions = data.m_inputStrings[type];
			*out += "\t\t";
			*out += CreateConnectionString( events.m_strActivate, target, actions.m_strActivate );
			*out += "\n\t\t";
			*out += CreateConnectionString( events.m_strDeactivate, target, actions.m_strDeactivate );
			*out += "\n";
		};
		connect( start, CONNECTION_HAZARD_MODEL );
		connect( end, CONNECTION_HAZARD_MODEL );
		connect( brush, CONNECTION_HAZARD_BRUSH );
		*out += "\t}\n";
		*out += VMFEntityProperties( this );
		*out += VMFEntityFooter();
	}
	QVector<ExtentsInLine_t> rows;
	GetAllExtents( rows );
	IntVector3D opposite;
	VectorAngles( m_ivForward, -m_ivUp, opposite );
	auto modelPos = [&]( const IntVector3D &voxel )
	{
		auto p = OffsetPosition( voxel.ToQVector3D(), m_vecLocalPos );
		for ( float &value : p.v ) value *= 128;
		return OffsetPosition( p, data.m_ivExportOffset.ToQVector3D() );
	};
	for ( int i = 0; i < rows.Count(); ++i )
	{
		const auto &row = rows[i];
		CreateHazardEntities( brush, row.m_ivBottom, row.m_ivTop, m_ivUp, m_ivForward,
			IntVector3D::crossProduct( m_ivUp, m_ivForward ), limits, out );
		CreateHazardModel( start, modelPos( row.m_ivBottom ), m_ivAng, limits, out );
		CreateHazardModel( end, modelPos( row.m_ivTop ), opposite, limits, out );
	}
}

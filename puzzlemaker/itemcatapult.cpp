#include "itemcatapulttarget.h"
#include "brushcreation.h"
#include "editoractions.h"
#include "mathlib/vector.h"
#include "tier1/KeyValues.h"
#include "tier1/strtools.h"

#include <xmmintrin.h>

void DrawConnectionLine( CEditorItemBase *, CEditorItemBase *, const QColor & );
void DrawConnectionLine( CEditorItemBase *, const QVector3D & );
void DrawDottedArc( int, const QVector3D &, const QVector3D &, float, const QColor & );
QString CreateConnectionString( const QString &, const QString &, const QString & );
void VectorAngles( const IntVector3D &, const IntVector3D &, IntVector3D & );

namespace
{
	const float units = 128.0f;
	const float gravity = 600.0f;

	QVector3D Center( const CEditorItemBase *item )
	{
		return GetCenterOnPlane( item->GetVoxelPos(), item->GetUp() );
	}

	QVector3D Offset( QVector3D pos, const IntVector3D &normal, float distance )
	{
		auto up = normal.ToQVector3D();
		for ( int i = 0; i < 3; ++i ) pos.v[i] += up.v[i] * distance;
		return pos;
	}

	Vector Difference( const QVector3D &start, const QVector3D &end )
	{
		return Vector( end.v[0] - start.v[0], end.v[1] - start.v[1], end.v[2] - start.v[2] );
	}

	// Match the single-precision square roots in the Win32 editor.
	float Root( float x ) { return _mm_cvtss_f32( _mm_sqrt_ss( _mm_set_ss( x ) ) ); }
	float Length( const Vector &v ) { return Root( ( v.y * v.y + v.z * v.z ) + v.x * v.x ); }

	float MinimumHeight( float dz )
	{
		return dz > 0 ? dz : ( dz < 0 ? 0.f : .5f );
	}

	Vector Velocity( const Vector &distance, float time )
	{
		Vector velocity = distance * ( 1.f / time );
		velocity.z += .5f * gravity * time;
		return velocity;
	}
}

CItemCatapult::CItemCatapult() : m_pTarget( nullptr ), m_flCatapultHeight( 3 ), m_flPreviousCatapultHeight( 3 ) {}
CItemCatapult::~CItemCatapult() = default;
bool CItemCatapult::IsFullyFormed() const { return m_pTarget != nullptr; }
CEditorItemBase *CItemCatapult::GetPartner() { return m_pTarget; }

void CItemCatapult::AddOutput( CEditorItemConnection *c )
{
	CEditorItemBase::AddOutput( c );
	if ( c->GetType() == CONNECTION_CATAPULT_TARGET )
		m_pTarget = static_cast<CItemCatapultTarget *>( c->GetReceiver() );
}

void CItemCatapult::Validate()
{
	CEditorItemBase::Validate();
	if ( !m_pTarget ) return;
	SetInvalidFlag( INVALID_POSITION_NOT_ALLIGNED, GetUp().z() == -1 &&
		!IsSurfaceOppositeToItem( GetVoxelPos(), GetUp(), m_pTarget ) );
	SetInvalidFlag( INVALID_POSITION, GetInvalidFlag( INVALID_POSITION ) ||
		( GetUp().z() == 0 && GetUp() == m_pTarget->GetUp() ) );
}

void CItemCatapult::OnDeleted()
{
	CEditorItemBase::OnDeleted();
	if ( m_pTarget ) CActionFactory::Get()->AddAction( new CAddObject( false, m_pTarget ) );
}

void CItemCatapult::MoveTarget()
{
	if ( !m_pTarget ) return;
	IntVector3D pos;
	g_TestChamber.PieceAcrossFrom( this, &pos, 0, false );
	auto *move = new CMoveObject( m_pTarget, false );
	m_pTarget->SetValidPos( pos, -m_ivUp );
	move->SetEndData();
	CActionFactory::Get()->AddAction( move );
}

void CItemCatapult::OnPropertyChanged( ItemPropertyType_t property, const QString &, const QString &value )
{
	if ( property != ITEM_PROPERTY_VERTICAL_ALIGNMENT ) return;
	if ( value == "1" ) MoveTarget();
	if ( m_pTarget ) m_pTarget->SetPropertyValue( property, value, false );
}

void CItemCatapult::OnWorldChanged()
{
	CEditorItemBase::OnWorldChanged();
	if ( GetPropertyValue( ITEM_PROPERTY_VERTICAL_ALIGNMENT ) == "1" ) MoveTarget();
}

void CItemCatapult::OnUpdate()
{
	CEditorItemBase::OnUpdate();
	if ( !m_pTarget ) return;

	// Project the target onto the plate's surface before choosing the nearest orientation.
	auto delta = m_pTarget->GetVoxelPos() - GetVoxelPos();
	auto normal = GetUp();
	normal *= IntVector3D::dotProduct( delta, normal );
	delta -= normal;
	if ( delta.isNull() ) return;
	// Both axes are grid unit vectors. Exact diagonals keep the current
	// quarter turn even when normalizing would round a component upwards.
	int forward = IntVector3D::dotProduct( delta, GetForward() );
	int side = IntVector3D::dotProduct( delta, IntVector3D::crossProduct( GetForward(), GetUp() ) );
	auto *move = new CMoveObject( this, true );
	if ( side < -abs( forward ) ) Rotate( 90 );
	if ( side > abs( forward ) ) Rotate( -90 );
	if ( forward > 0 ) Rotate( 180 );
	move->SetEndData();
	CActionFactory::Get()->AddAction( move );
}

void CItemCatapult::OnMoveStart()
{
	CEditorItemBase::OnMoveStart();
	m_flPreviousCatapultHeight = m_flCatapultHeight;
}

void CItemCatapult::OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
	const IntVector3D &, const QVector3D &, const IntVector3D & )
{
	if ( !m_pTarget ) return;
	if ( GetUp().z() && GetPropertyValue( ITEM_PROPERTY_VERTICAL_ALIGNMENT ) == "1" ) MoveTarget();
	AdjustCatapultWithHeight( nullptr );
}

void CItemCatapult::OnMoveEnd()
{
	CEditorItemBase::OnMoveEnd();
	if ( !m_pTarget ) CreateCatapultTarget();
	if ( !m_pTarget ) return;
	bool vertical = GetUp().z() && ( ( g_nOpState != VWPT_PRESS_PIECE_LOCK &&
		GetUp().z() == m_pTarget->GetUp().z() && GetVoxelPos() == m_pTarget->GetVoxelPos() ) ||
		IsSurfaceOppositeToItem( GetVoxelPos(), GetUp(), m_pTarget ) );
	SetPropertyValue( ITEM_PROPERTY_VERTICAL_ALIGNMENT, QString( vertical ? "1" : "0" ), true );
	CActionFactory::Get()->AddAction( new CAdjustCatapultHeight( this, m_flPreviousCatapultHeight, m_flCatapultHeight ) );
}

void CItemCatapult::CreateCatapultTarget()
{
	delete m_pTarget;
	m_pTarget = static_cast<CItemCatapultTarget *>( g_ItemManager.CreateItem(
		QString( "ITEM_CATAPULT_TARGET" ), m_ivVoxelPos, IntVector3D() ) );
	if ( !m_pTarget ) return;
	auto *added = new CAddObject( true, m_pTarget );
	auto *connection = g_ItemManager.CreateConnection( this, m_pTarget, CONNECTION_CATAPULT_TARGET, false, true );
	auto *placed = new CPlaceConnection( connection, true );
	CActionFactory::Get()->AddAction( added );
	CActionFactory::Get()->AddAction( placed );
	if ( GetUp().z() == -1 )
		SetPropertyValue( ITEM_PROPERTY_VERTICAL_ALIGNMENT, QString( "1" ), true );
	else
	{
		g_ItemManager.SetSelectedItem( m_pTarget );
		g_nOpState = VWPT_PRESS_PIECE_LOCK;
	}
	CActionFactory::Get()->AddAction( new CAdjustCatapultHeight( this, m_flPreviousCatapultHeight, m_flCatapultHeight ) );
}

void CItemCatapult::CopyItemData( const CEditorItemBase *from )
{
	CEditorItemBase::CopyItemData( from );
	m_flCatapultHeight = static_cast<const CItemCatapult *>( from )->m_flCatapultHeight;
	CreateCatapultTarget();
	if ( !m_pTarget ) return;
	if ( GetPropertyValue( ITEM_PROPERTY_VERTICAL_ALIGNMENT ) == "1" )
		MoveTarget();
	else
	{
		m_pTarget->SetVoxelPos( m_ivVoxelPos );
		m_pTarget->SetAngles( m_ivAng );
		m_pTarget->InvalidateTransforms();
	}
}

void CItemCatapult::SaveExtraData( CKeyValues *data ) const
{
	CEditorItemBase::SaveExtraData( data );
	reinterpret_cast<KeyValues *>( data )->SetFloat( "CatapultHeight", m_flCatapultHeight );
}

void CItemCatapult::LoadExtraData( CKeyValues *data )
{
	CEditorItemBase::LoadExtraData( data );
	m_flCatapultHeight = reinterpret_cast<KeyValues *>( data )->GetFloat( "CatapultHeight", 3.f );
}

float CItemCatapult::GetCatapultSpeed( float height, bool player )
{
	if ( !m_pTarget ) return 0;
	auto start = Center( this ), end = Center( m_pTarget );
	if ( player ) end.v[2] -= .25f;
	Vector delta = Difference( start, end );
	if ( GetPropertyValue( ITEM_PROPERTY_VERTICAL_ALIGNMENT ) == "1" )
	{
		if ( GetUp().z() != 1 ) height += delta.z;
		return gravity * Root( MAX( height, 0.f ) * units / ( player ? gravity : gravity * .5f ) );
	}

	// The trigger measures speed along the direct line between endpoints.
	// Its travel time includes both the climb to the apex and the descent.
	float rise = MAX( height, MinimumHeight( delta.z ) ) * units;
	float fall = rise - delta.z * units;
	float seconds = Root( 2 * rise / gravity ) + Root( 2 * fall / gravity );
	return Length( delta ) * units / seconds;
}

void CItemCatapult::AdjustCatapultWithHeight( float *height )
{
	if ( !m_pTarget ) return;
	Vector delta = Difference( Center( this ), Center( m_pTarget ) );
	if ( delta.IsZero( .01f ) ) return;
	float requested = height ? *height : m_flCatapultHeight;
	if ( GetPropertyValue( ITEM_PROPERTY_VERTICAL_ALIGNMENT ) == "1" )
	{
		float drop = GetUp().z() == 1 ? 0.f : -delta.z;
		requested = MAX( 0.f, requested - drop );
		m_flCatapultHeight = requested + drop;
	}
	else
	{
		requested = MAX( requested, MinimumHeight( delta.z ) );
		m_flCatapultHeight = requested;
	}
	QString speed;
	speed.Format( "%g", GetCatapultSpeed( requested, false ) );
	SetPropertyValue( ITEM_PROPERTY_CATAPULT_SPEED, speed, true );
}

QVector3D CItemCatapult::GetCatapultHandlePosition()
{
	auto start = Center( this );
	if ( !m_pTarget ) return start;
	if ( IsSurfaceOppositeToItem( GetVoxelPos(), GetUp(), m_pTarget ) )
		return Offset( start, GetUp(), m_flCatapultHeight );

	Vector delta = Difference( start, Center( m_pTarget ) );
	if ( delta.IsZero( .01f ) ) return start;
	delta *= units;
	float speed = V_atof( GetPropertyValue( ITEM_PROPERTY_CATAPULT_SPEED ).Get() );
	float seconds = Length( delta ) / speed;
	auto velocity = Velocity( delta, seconds );
	float half = seconds * .5f;
	for ( int i = 0; i < 3; ++i ) start.v[i] = start.v[i] * units + velocity[i] * half;
	start.v[2] -= ( .5f * gravity * half ) * half;
	for ( float &x : start.v ) x /= units;
	return start;
}

float CItemCatapult::ComputeCatapultApexHeightFromHandle( const QVector3D &handle )
{
	if ( !m_pTarget ) return 0;
	auto start = Center( this );
	if ( GetPropertyValue( ITEM_PROPERTY_VERTICAL_ALIGNMENT ) == "1" )
		return ( handle.v[2] - start.v[2] ) * GetUp().z();

	// Fit a parabola through the start, midpoint handle and target.
	Vector delta = Difference( start, Center( m_pTarget ) );
	float width = Root( delta.x * delta.x + delta.y * delta.y );
	float midpoint = 4.f * ( handle.v[2] - start.v[2] );
	float a = ( 2 * delta.z - midpoint ) / ( width * width );
	float b = ( midpoint - delta.z ) / width;
	float x = -( b / ( 2 * a ) );
	if ( x < 0 ) x = 0;
	if ( x > width ) x = width;
	return ( x * a + b ) * x;
}

void CItemCatapult::RenderArc()
{
	if ( !m_pTarget || ( GetVoxelPos() == m_pTarget->GetVoxelPos() && GetUp() == m_pTarget->GetUp() ) ) return;
	bool selected = GetSelectState() == SELECT_STATE_SOLE_SELECTION ||
		m_pTarget->GetSelectState() == SELECT_STATE_SOLE_SELECTION;
	bool selectedOnly = ( GetViewport()->m_iEnabledGeometryTypes & 4 ) != 0;
	if ( selectedOnly && !selected ) return;
	if ( GetInvalidFlag( INVALID_POSITION_NOT_ALLIGNED ) )
	{
		DrawConnectionLine( this, m_pTarget, QColor{ 0xda1747f7 } );
		return;
	}
	if ( IsSurfaceOppositeToItem( GetVoxelPos(), GetUp(), m_pTarget ) )
	{
		DrawConnectionLine( this, GetCatapultHandlePosition() );
		return;
	}
	auto start = Center( this );
	Vector delta = Difference( start, Center( m_pTarget ) ) * units;
	float speed = V_atof( GetPropertyValue( ITEM_PROPERTY_CATAPULT_SPEED ).Get() );
	float seconds = MAX( units, Length( delta ) ) / speed;
	Vector v = Velocity( delta, seconds ) / units;
	unsigned alpha = selected ? ( selectedOnly ? 100 : 255 ) : 75;
	DrawDottedArc( 21, start, QVector3D{{ v.x, v.y, v.z }}, seconds, QColor{ 0xffffffu | ( alpha << 24 ) } );
}

void CItemCatapult::RenderTranslucent() { if ( GetViewport()->m_iEnabledGeometryTypes & 8 ) RenderArc(); }
void CItemCatapult::RenderGhost() { if ( GetViewport()->m_iEnabledGeometryTypes & 8 ) RenderArc(); }

static IntVector3D TriggerOrigin( CItemCatapult *plate, float distance )
{
	auto pos = Center( plate );
	for ( float &x : pos.v ) x *= units;
	return IntVector3D::FromQVector3D( Offset( pos, plate->GetUp(), distance ) );
}

static void TriggerSolid( CItemCatapult *plate, const IntVector3D &origin, ExportLimitData_t &limits, QString *out )
{
	CExportSolid solid;
	GenerateInvisibleTriggerSolid( origin, plate->GetUp(), plate->GetForward(), IntVector3D( 16, 48, 8 ), solid );
	solid.Export( limits, out );
	if ( out ) *out += "}\n";
}

static void AppendSpeeds( QString *out, float physics, float player )
{
	QString speeds;
	speeds.Format( "\t\"physicsSpeed\" \"%g\"\n\t\"playerSpeed\" \"%g\"\n",
		physics == 0 ? 0.f : physics, player == 0 ? 0.f : player );
	*out += speeds;
}

static void AppendConnection( QString *out, const QString &target, const char *action )
{
	*out += "\t\t";
	*out += CreateConnectionString( QString( "OnCatapulted" ), target, QString( action ) );
	*out += "\n";
}

void CItemCatapult::CreateCatapultTriggerTarget( const QString &name, const QString &target,
	ExportLimitData_t &limits, QString *out )
{
	bool helper = V_strstr( target.Get(), "Trigger" ) != nullptr;
	auto origin = TriggerOrigin( this, 4.f );
	VMFEntityGenericHeader( QString( "trigger_catapult" ), name, limits, out );
	if ( out )
	{
		*out += "\t\"spawnflags\" \"4105\"\n\t\"StartDisabled\" \"0\"\n\t\"Visible\" \"0\"\n\t\"launchTarget\" \"";
		*out += target;
		*out += "\"\n";
		AppendSpeeds( out, GetCatapultSpeed( m_flCatapultHeight, false ), GetCatapultSpeed( m_flCatapultHeight, true ) );
		if ( !helper ) *out += "\t\"AirCtrlSupressionTime\" \"0\"\n";
		*out += VMFIntVector3D( QString( "origin" ), origin, 1 );
		*out += "\tconnections\n\t{\n";
		QString plate;
		plate.Format( "%s%u", m_pItemData->m_strTargetName.Get(), GetID() );
		AppendConnection( out, plate, helper ? "instance:animate_straightup_relay;Trigger" : "instance:animate_angled_relay;Trigger" );
		if ( helper ) AppendConnection( out, target, "Enable" );
		*out += "\t}\n";
	}
	TriggerSolid( this, origin, limits, out );
}

void CItemCatapult::CreateCatapultTriggerHelper( const QString &name, const QString &target,
	ExportLimitData_t &limits, QString *out )
{
	auto origin = TriggerOrigin( this, 56.f );
	VMFEntityGenericHeader( QString( "trigger_catapult" ), name, limits, out );
	if ( out )
	{
		*out += "\t\"spawnflags\" \"4105\"\n\t\"StartDisabled\" \"1\"\n\t\"Visible\" \"0\"\n\t\"useExactVelocity\" \"";
		if ( target == "" )
		{
			*out += "0\"\n";
			IntVector3D angles;
			VectorAngles( GetUp(), GetForward(), angles );
			*out += VMFIntVector3D( QString( "launchDirection" ), angles, 1 );
		}
		else
		{
			*out += "1\"\n\t\"launchTarget\" \"";
			*out += target;
			*out += "\"\n\t\"AirCtrlSupressionTime\" \"0\"\n";
		}
		AppendSpeeds( out, GetCatapultSpeed( m_flCatapultHeight, false ), GetCatapultSpeed( m_flCatapultHeight, true ) );
		*out += VMFIntVector3D( QString( "origin" ), origin, 1 );
		*out += "\tconnections\n\t{\n";
		AppendConnection( out, name, "Disable" );
		*out += "\t}\n";
	}
	TriggerSolid( this, origin, limits, out );
}

void CItemCatapult::Export( ExportLimitData_t &limits, QString *out )
{
	VMFEntityInstanceHeader( this, 0, m_pItemData->m_strTargetName, GetID(), limits, out );
	if ( out )
	{
		*out += VMFEntityOrigin( this );
		*out += VMFEntityAngles( this );
		*out += VMFEntityProperties( this );
		*out += VMFEntityFooter();
	}

	QString base, trigger, helper, target;
	base.Format( "%s%u", m_pItemData->m_strTargetName.Get(), GetID() );
	trigger = helper = target = base;
	trigger += "-trigger";
	helper += "-helperTrigger";
	target += "-target";
	bool vertical = GetPropertyValue( ITEM_PROPERTY_VERTICAL_ALIGNMENT ) == "1" && GetUp().z() == 1;
	if ( vertical && m_flCatapultHeight * units >= 56.f )
	{
		CreateCatapultTriggerHelper( helper, QString( "" ), limits, out );
		target = helper;
	}
	else
	{
		VMFEntityGenericHeader( QString( "info_target" ), target, limits, out );
		if ( out )
		{
			auto end = vertical ? Offset( Center( this ), GetUp(), m_flCatapultHeight ) : Center( m_pTarget );
			for ( float &x : end.v ) x *= units;
			*out += VMFQVector3D( QString( "origin" ), end, 1 );
			*out += VMFEntityFooter();
		}
		if ( GetUp().z() == -1 )
		{
			CreateCatapultTriggerHelper( helper, target, limits, out );
			target = helper;
		}
	}
	CreateCatapultTriggerTarget( trigger, target, limits, out );
}

#include "itempaintdropper.h"
#include "brushcreation.h"
#include "editoractions.h"
#include "tier1/strtools.h"
#include <xmmintrin.h>

void VectorAngles( const IntVector3D &, const IntVector3D &, IntVector3D & );
void DrawConnectionLine( CEditorItemBase *, CEditorItemBase *, const QColor & );
void DrawDottedLine( const QVector3D &, const QVector3D &, const QColor &, const QColor &, int, int );
void DrawDottedArc( int, const QVector3D &, const QVector3D &, float, const QColor & );

int GetNumBlobsPerSecond( PaintFlowType_t flow )
{
	const int counts[] = { 5, 10, 20, 1 };
	return flow >= PAINT_FLOW_LIGHT && flow <= PAINT_FLOW_DRIP ? counts[flow] : 0;
}

int GetAmbientSoundIndex( PaintFlowType_t flow )
{
	const int indices[] = { 2, 2, 3, 1 };
	return flow >= PAINT_FLOW_LIGHT && flow <= PAINT_FLOW_DRIP ? indices[flow] : 0;
}

CItemPaintDropper::CItemPaintDropper() : m_pPaintSplat( nullptr ), m_pPlacementHelper( nullptr ),
	m_bShouldRecomputeSpeed( true ), m_flMaxBlobSpeed( 1000 ), m_flTotalTime( 1 ),
	m_ivPreviousSplatPos( 0, 0, 0 ), m_ivPreviousSplatUp( 0, 0, 1 ) {}
CItemPaintDropper::~CItemPaintDropper() = default;
bool CItemPaintDropper::IsFullyFormed() const { return m_pPaintSplat != nullptr; }
CEditorItemBase *CItemPaintDropper::GetPartner() { return m_pPaintSplat; }

void CItemPaintDropper::Copy( const CEditorItemBase *from )
{
	CEditorItemBase::Copy( from );
	const auto *source = static_cast<const CItemPaintDropper *>( from );
	if ( m_pPaintSplat && source->m_pPaintSplat ) m_pPaintSplat->CopyItemData( source->m_pPaintSplat );
}

void CItemPaintDropper::CopyItemData( const CEditorItemBase *from )
{
	CEditorItemBase::CopyItemData( from );
	RememberSplat();
	auto *source = static_cast<const CItemPaintDropper *>( from );
	m_bEnabled = source->m_bEnabled;
	m_bShouldRecomputeSpeed = source->m_bShouldRecomputeSpeed;
	m_flMaxBlobSpeed = source->m_flMaxBlobSpeed;
	m_flTotalTime = source->m_flTotalTime;
}

void CItemPaintDropper::CreateSubItems()
{
	IntVector3D pos, angles;
	g_TestChamber.PieceAcrossFrom( this, &pos, 32, false );
	VectorAngles( GetForward(), -GetUp(), angles );
	m_pPaintSplat = static_cast<CItemPaintSplat *>( g_ItemManager.CreateItem( QString( "ITEM_PAINT_SPLAT" ), pos, angles ) );
	if ( !m_pPaintSplat ) return;
	auto *connection = g_ItemManager.CreateConnection( m_pPaintSplat, this, CONNECTION_PAINT_DROPPER, false, true );
	auto *added = new CAddObject( true, m_pPaintSplat );
	auto *placed = new CPlaceConnection( connection, true );
	CActionFactory::Get()->AddAction( added );
	CActionFactory::Get()->AddAction( placed );
}

void CItemPaintDropper::AddInput( CEditorItemConnection *c, bool loading )
{
	CEditorItemBase::AddInput( c, loading );
	if ( c->GetType() == CONNECTION_PAINT_DROPPER )
	{
		m_pPaintSplat = static_cast<CItemPaintSplat *>( c->GetSender() );
		RememberSplat();
	}
	else if ( c->GetType() == CONNECTION_STANDARD && !loading && GetInputCountForType( CONNECTION_STANDARD ) == 1 )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_ENABLED, QString( "0" ) );
}

void CItemPaintDropper::RemoveInput( CEditorItemConnection *c )
{
	CEditorItemBase::RemoveInput( c );
	if ( !GetInputCountForType( CONNECTION_STANDARD ) )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_ENABLED, QString( "1" ) );
}

void CItemPaintDropper::OnPropertyChanged( ItemPropertyType_t property, const QString &oldValue, const QString &value )
{
	if ( property == ITEM_PROPERTY_DROPPER_ENABLED )
	{
		m_bEnabled = value == "1";
		DeleteAllConnectionsOfType( CONNECTION_STANDARD );
		InvalidateTransforms();
	}
	if ( !m_pPaintSplat ) return;
	if ( property == ITEM_PROPERTY_PAINT_TYPE )
	{
		if ( !( oldValue == value ) ) m_pPaintSplat->SetPropertyValue( property, value, true );
	}
	else if ( property == ITEM_PROPERTY_DROPPER_ENABLED || property == ITEM_PROPERTY_ALLOW_STREAK_PAINT ||
		property == ITEM_PROPERTY_PAINT_FLOW_TYPE || property == ITEM_PROPERTY_START_ENABLED )
	{
		if ( !( m_pPaintSplat->GetPropertyValue( property ) == value ) )
			m_pPaintSplat->SetPropertyValue( property, value, property == ITEM_PROPERTY_DROPPER_ENABLED );
	}
}

void CItemPaintDropper::LoadExtraData( CKeyValues *data )
{
	CEditorItemBase::LoadExtraData( data );
	m_bEnabled = GetPropertyValue( ITEM_PROPERTY_DROPPER_ENABLED ) == "1";
	InvalidateTransforms();
}

void CItemPaintDropper::RememberSplat()
{
	if ( !m_pPaintSplat ) return;
	m_ivPreviousSplatPos = m_pPaintSplat->GetVoxelPos();
	m_ivPreviousSplatUp = m_pPaintSplat->GetUp();
}

void CItemPaintDropper::OnMoveStart() { CEditorItemBase::OnMoveStart(); RememberSplat(); }
void CItemPaintDropper::OnMoveEnd() { CEditorItemBase::OnMoveEnd(); RememberSplat(); }
void CItemPaintDropper::OnWorldChanged() { CEditorItemBase::OnWorldChanged(); RememberSplat(); }
void CItemPaintDropper::OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
	const IntVector3D &, const QVector3D &, const IntVector3D & )
{
	if ( m_bEnabled ) m_bShouldRecomputeSpeed = true;
}

void CItemPaintDropper::GetPredictedPaintSplat( IntVector3D &pos, IntVector3D &normal, bool wall )
{
	if ( g_nOpState != VWPT_PRESS_PIECE )
	{
		pos = m_pPaintSplat->GetVoxelPos();
		normal = m_pPaintSplat->GetUp();
	}
	else if ( !wall )
	{
		g_TestChamber.PieceAcrossFrom( this, &pos, 0, false );
		normal = -m_ivUp;
	}
	else if ( m_ivPreviousSplatUp.z() == -1 )
	{
		g_TestChamber.PieceAcrossFrom( nullptr, m_ivPreviousSplatPos, m_ivPreviousSplatUp, &pos, 0, false );
		normal = -m_ivPreviousSplatUp;
	}
	else
	{
		pos = m_ivPreviousSplatPos;
		normal = m_ivPreviousSplatUp;
	}
}

void CItemPaintDropper::MoveSplat()
{
	auto *move = new CMoveObject( m_pPaintSplat, false );
	IntVector3D pos, normal;
	GetPredictedPaintSplat( pos, normal, m_ivUp.z() == 0 );
	m_pPaintSplat->SetValidPos( pos, normal );
	move->SetEndData();
	CActionFactory::Get()->AddAction( move );
}

void CItemPaintDropper::SetGroupValidPos( const IntVector3D &pos, const IntVector3D &normal )
{
	SetValidPos( pos, normal );
	if ( !m_pPaintSplat ) return;
	m_pPaintSplat->m_ivPreviousDropperPos = m_ivVoxelPos;
	m_pPaintSplat->m_ivPreviousDropperUp = m_ivUp;
	MoveSplat();
	m_pPaintSplat->Validate();
	m_bShouldRecomputeSpeed = true;
}

bool CItemPaintDropper::IsValidSurfaceForWallPaintDropper( const IntVector3D &pos, const IntVector3D &normal )
{
	if ( normal.z() || !m_pPaintSplat ) return false;
	auto start = GetCenterOnPlane( pos, normal );
	IntVector3D target, up;
	GetPredictedPaintSplat( target, up, true );
	auto end = GetCenterOnPlane( target, up );
	float x = end.v[0] - start.v[0], y = end.v[1] - start.v[1];
	if ( end.v[2] >= start.v[2] || x * normal.x() + y * normal.y() <= 1 ||
		x * normal.y() != y * normal.x() ) return false;
	auto *list = g_TestChamber.CollisionEntries( pos - normal );
	for ( int i = 0; list && i < list->Count(); ++i )
		if ( (*list)[i].m_pVox->m_bIsEmbedded && (*list)[i].m_pItem != this ) return false;
	return true;
}

bool CItemPaintDropper::ShouldHighlightValidPlacementSurface( const IntVector3D &pos, const IntVector3D &normal )
{
	return IsValidSurfaceForWallPaintDropper( pos, normal );
}

void CItemPaintDropper::Validate()
{
	if ( !m_bEnabled )
	{
		m_fInvalidFlags = 0;
		return;
	}
	CEditorItemBase::Validate();
	if ( !m_pPaintSplat ) return;
	bool misaligned = m_ivUp.z() == 0 ? !IsValidSurfaceForWallPaintDropper( m_ivVoxelPos, m_ivUp )
		: m_pPaintSplat->m_ivUp.z() == 0;
	SetInvalidFlag( INVALID_POSITION_NOT_ALLIGNED, misaligned );
	SetInvalidFlag( INVALID_POSITION, m_ivUp.z() == 1 || GetInvalidFlag( INVALID_POSITION ) );
}

namespace
{
	float Root( float x ) { return _mm_cvtss_f32( _mm_sqrt_ss( _mm_set_ss( x ) ) ); }

	QVector3D WorldPosition( const IntVector3D &pos, const IntVector3D &normal, float offset = 0 )
	{
		auto center = GetCenterOnPlane( pos, normal ), axis = normal.ToQVector3D();
		for ( int i = 0; i < 3; ++i ) center.v[i] = center.v[i] * 128.f + axis.v[i] * offset;
		return center;
	}
}

void CItemPaintDropper::RecomputeBlobSpeed()
{
	if ( !m_pPaintSplat || !m_pPaintSplat->IsValid() || !IsValid() )
	{
		m_flTotalTime = 1;
		return;
	}
	IntVector3D pos, normal;
	GetPredictedPaintSplat( pos, normal, m_ivUp.z() == 0 );
	auto start = WorldPosition( GetVoxelPos(), GetUp(), 48 );
	auto end = WorldPosition( pos, normal );
	float dx = end.v[0] - start.v[0], dy = end.v[1] - start.v[1];
	m_flTotalTime = Root( -2.f * ( end.v[2] - start.v[2] ) / 600.f );
	m_flMaxBlobSpeed = Root( dy * dy + dx * dx ) / m_flTotalTime;
}

float CItemPaintDropper::GetMaxBlobSpeed()
{
	if ( m_bShouldRecomputeSpeed )
	{
		RecomputeBlobSpeed();
		m_bShouldRecomputeSpeed = false;
	}
	return m_flMaxBlobSpeed;
}

float CItemPaintDropper::GetBombSpeed()
{
	auto start = WorldPosition( GetVoxelPos(), GetUp(), 48 );
	auto end = WorldPosition( m_pPaintSplat->GetVoxelPos(), m_pPaintSplat->GetUp() );
	float x = end.v[0] - start.v[0], y = end.v[1] - start.v[1], z = end.v[2] - start.v[2];
	return Root( ( y * y + z * z ) + x * x ) / Root( -2.f * z / 300.f );
}

void CItemPaintDropper::RenderOpaque()
{
	if ( !m_bEnabled ) return;
	auto color = GetRenderColor();
	int index = V_atoi( GetPropertyValue( ITEM_PROPERTY_PAINT_TYPE ).Get() );
	GetViewport()->DrawDisplayListModel( GetModel( index ), color, GetPos(), m_ivAng, 9, m_ID,
		m_animation.current.sequence, m_animation.cycle );
}

void CItemPaintDropper::RenderIcons()
{
	if ( m_bEnabled ) CEditorItemBase::RenderIcons();
}

void CItemPaintDropper::RenderTranslucent()
{
	if ( !( GetViewport()->m_iEnabledGeometryTypes & 8 ) || !m_bEnabled || !m_pPaintSplat ) return;
	if ( !IsValid() )
	{
		DrawConnectionLine( this, m_pPaintSplat, QColor{ 0xda1747f7 } );
		return;
	}
	bool selected = GetSelectState() == SELECT_STATE_SOLE_SELECTION || m_pPaintSplat->GetSelectState() == SELECT_STATE_SOLE_SELECTION;
	const QColor color{ selected ? 0x80ffffffu : 0x40ffffffu };
	auto start = GetCenterOnPlane( m_ivVoxelPos, m_ivUp );
	if ( m_ivUp.z() == 0 )
	{
		float speed = GetMaxBlobSpeed() / 128.f;
		auto velocity = GetUp().ToQVector3D();
		for ( auto &v : velocity.v ) v *= speed;
		DrawDottedArc( 21, start, velocity, m_flTotalTime, color );
	}
	else
	{
		auto end = GetCenterOnPlane( m_pPaintSplat->GetVoxelPos(), m_pPaintSplat->GetUp() );
		DrawDottedLine( start, end, color, color, 2, 10 );
	}
}

void SetPaintExportType( CEditorItemBase *item )
{
	int type = V_atoi( item->GetPropertyValue( ITEM_PROPERTY_PAINT_TYPE ).Get() );
	QString value;
	value.Format( "%d", type > 0 ? type + 1 : type );
	item->SetPropertyValue( ITEM_PROPERTY_PAINT_EXPORT_TYPE, value, true );
}

void CItemPaintDropper::OnPreExport()
{
	if ( !m_pPaintSplat ) return;
	SetPaintExportType( this );
	m_pPlacementHelper = g_ItemManager.CreateItem( QString( "ITEM_PLACEMENT_HELPER" ),
		m_pPaintSplat->GetVoxelPos(), m_pPaintSplat->GetAngles() );
}

void CItemPaintDropper::OnPostExport()
{
	if ( m_pPlacementHelper ) g_ItemManager.DeleteItem( m_pPlacementHelper, false );
	m_pPlacementHelper = nullptr;
}

void CItemPaintDropper::CreateCatapultTrigger( const QString &name, const QString &target, ExportLimitData_t &limits, QString *out )
{
	VMFEntityGenericHeader( QString( "info_target" ), target, limits, out );
	if ( out )
	{
		auto pos = WorldPosition( m_pPaintSplat->GetVoxelPos(), m_pPaintSplat->GetUp() );
		*out += VMFQVector3D( QString( "origin" ), pos, 1 );
		*out += VMFEntityFooter();
	}
	IntVector3D origin = IntVector3D::FromQVector3D( WorldPosition( GetVoxelPos(), GetUp(), 48 ) );
	VMFEntityGenericHeader( QString( "trigger_catapult" ), name, limits, out );
	if ( out )
	{
		float speed = GetBombSpeed();
		QString fields;
		fields.Format( "\t\"spawnflags\" \"4105\"\n\t\"StartDisabled\" \"0\"\n\t\"Visible\" \"0\"\n"
			"\t\"launchTarget\" \"%s\"\n\t\"physicsSpeed\" \"%g\"\n\t\"playerSpeed\" \"%g\"\n",
			target.Get(), speed, speed );
		*out += fields;
		*out += VMFIntVector3D( QString( "origin" ), origin, 1 );
	}
	CExportSolid solid;
	GenerateInvisibleTriggerSolid( origin, GetUp(), GetForward(), IntVector3D( 32, 32, 32 ), solid );
	solid.Export( limits, out );
	if ( out ) *out += "}\n";
}

void CItemPaintDropper::Export( ExportLimitData_t &limits, QString *out )
{
	if ( !m_bEnabled ) return;
	auto flow = PaintFlowType_t( V_atoi( GetPropertyValue( ITEM_PROPERTY_PAINT_FLOW_TYPE ).Get() ) );
	const auto &prefix = m_pItemData->m_strTargetName;
	VMFEntityInstanceHeader( this, flow == PAINT_FLOW_BOMB ? 1 : 0, prefix, GetID(), limits, out );
	if ( out )
	{
		*out += VMFEntityOrigin( this );
		*out += VMFEntityAngles( this );
		*out += VMFEntityProperties( this );
		float speed = GetMaxBlobSpeed();
		if ( flow != PAINT_FLOW_BOMB )
		{
			const bool drip = flow == PAINT_FLOW_DRIP;
			float streak = GetPropertyValue( ITEM_PROPERTY_ALLOW_STREAK_PAINT ) == "1" ? .35f : 0.f;
			QString fields;
			fields.Format( "\t\"replace04\" \"$max_blob_speed %g\"\n\t\"replace05\" \"$streak_time %g\"\n"
				"\t\"replace06\" \"$blobs_per_second %d\"\n\t\"replace07\" \"$spread_angle %d\"\n"
				"\t\"replace08\" \"$render_mode %d\"\n\t\"replace09\" \"$ambient_sound %d\"\n"
				"\t\"replace10\" \"$angled_blobs_per_second %d\"\n",
				speed == 0 ? 0.f : speed, streak, GetNumBlobsPerSecond( flow ), drip ? 0 : 8,
				drip ? 1 : 0, GetAmbientSoundIndex( flow ), drip ? 0 : 3 );
			*out += fields;
		}
		*out += VMFEntityFooter();
	}
	if ( flow == PAINT_FLOW_BOMB && GetUp().z() == 0 && m_pPaintSplat )
	{
		QString trigger, target;
		trigger.Format( "%s%u-catapult", prefix.Get(), GetID() );
		target.Format( "%s%u-target", prefix.Get(), GetID() );
		CreateCatapultTrigger( trigger, target, limits, out );
	}
}

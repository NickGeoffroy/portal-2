#include "itembeams.h"
#include "beamrender.h"
#include "mathlib/vmatrix.h"

Orientation_t NormalSurface( const IntVector3D & );

CItemTBeam::CItemTBeam() = default;
CItemTBeam::~CItemTBeam() = default;

void CItemTBeam::AddInput( CEditorItemConnection *c, bool loading )
{
	CEditorItemBase::AddInput( c, loading );
	if ( !loading && c->GetType() == CONNECTION_STANDARD && GetInputCountForType( CONNECTION_STANDARD ) == 1 )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_ENABLED, QString( "0" ) );
}

void CItemTBeam::RemoveInput( CEditorItemConnection *c )
{
	CEditorItemBase::RemoveInput( c );
	if ( c->GetType() == CONNECTION_STANDARD && !GetInputCountForType( CONNECTION_STANDARD ) )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_ENABLED, QString( "1" ) );
}

void CItemTBeam::OnPreExport()
{
	const auto &properties = m_pItemData->m_defaultProperties;
	if ( !properties.IsValidIndex( properties.Find( ITEM_PROPERTY_CONNECTION_COUNT_POLARITY ) ) ) return;
	QString count;
	count.Format( "%d", GetInputCountForType( CONNECTION_TBEAM_POLARITY ) );
	SetPropertyValue( ITEM_PROPERTY_CONNECTION_COUNT_POLARITY, count, true );
}

void CItemTBeam::Export( ExportLimitData_t &limits, QString *out )
{
	CEditorItemBase::Export( limits, out );
	bool white = g_TestChamber.IsPortalableSide( GetVoxelPos(), NormalSurface( m_ivUp ) );
	VMFInstance( this, limits, out, white ? 1 : 2 );
}

void CItemTBeam::RenderTranslucent()
{
	auto *view = GetViewport();
	if ( !( view->m_iEnabledGeometryTypes & 8 ) ) return;
	bool enabled = GetPropertyValue( ITEM_PROPERTY_START_ENABLED ) == "1";
	bool reversed = GetPropertyValue( ITEM_PROPERTY_START_REVERSED ) == "1";
	bool selected = m_selectState != SELECT_STATE_UNSELECTED;
	int width = 2;
	QColor color{ reversed ? 0x505076c2u : 0x50ab693du };
	unsigned alpha = selected ? 170 : 120;
	if ( enabled )
	{
		float range = view->maxCameraDistance - view->minCameraDistance;
		float zoom = range ? ( view->cameraDistance - view->minCameraDistance ) / range : 0.f;
		width = int( ( selected ? 7.f : 5.f ) - 3.f * zoom );
		color.rgba = ( alpha << 24 ) | ( reversed ? 0x397bffu : 0xff8326u );
	}

	IntVector3D across;
	g_TestChamber.PieceAcrossFrom( this, &across, 32, false );
	const auto pos = GetPos();
	int segments = 6 * int( BeamDistance( pos, across.ToQVector3D() ) + .5f ) + 3;
	const Vector axis( m_ivUp.x(), m_ivUp.y(), m_ivUp.z() );
	const Vector facing( m_ivForward.x(), m_ivForward.y(), m_ivForward.z() );
	auto origin = AddCenterVoxelOffset( pos );
	for ( int i = 0; i < 3; ++i ) origin.v[i] -= axis[i] * .115f;

	// Each strand starts a third of a turn from the previous strand.
	VMatrix spacing, twist;
	MatrixBuildRotationAboutAxis( spacing, axis, 120.f );
	MatrixBuildRotationAboutAxis( twist, axis, 110.f / 6.f );
	auto draw = [&]( float radius, int thickness, QColor tint )
	{
		Vector offset = facing * radius;
		for ( int strand = 0; strand < 3; ++strand )
		{
			Vector radial = offset;
			auto point = [&]( int n )
			{
				QVector3D p;
				for ( int i = 0; i < 3; ++i )
					p.v[i] = origin.v[i] + ( axis[i] * ( 1.f / 6.f ) ) * n + radial[i];
				return p;
			};
			BeginBeamLines( thickness, segments );
			auto previous = point( 0 );
			for ( int n = 1; n <= segments; ++n )
			{
				radial = twist * radial;
				auto next = point( n );
				DrawLine( previous, next, tint, tint, true );
				previous = next;
			}
			glEnd();
			offset = spacing * offset;
		}
	};
	draw( .5f, width, color );
	if ( enabled ) draw( .502f, 1, QColor{ ( ( alpha - 20 ) << 24 ) | ( reversed ? 0xcdf5ffu : 0xf2dcceu ) } );
}

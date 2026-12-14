#include "itembeams.h"
#include "beamrender.h"

void glDepthMask( bool );
void glPushMatrix();
void glPopMatrix();
void DrawDottedLine_NumSegments( const QVector3D &, const QVector3D &, const QColor &, int, int );

CItemLaserEmitter::CItemLaserEmitter() { m_nConfig = 11; }
CItemLaserEmitter::~CItemLaserEmitter() = default;

void CItemLaserEmitter::AddInput( CEditorItemConnection *c, bool loading )
{
	CEditorItemBase::AddInput( c, loading );
	if ( !loading && GetInputCount() == 1 )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_ENABLED, QString( "0" ) );
}

void CItemLaserEmitter::RemoveInput( CEditorItemConnection *c )
{
	CEditorItemBase::RemoveInput( c );
	if ( !GetInputCount() )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_ENABLED, QString( "1" ) );
}

void CItemLaserEmitter::RenderTranslucent()
{
	if ( !( GetViewport()->m_iEnabledGeometryTypes & 8 ) ) return;
	bool enabled = GetPropertyValue( ITEM_PROPERTY_START_ENABLED ) == "1";
	bool selected = GetSelectState() != SELECT_STATE_UNSELECTED;
	float scale = selected ? 1.f : .5f;
	bool offset = m_pItemData->m_strType == "ITEM_LASER_EMITTER_OFFSET";
	IntVector3D across;
	g_TestChamber.PieceAcrossFrom( this, &across, 0, false );
	auto start = AddCenterVoxelOffset( GetPos() ), end = AddCenterVoxelOffset( across.ToQVector3D() );
	auto up = m_ivUp.ToQVector3D(), forward = m_ivForward.ToQVector3D();
	for ( int i = 0; i < 3; ++i )
	{
		float shift = offset ? .25f * forward.v[i] : 0.f;
		start.v[i] += -.5f * up.v[i] - shift;
		end.v[i] += .5f * up.v[i] - shift;
	}
	glDepthMask( false );
	glPushMatrix();
	for ( int layer = 0; layer < 2; ++layer )
	{
		int width = int( scale * ( layer ? 2 : 5 ) );
		unsigned alpha = int( scale * ( layer ? 205 : 145 ) );
		QColor color{ ( alpha << 24 ) | ( layer ? 0x2a2aceu : 0xa3adffu ) };
		if ( enabled )
		{
			BeginBeamLines( width, 1 );
			DrawLine( start, end, color, color, true );
			glEnd();
		}
		else
			DrawDottedLine_NumSegments( start, end, color, width, int( BeamDistance( start, end ) * 5 + .5f ) );
	}

	// The endpoint marker remains visible for disabled emitters.
	QColor mark{ selected ? 0xff2745ffu : 0x7f2745ffu };
	BeginBeamLines( 5, 2 );
	for ( int i = 0; i < 2; ++i )
	{
		float delta = i ? -.02f : .02f;
		QVector3D a = {{ end.v[0] - .02f, end.v[1] - delta, end.v[2] - delta }};
		QVector3D b = {{ end.v[0] + .02f, end.v[1] + delta, end.v[2] + delta }};
		DrawLine( a, b, mark, mark, true );
	}
	glEnd();
	glDepthMask( true );
	glPopMatrix();
}

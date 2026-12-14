#include "utils.h"
#include "brushcreation.h"
#include "batchgeometry.h"
#include "render_utils.h"

void glDepthMask( bool );
void glLoadName( unsigned );
void glEnable( int );
void glDisable( int );
#include "editoractions.h"
#include "tier1/KeyValues.h"
#include "tier1/strtools.h"
#include "mathlib/vmatrix.h"
#include <xmmintrin.h>

using ItemData = CEditorItemFactory::ItemData;
using Voxel = CEditorItemFactory::OccupiedVoxel;
using Point = CEditorItemFactory::ItemTransformedOffsetConnectionPoints_t;
using Connections = QVector<CEditorItemConnection *>;

static_assert( offsetof( CQP2EditorViewport, m_bShowBackfaces ) == 0x22a &&
	offsetof( CQP2EditorViewport, m_pHoveringItem ) == 0xa1c &&
	offsetof( CQP2EditorViewport, m_nForceBackfaceSurfaceRendering ) == 0xa48, "Win32 viewport interaction layout" );
static_assert( sizeof( CEditorItemBase ) == 0x204 &&
	offsetof( CEditorItemBase, m_errorIcon ) == 0xf4 &&
	offsetof( CEditorItemBase, m_connectionPoints ) == 0x1bc &&
	offsetof( CEditorItemBase, m_collisionVoxels ) == 0x1d4 &&
	offsetof( CEditorItemBase, m_connectionVisibility ) == 0x200, "Win32 editor item layout" );
static_assert( offsetof( ItemData, m_desiredOrientation ) == 0x4c && offsetof( ItemData, m_canAnchorOnGoo ) == 0x55 &&
	offsetof( ItemData, m_occupiedVoxels ) == 0x17c && sizeof( Voxel ) == 44, "Win32 item placement layout" );
static_assert( offsetof( ItemData, m_locked ) == 0x54 && offsetof( ItemData, m_inputStrings ) == 0x15c &&
	offsetof( ItemData::SubType, sequences ) == 0x40, "Win32 item definition layout" );

static_assert( offsetof( ItemData, m_embedSolids ) == 0x190 && sizeof( CEditorItemFactory::EmbedSolid ) == 28 &&
	offsetof( ItemData, m_overlays ) == 0x1a4 && sizeof( OverlayData_t ) == 60, "Win32 item export layout" );
static_assert( offsetof( ItemData, m_connectionPriorities ) == 0x1b8 &&
	sizeof( CEditorItemFactory::ItemConnectionPoint_t ) == 40, "Win32 item connection layout" );

// The editor treats missing connections as a warning.
struct InvalidItemStateData_t { InvalidItemState_t state; int severity; };
InvalidItemStateData_t g_InvalidStateData[INVALID_STATE_COUNT] = {
	{ INVALID_POSITION, 1 }, { INVALID_CONNECTION, 1 }, { INVALID_SUBMERGED_IN_GOO, 1 },
	{ INVALID_POSITION_NOT_ALLIGNED, 1 }, { INVALID_NO_CONNECTIONS, 0 }
};

static void RequestItemUpdate()
{
	if ( !g_ItemManager.m_bDisableItemsNeedUpdating ) g_ItemManager.m_bItemsNeedUpdating = true;
}

extern double g_flCurTime, g_flDeltaTime;

CEditorItemBase::CEditorItemBase() :
	m_pItemData( nullptr ), m_ID( 0 ), m_selectState( SELECT_STATE_UNSELECTED ), selection{},
	m_nConfig( 0 ), m_nCurrentSubType( 0 ), m_vecLocalPos{}, m_ivUp( 0,0,1 ), m_ivForward( 1,0,0 ),
	m_fInvalidFlags( 0 ), m_flCreationTime( 0 ), m_animation{}, m_bConnectionPointsNeedTransform( true ),
	m_bCollisionVoxelsNeedTransform( false ), m_vFacingOffset{}, m_droppedIn( true ), m_moveStart( 0 ),
	m_connectionVisibility( CONNECTION_VISIBILITY_ANTLINE )
{
	m_Properties.SetLessFunc( DefLessFunc( ItemPropertyType_t ) );
	m_animation.rate = 1.0f;
}

CEditorItemBase::~CEditorItemBase() = default;

void CEditorItemBase::Initialize( unsigned id, const IntVector3D &pos, const IntVector3D &angles, ItemData *data )
{
	m_ID = id;
	m_pItemData = data;
	m_ivVoxelPos = pos;
	SetAngles( angles );
	m_renderColor = data->m_color;
	m_flCreationTime = float( g_flCurTime );
	SetupProperties();
	switch ( data->m_handleType )
	{
	case HANDLE_4_DIRECTIONS:
	case HANDLE_36_DIRECTIONS:
		m_nConfig = 0;
		break;
	case HANDLE_5_POSITIONS:
		m_nConfig = 11;
		break;
	default:
		m_nConfig = 4;
		break;
	}
	if ( data->subtypes.IsValidIndex( m_nCurrentSubType ) && data->subtypes[m_nCurrentSubType].models.Count() )
		m_animation.model = GetModel( 0 ).nRenderModel;
	m_errorIcon.Initialize( g_ItemManager.GetRenderableData( QString( "ErrorState" ) ), this, FACE_CAMERA );
	m_heart.Initialize( g_ItemManager.GetRenderableData( QString( "ConnectionHeartSolid" ) ), this, FACE_CAMERA );
	RecomputeCollisionVoxels();
	RecomputeConnectionPoints();
}

void CEditorItemBase::Copy( const CEditorItemBase *other )
{
	CreateSubItems();
	CopyItemData( other );
}

unsigned CEditorItemBase::GetID() const { return m_ID; }
float CEditorItemBase::GetCreationTime() const { return m_flCreationTime; }
int CEditorItemBase::GetSubType() const { return m_nCurrentSubType; }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const QVector3D &CEditorItemBase::GetLocalPos() const { return m_vecLocalPos; }
const IntVector3D &CEditorItemBase::GetAngles() const { return m_ivAng; }
const IntVector3D &CEditorItemBase::GetUp() const { return m_ivUp; }
const IntVector3D &CEditorItemBase::GetForward() const { return m_ivForward; }
IntVector3D CEditorItemBase::GetRight() const { return IntVector3D::crossProduct( m_ivForward, m_ivUp ); }
HandleType_t CEditorItemBase::GetHandleType() const { return m_pItemData->m_handleType; }
SelectState_t CEditorItemBase::GetSelectState() const { return m_selectState; }
void CEditorItemBase::SetSelectState( SelectState_t state ) { m_selectState = state; }
void CEditorItemBase::SetRenderColor( const QColor &color ) { m_renderColor = color; }
void CEditorItemBase::SetLocalPos( const QVector3D &pos ) { m_vecLocalPos = pos; }
ConnectionVisibility_t CEditorItemBase::GetConnectionVisibility() const { return m_connectionVisibility; }
void CEditorItemBase::SetConnectionVisibility( ConnectionVisibility_t mode ) { m_connectionVisibility = mode; }
bool CEditorItemBase::CanSurfaceChangePortalability() const { return true; }
bool CEditorItemBase::IsDeletable() const { return m_pItemData->m_canDelete && !m_pItemData->m_locked; }
bool CEditorItemBase::IsMarkedAsDeleted() const { return selection[0] != 0; }
bool CEditorItemBase::IsHovered() const { return GetViewport()->GetHoveringItem() == this; }

void CEditorItemBase::SetNewItemType( ItemData *data )
{
	m_pItemData = data;
	m_renderColor = data->m_color;
}

void CEditorItemBase::SetVoxelPos( const IntVector3D &pos )
{
	InvalidateTransforms();
	m_ivVoxelPos = pos;
}

void CEditorItemBase::SetPos( const IntVector3D &voxel, const QVector3D &local )
{
	SetVoxelPos( voxel );
	SetLocalPos( local );
}

QVector3D CEditorItemBase::GetPos() const
{
	auto result = m_ivVoxelPos.ToQVector3D();
	for ( int i = 0; i < 3; ++i ) result.v[i] += m_vecLocalPos.v[i];
	return result;
}

void CEditorItemBase::SetAngles( const IntVector3D &angles )
{
	m_ivAng = angles;
	AngleVectors( m_ivAng, &m_ivForward, nullptr, &m_ivUp );
}

static QMatrix4x4 ItemRotation( const IntVector3D &axis, int degrees )
{
	VMatrix rotation;
	MatrixBuildRotationAboutAxis( rotation, Vector( axis.x(), axis.y(), axis.z() ), float( degrees ) );
	QMatrix4x4 transform;
	memcpy( transform.m, rotation.Base(), sizeof( transform.m ) );
	return transform;
}

void CEditorItemBase::Rotate( int degrees )
{
	m_ivForward = ItemRotation( m_ivUp, -degrees ) * m_ivForward;
	VectorAngles( m_ivForward, m_ivUp, m_ivAng );
	InvalidateTransforms();
}

void CEditorItemBase::SetConfigAction( int config )
{
	SetConfig( config );
	InvalidateTransforms();
	RequestItemUpdate();
}

void CEditorItemBase::SetItemAcrossFrom( const IntVector3D &pos, const IntVector3D &angles )
{
	m_ivItemAcrossPos = pos;
	m_ivItemAcrossAngles = angles;
}

IntVector3D CEditorItemBase::GetVoxelAcrossFrom() const { return m_ivItemAcrossPos; }

static float LocalHeight( const QVector3D &offset, const IntVector3D &up )
{
	return offset.v[0]*up.x() + offset.v[1]*up.y() + offset.v[2]*up.z();
}

static const IntVector3D itemNormals[ORIENTATION_COUNT] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };

IntVector3D CEditorItemBase::TryToAnchor( const IntVector3D &pos )
{
	if ( IsValidNormal( m_ivUp ) && g_TestChamber.IsSolid( pos - m_ivUp ) ) return m_ivUp;
	// In corners the editor prefers the positive axes, in X, Y, Z order.
	for ( const auto &normal : itemNormals )
		if ( IsValidNormal( normal ) && g_TestChamber.IsSolid( pos - normal ) ) return normal;
	return IntVector3D();
}

static QVector3D TransformPoint( const QMatrix4x4 &matrix, const QVector3D &point )
{
	QVector3D result;
	for ( int i = 0; i < 3; ++i )
	{
		const auto &row = matrix.m[i];
		result.v[i] = row[0]*point.v[0] + row[1]*point.v[1] + row[2]*point.v[2] + row[3];
	}
	return result;
}

static void SetLaserAlignment( CEditorItemBase *item, bool center )
{
	static const struct { const char *centered, *offset; } types[] = {
		{ "ITEM_LASER_EMITTER_CENTER", "ITEM_LASER_EMITTER_OFFSET" },
		{ "ITEM_LASER_CATCHER_CENTER", "ITEM_LASER_CATCHER_OFFSET" },
		{ "ITEM_LASER_RELAY_CENTER", "ITEM_LASER_RELAY_OFFSET" }
	};
	for ( const auto &pair : types )
	{
		if ( item->m_pItemData->m_strType == ( center ? pair.offset : pair.centered ) )
		{
			g_ItemManager.Transmute( item, QString( center ? pair.centered : pair.offset ) );
			return;
		}
	}
}

void CEditorItemBase::SetConfig( int config )
{
	const auto handle = GetHandleType();
	switch ( handle )
	{
	case HANDLE_NONE:
		return;
	case HANDLE_4_DIRECTIONS:
		if ( config % 9 ) return;
		Rotate( config * 10 );
		break;
	case HANDLE_36_DIRECTIONS:
	{
		// Fine adjustments only change the visual facing. Keep the integer
		// axes used for voxel placement unchanged.
		auto matrix = ItemRotation( m_ivUp, -5 * config );
		auto forward = TransformPoint( matrix, m_ivForward.ToQVector3D() );
		QVectorAngles( forward, m_ivUp.ToQVector3D(), m_vFacingOffset );
		break;
	}
	case HANDLE_8_POSITIONS:
	case HANDLE_6_POSITIONS:
		if ( config % 9 == 0 )
		{
			Rotate( config * 10 );
			m_vecLocalPos = m_ivForward.ToQVector3D();
			for ( float &value : m_vecLocalPos.v ) value *= -.375f;
		}
		else if ( ( config - 4 ) % 9 == 0 )
		{
			if ( handle == HANDLE_6_POSITIONS ) m_vecLocalPos = {};
			Rotate( ( config - 4 ) * 10 );
			if ( handle == HANDLE_8_POSITIONS )
			{
				m_vecLocalPos = m_ivForward.ToQVector3D();
				for ( float &value : m_vecLocalPos.v ) value *= -.125f;
			}
		}
		else return;
		break;
	case HANDLE_5_POSITIONS:
		if ( config % 9 == 0 )
		{
			SetLaserAlignment( this, false );
			Rotate( config * 10 );
		}
		else if ( config == 11 ) SetLaserAlignment( this, true );
		break;
	}
	m_nConfig = config;
}

static void RotatePlacement( const IntVector3D &axis, int degrees, IntVector3D &forward, QVector3D &offset )
{
	auto rotation = ItemRotation( axis, degrees );
	forward = rotation * forward;
	offset = TransformPoint( rotation, offset );
}

void CEditorItemBase::SetValidPos( const IntVector3D &pos, const IntVector3D &requested )
{
	IntVector3D normal = requested;
	if ( !IsValidNormal( normal ) || ( !g_TestChamber.IsSolid( pos - normal ) &&
		!( m_pItemData->m_canAnchorOnGoo && g_TestChamber.IsGoo( pos - normal ) ) ) )
		normal = TryToAnchor( pos );

	if ( IsValidNormal( normal ) && ( normal != m_ivUp || !GetInvalidFlag( INVALID_POSITION ) ) )
	{
		// If the forward axis points through the new face, turn the item
		// around the shared edge and carry its local offset with it.
		if ( m_ivForward == normal || m_ivForward == -normal )
		{
			auto axis = IntVector3D::crossProduct( m_ivUp, normal );
			if ( !axis.isNull() ) RotatePlacement( axis, 90, m_ivForward, m_vecLocalPos );
		}
		if ( !normal.z() && m_ivUp.z() )
		{
			const int vertical = m_ivForward.z();
			const int side = IntVector3D::dotProduct( normal,
				IntVector3D::crossProduct( m_ivForward, IntVector3D( 0,0,1 ) ) );
			int degrees = 0;
			switch ( m_pItemData->m_desiredOrientation )
			{
			case DESIRES_UP:
				if ( vertical != 1 ) degrees = vertical == -1 ? 180 : ( side > 0 ? 90 : -90 );
				break;
			case DESIRES_DOWN:
				if ( vertical != -1 ) degrees = vertical == 1 ? 180 : ( side < 0 ? 90 : -90 );
				break;
			case DESIRES_HORIZONTAL:
				if ( vertical ) degrees = -90;
				break;
			}
			if ( degrees ) RotatePlacement( normal, degrees, m_ivForward, m_vecLocalPos );
		}
		m_ivUp = normal;
	}
	// Even a cell with no valid support updates the drag position.
	VectorAngles( m_ivForward, m_ivUp, m_ivAng );
	SetVoxelPos( pos );
}

bool CEditorItemBase::FindNearestBarrier( float *distance )
{
	if ( !m_pItemData->m_bCanAnchorOnBarriers ) return false;
	const char *types[] = { "ITEM_BARRIER", "ITEM_LIGHT_BRIDGE", "ITEM_PANEL_CLEAR",
		"ITEM_PANEL_ANGLED", "ITEM_PISTON_PLATFORM", "ITEM_RAIL_PLATFORM" };
	QVector<CEditorItemBase *> candidates;
	for ( auto type : types ) g_ItemManager.GetItemsOfDataType( QString( type ), candidates );

	// Preserve the factory's traversal order. The first surface within
	// half a voxel wins, even if a later one is closer.
	const float offset = LocalHeight( m_vecLocalPos, m_ivUp );
	float hit = 0;
	for ( int i = 0; i < candidates.Count(); ++i )
	{
		if ( candidates[i]->ItemSurfaceBetweenVoxels( m_ivVoxelPos, m_ivVoxelPos - m_ivUp, hit, 0x71 ) &&
			fabsf( hit - offset ) <= 0.5f )
		{
			if ( distance ) *distance = hit;
			return true;
		}
	}
	return false;
}

void CEditorItemBase::ReAnchorOntoBarrier()
{
	if ( !m_pItemData->m_bCanAnchorOnBarriers ) return;
	float distance = 0;
	FindNearestBarrier( &distance );
	m_vecLocalPos = m_ivUp.ToQVector3D();
	for ( float &value : m_vecLocalPos.v ) value *= distance;
	InvalidateTransforms();
}

void CEditorItemBase::SetGroupValidPos( const IntVector3D &pos, const IntVector3D &normal )
{
	SetValidPos( pos, normal );
}

bool CEditorItemBase::IsValidNormal( const IntVector3D &normal )
{
	if ( !normal.lengthSquared() ) return false;
	const int mask = normal == IntVector3D( 0,0,1 ) ? 1 : normal == IntVector3D( 0,0,-1 ) ? 2 : 4;
	return !( m_pItemData->m_invalidSurfaces & mask );
}

void CEditorItemBase::MarkAsDeleted( bool deleted )
{
	selection[0] = deleted;
	if ( deleted ) OnDeleted();
	else OnUnDeleted();
}

void CEditorItemBase::OnDeleted() { InvalidateTransforms(); RequestItemUpdate(); }
void CEditorItemBase::OnUnDeleted() { InvalidateTransforms(); RequestItemUpdate(); }
void CEditorItemBase::OnMoveStart() { m_moveStart = float( Plat_FloatTime() ); }
void CEditorItemBase::SetDroppedIn( bool dropped ) { m_droppedIn = dropped; }

void CEditorItemBase::OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
	const IntVector3D &, const QVector3D &, const IntVector3D & )
{
	if ( m_pItemData->m_locked && g_nOpState == VWPT_PRESS_PIECE &&
		m_selectState == SELECT_STATE_SOLE_SELECTION && !CActionFactory::Get()->m_bIgnoreNewActions )
		g_ItemManager.EmitSound( SOUND_MOVE_LOCKED );
}

void CEditorItemBase::OnMoveEnd()
{
	if ( m_droppedIn ) return;
	EmitSound( ItemSoundEvent_t( 0 ) );
	m_droppedIn = true;
	CActionFactory::Get()->m_bMarkUndoAtFrameEnd = true;
	RequestItemUpdate();
}

void CEditorItemBase::SetInvalidFlag( InvalidItemState_t state, bool invalid )
{
	if ( unsigned( state ) >= INVALID_STATE_COUNT ) return;
	if ( invalid ) m_fInvalidFlags |= 1u << state;
	else m_fInvalidFlags &= ~( 1u << state );
}

bool CEditorItemBase::GetInvalidFlag( InvalidItemState_t state ) const
{
	return unsigned( state ) < INVALID_STATE_COUNT && ( m_fInvalidFlags & ( 1u << state ) ) != 0;
}

bool CEditorItemBase::IsValid() const
{
	for ( int i = 0; i < INVALID_STATE_COUNT; ++i )
		if ( ( m_fInvalidFlags & ( 1u << i ) ) && g_InvalidStateData[i].severity == 1 ) return false;
	return true;
}

bool CEditorItemBase::ShouldHighlightBase() const
{
	return m_selectState == SELECT_STATE_SOLE_SELECTION || m_selectState == SELECT_STATE_ONE_OF_MANY ||
		IsHovered() || !IsValid() || ShouldHighlight();
}

void CEditorItemBase::OnUpdate()
{
	Validate();
	if ( IsValid() )
	{
		if ( m_errorIcon.m_bVisible && m_errorIcon.GetAnimation() != ANIM_ICON_HIDE )
		{
			m_errorIcon.SetAnimation( ANIM_ICON_HIDE, true );
			g_ItemManager.QueueErrorCorrectedSound();
		}
	}
	else if ( g_nOpState != VWPT_PRESS_PIECE && g_nOpState != VWPT_PRESS_PIECE_LOCK &&
		m_errorIcon.GetAnimation() != ANIM_ICON_SHOW && m_errorIcon.GetAnimation() != ANIM_ICON_IDLE )
	{
		m_errorIcon.SetAnimation( ANIM_ICON_SHOW, false );
		m_errorIcon.QueueAnimation( ANIM_ICON_IDLE, false );
		g_ItemManager.QueueErrorSound();
	}
}

QColor CEditorItemBase::GetRenderColor() const
{
	const bool glow = ( GetViewport()->m_iEnabledGeometryTypes & 16 ) != 0;
	const bool selected = m_selectState == SELECT_STATE_SOLE_SELECTION || m_selectState == SELECT_STATE_ONE_OF_MANY;
	const bool hovered = IsHovered();
	const bool portalable = g_TestChamber.IsPortalableSide( m_ivVoxelPos, NormalSurface( m_ivUp ) );
	if ( !IsValid() )
	{
		if ( selected )
			return hovered ? ( glow ? 0xfb0d5bffu : 0xfe2183ffu ) : ( glow ? 0xd70d5bffu : 0xe1176ff7u );
		return hovered ? ( glow ? 0x9b0d29ffu : 0xfe1747f7u ) : ( glow ? 0x730d29ffu : 0xda1747f7u );
	}

	if ( selected )
	{
		if ( !glow ) return hovered ? 0xffe6fcffu : 0xffd6f6ffu;
		if ( hovered ) return portalable ? 0x7311ebf9u : 0x5025fff9u;
		return portalable ? 0x5f00c6eeu : 0x410fdcffu;
	}
	if ( !hovered ) return 0xfff0f0f0u;
	if ( !glow ) return 0xffffffffu;
	return portalable ? 0xcd5a5a5au : 0xcd464646u;
}

namespace
{
	void DrawSurfaceHint( const IntVector3D &cell, Orientation_t side, const IntVector3D &normal,
		const IntVector3D &x, const IntVector3D &y, unsigned alpha )
	{
		const auto center = GetCenterOnPlane( cell, side );
		const auto dx = x.ToQVector3D(), dy = y.ToQVector3D();
		QVector3D corners[4];
		for ( int i = 0; i < 3; ++i )
		{
			float a = center.v[i] + dx.v[i]*.5f, b = center.v[i] - dx.v[i]*.5f;
			corners[0].v[i] = a + dy.v[i]*.5f;
			corners[1].v[i] = a - dy.v[i]*.5f;
			corners[2].v[i] = b - dy.v[i]*.5f;
			corners[3].v[i] = b + dy.v[i]*.5f;
		}
		const unsigned tint = normal.y() ? 0xe6e6d2u : normal.z() ? 0xe6d2beu : 0xe6dcc8u;
		DrawLineLoop( corners[0], corners[1], corners[2], corners[3], 0x4b4b4bu | ( alpha << 24 ), 3, 0 );
		DrawQuad( corners, tint | ( alpha << 24 ) );
	}
}

void CEditorItemBase::RenderBackFacingSurfaceHint()
{
	auto *view = GetViewport();
	if ( m_selectState != SELECT_STATE_SOLE_SELECTION ||
		( g_nOpState != VWPT_PRESS_PIECE && g_nOpState != VWPT_PRESS_PIECE_LOCK ) ||
		( !view->m_nForceBackfaceSurfaceRendering && !view->m_bShowBackfaces ) ) return;

	const float fade = clamp( float( ( Plat_FloatTime() - m_moveStart - .1f ) / .1f ), 0.f, 1.f );
	const auto facing = NormalSurface( m_ivUp );
	const auto last = g_TestChamber.m_ivChamberSize - IntVector3D( 1,1,1 );
	const IntVector3D radius( 3,3,3 );
	const int blend = 0x444e4c42;
	glDepthMask( false );
	glEnable( blend );
	for ( int s = 0; s < ORIENTATION_COUNT; ++s )
	{
		const auto side = Orientation_t( s );
		const auto &normal = itemNormals[s];
		if ( !IsValidNormal( normal ) ) continue;
		auto low = m_ivVoxelPos - radius, high = m_ivVoxelPos + radius;
		// In the placement direction include parallel walls at every depth.
		if ( side == facing )
		{
			auto start = normal, end = normal;
			start *= IntVector3D::dotProduct( low, normal );
			end *= IntVector3D::dotProduct( last - m_ivVoxelPos, normal );
			low -= start;
			high += end;
		}
		ClampIntVector3D( IntVector3D(), low, last );
		ClampIntVector3D( IntVector3D(), high, last );
		IntVector3D u, v;
		GetXYonPlane( side, u, v );
		for ( int x = low.x(); x <= high.x(); ++x )
		for ( int y = low.y(); y <= high.y(); ++y )
		for ( int z = low.z(); z <= high.z(); ++z )
		{
			const IntVector3D cell( x,y,z );
			if ( g_TestChamber.IsSolid( cell ) || !g_TestChamber.IsSolid( cell - normal ) ||
				view->IsSurfaceVisible( cell, side, nullptr ) ) continue;

			auto origin = m_ivVoxelPos;
			float intensity = fade;
			if ( side == facing )
			{
				int depth = IntVector3D::dotProduct( cell - origin, normal );
				if ( depth )
				{
					auto offset = normal;
					offset *= depth;
					origin += offset;
					intensity *= .5f;
				}
			}
			const float squared = float( ( cell - origin ).lengthSquared() );
			const float distance = _mm_cvtss_f32( _mm_sqrt_ss( _mm_set_ss( squared ) ) );
			intensity *= 1.f - distance * .25f;
			if ( intensity > 0 ) DrawSurfaceHint( cell, side, normal, u, v, int( intensity * 64 ) );
		}
	}
	glDisable( blend );
	glDepthMask( true );
}

void CEditorItemBase::Render()
{
	enum { Opaque = 1, Translucent = 2, Ghost = 4, Details = 8, Glow = 16, Picking = 32 };
	auto *view = GetViewport();
	const auto flags = view->m_iEnabledGeometryTypes;
	// During these operations the picking pass needs only the helper shapes.
	if ( ( flags & Picking ) && ( g_nOpState == 3 || g_nOpState == 8 ||
		g_nOpState == VWPT_PRESS_PIECE || g_nOpState == VWPT_PRESS_PIECE_LOCK ) )
	{
		if ( flags & Opaque ) RenderPickingHelpers();
		return;
	}
	if ( ( flags & Opaque ) && ( !( flags & Glow ) || ShouldHighlightBase() ) )
		RenderOpaque();

	// Derived items can change the enabled geometry between passes.
	const auto details = view->m_iEnabledGeometryTypes;
	if ( ( details & Details ) && ( details & ( Translucent | Ghost ) ) )
	{
		RenderCollision( ( details & Ghost ) != 0 );
		RenderEmbeddingVoxels();
	}
	if ( view->m_iEnabledGeometryTypes & Translucent ) RenderTranslucent();
	if ( view->m_iEnabledGeometryTypes & Ghost ) RenderGhost();
	if ( view->m_iEnabledGeometryTypes & Details ) RenderBackFacingSurfaceHint();
}

void CEditorItemBase::RenderOpaque()
{
	static bool drawItemAxes = false;
	if ( drawItemAxes )
		DrawAxes( AddCenterVoxelOffset( GetPos() ), IntVector3D::crossProduct( m_ivUp, m_ivForward ), m_ivForward, m_ivUp );

	const auto color = GetRenderColor();
	const auto angles = m_ivAng + IntVector3D::ApproximateQVector3D_Round( m_vFacingOffset );
	GetViewport()->DrawDisplayListModel( GetModel( 0 ), color, GetPos(), angles, 9, m_ID,
		m_animation.current.sequence, m_animation.cycle );
}

void CEditorItemBase::RenderCollision( bool ghost )
{
	if ( IsValid() ) return;
	QVector<IntVector3D> positions;
	GetInvalidPositionsOfType( positions );
	const float opacity = GetPulsingAlpha() * ( 75.f / 255.f ) * ( ghost ? .35f : 1.f );
	const QColor color( 0xffu | ( unsigned( int( opacity * 255.999f ) ) << 24 ) );
	glDepthMask( false );
	for ( int i = 0; i < positions.Count(); ++i )
	{
		const auto &cell = positions[i];
		const bool solid = g_TestChamber.IsSolid( cell );
		int mask = 0;
		for ( int side = 0; side < ORIENTATION_COUNT; ++side )
		{
			const auto adjacent = cell + itemNormals[side];
			const bool neighborSolid = g_TestChamber.IsSolid( adjacent );
			const bool neighborEmbedded = g_TestChamber.ItemEmbedsAtVoxel( adjacent, this );
			// Suppress the internal faces of a continuous embedded region.
			if ( !neighborSolid && ( neighborEmbedded || ( solid && !ghost ) ) ) continue;
			if ( solid && neighborSolid && neighborEmbedded && g_TestChamber.ItemEmbedsAtVoxel( cell, this ) ) continue;
			mask |= 1 << side;
		}
		DrawAABB( cell.ToQVector3D(), ( cell + IntVector3D( 1,1,1 ) ).ToQVector3D(), color, mask );
	}
	glDepthMask( true );
}

void CEditorItemBase::RenderEmbeddingVoxels()
{
	const bool valid = IsValid();
	if ( valid && ( m_selectState != SELECT_STATE_SOLE_SELECTION ||
		( g_nOpState != VWPT_PRESS_PIECE && g_nOpState != VWPT_PRESS_PIECE_LOCK ) ) ) return;

	// Match the editor's byte conversion before reducing outline opacity.
	const int pulse = valid ? 60 : int( GetPulsingAlpha() * 200 );
	const unsigned alpha = int( pulse * ( 1.f / 255.f ) * .35f * 255.999f );
	const QColor color( ( alpha << 24 ) | ( valid ? 0u : 0xffu ) );
	const auto &voxels = *GetTransformedCollisionVoxels();
	auto *view = GetViewport();
	for ( int i = 0; i < voxels.Count(); ++i )
	{
		const auto &voxel = voxels[i];
		if ( !voxel.m_bIsEmbedded ) continue;
		for ( int side = 0; side < ORIENTATION_COUNT; ++side )
			view->DrawBackfaceOutline( voxel.m_ivPos, Orientation_t( side ), this, color );
	}
}

namespace
{
	void AddDebugMarker( CBatchGeometryTrianglePrivate &batch, const QVector3D &pos, const IntVector3D &dir,
		Orientation_t side, const IntVector3D &lift, QColor color )
	{
		const auto across = IntVector3D::crossProduct( itemNormals[side], dir ).ToQVector3D();
		const auto forward = dir.ToQVector3D(), normal = lift.ToQVector3D();
		QVector3D tip, left, right;
		for ( int i = 0; i < 3; ++i )
		{
			const float center = pos.v[i] + normal.v[i] * .01f;
			const float along = forward.v[i] * .45f * .125f;
			const float width = across.v[i] * .45f * .125f;
			tip.v[i] = center + along;
			left.v[i] = center - along + width;
			right.v[i] = center - along - width;
		}
		batch.AddTriangle( tip, left, right, color );
		batch.AddTriangle( tip, right, left, color );
	}

	void AddDebugFace( CBatchGeometryQuadPrivate &batch, const IntVector3D &voxel,
		const CEditorItemFactory::OccupiedSubSurface &face, QColor color )
	{
		IntVector3D u, v;
		GetXYonPlane( NormalSurface( face.m_ivNormal ), u, v );
		const auto cell = voxel.ToQVector3D(), sub = face.m_ivPos.ToQVector3D();
		const auto normal = face.m_ivNormal.ToQVector3D(), x = u.ToQVector3D(), y = v.ToQVector3D();
		QVector3D corners[4];
		for ( int i = 0; i < 3; ++i )
		{
			const float half = .45f * .25f;
			const float center = cell.v[i] + sub.v[i]*.25f + .125f - normal.v[i]*half;
			const float dx = x.v[i]*half, dy = y.v[i]*half;
			corners[0].v[i] = center + dx + dy;
			corners[1].v[i] = center - dx + dy;
			corners[2].v[i] = center - dx - dy;
			corners[3].v[i] = center + dx - dy;
		}
		batch.AddQuad( corners, color, color );
		const QVector3D reverse[] = { corners[0], corners[3], corners[2], corners[1] };
		batch.AddQuad( reverse, color, color );
	}
}

void CEditorItemBase::RenderDebugInfo()
{
	if ( !( GetViewport()->m_iEnabledGeometryTypes & 8 ) ) return;
	glLoadName( 0 );
	CBatchGeometryTrianglePrivate markers;
	const auto &priorities = GetTransformedConnectionPriorities();
	for ( int i = 0; i < priorities.Count(); ++i )
	for ( int j = 0; j < priorities[i].Count(); ++j )
	{
		const auto &point = priorities[i][j];
		if ( !point.IsValidPosition() ) continue;
		const auto &start = point.m_start;
		const auto &offset = point.m_offset;
		// All three markers lift off the starting plane, even at a bend.
		const auto &normal = itemNormals[start.m_planeSide];
		const QColor color( IsConnectionPointAvailable( i,j ) ? 0xffff0000u : 0xff00ffffu );
		AddDebugMarker( markers, start.m_vPos, start.m_ivDir, start.m_planeSide, normal, color );
		AddDebugMarker( markers, start.m_vSignageOffset, start.m_ivDir, start.m_planeSide, normal, 0xffff00ffu );
		AddDebugMarker( markers, offset.m_vPos, offset.m_ivDir, offset.m_planeSide, normal, color );
	}

	CBatchGeometryQuadPrivate faces;
	for ( int i = 0; i < m_collisionVoxels.Count(); ++i )
	{
		const auto &voxel = m_collisionVoxels[i];
		const QColor color( voxel.m_bIsEmbedded ? 0x4bff64afu : voxel.m_bIsAnchor ? 0x961919ffu : 0x4b6464ffu );
		if ( !voxel.m_occupiedSurfaces.Count() )
		{
			auto low = voxel.m_ivPos.ToQVector3D(), high = low;
			for ( int k = 0; k < 3; ++k )
			{
				low.v[k] += .05f;
				high.v[k] = high.v[k] + 1.f - .05f;
			}
			DrawAABB( low, high, color, 63 );
		}
		for ( int j = 0; j < voxel.m_occupiedSurfaces.Count(); ++j )
			AddDebugFace( faces, voxel.m_ivPos, voxel.m_occupiedSurfaces[j], color );
	}
	faces.Draw();
	markers.Draw();
}

void CEditorItemBase::RenderIcons()
{
	unsigned flags = GetViewport()->m_iEnabledGeometryTypes;
	if ( ( flags & 8 ) && !( flags & 32 ) )
	{
		m_errorIcon.Render();
		m_heart.Render();
	}
}

void CEditorItemBase::SetAnimation( AnimationSequence_t sequence )
{
	m_animation.queue.Purge();
	m_animation.Start( { GetSequenceFromAnimation( sequence ), nullptr, nullptr, ANIM_NO_ACTION } );
}

void CEditorItemBase::QueueNextAnimation( AnimationSequence_t sequence )
{
	m_animation.queue.Purge();
	CEditorItemBase::QueueAnimation( sequence );
}

void CEditorItemBase::QueueAnimation( AnimationSequence_t sequence )
{
	m_animation.queue.AddToTail( { GetSequenceFromAnimation( sequence ), nullptr, nullptr, ANIM_NO_ACTION } );
}

void CEditorItemBase::UpdateAnimations()
{
	m_animation.Advance( float( g_flDeltaTime ) );
	m_errorIcon.UpdateAnimation();
	m_heart.UpdateAnimation();
}

void CEditorItemBase::SetSubType( int subtype )
{
	m_nCurrentSubType = subtype;
	m_animation.model = GetModel( 0 ).nRenderModel;
}

void CEditorItemBase::CopyItemData( const CEditorItemBase *other )
{
	if ( this == other ) return;
	m_ivVoxelPos = other->m_ivVoxelPos;
	m_vecLocalPos = other->m_vecLocalPos;
	SetAngles( other->m_ivAng );
	m_nConfig = other->m_nConfig;
	m_vFacingOffset = other->m_vFacingOffset;
	m_nCurrentSubType = other->m_nCurrentSubType;
	m_animation = other->m_animation;

	// Preserve the destination's identity and property set. Copying should
	// not generate UI callbacks or change the editor's undo history.
	for ( int i = 0; i < ITEM_PROPERTY_COUNT; ++i )
	{
		auto type = ItemPropertyType_t( i );
		auto src = other->m_Properties.Find( type );
		if ( src == other->m_Properties.InvalidIndex() ) continue;
		auto dst = m_Properties.Find( type );
		if ( dst != m_Properties.InvalidIndex() ) m_Properties[dst] = other->m_Properties[src];
	}
	RecomputeCollisionVoxels();
}

void CEditorItemBase::SetHeartAnimation( AnimationSequence_t sequence, bool hide )
{
	m_heart.SetAnimation( sequence, hide );
}

void CEditorItemBase::QueueHeartAnimation( AnimationSequence_t sequence, bool hide )
{
	m_heart.QueueAnimation( sequence, hide );
}

ModelHandle_t CEditorItemBase::GetModel( int index ) const
{
	if ( !m_pItemData->subtypes.IsValidIndex( m_nCurrentSubType ) ) return {};
	const auto &models = m_pItemData->subtypes[m_nCurrentSubType].models;
	return models.IsValidIndex( index ) ? models[index].m_modelHandle : ModelHandle_t{};
}

int CEditorItemBase::GetSequenceFromAnimation( AnimationSequence_t animation )
{
	return m_pItemData->subtypes[m_nCurrentSubType].sequences[animation];
}

AnimationSequence_t CEditorItemBase::GetAnimation() const
{
	const auto &sequences = m_pItemData->subtypes[m_nCurrentSubType].sequences;
	for ( int i = 0; i < ANIM_COUNT; ++i )
		if ( sequences[i] == m_animation.current.sequence ) return AnimationSequence_t( i );
	return ANIM_COUNT;
}

void CEditorItemBase::EmitSound( ItemSoundEvent_t event )
{
	if ( !m_pItemData->subtypes.IsValidIndex( m_nCurrentSubType ) ) return;
	const auto &sounds = m_pItemData->subtypes[m_nCurrentSubType].sounds;
	if ( unsigned( event ) < ARRAYSIZE( sounds ) && sounds[event].Length() )
		g_ItemManager.EmitSound( sounds[event] );
}

const QMap<ItemPropertyType_t, QString> &CEditorItemBase::GetProperties() const { return m_Properties; }
int CEditorItemBase::GetItemPropertyCount() const { return m_Properties.Count(); }

void CEditorItemBase::SetupProperties()
{
	const auto &defaults = m_pItemData->m_defaultProperties;
	for ( int i = 0; i < ITEM_PROPERTY_COUNT; ++i )
	{
		auto type = ItemPropertyType_t( i );
		auto index = defaults.Find( type );
		if ( index != defaults.InvalidIndex() ) m_Properties.InsertOrReplace( type, defaults[index] );
	}
}

QString CEditorItemBase::GetPropertyValue( ItemPropertyType_t type ) const
{
	auto index = m_Properties.Find( type );
	return index == m_Properties.InvalidIndex() ? QString() : m_Properties[index];
}

void CEditorItemBase::SetPropertyValue( ItemPropertyType_t type, const QString &value, bool notify )
{
	auto index = m_Properties.Find( type );
	if ( index == m_Properties.InvalidIndex() ) return;
	QString previous = m_Properties[index];
	m_Properties[index] = value;
	CheckValidStartingState();
	if ( type == m_pItemData->m_subTypeProperty && type != INVALID_ITEM_PROPERTY )
		SetSubType( V_atoi( value.Get() ) );
	if ( notify ) OnPropertyChanged( type, previous, value );
	unsigned flags = g_ItemManager.GetItemPropertyData( type ).m_fUpdateFlags;
	if ( flags & 1 ) RequestItemUpdate();
	if ( flags & 4 ) g_TestChamber.AntLineNeedsUpdate();
	if ( flags & 2 ) InvalidateTransforms();
}

void CEditorItemBase::CheckValidStartingState()
{
	RequestItemUpdate();
	SetInvalidFlag( INVALID_NO_CONNECTIONS, false );
	if ( !GetInputCountForType( CONNECTION_STANDARD ) && CanTakeInputs( false ) &&
		( GetPropertyValue( ITEM_PROPERTY_START_ENABLED ) == "0" ||
		  GetPropertyValue( ITEM_PROPERTY_START_DEPLOYED ) == "0" ||
		  GetPropertyValue( ITEM_PROPERTY_START_OPEN ) == "0" ) )
		SetInvalidFlag( INVALID_NO_CONNECTIONS, true );
}

const Connections &CEditorItemBase::GetInputs() const { return m_Inputs; }
const Connections &CEditorItemBase::GetOutputs() const { return m_Outputs; }
int CEditorItemBase::GetInputCount() const { return m_Inputs.Count(); }
int CEditorItemBase::GetOutputCount() const { return m_Outputs.Count(); }

static int CountType( const Connections &links, ConnectionType_t type )
{
	int count = 0;
	for ( int i = 0; i < links.Count(); ++i )
		if ( links[i]->GetType() == type ) ++count;
	return count;
}

int CEditorItemBase::GetInputCountForType( ConnectionType_t type ) const { return CountType( m_Inputs, type ); }
int CEditorItemBase::GetOutputCountForType( ConnectionType_t type ) const { return CountType( m_Outputs, type ); }

bool CEditorItemBase::IsConnectedTo( const CEditorItemBase *other ) const
{
	for ( int i = 0; i < m_Outputs.Count(); ++i )
		if ( m_Outputs[i]->GetType() == CONNECTION_STANDARD && m_Outputs[i]->GetReceiver() == other ) return true;
	for ( int i = 0; i < m_Inputs.Count(); ++i )
		if ( m_Inputs[i]->GetType() == CONNECTION_STANDARD && m_Inputs[i]->GetSender() == other ) return true;
	return false;
}

CEditorItemConnection *CEditorItemBase::GetFirstConnectionOfType( const ConnectionType_t &type )
{
	for ( int i = 0; i < m_Outputs.Count(); ++i )
		if ( type == CONNECTION_TYPE_ANY || m_Outputs[i]->GetType() == type ) return m_Outputs[i];
	for ( int i = 0; i < m_Inputs.Count(); ++i )
		if ( type == CONNECTION_TYPE_ANY || m_Inputs[i]->GetType() == type ) return m_Inputs[i];
	return nullptr;
}

void CEditorItemBase::DeleteAllConnectionsOfType( const ConnectionType_t &type )
{
	while ( auto *link = GetFirstConnectionOfType( type ) )
		CActionFactory::Get()->AddAction( new CPlaceConnection( link, false ) );
}

void CEditorItemBase::GetSubItems( QVector<CEditorItemBase *> &items ) const
{
	// Both lists collect the receiver of each non-standard connection.
	for ( int i = 0; i < m_Outputs.Count(); ++i )
		if ( m_Outputs[i]->GetType() != CONNECTION_STANDARD ) items.AddToTail( m_Outputs[i]->GetReceiver() );
	for ( int i = 0; i < m_Inputs.Count(); ++i )
		if ( m_Inputs[i]->GetType() != CONNECTION_STANDARD ) items.AddToTail( m_Inputs[i]->GetReceiver() );
}

void CEditorItemBase::CreateSubItemsBase()
{
	QVector<CEditorItemBase *> children;
	GetSubItems( children );
	for ( int i = 0; i < children.Count(); ++i )
	{
		children[i]->DeleteAllConnectionsOfType( CONNECTION_TYPE_ANY );
		g_ItemManager.DeleteItem( children[i], true );
	}
	CreateSubItems();
}

void CEditorItemBase::UpdatePropertyConnectionCount()
{
	auto &properties = m_pItemData->m_defaultProperties;
	if ( properties.Find( ITEM_PROPERTY_CONNECTION_COUNT ) == properties.InvalidIndex() ) return;
	QString value;
	value.Format( "%d", GetInputCountForType( CONNECTION_STANDARD ) );
	SetPropertyValue( ITEM_PROPERTY_CONNECTION_COUNT, value, true );
}

void CEditorItemBase::AddInput( CEditorItemConnection *link, bool )
{
	m_Inputs.AddToTail( link );
	CheckValidStartingState();
	UpdatePropertyConnectionCount();
}

void CEditorItemBase::RemoveInput( CEditorItemConnection *link )
{
	m_Inputs.FindAndRemove( link );
	CheckValidStartingState();
	UpdatePropertyConnectionCount();
}

void CEditorItemBase::AddOutput( CEditorItemConnection *link )
{
	m_Outputs.AddToTail( link );
	UpdatePropertyConnectionCount();
}

void CEditorItemBase::RemoveOutput( CEditorItemConnection *link )
{
	m_Outputs.FindAndRemove( link );
	UpdatePropertyConnectionCount();
}

// Item definitions use eighths of a voxel, with X and Y measured from
// the first cell center and Z measured from the supporting surface.
static QVector3D ConnectionLocalPos( const QVector3D &source, const QMatrix4x4 &matrix, const QVector3D &local )
{
	QVector3D grid = { source.v[0]*.125f - .4375f, source.v[1]*.125f - .4375f, source.v[2]*.125f };
	auto result = TransformPoint( matrix, grid );
	for ( int i = 0; i < 3; ++i ) result.v[i] += local.v[i];
	return result;
}

static void ShiftPoint( QVector3D &point, const IntVector3D &axis, float distance )
{
	point.v[0] += axis.x()*distance;
	point.v[1] += axis.y()*distance;
	point.v[2] += axis.z()*distance;
}

// At an inside corner the route turns onto the wall. At an exposed edge
// it runs down the outside face. Both use the same bend for the sign.
static void WrapConnection( Point &point, const IntVector3D &up, float fraction )
{
	auto &start = point.m_start;
	const auto dir = start.m_ivDir;
	bool wall = g_TestChamber.IsSolid( start.m_ivVoxelPos );
	if ( wall || !g_TestChamber.IsSolid( start.m_ivVoxelPos - up ) )
	{
		auto bend = wall ? dir + up : dir - up;
		ShiftPoint( start.m_vPos, bend, fraction );
		ShiftPoint( start.m_vSignageOffset, bend, fraction + .125f );
		start.m_ivDir = wall ? -up : up;
		start.m_ivVoxelPos += wall ? dir : -up;
		start.m_planeSide = NormalSurface( wall ? dir : -dir );
	}
	auto &offset = point.m_offset;
	offset.m_ivDir = start.m_ivDir;
	offset.m_ivVoxelPos = start.m_ivVoxelPos;
	offset.m_planeSide = start.m_planeSide;
	offset.m_vPos = start.m_vPos;
	ShiftPoint( offset.m_vPos, offset.m_ivDir, -.375f );
}

// For a start on the item's own face only the outgoing end of the route
// crosses the edge. Place it one sixteenth of a voxel past that edge.
static void OffsetConnection( Point &point, const IntVector3D &voxel, const IntVector3D &up )
{
	const auto &start = point.m_start;
	const auto &dir = start.m_ivDir;
	auto delta = start.m_vPos;
	ShiftPoint( delta, start.m_ivVoxelPos, -1 );
	float distance = LocalHeight( delta, GetPositiveNormal( dir ) );
	if ( IsPositiveNormal( -dir ) ) distance = 1 - distance;

	auto &offset = point.m_offset;
	offset.m_vPos = start.m_vPos;
	ShiftPoint( offset.m_vPos, dir, -( distance + .0625f ) );
	const auto neighbor = voxel - dir;
	if ( g_TestChamber.IsSolid( neighbor ) )
	{
		ShiftPoint( offset.m_vPos, dir + up, .0625f );
		offset.m_ivDir = -up;
		offset.m_planeSide = NormalSurface( dir );
		offset.m_ivVoxelPos = start.m_ivVoxelPos;
	}
	else if ( !g_TestChamber.IsSolid( neighbor - up ) )
	{
		ShiftPoint( offset.m_vPos, dir - up, .0625f );
		offset.m_ivDir = up;
		offset.m_planeSide = NormalSurface( -dir );
		offset.m_ivVoxelPos = neighbor - up;
	}
	else
	{
		offset.m_ivDir = dir;
		offset.m_ivVoxelPos = neighbor;
		offset.m_planeSide = start.m_planeSide;
	}
}

void CEditorItemBase::RecomputeConnectionPoints()
{
	QMatrix4x4 matrix = {};
	VectorMatrix( m_ivForward, m_ivUp, matrix );
	const auto center = GetCenterOnPlane( m_ivVoxelPos, m_ivUp );
	const auto &priorities = m_pItemData->m_connectionPriorities;
	for ( int i = 0; i < priorities.Count(); ++i )
	{
		QVector<Point> points;
		points.EnsureCount( priorities[i].Count() );
		for ( int j = 0; j < points.Count(); ++j )
		{
			const auto &source = priorities[i][j];
			auto &point = points[j];
			point.m_nGroupID = source.m_nGroupID;
			point.m_pConnectedItem = nullptr;
			auto &start = point.m_start;
			const auto local = ConnectionLocalPos( source.m_vPos, matrix, m_vecLocalPos );
			start.m_vPos = local;
			start.m_vSignageOffset = ConnectionLocalPos( source.m_vSignageOffset, matrix, m_vecLocalPos );
			for ( int axis = 0; axis < 3; ++axis )
			{
				start.m_vPos.v[axis] += center.v[axis];
				start.m_vSignageOffset.v[axis] += center.v[axis];
			}
			start.m_ivDir = matrix * source.m_ivDir;
			const float distance = .5f - LocalHeight( local, start.m_ivDir );
			const float cells = floorf( distance );
			auto displacement = start.m_ivDir;
			displacement *= int( cells );
			start.m_ivVoxelPos = m_ivVoxelPos - displacement;
			start.m_planeSide = NormalSurface( m_ivUp );
			if ( distance > 1 )
				WrapConnection( point, m_ivUp, distance - cells );
			else
				OffsetConnection( point, m_ivVoxelPos, m_ivUp );

			if ( !g_TestChamber.IsValidAntLinePosition( start.m_ivVoxelPos, start.m_planeSide, start.m_vPos ) )
			{
				ShiftPoint( start.m_vPos, start.m_ivDir, -.125f );
				ShiftPoint( start.m_vSignageOffset, start.m_ivDir, -.125f );
			}
		}
		SetTransformedConnectionPoints( points, i );
	}
}

void CEditorItemBase::ConnectItemToConnectionPoint( CEditorItemBase *other, int priority, int index )
{
	if ( !m_connectionPoints.IsValidIndex( priority ) || !m_connectionPoints[priority].IsValidIndex( index ) ) return;
	auto &selected = m_connectionPoints[priority][index];
	selected.m_pConnectedItem = other;
	const int group = selected.m_nGroupID;
	// Promote matching points by exactly one level. The editor tests the
	// original slot number even when removing earlier siblings shifts it.
	for ( int i = 1; i < m_connectionPoints.Count(); ++i )
	{
		auto &points = m_connectionPoints[i];
		for ( int j = 0; j < points.Count(); )
		{
			if ( ( i == priority && j == index ) || points[j].m_nGroupID != group )
			{
				++j;
				continue;
			}
			m_connectionPoints[i-1].AddToTail( points[j] );
			points.Remove( j );
		}
	}
}

const QVector<QVector<Point>> &CEditorItemBase::GetTransformedConnectionPriorities()
{
	if ( m_bConnectionPointsNeedTransform )
	{
		m_connectionPoints.Purge();
		RecomputeConnectionPoints();
	}
	return m_connectionPoints;
}

void CEditorItemBase::SetTransformedConnectionPoints( const QVector<Point> &points, int priority )
{
	if ( priority < 0 ) return;
	m_connectionPoints.EnsureCount( priority + 1 );
	m_connectionPoints[priority] = points;
	m_bConnectionPointsNeedTransform = false;
}

bool CEditorItemBase::IsConnectionPointAvailable( int priority, int index )
{
	if ( !m_connectionPoints.IsValidIndex( priority ) ) return false;
	const auto &points = m_connectionPoints[priority];
	return points.IsValidIndex( index ) && !points[index].m_pConnectedItem;
}

int CEditorItemBase::GetConnectionPointCount()
{
	const auto &groups = GetTransformedConnectionPriorities();
	int total = 0;
	for ( int i = 0; i < groups.Count(); ++i ) total += groups[i].Count();
	return total;
}

bool CEditorItemBase::CanTakeInputs( bool ignoreLimit )
{
	if ( !ignoreLimit && ( GetInputCount() == GetConnectionPointCount() || GetInputCount() == 8 ) ) return false;
	const auto &inputs = m_pItemData->m_inputStrings;
	return inputs.Count() && inputs[0].m_strActivate.Length() != 0;
}

bool CEditorItemBase::CanGiveOutputs( bool ignoreLimit )
{
	if ( !ignoreLimit && ( GetOutputCount() == GetConnectionPointCount() || GetOutputCount() == 8 ) ) return false;
	const auto &outputs = m_pItemData->m_outputStrings;
	return outputs.Count() && outputs[0].m_strActivate.Length() != 0;
}

bool CEditorItemBase::CanConnect() { return CanTakeInputs( false ) || CanGiveOutputs( false ); }

const QVector<Voxel> *CEditorItemBase::GetTransformedCollisionVoxels()
{
	if ( m_bCollisionVoxelsNeedTransform ) RecomputeCollisionVoxels();
	return &m_collisionVoxels;
}

void CEditorItemBase::SetTransformedCollisionVoxels( const QVector<Voxel> &voxels )
{
	m_bCollisionVoxelsNeedTransform = false;
	m_collisionVoxels = voxels;
}

void CEditorItemBase::TransformCollisionVoxelStandard( QVector<Voxel> &voxels )
{
	QMatrix4x4 matrix = {};
	VectorMatrix( m_ivForward, m_ivUp, matrix );
	const auto &source = m_pItemData->m_occupiedVoxels;
	const bool raised = LocalHeight( m_vecLocalPos, m_ivUp ) > 1.0f / 3.0f;
	for ( int i = 0; i < source.Count(); ++i )
	{
		const auto &src = source[i];
		auto &dst = voxels[voxels.AddToTail()];
		dst.m_ivPos = m_ivVoxelPos + matrix * src.m_ivPos;
		dst.m_fCollisionFlags = src.m_fCollisionFlags;
		dst.m_fCollisionTypeFlags = src.m_fCollisionTypeFlags;
		dst.m_bIsAnchor = src.m_bIsAnchor;
		dst.m_bIsEmbedded = src.m_bIsEmbedded;
		dst.m_bOccupiesEntireVoxel = src.m_bOccupiesEntireVoxel && !src.m_occupiedSurfaces.Count();

		// Each voxel has a 4x4x4 grid. Rotate around its center, with
		// the extra step for raised items applied in world coordinates.
		for ( int j = 0; j < src.m_occupiedSurfaces.Count(); ++j )
		{
			const auto &part = src.m_occupiedSurfaces[j];
			auto local = part.m_ivPos.ToQVector3D();
			for ( float &component : local.v ) component -= 1.5f;
			auto rotated = TransformPoint( matrix, local );
			for ( float &component : rotated.v ) component += 1.5f;
			auto pos = IntVector3D::ApproximateQVector3D_Round( rotated );
			if ( raised ) pos += m_ivUp;
			dst.m_occupiedSurfaces.AddToTail( { matrix * part.m_ivNormal, pos } );
		}
	}
}

void CEditorItemBase::RecomputeCollisionVoxels()
{
	QVector<Voxel> voxels;
	TransformCollisionVoxelStandard( voxels );
	SetTransformedCollisionVoxels( voxels );
}

void CEditorItemBase::GetInvalidPositionsOfType( QVector<IntVector3D> &positions )
{
	const auto &voxels = *GetTransformedCollisionVoxels();
	for ( int i = 0; i < voxels.Count(); ++i )
	{
		const auto &cell = voxels[i];
		auto *entries = g_TestChamber.CollisionEntries( cell.m_ivPos );
		if ( !entries ) continue;
		for ( int j = 0; j < entries->Count(); ++j )
		{
			const auto &entry = (*entries)[j];
			if ( entry.m_pItem == this )
			{
				if ( entry.m_pVox->m_bIsEmbedded && !g_TestChamber.IsSolid( cell.m_ivPos ) )
					positions.AddToTail( cell.m_ivPos );
			}
			else if ( cell.Intersects( *entry.m_pVox ) )
				positions.AddToTail( cell.m_ivPos );
		}
	}
}

bool CEditorItemBase::CheckEmbedsHere( const IntVector3D &pos ) const
{
	for ( int i = 0; i < m_collisionVoxels.Count(); ++i )
		if ( m_collisionVoxels[i].m_bIsEmbedded && pos == m_collisionVoxels[i].m_ivPos ) return true;
	return false;
}

bool CEditorItemBase::IsVoxelWithinExtents( const IntVector3D &pos )
{
	const auto &voxels = *GetTransformedCollisionVoxels();
	for ( int i = 0; i < voxels.Count(); ++i )
		if ( pos == voxels[i].m_ivPos ) return true;
	return false;
}

bool CEditorItemBase::IsBoundIntersectingWithAnchorPoint( const IntVector3D &mins, const IntVector3D &maxs )
{
	const auto &voxels = *GetTransformedCollisionVoxels();
	for ( int i = 0; i < voxels.Count(); ++i )
		if ( voxels[i].m_bIsAnchor && mins <= voxels[i].m_ivPos && voxels[i].m_ivPos <= maxs ) return true;
	return false;
}

void CEditorItemBase::WriteCollisionToDataModel()
{
	if ( IsMarkedAsDeleted() ) return;
	for ( int i = 0; i < m_collisionVoxels.Count(); ++i )
	{
		auto &voxel = m_collisionVoxels[i];
		g_TestChamber.AddCollisionEntry( voxel.m_ivPos, CollisionEntry_t{ this, &voxel } );
	}
}

void CEditorItemBase::UpdateCollisionTransforms()
{
	GetTransformedCollisionVoxels();
	WriteCollisionToDataModel();
}

bool CEditorItemBase::IsCollidingWith( CEditorItemBase *other )
{
	const auto &voxels = *GetTransformedCollisionVoxels();
	for ( int i = 0; i < voxels.Count(); ++i )
	{
		auto *entries = g_TestChamber.CollisionEntries( voxels[i].m_ivPos );
		if ( !entries ) continue;
		for ( int j = 0; j < entries->Count(); ++j )
			if ( (*entries)[j].m_pItem == other && voxels[i].Intersects( *(*entries)[j].m_pVox ) ) return true;
	}
	return false;
}

bool CEditorItemBase::IsAnchoredOntoBarrier() { return FindNearestBarrier( nullptr ); }
void CEditorItemBase::OnWorldChanged() { ReAnchorOntoBarrier(); }
void CEditorItemBase::GetInvalidPositions( QVector<IntVector3D> &positions ) { GetInvalidPositionsOfType( positions ); }

void CEditorItemBase::Validate()
{
	const auto &voxels = *GetTransformedCollisionVoxels();
	bool submerged = false;
	for ( int i = 0; i < voxels.Count() && !submerged; ++i )
		submerged = !voxels[i].m_bIsEmbedded && g_TestChamber.IsGoo( voxels[i].m_ivPos );
	if ( submerged && ( GetHandleType() == HANDLE_6_POSITIONS || GetHandleType() == HANDLE_8_POSITIONS ) &&
		!g_TestChamber.IsGoo( m_ivVoxelPos + IntVector3D( 0,0,1 ) ) && m_vecLocalPos.v[2] > 0.25f )
		submerged = false;
	SetInvalidFlag( INVALID_SUBMERGED_IN_GOO, submerged );

	if ( m_pItemData->m_locked )
	{
		SetInvalidFlag( INVALID_POSITION, false );
		return;
	}
	const IntVector3D support = m_ivVoxelPos - m_ivUp;
	bool anchored = FindNearestBarrier( nullptr ) && m_pItemData->m_bCanAnchorOnBarriers;
	if ( !anchored && g_TestChamber.IsPositionInBound( support ) && !g_TestChamber.IsSolid( support ) )
		SetInvalidFlag( INVALID_POSITION, true );
	else ValidateVoxelPlacement();
}

void CEditorItemBase::Export( ExportLimitData_t &limits, QString *out )
{
	VMFInstanceDefault( this, limits, out, 0 );
}

// Item definitions store centers relative to the voxel corner. Rotate
// around the center before translating to the export voxel.
namespace
{
	struct ItemExportTransform
	{
		QMatrix4x4 rotation = {};
		IntVector3D center;

		ItemExportTransform( const CEditorItemBase &item, IntVector3D voxel )
		{
			VectorMatrix( item.m_ivForward, item.m_ivUp, rotation );
			voxel *= 128;
			center = voxel + IntVector3D( 64,64,64 );
		}

		IntVector3D Position( const IntVector3D &local ) const
		{
			return center + rotation * ( local - IntVector3D( 64,64,64 ) );
		}
	};
}

void CEditorItemBase::ExportOverlays( ExportLimitData_t &limits, QString *out )
{
	const auto &overlays = m_pItemData->m_overlays;
	if ( !overlays.Count() ) return;
	const ItemExportTransform transform( *this, m_ivVoxelPos );
	for ( int i = 0; i < overlays.Count(); ++i )
	{
		const auto &overlay = overlays[i];
		VMFOverlay( overlay, transform.Position( overlay.m_ivCenter ), m_ivUp, m_ivForward, {{1,1}}, limits, out );
	}
}

void CEditorItemBase::ExportWorldSolidsForItem( ExportLimitData_t &limits, QString *out )
{
	const auto &voxels = *GetTransformedCollisionVoxels();
	int first = 0;
	while ( first < voxels.Count() && !voxels[first].m_bIsEmbedded ) ++first;
	if ( first == voxels.Count() ) return;
	GenerateEmbeddingHull( this, limits, out );

	const auto &solids = m_pItemData->m_embedSolids;
	if ( !solids.Count() ) return;
	const auto support = m_ivVoxelPos - m_ivUp;
	const ItemExportTransform transform( *this, support );
	const auto axis = transform.rotation * IntVector3D( 0,1,0 );
	const auto side = NormalSurface( m_ivUp );
	const bool small = g_TestChamber.IsGoo( m_ivVoxelPos + m_ivUp ) ||
		g_TestChamber.HasSmallGridItem( m_ivVoxelPos, side );

	for ( int i = 0; i < solids.Count(); ++i )
	{
		const auto &def = solids[i];
		const auto origin = transform.Position( def.m_ivCenter );
		// Sample the tile just outside this solid's front face. A single
		// item can cover tiles with different portalability.
		auto offset = m_ivUp;
		offset *= 64;
		const auto sample = origin + offset - IntVector3D( 64,64,64 );
		const IntVector3D tile( sample.x()/128.f, sample.y()/128.f, sample.z()/128.f );
		const bool portalable = g_TestChamber.IsPortalableSide( tile, side );
		const auto material = g_TestChamber.GetSurfaceMaterial( side, !small && portalable,
			small ? GRID_SMALL : def.m_grid );
		CExportSolid solid;
		GenerateEmbeddingHullSolid( origin, m_ivUp, axis, def.m_ivDimensions, material, support, solid );
		solid.Export( limits, out );
	}
}

void CEditorItemBase::SaveExtraData( CKeyValues *data ) const
{
	auto *kv = reinterpret_cast<KeyValues *>( data );
	QString facing;
	facing.Format( "%g %g %g", m_vFacingOffset.v[0], m_vFacingOffset.v[1], m_vFacingOffset.v[2] );
	kv->SetString( "Facing", facing.Get() );
	// The spelling is part of the on-disk format.
	kv->SetInt( "ConnectionVisiblity", m_connectionVisibility );
}

void CEditorItemBase::LoadExtraData( CKeyValues *data )
{
	auto *kv = reinterpret_cast<KeyValues *>( data );
	m_vFacingOffset = QStringToQVector3D( QString( kv->GetString( "Facing", "0 0 0" ) ) );
	m_connectionVisibility = ConnectionVisibility_t( kv->GetInt( "ConnectionVisiblity", 0 ) );
}

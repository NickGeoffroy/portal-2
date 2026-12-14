#include "itemVMFExport.h"
#include "utils.h"
#include "tier1/strtools.h"

using Factory = CEditorItemFactory;
using Voxel = Factory::OccupiedVoxel;

namespace
{
	bool CreatorLess( const QString &a, const QString &b )
	{
		return V_stricmp( a.Get(), b.Get() ) < 0;
	}

	const IntVector3D normals[ORIENTATION_COUNT] = {
		{ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 },
		{ -1, 0, 0 }, { 0, -1, 0 }, { 0, 0, -1 }
	};

	void SurfaceAxes( const IntVector3D &normal, IntVector3D &x, IntVector3D &y )
	{
		GetXYonPlane( NormalSurface( normal ), x, y );
		x = GetPositiveNormal( x );
		y = GetPositiveNormal( y );
	}

	IntVector3D Scaled( IntVector3D axis, int amount )
	{
		axis *= amount;
		return axis;
	}
}

CEditorItemFactory::CEditorItemFactory() :
	m_creators( CreatorLess ), m_nextItemID( 0 ), m_pSelectedItem( nullptr ),
	m_errorQueued( false ), m_correctionQueued( false ), m_bItemsNeedUpdating( true ),
	m_bDisableItemsNeedUpdating( false ), m_bConnectionsNeedUpdating( true ), m_bWorldChanged( true )
{
	for ( auto &p : m_properties )
	{
		p.m_strSaveFileName = p.m_strExportName = p.m_strDataFileName = p.m_strDefaultValue = QString( "NOT_INITIALIZED" );
		p.m_fUpdateFlags = 0;
	}
}

// ClearData owns the live and deleted chamber objects. At process shutdown
// only the factory's strings and containers are destroyed.
CEditorItemFactory::~CEditorItemFactory() = default;

CEditorItemFactory::ItemSubType::ItemSubType()
{
	for ( int i = 0; i < ANIM_COUNT; ++i ) sequences[i] = i;
	static const char *const defaults[] = { "P2Editor.PlaceOther", "P2Editor.ExpandOther",
		"P2Editor.CollapseOther", "P2Editor.RemoveOther", "", "" };
	for ( int i = 0; i < 6; ++i ) sounds[i] = QString( defaults[i] );
}

bool Factory::ItemTransformedOffsetConnectionPoints_t::IsValidPosition() const
{
	return g_TestChamber.IsValidAntLinePosition( m_start.m_ivVoxelPos, m_start.m_planeSide, m_start.m_vPos ) &&
		g_TestChamber.IsValidAntLinePosition( m_offset.m_ivVoxelPos, m_offset.m_planeSide, m_offset.m_vPos );
}

// Each voxel contains a four-by-four-by-four grid of subpositions.
// Full surfaces occupy one face per position, slices occupy all six.
void Voxel::MarkEntireSurface( const IntVector3D &normal )
{
	m_bOccupiesEntireVoxel = false;
	IntVector3D x, y;
	SurfaceAxes( normal, x, y );
	const auto origin = IsPositiveNormal( normal ) ? IntVector3D( 0, 0, 0 ) : Scaled( normal, -3 );
	for ( int i = 0; i < 4; ++i )
	for ( int j = 0; j < 4; ++j )
		m_occupiedSurfaces.AddToTail( Factory::OccupiedSubSurface{ normal, origin + Scaled( x, i ) + Scaled( y, j ) } );
}

void Voxel::MarkEntirePosition( const IntVector3D &pos )
{
	m_bOccupiesEntireVoxel = false;
	for ( const auto &normal : normals )
		m_occupiedSurfaces.AddToTail( Factory::OccupiedSubSurface{ normal, pos } );
}

void Voxel::MarkPartialSlice( const IntVector3D &pos, const IntVector3D &normal,
	const IntVector3D &direction, int width )
{
	IntVector3D x, y;
	SurfaceAxes( normal, x, y );
	const int dx = IntVector3D::dotProduct( direction, x ), dy = IntVector3D::dotProduct( direction, y );
	const int firstX = dx < 0 ? 4 - width : 0, lastX = dx > 0 ? width : 4;
	const int firstY = dy < 0 ? 4 - width : 0, lastY = dy > 0 ? width : 4;
	for ( int i = firstX; i < lastX; ++i )
	for ( int j = firstY; j < lastY; ++j )
		MarkEntirePosition( pos + Scaled( x, i ) + Scaled( y, j ) );
}

void Voxel::MarkSlice( const IntVector3D &pos, const IntVector3D &normal )
{
	MarkPartialSlice( pos, normal, IntVector3D( 0, 0, 0 ), 4 );
}

static_assert( offsetof( CQP2EditorViewport, m_camera ) + offsetof( Camera_t, position ) == 0x94,
	"Win32 camera position" );

static double ItemDepthSquared( const CEditorItemBase *item )
{
	const auto &eye = GetViewport()->m_camera.position;
	const auto &p = item->GetVoxelPos();
	const float x = float( p.x() ) - eye.v[0];
	const double y = double( p.y() ) - eye.v[1], z = double( p.z() ) - eye.v[2];
	return ( double( x ) * x + y * y ) + z * z;
}

int DepthTest( CEditorItemBase *const *a, CEditorItemBase *const *b )
{
	// Win32 spills the second depth to float before subtracting the first.
	const float second = float( ItemDepthSquared( *b ) );
	return int( ( second - ItemDepthSquared( *a ) ) * 10 );
}

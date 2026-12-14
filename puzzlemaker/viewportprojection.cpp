#include "itemVMFExport.h"
#include "editorevents.h"
#include "materialsystem/imaterialsystem.h"
#include <math.h>

#pragma function( tan, sqrt )

float CalcFovXFromFovY( float, float );
QVector3D GetCenterOnPlane( const IntVector3D &, Orientation_t );

namespace
{
	QVector3D Forward( const Camera_t &camera )
	{
		return QVector3D( camera.cameraX, camera.cameraY, camera.cameraVertical );
	}
}

QVector3D CQP2EditorViewport::ProjectPointToScreen( const QVector3D &point, bool main ) const
{
	const auto &camera = main ? m_camera : *m_currentCamera;
	const auto offset = point - camera.position;
	const float depth = QVector3D::dotProduct( offset, Forward( camera ) );
	const float inverseDepth = 1.0f / depth, pixels = 1.0f / camera.pixelScale;
	// Screen projection uses an integer center even for odd widget dimensions.
	return QVector3D( m_widgetWidth / 2 + QVector3D::dotProduct( offset, camera.cameraRight ) * inverseDepth * pixels,
		m_widgetHeight / 2 - QVector3D::dotProduct( offset, camera.cameraUp ) * inverseDepth * pixels, depth );
}

float CQP2EditorViewport::ComputePixelWidthAtPoint( const QVector3D &point, bool main )
{
	const auto &camera = main ? m_camera : *m_currentCamera;
	const auto &eye = camera.position;
	const double depth = ( double( point.x() ) - eye.x() ) * camera.cameraX +
		( double( point.y() ) - eye.y() ) * camera.cameraY +
		( double( point.z() ) - eye.z() ) * camera.cameraVertical;
	return float( depth * camera.pixelScale );
}

QVector3D CQP2EditorViewport::GetMouseOnPlaneModelSpace( const QPoint &mouse,
	const QVector3D &point, const QVector3D &normal ) const
{
	// Dragging uses the fixed 20-degree main view, independent of the current render pass.
	const float vertical = 0.34906584f;
	const float horizontal = CalcFovXFromFovY( vertical, float( m_widgetWidth ) / m_widgetHeight );
	const float x = ( 2.0f * mouse.x() / m_widgetWidth - 1 ) * float( tan( horizontal * 0.5 ) );
	const float y = ( 2.0f * mouse.y() / m_widgetHeight - 1 ) * float( tan( vertical * 0.5 ) );
	const auto ray = ( Forward( m_camera ) + m_camera.cameraRight * x - m_camera.cameraUp * y ).normalized();
	const float denominator = QVector3D::dotProduct( normal, ray );
	if ( denominator == 0 ) return QVector3D();
	const float distance = QVector3D::dotProduct( normal, point - m_camera.position ) / denominator;
	return m_camera.position + ray * distance;
}

QVector3D CQP2EditorViewport::GetDraggingPosition( const QPoint &mouse,
	const QVector3D &origin, const IntVector3D &direction )
{
	const auto axis = direction.ToQVector3D();
	const auto tangent = QVector3D::crossProduct( m_camera.position - origin, axis ).normalized();
	return GetMouseOnPlaneModelSpace( mouse, origin, QVector3D::crossProduct( axis, tangent ) );
}

float CQP2EditorViewport::GetMouseDistanceRelativeToPoint( const QPoint &mouse, const QVector3D &point,
	const QVector3D &normal, const IntVector3D &direction )
{
	const auto hit = GetMouseOnPlaneModelSpace( mouse, point, normal );
	return float( ( double( hit.x() ) - point.x() ) * direction.x() +
		( double( hit.y() ) - point.y() ) * direction.y() + ( double( hit.z() ) - point.z() ) * direction.z() );
}

void glSelectBuffer( int, unsigned * );
int glRenderMode( unsigned );
void glMatrixMode( MaterialMatrixMode_t );
void glPushMatrix();
void glPopMatrix();
void glLoadIdentity();
void glGetIntegerv( unsigned, int * );
void gluPickMatrix( double, double, double, double, int *const );
void glInitNames();
void glPushName( unsigned );
void glPopName();

namespace
{
	constexpr int SelectionSize = 1024;
	constexpr unsigned SelectMode = 0x54434c53, RenderMode = 0x52444e52, ViewportQuery = 0x54505756;

	// Each selection record contains a name count, near and far depth, then the name stack.
	struct Selection
	{
		unsigned words[SelectionSize];
		int next = 0;
		const unsigned *Read()
		{
			if ( next > SelectionSize - 3 ) return nullptr;
			const unsigned *hit = words + next;
			if ( hit[0] > unsigned( SelectionSize - next - 3 ) ) return nullptr;
			next += 3 + hit[0];
			return hit;
		}
	};
}

int CQP2EditorViewport::GetPickingInfo( const QPoint &mouse, unsigned *buffer, int count )
{
	glSelectBuffer( count, buffer );
	glRenderMode( SelectMode );
	glMatrixMode( MATERIAL_PROJECTION );
	glPushMatrix();
	glLoadIdentity();
	int viewport[4];
	glGetIntegerv( ViewportQuery, viewport );
	gluPickMatrix( mouse.x(), viewport[3] - mouse.y(), 1, 1, viewport );
	glInitNames();
	glPushName( 1 );
	Draw3DScene( RenderPass_t( 2 ) );
	glPopName();
	glMatrixMode( MATERIAL_PROJECTION );
	glPopMatrix();
	glMatrixMode( MATERIAL_VIEW );
	return glRenderMode( RenderMode );
}

QVector3D CQP2EditorViewport::ProjectMousePointToWorld( const QPoint &mouse, float depth, bool main )
{
	if ( depth == 0 )
	{
		// Picking always renders the main view. Undo its perspective depth mapping.
		Selection selection;
		const int hits = GetPickingInfo( mouse, selection.words, SelectionSize );
		if ( hits == 0 ) return QVector3D( -1, -1, -1 );
		unsigned nearest = 0xffffffffu;
		for ( int i = 0; i < hits; ++i )
		{
			const auto *hit = selection.Read();
			if ( !hit ) return QVector3D( -1, -1, -1 );
			if ( hit[1] < nearest ) nearest = hit[1];
		}
		const double front = m_camera.nearPlane, back = m_camera.farPlane;
		const double range = m_camera.farPlane - m_camera.nearPlane;
		const double z = 2.0 * nearest / 4294967295.0 - 1.0;
		depth = float( ( -2 * back * front / range ) / ( z - ( back + front ) / range ) );
		main = true;
	}
	const auto &camera = main ? m_camera : *m_currentCamera;
	const float x = ( mouse.x() - m_widgetWidth * 0.5f ) * camera.pixelScale * depth;
	const float y = ( mouse.y() - m_widgetHeight * 0.5f ) * camera.pixelScale * depth;
	return camera.position + camera.cameraRight * x + camera.cameraUp * -y + Forward( camera ) * depth;
}

RenderName_t CQP2EditorViewport::GetFaceIDAtPosition( const QPoint &mouse )
{
	return PickFace( mouse, false, false, false );
}

Orientation_t NormalSurface( const IntVector3D & );

RenderName_t CQP2EditorViewport::GetFaceIDAtPositionUpdateCarat( const QPoint &mouse, bool start, bool extend )
{
	return PickFace( mouse, true, start, extend );
}

RenderName_t CQP2EditorViewport::PickFace( const QPoint &mouse, bool update, bool start, bool extend )
{
	static_assert( sizeof( PickingInfo_t ) == 24 && offsetof( PickingInfo_t, updatesCarat ) == 5 &&
		offsetof( CQP2EditorViewport, pickingDetails ) == 0xa20 && offsetof( CQP2EditorViewport, m_pickedConfig ) == 0x274 &&
		offsetof( CQP2EditorViewport, m_surfaceOffset ) == 0xa50, "Win32 picking info" );
	const auto &info = *reinterpret_cast<const CUtlVector<PickingInfo_t> *>( pickingDetails );
	Selection selection;
	const int hits = GetPickingInfo( mouse, selection.words, SelectionSize );
	if ( hits == 0 ) return RENDER_NAME_BACKGROUND;
	m_pHoveringItem = nullptr;
	unsigned nearest = 0xffffffffu;
	auto selected = RENDER_NAME_NONE;
	IntVector3D cell( -1, -1, -1 );
	int config = 0, offset = 0;
	for ( int i = 0; i < hits; ++i )
	{
		const auto *hit = selection.Read();
		if ( !hit ) break;
		const bool closer = hit[1] < nearest;
		if ( closer ) nearest = hit[1];
		if ( !hit[0] || !hit[3] || hit[3] >= unsigned( info.Count() ) ) continue;
		const auto name = RenderName_t( hit[3] );
		// Priority handles take precedence over a closer ordinary surface.
		if ( !( name >= selected && info[name].priority ) && !( closer && !info[selected].priority ) )
			continue;
		selected = name;
		const unsigned count = hit[0];
		if ( count < 2 ) continue;
		// Models carry an item ID in place of the handle index or surface side.
		if ( name == RENDER_NAME_NO_MOVE_MODEL || name == RENDER_NAME_MODEL || name == RENDER_NAME_GHOST_MODEL )
		{
			if ( auto *item = g_ItemManager.GetItemByID( hit[4] ) ) m_pHoveringItem = item;
		}
		else config = int( hit[4] );
		if ( !update ) continue;
		m_pickedConfig = config;
		if ( count >= 5 ) cell = IntVector3D( int( hit[5] ), int( hit[6] ), int( hit[7] ) );
		if ( count >= 6 ) offset = int( hit[8] );
		if ( count >= 7 && hit[9] != 0xffffffffu ) config = int( hit[9] );
	}
	if ( !( start || extend ) || unsigned( selected ) >= unsigned( info.Count() ) || !info[selected].updatesCarat )
		return selected;

	auto side = Orientation_t( config );
	if ( m_pHoveringItem && ( selected == RENDER_NAME_MODEL || selected == RENDER_NAME_GHOST_MODEL ||
		( selected == RENDER_NAME_NO_MOVE_MODEL && unsigned( side ) < ORIENTATION_COUNT &&
			!g_TestChamber.IsSolid( cell - FaceNormal( side ) ) ) ) )
	{
		cell = m_pHoveringItem->GetVoxelPos();
		side = NormalSurface( m_pHoveringItem->GetUp() );
	}
	if ( unsigned( side ) >= ORIENTATION_COUNT ) return selected;
	m_surfaceOffset = offset / 128.0f;
	auto &carat = g_TestChamber.m_carat;
	const auto &anchor = carat.GetStartCarat();
	if ( !start && carat.IsValid() )
		g_TestChamber.MoveCarat( anchor.m_ivVoxelPos, Orientation_t( anchor.m_planeSide ), cell, side );
	else
		g_TestChamber.MoveCarat( cell, side, cell, side );
	return selected;
}

namespace ShadowTweaks
{
	extern bool bTwoSidedVoxels, bMainCamCulling;
}

bool CQP2EditorViewport::IsGeometryEnabled( GeometryTypeFlag_t flags )
{
	return ( m_iEnabledGeometryTypes & flags ) != 0;
}

bool CQP2EditorViewport::IsSurfaceVisible( const IntVector3D &cell, Orientation_t side, float *opacity )
{
	if ( unsigned( side ) >= ORIENTATION_COUNT || !g_TestChamber.HasSurface( cell, side ) ) return false;
	const Camera_t *camera = &m_camera;
	if ( IsGeometryEnabled( GeometryTypeFlag_t( 0x40 ) ) )
	{
		if ( side == ORIENTATION_Z_NEG ) return false;
		if ( ShadowTweaks::bTwoSidedVoxels ) return true;
		if ( !ShadowTweaks::bMainCamCulling ) camera = &m_shadowCamera;
	}

	const auto offset = GetCenterOnPlane( cell, side ) - camera->position;
	const float facing = side < 3 ? offset.v[side] : -offset.v[side - 3];
	float value = facing > 0 ? -1.0f : 1.0f;
	if ( m_outlineWipeSpeed > 0 )
	{
		const float x = offset.x(), y = offset.y(), z = offset.z();
		const float distance = float( sqrt( double( y * y + z * z + x * x ) ) );
		value = 1 - facing / ( distance / m_outlineWipeSpeed * 0.15f );
		if ( value < 0 ) value = 0;
		if ( value > 1 ) value = 1;
	}
	if ( opacity ) *opacity = value;
	return value > 0;
}

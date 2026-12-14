#include "itemVMFExport.h"
#include "editorwidgets.h"
#include "tier1/strtools.h"
#include "mathlib/vector.h"
#include <math.h>

extern QString texturepath;

namespace
{
constexpr int FirstDirection = 11;
constexpr int DirectionCount = 20;
}

QVector<QCursor> &CQP2EditorViewport::Cursors()
{
	static_assert( offsetof( CQP2EditorViewport, cursorStorage ) == 0xa58 &&
		sizeof( cursorStorage ) == sizeof( QVector<QCursor> ), "Win32 viewport cursor list" );
	return *reinterpret_cast<QVector<QCursor> *>( cursorStorage );
}

bool CQP2EditorViewport::InitializeCursors()
{
	struct CursorFile { const char *name; int x, y; };
	static const CursorFile files[] = {
		{ "cursor_arrow.png", 4, 2 },
		{ "cursor_arrow_move.png", 12, 12 },
		{ "cursor_arrow_move_press.png", 12, 12 },
		{ "cursor_move_copy_press.png", 12, 18 },
		{ "cursor_arrow_cross.png", 12, 10 },
		{ "cursor_arrowhead_pointempty.png", 4, 2 },
		{ "cursor_magnify.png", 13, 12 },
		{ "cursor_hand_open.png", 20, 19 },
		{ "cursor_hand_closed.png", 20, 19 },
		{ "cursor_arrow_orbit.png", 4, 2 },
		{ "cursor_arrow_orbit_press.png", 4, 2 }
	};
	static_assert( ARRAYSIZE( files ) == FirstDirection, "Directional cursor index" );

	auto &cursors = Cursors();
	cursors.clear();
	auto add = [&]( const char *name, int x, int y ) {
		QString path( texturepath );
		path += "cursors/";
		path += name;
		cursors.append( QCursor( QPixmap( path ), x, y ) );
	};
	for ( const auto &file : files ) add( file.name, file.x, file.y );
	for ( int i = 0; i < DirectionCount; ++i )
	{
		char name[32];
		V_snprintf( name, sizeof( name ), "cursor_dir%04d.png", i );
		add( name, 15, 15 );
	}
	return true;
}

void CQP2EditorViewport::SetDirectionalCursor( const IntVector3D &direction )
{
	const Vector forward( m_camera.cameraX, m_camera.cameraY, m_camera.cameraVertical );
	const float *r = m_camera.cameraRight.v, *u = m_camera.cameraUp.v;
	const Vector right( r[0], r[1], r[2] ), up( u[0], u[1], u[2] );
	Vector projected( direction.x(), direction.y(), direction.z() );
	projected -= forward * DotProduct( projected, forward );
	VectorNormalize( projected );

	// Each double-headed arrow covers nine degrees, measured clockwise from up.
	float angle = float( atan2( double( DotProduct( projected, right ) ),
		double( DotProduct( projected, up ) ) ) ) * 57.29578f;
	if ( angle < 0 ) angle += 180;
	angle += 4.5f;
	if ( angle > 180 ) angle -= 180;
	const int index = int( floorf( angle * ( 1.0f / 9.0f ) ) ) % DirectionCount;
	g_PuzzleMaker.SetMouseCursor( Cursors().at( FirstDirection + index ).shape() );
}

void CQP2EditorViewport::SetExtrudeCursor()
{
	static_assert( offsetof( CQP2EditorViewport, m_extrusionDirection ) == 0x9cc &&
		offsetof( CQP2EditorViewport, m_nHoverState ) == 0x224, "Win32 extrusion state" );
	auto &carat = g_TestChamber.m_carat;
	if ( carat.IsSurfaceSelection() )
	{
		const int side = carat.GetCurrentCarat().m_planeSide;
		const int sign = side < 3 ? 1 : -1;
		SetDirectionalCursor( IntVector3D( side % 3 == 0 ? sign : 0,
			side % 3 == 1 ? sign : 0, side % 3 == 2 ? sign : 0 ) );
	}
	else if ( !m_extrusionDirection.isNull() )
		SetDirectionalCursor( m_extrusionDirection );
	else
		g_PuzzleMaker.SetMouseCursor( Cursors().at( 1 ).shape() );
	m_nHoverState = 3;
	m_nViewState = VIEW_READY;
}

namespace
{
	int StepCell( int cell, int delta, int size )
	{
		if ( delta > 0 && cell < size - 1 ) return cell + 1;
		if ( delta < 0 && cell > 0 ) return cell - 1;
		return cell;
	}

	IntVector3D CursorStep( float yaw, float pitch, int step )
	{
		const auto &cell = g_TestChamber.m_carat.GetCurrentCarat().m_ivVoxelPos;
		const auto &size = g_TestChamber.m_ivChamberSize;
		if ( pitch > 45 || pitch < -45 )
			return IntVector3D( cell.x(), cell.y(), StepCell( cell.z(), pitch > 45 ? -step : step, size.z() ) );

		// At an exact diagonal both axes advance, each independently limited by the chamber.
		const int dx = yaw >= 45 && yaw <= 135 ? step : yaw >= 225 && yaw <= 315 ? -step : 0;
		const int dy = yaw <= 45 || yaw >= 315 ? step : yaw >= 135 && yaw <= 225 ? -step : 0;
		return IntVector3D( StepCell( cell.x(), dx, size.x() ), StepCell( cell.y(), dy, size.y() ), cell.z() );
	}
}

void CQP2EditorViewport::NudgeCursor( const IntVector3D &target, bool extend )
{
	auto &carat = g_TestChamber.m_carat;
	if ( !carat.IsValid() ) return;
	const auto &start = carat.GetStartCarat();
	const auto &current = carat.GetCurrentCarat();
	const IntVector3D anchor = extend ? start.m_ivVoxelPos : target;
	g_TestChamber.MoveCarat( anchor, Orientation_t( start.m_planeSide ), target, Orientation_t( current.m_planeSide ) );
}

void CQP2EditorViewport::NudgeCursorIn( bool extend )
{
	NudgeCursor( CursorStep( m_cameraYaw, m_cameraPitch, 1 ), extend );
}

void CQP2EditorViewport::NudgeCursorOut( bool extend )
{
	NudgeCursor( CursorStep( m_cameraYaw, m_cameraPitch, -1 ), extend );
}

void CQP2EditorViewport::NudgeCursorUpAlongFloor( bool extend )
{
	NudgeCursor( CursorStep( m_cameraYaw, 0, 1 ), extend );
}

void CQP2EditorViewport::NudgeCursorDownAlongFloor( bool extend )
{
	NudgeCursor( CursorStep( m_cameraYaw, 0, -1 ), extend );
}

void CQP2EditorViewport::NudgeCursorZPos( bool extend )
{
	auto cell = g_TestChamber.m_carat.GetCurrentCarat().m_ivVoxelPos;
	if ( cell.z() >= g_TestChamber.m_ivChamberSize.z() - 1 ) return;
	cell.setZ( cell.z() + 1 );
	NudgeCursor( cell, extend );
}

void CQP2EditorViewport::NudgeCursorZNeg( bool extend )
{
	auto cell = g_TestChamber.m_carat.GetCurrentCarat().m_ivVoxelPos;
	if ( cell.z() <= 0 ) return;
	cell.setZ( cell.z() - 1 );
	NudgeCursor( cell, extend );
}

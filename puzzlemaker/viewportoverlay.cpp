#include "render_utils.h"
#include "batchgeometry.h"
#include "utils.h"
#include "mathlib/vector.h"
#include <math.h>

#pragma function( cos )
extern double g_flCurTime, g_flDeltaTime;

Orientation_t NormalSurface( const IntVector3D & );
void glPushMatrix();
void glPopMatrix();
void glLoadName( unsigned );
void glEnable( int );
void glDisable( int );
void glDepthMask( bool );
void glDepthFunc( int );
void glEnd();

namespace
{
	const GeometryTypeFlag_t mainPass = GeometryTypeFlag_t( 8 );
	const int depthAlways = 0x59574c41, depthLess = 0x5353454c;
	const int blend = 0x444e4c42;
}

static_assert( offsetof( VoxelData_t, dark ) == 11 && offsetof( VoxelData_t, material ) == 14 &&
	offsetof( VoxelData_t, drawDecorators ) == 17, "Win32 voxel decoration layout" );

void CQP2EditorViewport::Reset()
{
	ViewReset();
	ClearSelection();
}

void CQP2EditorViewport::ResetTestChamber()
{
	g_TestChamber.NewChamber();
	// The outermost layer is a border. Each axis consumes two successive random numbers.
	const int extent = CVoxelTestChamber::ChamberSize - 1;
	for ( int x = 0; x < extent; ++x )
	for ( int y = 0; y < extent; ++y )
	for ( int z = 0; z < extent; ++z )
	{
		auto &voxel = g_TestChamber.voxels[x][y][z];
		for ( int axis = 0; axis < 3; ++axis )
		{
			voxel.material[axis] = static_cast<unsigned char>( RandMaterial( false ) );
			voxel.dark[axis] = RandDK();
		}
	}
	ClearSelection();
	ViewReset();
}

static_assert( offsetof( CQP2EditorViewport, m_profileWidth ) == 0x3b8, "Win32 profile line width" );

void CQP2EditorViewport::DrawFrontFaceProfile( const IntVector3D &cell, Orientation_t side )
{
	if ( m_profileWidth < 1 ) return;
	const auto normal = FaceNormal( side );
	IntVector3D x, y;
	GetXYonPlane( side, x, y );
	const IntVector3D edges[] = { x, y, -x, -y };
	auto pos = cell;
	// Align the winding with the local axes of this face.
	switch ( side )
	{
	case ORIENTATION_Y_POS: pos += IntVector3D( 1, 0, 0 ); break;
	case ORIENTATION_X_NEG: pos += IntVector3D( 1, 1, 0 ); break;
	case ORIENTATION_Y_NEG: pos += IntVector3D( 0, 1, 0 ); break;
	case ORIENTATION_Z_NEG: pos += IntVector3D( 0, 1, 1 ); break;
	default: break;
	}

	for ( int i = 0; i < 4; ++i )
	{
		const auto adjacent = cell + edges[i] - normal;
		pos += edges[i];
		if ( g_TestChamber.IsSolid( adjacent ) || IsSurfaceVisible( adjacent, NormalSurface( edges[i] ), nullptr ) )
			continue;
		glBeginLines( 1, m_profileWidth );
		DrawLine( pos.ToQVector3D(), ( pos + edges[( i + 1 ) % 4] ).ToQVector3D(), QColor( 0xc3000000 ) );
		glEnd();
	}
}

void CQP2EditorViewport::DrawVoxelDecorators()
{
	if ( !IsGeometryEnabled( mainPass ) ) return;
	const auto size = g_TestChamber.m_ivChamberSize;
	glLoadName( RENDER_NAME_SURFACE );
	glPushMatrix();
	glEnable( blend );
	glDepthMask( false );
	for ( int x = 0; x < size.x(); ++x )
	for ( int y = 0; y < size.y(); ++y )
	for ( int z = 0; z < size.z(); ++z )
	{
		if ( !g_TestChamber.voxels[x][y][z].drawDecorators ) continue;
		const IntVector3D cell( x, y, z );
		for ( int i = 0; i < ORIENTATION_COUNT; ++i )
		{
			const auto side = Orientation_t( i );
			if ( m_profileLines && IsSurfaceVisible( cell, side, nullptr ) )
				DrawFrontFaceProfile( cell, side );
			else
				DrawBackfaceOutline( cell, side, nullptr, QColor( 0x3c000000 ) );
		}
	}
	glDepthMask( true );
	glDisable( blend );
	glPopMatrix();
}

namespace
{
	// Selection coordinates are inclusive. The active surface lies one cell
	// inside the expanded box, on the side opposite the outward normal.
	void CollapseSelection( IntVector3D &low, IntVector3D &high, const IntVector3D &normal )
	{
		( IsPositiveNormal( normal ) ? high : low ) -= normal;
	}
}

void CQP2EditorViewport::DrawCaratSelectionMesh()
{
	if ( g_TestChamber.IsSelectingEverything() ) return;
	auto &carat = g_TestChamber.m_carat;
	const auto side = Orientation_t( carat.GetCurrentCarat().m_planeSide );
	auto low = carat.GetMins();
	auto high = carat.GetMaxs() + IntVector3D( 1, 1, 1 );
	const auto span = high - low;
	const float zoom = ( cameraDistance - minCameraDistance ) / maxCameraDistance;
	const float pad = ( zoom < 0 ? 0 : zoom > 1 ? 1 : zoom ) * 0.10000001f + 0.05f;
	const QVector3D margin( pad, pad, pad );
	auto edge = [&]( const IntVector3D &a, const IntVector3D &b ) {
		DrawAABB( GetMins( a, b ).ToQVector3D() - margin, GetMaxs( a, b ).ToQVector3D() + margin,
			QColor( 0x401919ff ), 63 );
	};

	glPushMatrix();
	glLoadName( RENDER_NAME_HANDLE_EXTRUDE );
	if ( carat.IsSurfaceSelection() )
	{
		CollapseSelection( low, high, FaceNormal( side ) );
		IntVector3D x, y;
		GetXYonPlane( side, x, y );
		x = GetPositiveNormal( x );
		y = GetPositiveNormal( y );
		x *= IntVector3D::dotProduct( span, x );
		y *= IntVector3D::dotProduct( span, y );
		const IntVector3D corners[] = { low, low + x, high, low + y };
		for ( int i = 0; i < 4; ++i ) edge( corners[i], corners[( i + 1 ) % 4] );
	}
	else
	{
		const IntVector3D x( span.x(), 0, 0 ), y( 0, span.y(), 0 ), z( 0, 0, span.z() );
		const IntVector3D bottom[] = { low, low + x, high - z, low + y };
		const IntVector3D top[] = { low + z, high - y, high, high - x };
		for ( int i = 0; i < 4; ++i )
		{
			const int next = ( i + 1 ) % 4;
			edge( bottom[i], bottom[next] );
			edge( top[i], top[next] );
			edge( top[i], bottom[i] );
		}
	}
	glPopMatrix();
}

void CQP2EditorViewport::DrawCarat()
{
	if ( !ShouldDrawCarat() ) return;
	if ( IsGeometryEnabled( GeometryTypeFlag_t( 32 ) ) ) DrawCaratSelectionMesh();
	else if ( g_TestChamber.m_carat.IsSurfaceSelection() ) DrawCaratSurface();
	else if ( g_nOpState != VWPT_DRAG_ITEM_HANDLE ) DrawCaratVolume();
}

void CQP2EditorViewport::DrawCaratSurface()
{
	auto &carat = g_TestChamber.m_carat;
	const auto offset = FaceNormal( carat.GetCurrentCarat().m_planeSide ).ToQVector3D() * 0.001f;
	const auto low = carat.GetMins().ToQVector3D() + offset;
	const auto high = carat.GetMaxs().ToQVector3D() + QVector3D( 1, 1, 1 ) + offset;
	const int factor = !m_dragState && m_nHoverState == RENDER_NAME_HANDLE_EXTRUDE ? 150 : 100;

	glDepthFunc( depthAlways );
	DrawFaceHighlight( low, high, QColor( 0x0f04222e ).lighter( factor ), 0.025f, 3, true );
	DrawFaceHighlight( low, high, QColor( 0x1044e4ff ).lighter( factor ), -0.03f, 3, false );
	DrawFaceHighlight( low, high, QColor( 0x1044e4ff ).lighter( factor ), 0.07f, 3, false );
	glDepthFunc( depthLess );
	const bool extruding = g_nOpState == VWPT_DRAG_EXTRUDE;
	const auto color = QColor( 255, 228, 68, extruding ? 95 : 215 ).lighter( factor );
	DrawFaceHighlight( low, high, color, -0.03f, extruding ? 3 : 2, false );
	DrawFaceHighlight( low, high, color, 0.025f, extruding ? 3 : 2, false );
	if ( !extruding )
	{
		DrawLineAABB( low, high, QColor( 0x0f44e4ff ).lighter( factor ), -0.02f, 1, 0 );
		DrawLineAABB( low, high, QColor( 0x0f44e4ff ).lighter( factor ), 0.02f, 1, 0 );
		DrawLineAABB( low, high, QColor( 0x2308445f ).lighter( factor ), 0, 1, 0 );
	}
}

void CQP2EditorViewport::DrawCaratVolume()
{
	auto &carat = g_TestChamber.m_carat;
	const auto mins = carat.GetMins(), maxs = carat.GetMaxs();
	const auto low = mins.ToQVector3D();
	const auto high = maxs.ToQVector3D() + QVector3D( 1, 1, 1 );
	const int factor = !m_dragState && m_nHoverState == RENDER_NAME_HANDLE_EXTRUDE ? 150 : 100;
	glDepthMask( false );
	glDepthFunc( depthAlways );
	DrawBoundingQuadsInner( low, high, QColor( 0x1944e4ff ).lighter( factor ), 0.02f, 2, false );
	DrawBoundingQuadsInner( low, high, QColor( 0x1944e4ff ).lighter( factor ), -0.02f, 2, false );
	DrawBoundingQuadsInner( low, high, QColor( 0x3704222e ).lighter( factor ), 0, 2, true );
	glDepthFunc( depthLess );
	DrawBoundingQuadsInner( low, high, QColor( 0xe144e4ff ).lighter( factor ), -0.03f, 2, false );
	DrawBoundingQuadsInner( low, high, QColor( 0xdc44e4ff ).lighter( factor ), 0.03f, 2, false );
	DrawBoundingQuadsInner( low, high, QColor( 0xe108445f ).lighter( factor ), 0, 2, false );

	if ( m_caratSolidHint )
	{
		CBatchGeometryQuadPrivate batch;
		const QColor fill( 0x8038383a );
		for ( int x = mins.x(); x <= maxs.x(); ++x )
		for ( int y = mins.y(); y <= maxs.y(); ++y )
		for ( int z = mins.z(); z <= maxs.z(); ++z )
		{
			const IntVector3D cell( x, y, z );
			if ( !g_TestChamber.IsSolid( cell ) ) continue;
			for ( int i = 0; i < ORIENTATION_COUNT; ++i )
			{
				const auto side = Orientation_t( i );
				if ( !g_TestChamber.IsInSelectionBoundary( cell, side ) ) continue;
				IntVector3D u, v;
				GetXYonPlane( side, u, v );
				const auto p = GetQuadStartPosition( u, v, cell, side ).ToQVector3D();
				QVector3D points[4];
				InitQuad( u, v, p.x(), p.y() + 1, p.x() + 1, p.y(), p.z(), points );
				batch.AddQuad( points, fill, fill );
			}
		}
		batch.Draw();
	}
	glDepthMask( true );
}

namespace
{
	void OutwardFace( IntVector3D &low, IntVector3D &high, const IntVector3D &normal )
	{
		const int a = IntVector3D::dotProduct( low, normal ), b = IntVector3D::dotProduct( high, normal );
		auto delta = normal;
		delta *= abs( a - b );
		( b > a ? low : high ) += delta;
	}
}

void CQP2EditorViewport::DrawExtrusionHintTrail( Orientation_t side, IntVector3D low, IntVector3D high,
	const QColor &color, int steps )
{
	auto normal = FaceNormal( side );
	OutwardFace( low, high, normal );
	const bool positive = IsPositiveNormal( normal );
	normal *= steps;
	( positive ? high : low ) += normal;
	DrawLineAABB( low.ToQVector3D(), high.ToQVector3D(), color, 0, 3, 10 );
}

void CQP2EditorViewport::DrawExtrusionHintSide( Orientation_t side, IntVector3D low, IntVector3D high,
	const QColor &color )
{
	const auto normal = FaceNormal( side );
	OutwardFace( low, high, normal );
	IntVector3D x, y;
	GetXYonPlane( side, x, y );
	const auto span = high - low;
	const auto u = x.ToQVector3D() * 0.5f * float( IntVector3D::dotProduct( x, span ) );
	const auto v = y.ToQVector3D() * 0.5f * float( IntVector3D::dotProduct( y, span ) );
	const auto center = ( low + high ).ToQVector3D() * 0.5f;
	const QVector3D corners[] = { u + v, v - u, ( u + v ) * -1.f, u - v };

	// Fade the far corners. A face seen straight on has no depth contrast.
	float weight[4], nearest = 0, farthest = 1;
	for ( int i = 0; i < 4; ++i )
	{
		const auto &p = corners[i];
		Vector dir( p.x(), p.y(), p.z() );
		VectorNormalize( dir );
		const float depth = dir.x * m_camera.cameraX + dir.y * m_camera.cameraY + dir.z * m_camera.cameraVertical;
		weight[i] = ( 1 - depth ) * 0.5f;
		if ( weight[i] < farthest ) farthest = weight[i];
		if ( weight[i] > nearest ) nearest = weight[i];
	}
	const auto direction = normal.ToQVector3D();
	auto tint = [&]( float opacity ) {
		auto shaded = color;
		shaded.setAlphaF( opacity * color.alphaF() );
		return shaded;
	};
	for ( int i = 0; i < 4; ++i )
	{
		const float scale = nearest == farthest ? 0 : ( weight[i] - farthest ) / ( nearest - farthest ) * 2;
		weight[i] = scale > 1 ? 1 : scale;
		const auto start = center + corners[i];
		DrawDottedLine( start, start + direction * 3.f, tint( weight[i] ), tint( 0 ), 3, 10 );
	}

	glBeginLines( 32, 2 );
	const float phase = float( fmod( g_flCurTime * 2, 1.0 ) );
	for ( int step = 0; step < 8; ++step )
	{
		const auto offset = direction * ( ( step + phase ) * 0.14f );
		const float fade = ( 1 - ( step + phase ) * 0.125f ) * 0.5f;
		for ( int i = 0; i < 4; ++i )
		{
			const int next = ( i + 1 ) % 4;
			DrawLine( center + corners[i] + offset, center + corners[next] + offset,
				tint( fade * weight[i] ), tint( fade * weight[next] ), true );
		}
	}
	glEnd();
}

void CQP2EditorViewport::DrawExtrusionHint()
{
	if ( !IsGeometryEnabled( mainPass ) || g_nOpState != VWPT_DRAG_EXTRUDE ) return;
	glDepthMask( false );
	auto &carat = g_TestChamber.m_carat;
	auto low = carat.GetMins();
	auto high = carat.GetMaxs() + IntVector3D( 1, 1, 1 );
	const QColor color( 0xff00ffff );
	const bool surface = carat.IsSurfaceSelection();
	if ( surface ) CollapseSelection( low, high, FaceNormal( m_extrusionSide ) );
	if ( !surface && m_chooseDragAxis )
	{
		auto origin = ProjectPointToScreen( m_dragOrigin, true );
		origin.setZ( 0 );
		QVector<QVector3D> axes;
		const int shortest = GetProjectedExtrusionAxes( origin, axes );
		const auto excluded = GetExcludedExtrusionSide( axes, shortest );
		for ( int i = 0; i < ORIENTATION_COUNT; ++i )
		{
			if ( excluded != INVALID_ORIENTATION && ( i == excluded || i == excluded + 3 ) ) continue;
			DrawExtrusionHintSide( Orientation_t( i ), low, high, color );
		}
	}
	else if ( !m_extrusionSteps )
	{
		DrawExtrusionHintSide( m_extrusionSide, low, high, color );
		DrawExtrusionHintSide( GetOppositeSide( m_extrusionSide ), low, high, color );
	}
	else
	{
		const auto side = m_extrusionSteps > 0 ? m_extrusionSide : GetOppositeSide( m_extrusionSide );
		DrawExtrusionHintSide( side, low, high, color );
		DrawExtrusionHintTrail( GetOppositeSide( side ), low, high, color, abs( m_extrusionSteps ) );
	}
	glDepthMask( true );
}

void CQP2EditorViewport::DrawExtrusionCollisionHint()
{
	auto &carat = g_TestChamber.m_carat;
	if ( !IsGeometryEnabled( mainPass ) || m_collisionHintTime <= 0 || !carat.IsValid() ) return;
	glDepthMask( false );
	glDepthFunc( depthAlways );
	const auto normal = FaceNormal( carat.GetCurrentCarat().m_planeSide );
	const auto low = carat.GetMins(), high = carat.GetMaxs();
	const float angle = float( g_flCurTime * 2160 ) * 0.0174532925f;
	const float pulse = ( float( cos( double( angle ) ) ) + 1 ) * 0.5f;
	QColor color( 255, 0, 0, 0 );
	color.setAlphaF( pulse * ( m_collisionHintTime * 0.5f ) * ( 96.f / 255 ) );
	m_collisionHintTime = float( m_collisionHintTime - g_flDeltaTime );

	// One blocked anchor highlights the entire item. Shared cells are drawn once.
	CUtlVector<IntVector3D> cells;
	const bool surface = carat.IsSurfaceSelection();
	const auto direction = surface ? normal : m_extrusionDirection;
	auto collect = [&]( CEditorItemBase *item, bool blocked ) {
		const auto &voxels = *item->GetTransformedCollisionVoxels();
		for ( int i = 0; !blocked && i < voxels.Count(); ++i )
		{
			const auto &v = voxels[i];
			if ( v.m_bIsAnchor && ( surface || IsPointWithinBounds( v.m_ivPos, low, high ) ) )
				blocked = g_TestChamber.IsSolid( v.m_ivPos + direction );
		}
		if ( !blocked ) return;
		for ( int i = 0; i < voxels.Count(); ++i )
		{
			const auto &v = voxels[i];
			if ( v.m_bIsAnchor && !cells.HasElement( v.m_ivPos ) ) cells.AddToTail( v.m_ivPos );
		}
	};
	if ( surface )
	{
		QVector<CEditorItemBase *> items;
		g_ItemManager.GetAnchoredItemsInBound( low, high, &items );
		for ( int i = 0; i < items.Count(); ++i ) collect( items[i], false );
	}
	else if ( !direction.isNull() )
	{
		for ( int i = 0; i < ORIENTATION_COUNT; ++i )
		{
			const auto n = FaceNormal( i );
			if ( n == -direction ) continue;
			// Examine the layer just outside each leading or lateral face.
			auto delta = n;
			delta *= abs( IntVector3D::dotProduct( high - low, n ) ) + 1;
			const auto first = low + ( i < 3 ? delta : n );
			const auto last = high + ( i < 3 ? n : delta );
			QVector<CEditorItemBase *> items;
			g_ItemManager.GetAnchoredItemsInBound( first, last, &items );
			const bool leading = n == direction;
			for ( int j = 0; j < items.Count(); ++j )
			{
				auto *item = items[j];
				if ( leading != ( item->GetUp() == n ) ) collect( item, leading );
			}
		}
	}

	const QVector3D margin( 0.05f, 0.05f, 0.05f );
	for ( int i = 0; i < cells.Count(); ++i )
	{
		const auto p = cells[i].ToQVector3D();
		DrawAABB( p + margin, p + QVector3D( 1, 1, 1 ) - margin, color, 63 );
	}
	glDepthFunc( depthLess );
	glDepthMask( true );
}

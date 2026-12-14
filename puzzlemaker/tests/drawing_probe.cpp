#include "drawing_trace.h"

void DrawLine( const QVector3D &a, const QVector3D &b, const QColor &c, const QColor &d, bool flag )
{
	Word( 19 ); Point( a ); Point( b ); Word( c.rgba ); Word( d.rgba ); Word( flag );
}


static unsigned occupied;
static bool surface, drawCarat, surfaceSelection;
static const IntVector3D cell( 2, 3, 5 ), high( 6, 8, 10 );
static IntVector3D axisX, axisY;

CCarat::CCarat() = default;
const IntVector3D &CCarat::GetMins() { return cell; }
const IntVector3D &CCarat::GetMaxs() { return high; }
bool CCarat::IsSurfaceSelection() { return surfaceSelection; }
bool CQP2EditorViewport::ShouldDrawCarat() { return drawCarat; }
bool CQP2EditorViewport::ShouldDrawObscured() { return m_bShowBackfaces; }
void CQP2EditorViewport::DrawDisplayListModel( ModelHandle_t model, const QColor &c, const QVector3D &p,
	const IntVector3D &angles, unsigned flags, unsigned id, int seq, float cycle )
{
	Word( 20 ); Word( model.nRenderModel ); Word( c.rgba ); Point( p ); Cell( angles );
	Word( flags ); Word( id ); Word( seq ); Number( cycle );
}

QVector3D GetVoxelCenter( const IntVector3D &p ) { return p.ToQVector3D() + QVector3D( 0.5f, 0.5f, 0.5f ); }
Orientation_t GetOppositeSide( Orientation_t side ) { return Orientation_t( ( side + 3 ) % 6 ); }
void GetXYonPlane( Orientation_t side, IntVector3D &x, IntVector3D &y )
{
	const IntVector3D normals[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
	y = side == 2 ? normals[1] : side == 5 ? normals[4] : normals[2];
	x = IntVector3D::crossProduct( y, normals[side] );
}

static bool Occupied( const IntVector3D &p )
{
	const auto delta = p - cell;
	const int slot = 4 + IntVector3D::dotProduct( axisX, delta ) + 3 * IntVector3D::dotProduct( axisY, delta );
	return ( occupied & ( 1u << slot ) ) != 0;
}
bool CVoxelTestChamber::IsSolid( const IntVector3D &p ) { return Occupied( p ); }
bool CVoxelTestChamber::ItemEmbedsAtVoxel( const IntVector3D &p, const CEditorItemBase * ) const { return Occupied( p ); }
bool CVoxelTestChamber::HasSurface( const IntVector3D &p, Orientation_t side )
{
	Word( 21 ); Cell( p ); Word( side ); return surface;
}
void DrawDottedLine_NumSegments( const QVector3D &a, const QVector3D &b, const QColor &c, int width, int count )
{
	Word( 22 ); Point( a ); Point( b ); Word( c.rgba ); Word( width ); Word( count );
}

IntVector3D GetQuadStartPosition( const IntVector3D &x, const IntVector3D &y, const IntVector3D &p, Orientation_t side )
{
	Word( 23 ); Cell( x ); Cell( y ); Cell( p ); Word( side );
	return IntVector3D( 7, 9, 11 );
}
void InitQuad( const IntVector3D &x, const IntVector3D &y, float a, float b, float c, float d, float z, QVector3D *p )
{
	Word( 24 ); Cell( x ); Cell( y ); Number( a ); Number( b ); Number( c ); Number( d ); Number( z );
	for ( int i = 0; i < 4; ++i ) p[i] = QVector3D( a, b, z + i );
}
void DrawQuad( QVector3D *p, const QColor &color )
{
	Word( 25 ); Word( color.rgba );
	for ( int i = 0; i < 4; ++i ) Point( p[i] );
}

struct EditorServiceProbe
{
	static void Run()
	{
		CQP2EditorViewport view;
		view.m_nCurHeight = 483;
		const QColor color( 0x7f492107 );
		view.Draw2DQuadFilled( -8, 24, 31, 99, color );
		view.Draw2DTexturedQuad( 42, -7, 37, 89, 55, color );
		view.Draw2DTriangleFilled( 0, 0, 3, 5, 7, 11, color );
		view.Draw2DLine( 99, 22, -9, 87, color );
		view.Draw2DBoxOutline( 13, 17, 26, 34, color );
		for ( int i = -1; i <= 1; ++i )
			for ( int j = -1; j <= 1; ++j )
				for ( int w = 1; w <= 6; ++w )
					view.Draw2DLineThickAxisAligned( 20, 45, 20 + i * 18, 45 + j * 7, w, color );
		Check( "primitives", 0xaab4ab43u );

		view.m_widgetHeight = 600;
		for ( int width = 300; width <= 1200; width += 300 )
		{
			view.m_widgetWidth = width;
			view.Draw2DBackdropRadial();
		}
		Check( "backdrop", 0xa5fde53du );

		const QVector3D pos( 3, 1, 2 );
		const IntVector3D angles( 45, 90, 180 );
		view.DrawHandleSelection4Way( pos, angles );
		view.DrawHandleSelection5Way( pos, angles );
		view.DrawHandleSelection6Way( pos, angles );
		Check( "wedges", 0xc96ffbc7u );
		view.m_shiftHeld = false;
		view.DrawHandleSelection36Way( pos, angles );
		view.m_shiftHeld = true;
		view.DrawHandleSelection36Way( pos, angles );
		Check( "rotation", 0x3eeba62du );

		view.gripResize = { 71, 72, 73 };
		for ( int mask = 0; mask < 8; ++mask )
		{
			drawCarat = ( mask & 1 ) != 0;
			surfaceSelection = ( mask & 2 ) != 0;
			for ( int op = 0; op <= 5; ++op )
			{
				g_nOpState = ViewportOperationState_t( op );
				for ( int hover = 4; hover <= 6; ++hover )
				{
					Word( mask ); Word( op ); Word( hover );
					view.m_nHoverState = hover;
					view.DrawSelectionResizeHandles( ( mask & 4 ) != 0 );
				}
			}
		}
		Check( "resize", 0x1bc3b755u );

		for ( int side = 0; side < 6; ++side )
			for ( int mask = 0; mask < 32; ++mask )
			{
				view.m_iEnabledGeometryTypes = mask & 1 ? 32 : 0;
				surface = ( mask & 2 ) != 0;
				view.m_bShowBackfaces = ( mask & 4 ) != 0;
				view.m_nForceBackfaceSurfaceRendering = ( mask & 8 ) ? 1u << ( ( side + ( mask >> 4 ) ) % 6 ) : 0;
				for ( int op = 8; op <= 11; ++op )
				{
					Word( mask ); Word( op );
					g_nOpState = ViewportOperationState_t( op );
					view.DrawBackfaceSelection( cell, Orientation_t( side ) );
				}
			}
		Check( "picking", 0xd96b97fbu );

		// Exhaust the 3x3 neighbourhood from each side. The item is only an identity token.
		alignas( CEditorItemBase ) unsigned char token[sizeof( CEditorItemBase )];
		const auto *item = reinterpret_cast<const CEditorItemBase *>( token );
		view.m_fullOutline = view.m_bShowBackfaces = true;
		for ( int side = 0; side < 6; ++side )
		{
			GetXYonPlane( Orientation_t( side ), axisX, axisY );
			for ( occupied = 0; occupied < 512; ++occupied )
			{
				Word( occupied );
				view.DrawBackfaceOutline( cell, Orientation_t( side ), item, color );
				for ( int camera = 0; camera < 8; ++camera )
				{
					view.m_camera.position = QVector3D( camera & 1 ? 10 : -10, camera & 2 ? 10 : -10, camera & 4 ? 10 : -10 );
					Word( camera );
					view.DrawBackfaceOutline( cell, Orientation_t( side ), nullptr, color );
				}
			}
		}
		Check( "outlines", 0xc8395075u );
	}
};

int main()
{
	EditorServiceProbe::Run();
	return valid ? 0 : 1;
}

#include "../render_utils.h"
#include "item_base_probe.h"

#include "viewport_fixture.h"
// The drawing fixture never resizes a selection. Keep the saved carat
// independent of the reference chamber and its geometry helpers.
CCarat::CCarat() = default;
static CQP2EditorViewport viewport;
CQP2EditorViewport *GetViewport() { return &viewport; }
void glColor4ub( unsigned char r, unsigned char g, unsigned char b, unsigned char a )
{
	printf( "color %d %d %d %d\n", r, g, b, a );
}
void glVertex3f( float x, float y, float z ) { printf( "v %.8g %.8g %.8g\n", x, y, z ); }
void glBegin( int kind, int count ) { printf( "begin %x %d %d\n", kind, count, g_glLineWidth ); }
void glEnd() { puts( "end" ); }
void glPushMatrix() { puts( "push" ); }
void glPopMatrix() { puts( "pop" ); }
void glRotatef( float a, float x, float y, float z ) { printf( "rotate %g %g %g %g\n", a, x, y, z ); }
void AngleVectors( const IntVector3D &, IntVector3D *x, IntVector3D *y, IntVector3D *z )
{
	*x = {1,0,0}; *y = {0,1,0}; *z = {0,0,1};
}
void GetXYonPlane( Orientation_t, IntVector3D &x, IntVector3D &y ) { x = {1,0,0}; y = {0,1,0}; }
QVector3D GetCenterOnPlane( const IntVector3D &v, const IntVector3D & ) { return v.ToQVector3D(); }
unsigned CEditorItemBase::GetID() const { return m_ID; }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const IntVector3D &CEditorItemBase::GetAngles() const { return m_ivAng; }
const IntVector3D &CEditorItemBase::GetUp() const { return m_ivUp; }
QVector3D CEditorItemBase::GetPos() const { return m_ivVoxelPos.ToQVector3D(); }
SelectState_t CEditorItemBase::GetSelectState() const { return m_selectState; }
// The reference drawing object also emits this inline query.
inline bool CQP2EditorViewport::IsGeometryEnabled( GeometryTypeFlag_t flags )
{
	return ( m_iEnabledGeometryTypes & flags ) != 0;
}
QVector3D CQP2EditorViewport::ProjectPointToScreen( const QVector3D &p, bool ) const
{
	return {{ p.v[0]*12, p.v[1]*9, p.v[2] }};
}
float CQP2EditorViewport::ComputePixelWidthAtPoint( const QVector3D &p, bool ) { return 0.1f + p.v[2] * 0.01f; }

int main()
{
	viewport.m_currentCamera = &viewport.m_camera;
	auto &cam = viewport.m_camera;
	cam.position = {{1,2,-3}};
	cam.clipPlanes[0] = { {{0,0,1}}, 0 };
	cam.clipPlanes[1] = { {{1,0,0}}, -5 };
	cam.clipPlanes[2] = { {{-1,0,0}}, -5 };
	cam.clipPlanes[3] = { {{0,1,0}}, -5 };
	cam.clipPlanes[4] = { {{0,-1,0}}, -5 };
	CEditorItemBase item, other;
	item.m_ivVoxelPos = {1,3,2};
	other.m_ivVoxelPos = {4,2,1};
	for ( int i = 0; i < 8; ++i )
	{
		item.m_selectState = SelectState_t( i % 4 );
		viewport.m_iEnabledGeometryTypes = i;
		if ( viewport.IsGeometryEnabled( GeometryTypeFlag_t( 4 ) ) != ( ( i & 4 ) != 0 ) ) return 1;
		printf( "alpha %d %d\n", g_glLineWidth, GetRenderAlphaForItem( &item ) );
	}
	const QColor red( 0x88332211 ), blue( 0xaa11ee33 );
	const QVector3D a = {{1,2,3}}, b = {{4,6,9}}, c = {{-3,-2,-1}}, d = {{8,-7,4}};
	const IntVector3D x( 1, 0, 0 ), y( 0, 1, 0 ), z( 0, 0, 1 );
	for ( int i = -4; i <= 20; ++i ) printf( "lerp %x\n", QColorLerp( red, blue, i / 16.f ).rgba );
	glRotateEulerAngles( a );
	glRotateEulerAngles( IntVector3D( 15, 20, -90 ) );
	DrawTriangle( a, b, c, red );
	DrawQuad( 1, 2, 3, 4, 5, ORIENTATION_Z_POS, red );
	for ( int i = 0; i < 6; ++i )
	{
		auto p = GetQuadStartPosition( -x, y, IntVector3D( 1, 4, 7 ), Orientation_t( i ) );
		printf( "start %d %d %d\n", p.x(), p.y(), p.z() );
		QVector3D q[4];
		InitQuad( -y, z, 2, 4, 6, 8, 10, q );
		DrawQuad( q, blue );
	}
	DrawAABB( b, a, red, 63 );
	DrawAABB( a, b, blue, 21 );
	DrawLineAABB( a, b, red, .25f, 1, 0 );
	const float depths[] = { -1, 0, .0003f, 2 };
	for ( float i : depths ) for ( float j : depths )
	{
		QVector3D p = {{1,3,i}}, q = {{4,5,j}};
		bool ok = ClipLineToPlane( p, q, cam.clipPlanes[0] );
		printf( "clip %d %g %g %g %g\n", ok, p.v[0], p.v[2], q.v[0], q.v[2] );
	}
	for ( int width = 1; width <= 3; ++width )
	{
		glBeginLines( 5, width );
		DrawLine( a, b, red );
		DrawLine( c, d, blue, red, true );
		DrawLine( a, a, red );
		DrawLine( c, c, red );
		DrawLine( c, d, blue, red, false );
		glEnd();
		DrawDottedLine( a, b, red, blue, width, 9 );
		DrawDottedLine( b, a, red, width, 10 );
		DrawDottedLine( c, d, blue, width, 15 );
		DrawDottedLine( a, a, blue, width, 2 );
		DrawDottedLine_NumSegments( c, d, red, width, 12 );
		DrawDottedLine_NumSegments( a, b, red, width, 3 );
		DrawDottedLine_NumSegments( a, b, red, width, 0 );
		DrawLineLoop( a, b, c, d, red, width, 20 );
	}
	DrawAxes( a, x, y, z );
	DrawAxes( b, z );
	DrawConnectionLine( &item, &other, red );
	DrawConnectionLine( &item, a );
	DrawDottedArc( 7, a, b, .75f, blue );
	return 0;
}

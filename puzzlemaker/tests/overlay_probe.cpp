#include "drawing_trace.h"
#include "item_base_probe.h"

CQP2EditorViewport *GetViewport() { return nullptr; }
static const IntVector3D normals[] = { {1,0,0}, {0,1,0}, {0,0,1}, {-1,0,0}, {0,-1,0}, {0,0,-1} };
Orientation_t NormalSurface( const IntVector3D &v )
{
	for ( int i = 0; i < 6; ++i ) if ( v == normals[i] ) return Orientation_t( i );
	return INVALID_ORIENTATION;
}
Orientation_t GetOppositeSide( Orientation_t side ) { return Orientation_t( ( side + 3 ) % 6 ); }
bool IsPositiveNormal( const IntVector3D &v ) { return v.x() + v.y() + v.z() > 0; }
IntVector3D GetPositiveNormal( const IntVector3D &v ) { return IsPositiveNormal( v ) ? v : -v; }
void GetXYonPlane( Orientation_t side, IntVector3D &x, IntVector3D &y )
{
	y = side == ORIENTATION_Z_POS ? normals[1] : side == ORIENTATION_Z_NEG ? normals[4] : normals[2];
	x = IntVector3D::crossProduct( y, normals[side] );
}
IntVector3D GetMins( const IntVector3D &a, const IntVector3D &b )
{
	return { MIN( a.x(), b.x() ), MIN( a.y(), b.y() ), MIN( a.z(), b.z() ) };
}
IntVector3D GetMaxs( const IntVector3D &a, const IntVector3D &b )
{
	return { MAX( a.x(), b.x() ), MAX( a.y(), b.y() ), MAX( a.z(), b.z() ) };
}
static CaratData_t current;
static IntVector3D low, high;
static bool surface, everything;
static Orientation_t excluded;
double g_flCurTime;
CCarat::CCarat() = default;
const CaratData_t &CCarat::GetCurrentCarat() { return current; }
const IntVector3D &CCarat::GetMins() { return low; }
const IntVector3D &CCarat::GetMaxs() { return high; }
bool CCarat::IsSurfaceSelection() { return surface; }
bool CVoxelTestChamber::IsSelectingEverything() { return everything; }
bool CVoxelTestChamber::IsSolid( const IntVector3D &p ) { return p.x() == 2 && p.y() == 1; }
bool CQP2EditorViewport::IsSurfaceVisible( const IntVector3D &p, Orientation_t side, float * )
{
	Cell( p ); Word( side );
	return ( p.x() + p.z() + side ) % 3 != 1;
}
void CQP2EditorViewport::DrawBackfaceOutline( const IntVector3D &p, Orientation_t side, const CEditorItemBase *, QColor c )
{
	Word( 21 ); Cell( p ); Word( side ); Word( c.rgba );
}
void glDepthFunc( int mode ) { Word( 22 ); Word( mode ); }
void DrawAABB( const QVector3D &a, const QVector3D &b, const QColor &c, int flags )
{
	Word( 23 ); Point( a ); Point( b ); Word( c.rgba ); Word( flags );
}
void DrawLineAABB( const QVector3D &a, const QVector3D &b, const QColor &c, float pad, int width, int dash )
{
	Word( 24 ); Point( a ); Point( b ); Word( c.rgba ); Number( pad ); Word( width ); Word( dash );
}
void DrawDottedLine( const QVector3D &a, const QVector3D &b, const QColor &c, const QColor &d, int width, int dash )
{
	Word( 25 ); Point( a ); Point( b ); Word( c.rgba ); Word( d.rgba ); Word( width ); Word( dash );
}
void DrawLine( const QVector3D &a, const QVector3D &b, const QColor &c, const QColor &d, bool clip )
{
	Word( 26 ); Point( a ); Point( b ); Word( c.rgba ); Word( d.rgba ); Word( clip );
}
void CQP2EditorViewport::DrawFaceHighlight( const QVector3D &a, const QVector3D &b, const QColor &c,
	float pad, int width, bool dotted )
{
	Word( 27 ); Point( a ); Point( b ); Word( c.rgba ); Number( pad ); Word( width ); Word( dotted );
}
QColor QColor::lighter( int factor ) const { return QColor( rgba ^ unsigned( factor ) ); }
float QColor::alphaF() const { return ( rgba >> 24 ) * ( 1.f / 255 ); }
void QColor::setAlphaF( float a ) { rgba = ( rgba & 0x00ffffff ) | ( unsigned( int( a * 255.999f ) ) << 24 ); }
QVector3D CQP2EditorViewport::ProjectPointToScreen( const QVector3D &p, bool flag ) const
{
	Point( p ); Word( flag );
	return QVector3D( 15, 27, 9 );
}
int CQP2EditorViewport::GetProjectedExtrusionAxes( const QVector3D &p, QVector<QVector3D> & ) const
{
	Point( p );
	return 2;
}
Orientation_t CQP2EditorViewport::GetExcludedExtrusionSide( const QVector<QVector3D> &, int index ) const
{
	Word( index );
	return excluded;
}

CEditorItemFactory g_ItemManager;
double g_flDeltaTime = 0.125;
bool CCarat::IsValid() { return true; }
bool CVoxelTestChamber::IsInSelectionBoundary( const IntVector3D &, Orientation_t side ) { return side % 2 == 0; }
void CVoxelTestChamber::NewChamber() { Word( 30 ); }
bool CQP2EditorViewport::ShouldDrawCarat() { return true; }
void CQP2EditorViewport::DrawBoundingQuadsInner( const QVector3D &a, const QVector3D &b, const QColor &c,
	float pad, int width, bool dotted )
{
	DrawLineAABB( a, b, c, pad, width, dotted ? 3 : 0 );
}
unsigned CQP2EditorViewport::RandMaterial( bool )
{
	const float roll = rand() * ( 1.f / RAND_MAX );
	return roll > 0.9 ? 2 : roll > 0.6 ? 1 : 0;
}
bool CQP2EditorViewport::RandDK() { return rand() * ( 1.f / RAND_MAX ) < 0.9; }
void CQP2EditorViewport::ViewReset() { g_nOpState = OPRT_READY; }
bool CQP2EditorViewport::ClearSelection() { return false; }
ConnectionType_t CEditorItemConnection::GetType() const { UnexpectedViewportCall(); }
unsigned CEditorItemBase::GetID() const { return m_ID; }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const IntVector3D &CEditorItemBase::GetAngles() const { return m_ivAng; }
static CEditorItemBase *anchor;
static QVector<CEditorItemFactory::OccupiedVoxel> occupied;
void CEditorItemFactory::GetAnchoredItemsInBound( const IntVector3D &a, const IntVector3D &b,
	QVector<CEditorItemBase *> *out ) const
{
	Cell( a ); Cell( b );
	out->AddToTail( anchor );
}
const IntVector3D &CEditorItemBase::GetUp() const { return normals[1]; }
const QVector<CEditorItemFactory::OccupiedVoxel> *CEditorItemBase::GetTransformedCollisionVoxels() { return &occupied; }
bool IsPointWithinBounds( const IntVector3D &p, const IntVector3D &a, const IntVector3D &b ) { return a <= p && p <= b; }
IntVector3D GetQuadStartPosition( const IntVector3D &x, const IntVector3D &y, const IntVector3D &cell, Orientation_t side )
{
	Cell( x ); Cell( y ); Cell( cell ); Word( side );
	return cell;
}
void InitQuad( const IntVector3D &x, const IntVector3D &y, float a, float b, float c, float d, float z, QVector3D *p )
{
	Cell( x ); Cell( y ); Number( a ); Number( b ); Number( c ); Number( d ); Number( z );
	for ( int i = 0; i < 4; ++i ) p[i] = QVector3D( i, i + 1, i + 2 );
}

struct EditorServiceProbe
{
	static void Run()
	{
		CQP2EditorViewport view{};
		srand( 412 );
		view.ResetTestChamber();
		for ( const auto &slice : g_TestChamber.voxels )
		for ( const auto &row : slice )
		for ( const auto &cell : row )
			for ( int i = 0; i < 3; ++i ) { Word( cell.material[i] ); Word( cell.dark[i] ); }
		Word( rand() );
		Check( "reset", 0x585ff610u );
		view.minCameraDistance = 5;
		view.maxCameraDistance = 40;
		view.m_camera.cameraX = 0.36f;
		view.m_camera.cameraY = 0.48f;
		view.m_camera.cameraVertical = 0.8f;
		g_TestChamber.m_ivChamberSize = IntVector3D( 4, 3, 5 );
		g_TestChamber.voxels[1][1][2].drawDecorators = true;
		g_TestChamber.voxels[3][2][1].drawDecorators = true;
		for ( int i = 0; i < 4; ++i )
		{
			view.m_iEnabledGeometryTypes = i ? 8 : 32;
			view.m_profileLines = i != 1;
			view.m_profileWidth = i == 2 ? 0 : 3;
			view.DrawVoxelDecorators();
		}
		for ( int i = 0; i < 6; ++i ) view.DrawFrontFaceProfile( { 1, 1, 1 }, Orientation_t( i ) );
		Check( "profiles", 0x4529839au );

		// Reference commands for +X, +Y, +Z, -X, -Y, -Z, then a volume.
		const unsigned meshes[] = { 0xd8fa432a, 0xdb6d832a, 0x4ebfe32a, 0x3185032a, 0xa21b232a, 0x503a632a, 0xec8bcf6a };
		const unsigned highlights[] = { 0x41128d6b, 0x05a0e6cb, 0x2721d7eb, 0x9819c13f, 0x089f2ca7, 0x429e63ff };
		const unsigned guides[] = { 0xf0f83986, 0xc0fddb06, 0x0667a0a6, 0x862e2dde, 0x961ca8ee, 0x10fea47e, 0x8e34939a };
		for ( int i = 0; i < 7; ++i )
		{
			surface = i < 6;
			current.m_planeSide = i % 6;
			low = IntVector3D( 1, 1, 1 );
			high = low + IntVector3D( surface && i % 3 == 0 ? 0 : 2,
				surface && i % 3 == 1 ? 0 : 3, surface && i % 3 == 2 ? 0 : 4 );
			for ( int zoom = 0; zoom < 4; ++zoom )
			{
				everything = zoom == 3;
				view.cameraDistance = float( zoom * 30 + 1 );
				view.DrawCaratSelectionMesh();
			}
			Check( surface ? "surface mesh" : "volume mesh", meshes[i] );
			if ( surface )
			{
				for ( int j = 0; j < 4; ++j )
				{
					view.m_dragState = j >> 1;
					view.m_nHoverState = RENDER_NAME_HANDLE_EXTRUDE;
					g_nOpState = j & 1 ? VWPT_DRAG_EXTRUDE : OPRT_READY;
					view.DrawCaratSurface();
				}
				Check( "highlight", highlights[i] );
			}
			view.m_extrusionSide = Orientation_t( i % 6 );
			for ( int j = -2; j <= 2; ++j )
			{
				g_nOpState = VWPT_DRAG_EXTRUDE;
				view.m_chooseDragAxis = !surface && j > 0;
				excluded = j == 1 ? INVALID_ORIENTATION : ORIENTATION_Y_POS;
				view.m_extrusionSteps = j;
				g_flCurTime = 3.125 + j * 0.0625;
				view.DrawExtrusionHint();
			}
			Check( "guides", guides[i] );
		}
		view.m_zoomScale = 1;
		view.cameraDistance = 40;
		view.m_caratSolidHint = true;
		view.DrawCaratVolume();
		Check( "fill", 0x9e9a809cu );

		CEditorItemBase item;
		anchor = &item;
		for ( int i = 0; i < 4; ++i )
		{
			auto &v = occupied[occupied.AddToTail()];
			v.m_ivPos = IntVector3D( i == 2 ? 1 : i + 1, 1, 2 );
			v.m_bIsAnchor = i != 3;
		}
		g_flCurTime = 0.125;
		for ( int i = 0; i < 12; ++i )
		{
			surface = i < 6;
			current.m_planeSide = i % 6;
			view.m_extrusionDirection = normals[i % 6];
			view.m_collisionHintTime = 1.5f;
			view.DrawExtrusionCollisionHint();
			Number( view.m_collisionHintTime );
		}
		Check( "collision", 0x551ac339u );
	}
};

int main()
{
	EditorServiceProbe::Run();
	return valid ? 0 : 1;
}

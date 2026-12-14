#include "drawing_trace.h"
#include "item_base_probe.h"
#include "service_fixture.h"
#include "../editorevents.h"

CPuzzleMaker g_PuzzleMaker;
CEditorItemFactory g_ItemManager;
namespace ShadowTweaks { float flDimLight = 0.81f, flDimDark = 0.64f; }

static CaratData_t start, current;
static bool surface, screenshot, boundary;
static int selection, floorPattern;
static CEditorItemBase *selected;

ConnectionType_t CEditorItemConnection::GetType() const { UnexpectedViewportCall(); }
unsigned CEditorItemBase::GetID() const { return m_ID; }
CCarat::CCarat() = default;
const CaratData_t &CCarat::GetStartCarat() { return start; }
const CaratData_t &CCarat::GetCurrentCarat() { return current; }
bool CCarat::IsSurfaceSelection() { return surface; }
bool CPuzzleMaker::IsTakingScreenshotASyncNotAutoSave() const { return screenshot; }
CEditorItemBase *CEditorItemFactory::GetSelectedItem() { return selected; }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const IntVector3D &CEditorItemBase::GetAngles() const { return m_ivAng; }
bool CVoxelTestChamber::IsInSelection( const IntVector3D &p )
{
	return selection == 1 || ( selection == 2 && p.z() == 3 );
}
bool CVoxelTestChamber::IsInSelectionBoundary( const IntVector3D &, Orientation_t ) { return boundary; }
bool CVoxelTestChamber::IsSolid( const IntVector3D &p )
{
	Cell( p );
	if ( floorPattern == 0 ) return true;
	if ( floorPattern == 1 ) return false;
	return p.z() < ( ( 5 * p.x() + 3 * p.y() + 19 ) % 10 );
}

class PlacementItem : public CEditorItemBase
{
public:
	bool ShouldHighlightValidPlacementSurface( const IntVector3D &p, const IntVector3D &normal ) override
	{
		Cell( p ); Cell( normal );
		return normal.z() == 1;
	}
};

QColor QColor::lighter( int factor ) const
{
	// Record both input color and factor, including intermediate lighting steps.
	Word( rgba ); Word( factor );
	return QColor( rgba ^ unsigned( factor ) );
}
float CQP2EditorViewport::GetZoomFactor() { return cameraDistance * m_zoomScale; }
bool CQP2EditorViewport::ShadowsEnabled() { return m_shadowCamera.width != 0; }
QVector3D AddCenterVoxelOffset( const QVector3D &p ) { return p + QVector3D( 0.5f, 0.5f, 0.5f ); }
QPoint::QPoint( int x, int y ) : m_x( x ), m_y( y ) {}
int QPoint::x() const { return m_x; }
int QPoint::y() const { return m_y; }
QVector3D CQP2EditorViewport::ProjectMousePointToWorld( const QPoint &p, float depth, bool flag )
{
	Word( p.x() ); Word( p.y() ); Number( depth ); Word( flag );
	return QVector3D( 1, 3, 5 );
}
void glRotatef( float degrees, float x, float y, float z )
{
	Word( 26 ); Number( degrees ); Point( { x, y, z } );
}
void glCallList( int id, int sequence, float cycle, bool debug )
{
	Word( 27 ); Word( id ); Word( sequence ); Number( cycle ); Word( debug );
}
void glColor4ub( unsigned char r, unsigned char g, unsigned char b, unsigned char a )
{
	Word( 28 ); Word( r ); Word( g ); Word( b ); Word( a );
}
void DrawLineLoop( const QVector3D &a, const QVector3D &b, const QVector3D &c, const QVector3D &d,
	const QColor &color, int width, int pixels )
{
	Word( 29 ); Point( a ); Point( b ); Point( c ); Point( d ); Word( color.rgba ); Word( width ); Word( pixels );
}
void DrawLineAABB( const QVector3D &a, const QVector3D &b, const QColor &color, float pad, int width, int pixels )
{
	Word( 30 ); Point( a ); Point( b ); Word( color.rgba ); Number( pad ); Word( width ); Word( pixels );
}

struct EditorServiceProbe
{
	static void Run()
	{
		CQP2EditorViewport view;
		const QColor color( 0x7f492107 );
		const QVector3D low( 1, 2, 3 ), high( 5, 6, 7 );
		view.minCameraDistance = 5;
		view.maxCameraDistance = 20;
		view.m_camera.pitch = 30;
		view.m_camera.yaw = 75;
		view.m_animationAngle = 11;
		for ( int i = 0; i < 16; ++i )
		{
			Word( i );
			view.m_iEnabledGeometryTypes = ( i & 1 ? 8 : 0 ) | ( i & 2 ? 32 : 0 ) | ( i & 4 ? 1 : 0 );
			view.m_selectionMeshes = ( i & 8 ) != 0;
			view.DrawDisplayListModel( { 31, 32, 33 }, color, QVector3D( -4.75f, 9.25f, 2 ),
				IntVector3D( 15, 30, 60 ), 9, 185, 7, 0.75f );
		}
		Check( "models", 0xca67ef59u );
		for ( int i = 0; i < 4; ++i )
		{
			view.m_previewModel = { unsigned( i & 1 ), 2, 3 };
			view.m_iEnabledGeometryTypes = i >> 1;
			for ( int j = 0; j <= 4; ++j )
			{
				view.m_pulse = j * 0.25f;
				view.cameraDistance = 5 + 3.75f * j;
				view.DrawDisplayListModelScreenSpace( 99, 101, QPoint( 75, 120 ) );
			}
		}
		Check( "preview", 0xe37de514u );

		view.m_zoomScale = 1.5f;
		for ( int side = -1; side <= 6; ++side )
		{
			current.m_planeSide = side;
			for ( int j = 0; j <= 8; ++j )
			{
				view.cameraDistance = float( j * 4 );
				view.DrawFaceHighlight( low, high, color, 0.125f, 3, j != 0 );
				view.DrawBoundingQuadsInner( low, high, color, 0.25f, 2, j != 0 );
			}
		}
		Check( "highlights", 0x35bb3b61u );

		srand( 17 );
		for ( int i = 0; i < 2048; ++i )
		{
			Word( view.RandMaterial( ( i & 1 ) != 0 ) );
			Word( view.RandDK() );
		}
		Check( "materials", 0x591d16b4u );

		start = { IntVector3D( 1, 2, 4 ), ORIENTATION_Z_POS };
		current = { IntVector3D( 3, 5, 4 ), ORIENTATION_Z_POS };
		g_TestChamber.m_ivChamberSize = IntVector3D( 8, 8, 9 );
		const IntVector3D cells[] = { start.m_ivVoxelPos, current.m_ivVoxelPos, IntVector3D( 2, 3, 4 ) };
		PlacementItem item;
		for ( int mode = 0; mode < 256; ++mode )
		{
			selected = mode & 1 ? &item : nullptr;
			surface = ( mode & 2 ) != 0;
			boundary = ( mode & 4 ) != 0;
			screenshot = ( mode & 8 ) != 0;
			view.m_nHoverState = mode & 16 ? 3 : 0;
			view.m_verticalCue = ( mode & 32 ) != 0;
			view.m_shadowCamera.width = mode & 64 ? 512 : 0;
			selection = mode % 3;
			for ( int op = 0; op <= 18; ++op )
			{
				g_nOpState = ViewportOperationState_t( op );
				for ( int side = 0; side < 6; ++side )
					for ( const auto &p : cells )
						Word( view.SetSurfaceColor( p, Orientation_t( side ), QColor( 0x33112200 ), color, ( mode & 128 ) != 0 ).rgba );
			}
		}
		selected = nullptr;
		Check( "surfaces", 0xdacf8770u );

		for ( int mode = 0; mode < 3; ++mode )
		{
			for ( int height = 2; height <= 11; height += 3 )
			{
				g_TestChamber.m_ivChamberSize = IntVector3D( 5, 3, height );
				for ( floorPattern = 0; floorPattern < 3; ++floorPattern )
					for ( int pass = 0; pass <= 1; ++pass )
					{
						view.m_iEnabledGeometryTypes = pass ? 8 : 32;
						if ( mode == 0 ) view.DrawDropShadowsSimple();
						if ( mode == 1 ) view.DrawDropShadowsHard();
						if ( mode == 2 ) view.DrawDropShadowsSoft();
					}
			}
			if ( mode == 0 ) Check( "simple", 0xf9116badu );
			if ( mode == 1 ) Check( "hard", 0x2850b29au );
			if ( mode == 2 ) Check( "soft", 0x996e45ccu );
		}
	}
};

int main()
{
	EditorServiceProbe::Run();
	return valid ? 0 : 1;
}

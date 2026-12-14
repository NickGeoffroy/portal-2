#include "../itemVMFExport.h"
#include "../editorevents.h"
#include "viewport_fixture.h"
#include "materialsystem/imaterialsystem.h"
#include <new>
#include <stdio.h>
#include <string.h>

#include "chamber_fixture.h"
namespace ShadowTweaks { bool bTwoSidedVoxels, bMainCamCulling; }
bool CVoxelTestChamber::HasSurface( const IntVector3D &, Orientation_t ) { return true; }
QVector3D GetCenterOnPlane( const IntVector3D &, Orientation_t ) { return QVector3D(); }
float CalcFovXFromFovY( float, float ) { UnexpectedViewportCall(); }

// Simulate a model, a closer surface and a higher-priority handle, in that order.
static int stage, hits;
static bool valid = true;
static unsigned *out;
static unsigned words[] = { 2, 0x80000000, 0, 9, 55, 1, 0x40000000, 0, 2, 1, 0xc0000000, 0, 7 };
CEditorItemFactory g_ItemManager;
static unsigned pickedItem;
CEditorItemBase *CEditorItemFactory::GetItemByID( unsigned id ) { pickedItem = id; return nullptr; }
QPoint::QPoint( int x, int y ) : m_x( x ), m_y( y ) {}
int QPoint::x() const { return m_x; }
int QPoint::y() const { return m_y; }

void glSelectBuffer( int size, unsigned *buffer ) { valid &= size == 1024 && stage == 0; out = buffer; stage = 1; }
int glRenderMode( unsigned mode )
{
	if ( stage == 1 && mode == 0x54434c53 ) { ++stage; return 0; }
	valid &= stage == 14 && mode == 0x52444e52;
	stage = 0;
	return hits;
}
void glMatrixMode( MaterialMatrixMode_t mode )
{
	valid &= ( ( stage == 2 || stage == 11 ) && mode == MATERIAL_PROJECTION ) || ( stage == 13 && mode == MATERIAL_VIEW );
	++stage;
}
void glPushMatrix() { valid &= stage++ == 3; }
void glLoadIdentity() { valid &= stage++ == 4; }
void glGetIntegerv( unsigned query, int *v ) { valid &= stage++ == 5 && query == 0x54505756; v[3] = 720; }
void gluPickMatrix( double x, double y, double w, double h, int *const v )
{
	valid &= stage++ == 6 && x == 320 && y == 480 && w == 1 && h == 1 && v[3] == 720;
}
void glInitNames() { valid &= stage++ == 7; }
void glPushName( unsigned id ) { valid &= stage++ == 8 && id == 1; }
void CQP2EditorViewport::Draw3DScene( RenderPass_t pass )
{
	valid &= stage++ == 9 && int( pass ) == 2;
	memcpy( out, words, sizeof( words ) );
}
void glPopName() { valid &= stage++ == 10; }
void glPopMatrix() { valid &= stage++ == 12; }

struct EditorServiceProbe
{
	static void Run()
	{
		CQP2EditorViewport view;
		view.m_widgetWidth = 640;
		view.m_widgetHeight = 480;
		view.m_camera.position = QVector3D( 1, 1, 1 );
		view.m_camera.cameraX = view.m_camera.cameraVertical = 0;
		view.m_camera.cameraY = 1;
		view.m_camera.nearPlane = 1;
		view.m_camera.farPlane = 5;
		view.m_camera.pixelScale = 1;
		view.m_currentCamera = nullptr;
		auto *table = new( view.pickingDetails ) CUtlVector<PickingInfo_t>();
		table->SetCount( 15 );
		for ( int i = 0; i < 15; ++i ) ( *table )[i].priority = i == 7;
		const QPoint center( 320, 240 );
		hits = 0;
		valid &= int( view.GetFaceIDAtPosition( center ) ) == 1;
		hits = 3;
		valid &= int( view.GetFaceIDAtPosition( center ) ) == 7 && pickedItem == 55;
		const auto p = view.ProjectMousePointToWorld( center, 0, false );
		valid &= p.x() == 1 && p.y() == 2.25f && p.z() == 1;
		hits = 2;
		valid &= int( view.GetFaceIDAtPosition( center ) ) == 2;
		words[0] = 0xffffffffu;
		valid &= int( view.GetFaceIDAtPosition( center ) ) == 0;
		valid &= view.ProjectMousePointToWorld( center, 0, true ).x() == -1;
		table->~CUtlVector();

		// In the shadow pass the main and shadow cameras can cull opposite faces.
		view.m_shadowCamera.position = QVector3D( -1, 0, 0 );
		view.m_iEnabledGeometryTypes = 0x40;
		view.m_outlineWipeSpeed = 0;
		const IntVector3D cell( 0, 0, 0 );
		float opacity = 7;
		valid &= !view.IsSurfaceVisible( cell, ORIENTATION_X_POS, &opacity ) && opacity == -1;
		ShadowTweaks::bMainCamCulling = true;
		valid &= view.IsSurfaceVisible( cell, ORIENTATION_X_POS, &opacity ) && opacity == 1;
		ShadowTweaks::bTwoSidedVoxels = true;
		valid &= view.IsSurfaceVisible( cell, ORIENTATION_X_NEG, nullptr );
		valid &= !view.IsSurfaceVisible( cell, ORIENTATION_Z_NEG, nullptr );
	}
};

int main()
{
	EditorServiceProbe::Run();
	printf( "picking valid=%d stage=%d\n", valid, stage );
	return valid && !stage ? 0 : 1;
}

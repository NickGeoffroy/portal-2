#include "../baserenderable.h"
#include <stdio.h>

CQP2EditorMainWindow *GetMainWindow();
double g_flDeltaTime;
void QVectorAngles( const QVector3D &dir, const QVector3D &up, QVector3D &out )
{
	printf( "orientation %.9g %.9g %.9g %.9g %.9g %.9g\n", dir.v[0], dir.v[1], dir.v[2], up.v[0], up.v[1], up.v[2] );
	for ( int i = 0; i < 3; ++i ) out.v[i] = 2 * dir.v[i] + up.v[i];
}
void glRotateEulerAngles( const QVector3D &v ) { printf( "angles %.9g %.9g %.9g\n", v.v[0], v.v[1], v.v[2] ); }
void glTranslatef( float x, float y, float z ) { printf( "translate %.9g %.9g %.9g\n", x, y, z ); }
void glCallList( int id, int seq, float cycle, bool flag )
{
	printf( "list %d sequence %d cycle %.9g flag %d\n", id, seq, cycle, flag );
}

static void Advance( CBaseRenderable &model, double delta )
{
	g_flDeltaTime = delta;
	model.UpdateAnimation();
	printf( "animation %d\n", model.GetAnimation() );
	model.Render();
}

void TestBaseRenderable()
{
	auto *view = GetViewport();
	GetMainWindow()->m_pViewport = view;
	view->m_camera.cameraX = .3f;
	view->m_camera.cameraY = -.4f;
	view->m_camera.cameraVertical = .5f;
	view->m_camera.cameraUp = {{ .2f, .4f, .8f }};
	CEditorItemFactory::RenderableData_t data;
	data.m_model.m_modelHandle = { 420, 421, 422 };
	for ( int i = 0; i < ANIM_COUNT; ++i ) data.m_animToSequences[i] = 100 + i;
	CEditorItemBase parent;
	parent.m_ivAng.Init( 35, 40, -90 );
	parent.m_vecLocalPos = {{ 3.25f, 4.f, 2.125f }};
	const IntVector3D normals[] = { {0,0,1}, {0,0,-1}, {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0} };
	for ( auto &normal : normals )
		for ( int facing = 0; facing < 3; ++facing )
		{
			parent.m_ivUp = normal;
			CBaseRenderable model;
			model.Initialize( &data, &parent, FacingMethod_t( facing ) );
			model.SetAngles( IntVector3D( 1, 2, 3 ) );
			model.SetWorldPosition( {{ .125f, -.25f, .75f }} );
			model.Render();
			model.SetVisible( true );
			model.Render();
			model.SetVisible( false );
			model.Render();
		}
	CBaseRenderable icon( &data );
	icon.SetAnimation( ANIM_ICON_SHOW, false );
	icon.Render();
	icon.Initialize( &data, nullptr, FACE_CAMERA_XY_ONLY );
	for ( int i = 0; i < ANIM_COUNT; ++i )
	{
		icon.SetAnimation( AnimationSequence_t( i ), false );
		Advance( icon, .1 );
		Advance( icon, .2 );
	}
	const double times[] = { 0, .04, .2, .5 };
	for ( double t : times )
	{
		icon.SetAnimation( ANIM_ICON_IDLE, false );
		Advance( icon, t );
		icon.QueueAnimation( ANIM_ICON_HEART_SUCCESS, false );
		icon.QueueAnimation( ANIM_ICON_HIDE, true );
		for ( int step = 0; step < 12; ++step ) Advance( icon, .1 );
		icon.SetVisible( true );
		icon.Render();
	}
	icon.SetAnimation( ANIM_EDITING_ACTIVATE, true );
	icon.QueueAnimation( ANIM_ICON_HIDE, true );
	icon.SetAnimation( ANIM_REAPPEAR, true );
	Advance( icon, .1 );
	CBaseRenderable copy( icon );
	copy.Initialize( &data, nullptr, FACE_CAMERA );
	Advance( copy, .05 );
	Advance( icon, .3 );
	Advance( copy, .4 );
	data.m_animToSequences[ANIM_ICON_HIDE] = 104;
	icon.SetAnimation( ANIM_ICON_HIDE, false );
	Advance( icon, .1 );
	icon.AnimationCallback( ANIM_HIDE_AFTER_COMPLETE );
	icon.Render();
}

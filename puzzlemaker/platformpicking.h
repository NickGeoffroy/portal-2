#pragma once
#include "itemVMFExport.h"

Orientation_t NormalSurface( const IntVector3D & );
void VectorAngles( const IntVector3D &, const IntVector3D &, IntVector3D & );
int GetRenderAlphaForItem( const CEditorItemBase * );
void glDepthFunc( int );
void glLoadName( unsigned );
void glPushName( unsigned );
void glPopName();
void glBegin( int, int );
void glEnd();
void qglColor( const QColor & );
void glVertex3f( float, float, float );

inline void DrawPlatformPickingRegions( const IntVector3D &voxel, const IntVector3D &normal,
	const IntVector3D &axis, const QVector3D &offset, float shift )
{
	auto *view = GetViewport();
	auto motion = axis.ToQVector3D(), center = voxel.ToQVector3D();
	for ( int i = 0; i < 3; ++i ) center.v[i] += .5f + offset.v[i] + shift * motion.v[i];
	// Camera-facing picking regions cover the handle and both drag directions.
	QVector3D across = {{
		view->m_camera.cameraY * motion.v[2] - view->m_camera.cameraVertical * motion.v[1],
		view->m_camera.cameraVertical * motion.v[0] - view->m_camera.cameraX * motion.v[2],
		view->m_camera.cameraX * motion.v[1] - view->m_camera.cameraY * motion.v[0]
	}};
	glLoadName( 13 );
	glDepthFunc( 0x59574c41 );
	for ( int direction = 0; direction < 3; ++direction )
	{
		IntVector3D pick = voxel;
		if ( direction == 1 ) pick += axis;
		if ( direction == 2 ) pick -= axis;
		glPushName( NormalSurface( normal ) );
		glPushName( pick.x() );
		glPushName( pick.y() );
		glPushName( pick.z() );
		glBegin( 0x44415551, 2 );
		qglColor( QColor{ direction ? 0xffff00ffu : 0xff000000u } );
		float outer = direction == 0 ? .75f : direction == 1 ? 101.f : -101.f;
		float inner = direction == 1 ? .75f : -.75f;
		const int order[] = { 0, 1, 2, 3, 0, 3, 2, 1 };
		for ( int corner : order )
		{
			float height = corner == 0 || corner == 3 ? outer : inner;
			float width = corner < 2 ? 100.f : -100.f;
			QVector3D point;
			for ( int i = 0; i < 3; ++i )
				point.v[i] = center.v[i] + height * motion.v[i] + width * across.v[i];
			glVertex3f( point.v[0], point.v[1], point.v[2] );
		}
		glEnd();
		for ( int i = 0; i < 4; ++i ) glPopName();
	}
	glDepthFunc( 0x5353454c );
}

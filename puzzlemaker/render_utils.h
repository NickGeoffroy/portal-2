#pragma once
#include "itemVMFExport.h"

extern int g_glLineWidth;
void glBegin( int, int );
inline void glBeginLines( int count, int width )
{
	g_glLineWidth = width;
	glBegin( width > 1 ? 0x44415551 : 0x454e494c, count );
}
void glRotateEulerAngles( const IntVector3D & );
void glRotateEulerAngles( const QVector3D & );
int GetRenderAlphaForItem( const CEditorItemBase * );
QColor QColorLerp( const QColor &, const QColor &, float );
bool ClipLineToPlane( QVector3D &, QVector3D &, const Plane_t & );
bool ClipDottedLine( QVector3D &, QVector3D & );
IntVector3D GetQuadStartPosition( const IntVector3D &, const IntVector3D &, const IntVector3D &, Orientation_t );
void InitQuad( const IntVector3D &, const IntVector3D &, float, float, float, float, float, QVector3D * );
void DrawTriangle( const QVector3D &, const QVector3D &, const QVector3D &, const QColor & );
void DrawQuad( QVector3D *, const QColor & );
void DrawQuad( float, float, float, float, float, Orientation_t, const QColor & );
void DrawBox( const QVector3D *, const QColor &, int );
void DrawAABB( const QVector3D &, const QVector3D &, const QColor &, int );
void DrawLine( const QVector3D &, const QVector3D &, const QColor &, const QColor &, bool );
inline void DrawLine( const QVector3D &a, const QVector3D &b, const QColor &color )
{
	DrawLine( a, b, color, color, true );
}
void DrawLineLoop( const QVector3D &, const QVector3D &, const QVector3D &, const QVector3D &, const QColor &, int, int );
void DrawLineAABB( const QVector3D &, const QVector3D &, const QColor &, float, int, int );
void DrawDottedLine( const QVector3D &, const QVector3D &, const QColor &, const QColor &, int, int );
void DrawDottedLine( const QVector3D &, const QVector3D &, const QColor &, int, int );
void DrawDottedLine_NumSegments( const QVector3D &, const QVector3D &, const QColor &, int, int );
void DrawDottedArc( int, const QVector3D &, const QVector3D &, float, const QColor & );
void DrawConnectionLine( CEditorItemBase *, const QVector3D & );
void DrawConnectionLine( CEditorItemBase *, CEditorItemBase *, const QColor & );
void DrawAxes( const QVector3D &, const IntVector3D &, const IntVector3D &, const IntVector3D & );
void DrawAxes( const QVector3D &, const IntVector3D & );

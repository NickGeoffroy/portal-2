#pragma once
#include "../render_utils.h"
#include "../utils.h"
#include "viewport_fixture.h"
#include "chamber_fixture.h"
#include "materialsystem/imaterialsystem.h"
#include <stdio.h>

// Command traces from the Win32 viewport, independent of the graphics driver.
// Quantize coordinates to 1/4096 to tolerate small CRT trigonometry differences.
static unsigned hashValue = 2166136261u;
static int matrices, names, batches;
static bool valid = true;

static void Word( unsigned value ) { hashValue = ( hashValue ^ value ) * 16777619u; }
static void Number( float value ) { Word( int( value * 4096 ) ); }
static void Point( const QVector3D &v ) { for ( float f : v.v ) Number( f ); }
static void Cell( const IntVector3D &v ) { Word( v.x() ); Word( v.y() ); Word( v.z() ); }
static void Check( const char *group, unsigned expected )
{
	printf( "%s %08x\n", group, hashValue );
	valid &= hashValue == expected && !matrices && !names && !batches;
	hashValue = 2166136261u;
}

int g_glLineWidth;
ViewportOperationState_t g_nOpState;
void glPushMatrix() { Word( 1 ); ++matrices; }
void glPopMatrix() { Word( 2 ); valid &= --matrices >= 0; }
void glPushName( unsigned id ) { Word( 3 ); Word( id ); ++names; }
void glPopName() { Word( 4 ); valid &= --names >= 0; }
void glLoadName( unsigned id ) { Word( 5 ); Word( id ); }
void glMatrixMode( MaterialMatrixMode_t mode ) { Word( 6 ); Word( mode ); }
void glLoadIdentity() { Word( 7 ); }
void glTranslatef( float x, float y, float z ) { Word( 8 ); Point( { x, y, z } ); }
void glRotateEulerAngles( const IntVector3D &angles ) { Word( 9 ); Cell( angles ); }
void glDepthMask( bool enabled ) { Word( 10 ); Word( enabled ); }
void glEnable( int mode ) { Word( 11 ); Word( mode ); }
void glDisable( int mode ) { Word( 12 ); Word( mode ); }
void glBindTexture( int mode, int id ) { Word( 13 ); Word( mode ); Word( id ); }
void glTexCoord2f( float u, float v ) { Word( 14 ); Number( u ); Number( v ); }
void glVertex3f( float x, float y, float z ) { Word( 15 ); Point( { x, y, z } ); }
void glBegin( int mode, int count ) { Word( 16 ); Word( mode ); Word( count ); Word( g_glLineWidth ); ++batches; }
void glEnd() { Word( 17 ); valid &= --batches >= 0; }
void qglColor( const QColor &c ) { Word( 18 ); Word( c.rgba ); }

QColor::QColor( int r, int g, int b, int a ) : rgba( r | ( g << 8 ) | ( b << 16 ) | ( unsigned( a ) << 24 ) ) {}
bool CQP2EditorViewport::IsGeometryEnabled( GeometryTypeFlag_t flags ) { return ( m_iEnabledGeometryTypes & flags ) != 0; }

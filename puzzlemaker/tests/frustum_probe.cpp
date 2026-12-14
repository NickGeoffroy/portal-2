#include "../itemVMFExport.h"
#include "viewport_fixture.h"
#include <stdio.h>

// Capture the editor's line submissions without opening a graphics context.
int g_glLineWidth;
static bool valid = true;
static int lines, phase;
static QVector3D points[12][2];
static const QColor tint( 0x7f102030 );

void glBegin( int mode, int count )
{
	valid &= phase == 0 && mode == 0x44415551 && count == 12 && g_glLineWidth == 2;
	phase = 1;
}

void glDepthFunc( int mode )
{
	if ( phase == 1 && mode == 0x59574c41 ) phase = 2;
	else if ( phase == 2 && mode == 0x5353454c ) phase = 3;
	else valid = false;
}

void DrawLine( const QVector3D &a, const QVector3D &b, const QColor &first, const QColor &last, bool flag )
{
	valid &= phase == 2 && lines < 12 && flag && first.rgba == tint.rgba && last.rgba == tint.rgba;
	if ( lines >= 12 ) return;
	points[lines][0] = a;
	points[lines][1] = b;
	++lines;
}

void glEnd()
{
	valid &= phase == 3 && lines == 12;
	phase = 4;
}

struct EditorServiceProbe
{
	static bool At( const QVector3D &p, int corner, float depth )
	{
		// With zero pitch and yaw the camera looks along +Y and Z is up.
		const float x = 2 + ( corner == 0 || corner == 3 ? depth : -depth );
		const float z = 5 + ( corner < 2 ? depth : -depth );
		const float expected[] = { x, 3 - 10 + depth, z };
		for ( int i = 0; i < 3; ++i )
		{
			float d = p.v[i] - expected[i];
			if ( !( d > -0.0001f && d < 0.0001f ) ) return false;
		}
		return true;
	}

	static void Check()
	{
		CQP2EditorViewport viewport;
		auto &camera = viewport.m_camera;
		camera.pivot = QVector3D( 2, 3, 5 );
		camera.distance = 10;
		camera.pitch = camera.yaw = 0;
		camera.width = camera.height = 1024;
		camera.nearPlane = 1;
		camera.farPlane = 150;
		camera.fovX = camera.fovY = 90;
		viewport.DrawCameraFrustum( &camera, 2, 7, tint );
		for ( int i = 0; i < 4; ++i )
		{
			const int next = ( i + 1 ) % 4;
			const auto *edge = points + 3 * i;
			valid &= At( edge[0][0], i, 2 ) && At( edge[0][1], next, 2 );
			valid &= At( edge[1][0], i, 7 ) && At( edge[1][1], next, 7 );
			valid &= At( edge[2][0], i, 2 ) && At( edge[2][1], i, 7 );
		}
	}
};

int main()
{
	EditorServiceProbe::Check();
	printf( "frustum lines=%d phase=%d valid=%d\n", lines, phase, valid );
	return valid && phase == 4 ? 0 : 1;
}

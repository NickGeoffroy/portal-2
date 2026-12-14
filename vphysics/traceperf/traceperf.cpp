//========= Copyright Valve Corporation, All rights reserved. ============//
// VPhysics ray and swept-box benchmark adapted for Portal 2.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <math.h>

#include "gametrace.h"
#include "vphysics_interface.h"

namespace
{
const char *const kCollisionInterface = "VPhysicsCollision007";
const Vector kOrigin( 0, 0, 0 );
const QAngle kAngles( 0, 0, 0 );
const int kGridRadius = 12;
const int kGridWidth = 2 * kGridRadius + 1;
const int kTraceCount = 4 * kGridWidth * kGridWidth;

struct TraceResult
{
	int hits;
	double milliseconds;
};

TraceResult Benchmark( IPhysicsCollision &collision, const CPhysCollide *collide, float halfWidth )
{
	const Vector mins( -halfWidth, -halfWidth, -halfWidth );
	const Vector maxs( halfWidth, halfWidth, halfWidth );
	TraceResult result = { 0, 0.0 };
	const double startTime = Plat_FloatTime();

	for ( int direction = 0; direction < 4; ++direction )
	{
		const int axis = direction / 2;
		const float distance = direction % 2 == 0 ? 128.0f : -128.0f;
		for ( int row = -kGridRadius; row <= kGridRadius; ++row )
		{
			for ( int column = -kGridRadius; column <= kGridRadius; ++column )
			{
				Vector start( row * 8.0f, row * 8.0f, column * 8.0f );
				start[axis] = -distance;
				Vector end = start;
				end[axis] = distance;
				trace_t trace;
				collision.TraceBox( start, end, mins, maxs, collide, kOrigin, kAngles, &trace );
				result.hits += trace.DidHit();
			}
		}
	}

	result.milliseconds = ( Plat_FloatTime() - startTime ) * 1000.0;
	return result;
}

bool CheckCenterTrace( IPhysicsCollision &collision, const CPhysCollide *collide, float halfWidth )
{
	const Vector mins( -halfWidth, -halfWidth, -halfWidth );
	const Vector maxs( halfWidth, halfWidth, halfWidth );
	const Vector start( -128, 0, 0 );
	const Vector end( 128, 0, 0 );
	trace_t trace;
	collision.TraceBox( start, end, mins, maxs, collide, kOrigin, kAngles, &trace );
	const float expectedFraction = ( 128.0f - 34.0f - halfWidth ) / 256.0f;
	return trace.DidHit() && !trace.startsolid && fabsf( trace.fraction - expectedFraction ) < 0.01f
		&& trace.plane.normal.x < -0.99f;
}

bool RunBenchmark( IPhysicsCollision &collision )
{
	CPhysConvex *convex = collision.BBoxToConvex( Vector( -34, -34, -34 ), Vector( 34, 34, 34 ) );
	if ( !convex )
		return false;

	CPhysCollide *collide = collision.ConvertConvexToCollide( &convex, 1 );
	if ( !collide )
		return false;

	const bool centerTracesPassed = CheckCenterTrace( collision, collide, 0.0f )
		&& CheckCenterTrace( collision, collide, 16.0f );
	const TraceResult rays = Benchmark( collision, collide, 0.0f );
	const TraceResult boxes = Benchmark( collision, collide, 16.0f );
	collision.DestroyCollide( collide );

	printf( "Rays: %d/%d hits, %.3f ms\n", rays.hits, kTraceCount, rays.milliseconds );
	printf( "Swept boxes: %d/%d hits, %.3f ms\n", boxes.hits, kTraceCount, boxes.milliseconds );
	// Each direction hits a 9x9 grid for rays and a 13x13 grid for boxes.
	return centerTracesPassed && rays.hits == 4 * 9 * 9 && boxes.hits == 4 * 13 * 13;
}
}

int main()
{
	HMODULE module = LoadLibraryExW( L"vphysics.dll", NULL,
		LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32 );
	if ( !module )
	{
		fprintf( stderr, "Could not load vphysics.dll from the executable directory (error %lu).\n", GetLastError() );
		return 1;
	}

	CreateInterfaceFn factory = reinterpret_cast<CreateInterfaceFn>( GetProcAddress( module, "CreateInterface" ) );
	IPhysicsCollision *collision = factory ? static_cast<IPhysicsCollision *>( factory( kCollisionInterface, NULL ) ) : NULL;
	if ( !collision )
	{
		fprintf( stderr, "vphysics.dll did not provide %s.\n", kCollisionInterface );
		FreeLibrary( module );
		return 1;
	}

	const bool success = RunBenchmark( *collision );
	FreeLibrary( module );
	if ( !success )
	{
		fprintf( stderr, "Collision benchmark failed its geometry checks.\n" );
		return 1;
	}
	return 0;
}

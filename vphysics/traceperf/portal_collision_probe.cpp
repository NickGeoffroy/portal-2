#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "gametrace.h"
#include "vcollide_parse.h"
#include "vphysics/collision_set.h"
#include "vphysics/constraints.h"

namespace
{
class TestCollisionSet : public IPhysicsCollisionSet
{
public:
	void EnableCollisions( int first, int second ) override
	{
		++enabledCount;
		enabledFirst = first;
		enabledSecond = second;
	}
	void DisableCollisions( int, int ) override { ++disabledCount; }
	bool ShouldCollide( int first, int second ) override
	{
		return first == enabledFirst && second == enabledSecond;
	}

	int enabledCount = 0;
	int disabledCount = 0;
	int enabledFirst = -1;
	int enabledSecond = -1;
};

class TestFrictionHandler : public IVPhysicsKeyHandler
{
public:
	void SetDefaults( void *data ) override
	{
		*static_cast<ragdollanimatedfriction_t *>( data ) = { 1.0f, 4.0f, 2.0f, 3.0f, 5.0f };
		++defaultCalls;
	}
	void ParseKeyValue( void *data, const char *key, const char *value ) override
	{
		if ( std::strcmp( key, "custom" ) == 0 && std::strcmp( value, "retain" ) == 0 )
		{
			++customCalls;
			static_cast<ragdollanimatedfriction_t *>( data )->timeHold = 6.0f;
		}
	}

	int defaultCalls = 0;
	int customCalls = 0;
};

bool LoadCollisionModel( IPhysicsCollision &collision, CPhysCollide *box, const char *keys, int keySize, vcollide_t &model )
{
	const int solidSize = collision.CollideSize( box );
	if ( solidSize <= 0 )
		return false;

	const int bufferSize = sizeof( solidSize ) + solidSize + keySize;
	char *buffer = new char[bufferSize];
	std::memcpy( buffer, &solidSize, sizeof( solidSize ) );
	const int written = collision.CollideWrite( buffer + sizeof( solidSize ), box );
	if ( written == solidSize )
	{
		std::memcpy( buffer + sizeof( solidSize ) + solidSize, keys, keySize );
		collision.VCollideLoad( &model, 1, buffer, bufferSize );
	}
	delete[] buffer;
	return model.solidCount == 1 && model.solids && model.solids[0] && model.pKeyValues;
}

const char kPackedFixture[] = R"(
solid
{
	"index" "5"
	"contents" "33"
	"name" "testbone"
	"parent" "basebone"
	"mass" "10"
	"surfaceprop" "metal"
	"massCenterOverride" "1 2 3"
	"rotInertiaLimit" "0.625"
}
fluid
{
	"index" "6"
	"surfaceprop" "water"
	"damping" "0.75"
	"surfaceplane" "1 2 3 4"
	"currentvelocity" "3 5 7"
	"contents" "16"
}
ragdollconstraint
{
	"parent" "3"
	"child" "5"
	"xmin" "-2"
	"xfriction" "0.125"
}
collisionrules
{
	"collisionpair" "1, 3"
	"selfcollisions" "0"
	"collisionpair" "2, 4"
}
animatedfriction
{
	"animfrictionmin" "2.5"
	"animfrictiontimehold" "0.125"
}
staticsolid
{
	"index" "11"
	"contents" "7"
}
customblock
{
	"outerkey" "value"
	"nested"
	{
		"nestedkey" "nestedvalue"
	}
}
)";

bool AtBlock( IVPhysicsKeyParser &parser, const char *name )
{
	return !parser.Finished() && std::strcmp( parser.GetCurrentBlockName(), name ) == 0;
}

bool CheckPackedFields( IPhysicsCollision &collision, vcollide_t &model )
{
	IVPhysicsKeyParser *parser = collision.VPhysicsKeyParserCreate( &model );
	if ( !parser )
		return false;

	bool solidPassed = AtBlock( *parser, "solid" );
	solid_t solid = {};
	parser->ParseSolid( &solid, nullptr );
	solidPassed = solidPassed && solid.index == 5 && solid.contents == 33 && solid.params.mass == 10.0f
		&& solid.params.rotInertiaLimit == 0.625f && solid.params.massCenterOverride == &solid.massCenterOverride
		&& solid.massCenterOverride.x == 1.0f && solid.massCenterOverride.y == 2.0f && solid.massCenterOverride.z == 3.0f
		&& !std::strcmp( solid.name, "testbone" ) && !std::strcmp( solid.parent, "basebone" )
		&& !std::strcmp( solid.surfaceprop, "metal" );

	bool fluidPassed = AtBlock( *parser, "fluid" );
	fluid_t fluid = {};
	parser->ParseFluid( &fluid, nullptr );
	std::printf( "Packed fluid values %d %d %.4f, plane %.4f %.4f %.4f %.4f, velocity %.4f %.4f %.4f, %s\n",
		fluid.index, fluid.params.contents, fluid.params.damping, fluid.params.surfacePlane.x,
		fluid.params.surfacePlane.y, fluid.params.surfacePlane.z, fluid.params.surfacePlane.w,
		fluid.params.currentVelocity.x, fluid.params.currentVelocity.y, fluid.params.currentVelocity.z, fluid.surfaceprop );
	fluidPassed = fluidPassed && fluid.index == 6 && fluid.params.contents == 16 && fluid.params.damping == 0.75f
		&& fluid.params.surfacePlane.x == 1.0f && fluid.params.surfacePlane.y == 2.0f
		&& fluid.params.surfacePlane.z == 3.0f && fluid.params.surfacePlane.w == 4.0f
		&& fluid.params.currentVelocity.x == 3.0f && fluid.params.currentVelocity.y == 5.0f
		&& fluid.params.currentVelocity.z == 7.0f && !std::strcmp( fluid.surfaceprop, "water" );

	bool constraintPassed = AtBlock( *parser, "ragdollconstraint" );
	constraint_ragdollparams_t constraint = {};
	parser->ParseRagdollConstraint( &constraint, nullptr );
	constraintPassed = constraintPassed && constraint.parentIndex == 3 && constraint.childIndex == 5
		&& constraint.axes[0].minRotation == -2.0f && constraint.axes[0].torque == 0.125f
		&& constraint.useClockwiseRotations;

	bool rulesPassed = AtBlock( *parser, "collisionrules" );
	TestCollisionSet set;
	ragdollcollisionrules_t rules;
	rules.Defaults( nullptr, &set );
	parser->ParseCollisionRules( &rules, nullptr );
	rulesPassed = rulesPassed && !rules.bSelfCollisions && set.enabledCount == 1 && set.ShouldCollide( 1, 3 );

	bool frictionPassed = AtBlock( *parser, "animatedfriction" );
	ragdollanimatedfriction_t friction = {};
	parser->ParseRagdollAnimatedFriction( &friction, nullptr );
	frictionPassed = frictionPassed && friction.minFriction == 2.5f && friction.timeHold == 0.125f;

	bool staticPassed = AtBlock( *parser, "staticsolid" );
	solid_t staticSolid = {};
	parser->ParseSolid( &staticSolid, nullptr );
	staticPassed = staticPassed && staticSolid.index == 11 && staticSolid.contents == 7;

	bool customPassed = AtBlock( *parser, "customblock" );
	if ( customPassed )
		parser->SkipBlock();
	customPassed = customPassed && AtBlock( *parser, "nested" );
	if ( customPassed )
		parser->SkipBlock();
	customPassed = customPassed && parser->Finished();
	collision.VPhysicsKeyParserDestroy( parser );
	std::printf( "Packed solid %d, fluid %d, constraint %d, rules %d, friction %d, static solid %d, custom block %d\n",
		solidPassed, fluidPassed, constraintPassed, rulesPassed, frictionPassed, staticPassed, customPassed );
	return solidPassed && fluidPassed && constraintPassed && rulesPassed && frictionPassed && staticPassed && customPassed;
}

bool CapturePackedFixture( IPhysicsCollision &collision, CPhysCollide *box, const char *filename )
{
	vcollide_t model = {};
	const bool loaded = LoadCollisionModel( collision, box, kPackedFixture, sizeof( kPackedFixture ), model );
	bool saved = false;
	if ( loaded && model.isPacked && model.descSize && CheckPackedFields( collision, model ) )
	{
		FILE *file = std::fopen( filename, "wb" );
		if ( file )
		{
			saved = std::fwrite( model.pKeyValues, 1, model.descSize, file ) == model.descSize;
			saved = std::fclose( file ) == 0 && saved;
		}
	}
	collision.VCollideUnload( &model );
	return saved;
}

bool CheckPackedFixture( IPhysicsCollision &collision, CPhysCollide *box, const char *filename, bool direct )
{
	FILE *file = std::fopen( filename, "rb" );
	if ( !file )
		return false;
	char bytes[65536];
	const size_t size = std::fread( bytes, 1, sizeof( bytes ), file );
	const bool read = !std::ferror( file ) && size > 1 && size < sizeof( bytes );
	std::fclose( file );
	if ( !read )
		return false;

	vcollide_t model = {};
	if ( direct )
	{
		model.isPacked = true;
		model.descSize = static_cast<unsigned short>( size );
		model.pKeyValues = bytes;
		return CheckPackedFields( collision, model );
	}

	const bool loaded = LoadCollisionModel( collision, box, bytes, static_cast<int>( size ), model );
	const bool parsed = loaded && model.isPacked && model.descSize == size && CheckPackedFields( collision, model );
	collision.VCollideUnload( &model );

	vcollide_t truncated = {};
	truncated.isPacked = true;
	truncated.descSize = static_cast<unsigned short>( size - 1 );
	truncated.pKeyValues = bytes;
	IVPhysicsKeyParser *unexpected = collision.VPhysicsKeyParserCreate( &truncated );
	if ( unexpected )
		collision.VPhysicsKeyParserDestroy( unexpected );
	std::printf( "Truncated descriptor rejected %d\n", !unexpected );
	return parsed && !unexpected;
}

bool CheckTextFallback( IPhysicsCollision &collision, CPhysCollide *box )
{
	// The scalar cannot be encoded as a float, but the original text is still available.
	const char keys[] = "solid { \"index\" \"2\" \"mass\" \"15 optional\" \"contents\" \"33\" }";
	vcollide_t model = {};
	const bool loaded = LoadCollisionModel( collision, box, keys, sizeof( keys ) - 1, model );
	const bool passed = loaded && !model.isPacked && !model.descSize && !std::strcmp( model.pKeyValues, keys );
	collision.VCollideUnload( &model );
	std::printf( "Noncanonical text descriptor retained %d\n", passed );
	return passed;
}

bool CheckRagdollBlocks( IPhysicsCollision &collision, IVPhysicsKeyParser *parser )
{
	if ( !parser )
		return false;

	TestCollisionSet set;
	ragdollcollisionrules_t rules;
	rules.Defaults( nullptr, &set );
	parser->ParseCollisionRules( &rules, nullptr );
	const bool rulesPassed = rules.pCollisionSet == &set && !rules.bSelfCollisions
		&& set.enabledCount == 1 && set.ShouldCollide( 1, 3 ) && set.disabledCount == 0;

	ragdollanimatedfriction_t full = { -1, -1, -1, -1, -1 };
	parser->ParseRagdollAnimatedFriction( &full, nullptr );
	const bool fullPassed = full.minFriction == 7.5f && full.maxFriction == 22.25f
		&& full.timeIn == 0.125f && full.timeOut == 1.25f && full.timeHold == 0.5f;

	ragdollanimatedfriction_t partial = { -1, -1, -1, -1, -1 };
	parser->ParseRagdollAnimatedFriction( &partial, nullptr );
	const bool partialPassed = partial.minFriction == 12.0f && partial.maxFriction == 0.0f
		&& partial.timeIn == 0.0f && partial.timeOut == 0.0f && partial.timeHold == 0.0f;

	TestFrictionHandler handler;
	ragdollanimatedfriction_t custom = {};
	parser->ParseRagdollAnimatedFriction( &custom, &handler );
	const bool handlerPassed = handler.defaultCalls == 1 && handler.customCalls == 1
		&& custom.minFriction == 1.0f && custom.maxFriction == 16.0f
		&& custom.timeIn == 2.0f && custom.timeOut == 3.0f && custom.timeHold == 6.0f;
	const bool finished = parser->Finished();
	collision.VPhysicsKeyParserDestroy( parser );

	std::printf( "Ragdoll rules %d, friction %d, defaults %d, custom keys %d, finished %d\n",
		rulesPassed, fullPassed, partialPassed, handlerPassed, finished );
	return rulesPassed && fullPassed && partialPassed && handlerPassed && finished;
}

bool CheckLoadedRagdoll( IPhysicsCollision &collision, CPhysCollide *box )
{
	const char keys[] = R"(
solid
{
	"index" "0"
	"mass" "10"
}
collisionrules
{
	"collisionpair" "0, 1"
}
animatedfriction
{
	"animfrictionmin" "2.5"
	"animfrictionmax" "9.0"
	"animfrictiontimehold" "0.25"
}
)";
	vcollide_t model = {};
	if ( !LoadCollisionModel( collision, box, keys, sizeof( keys ), model ) )
	{
		collision.VCollideUnload( &model );
		return false;
	}

	TestCollisionSet set;
	ragdollcollisionrules_t rules;
	rules.Defaults( nullptr, &set );
	ragdollanimatedfriction_t friction = {};
	bool gotRules = false;
	bool gotFriction = false;
	IVPhysicsKeyParser *parser = collision.VPhysicsKeyParserCreate( &model );
	if ( parser )
	{
		while ( !parser->Finished() )
		{
			const char *block = parser->GetCurrentBlockName();
			if ( std::strcmp( block, "collisionrules" ) == 0 )
			{
				parser->ParseCollisionRules( &rules, nullptr );
				gotRules = true;
			}
			else if ( std::strcmp( block, "animatedfriction" ) == 0 )
			{
				parser->ParseRagdollAnimatedFriction( &friction, nullptr );
				gotFriction = true;
			}
			else
			{
				parser->SkipBlock();
			}
		}
		collision.VPhysicsKeyParserDestroy( parser );
	}
	const bool rulesPassed = gotRules && rules.bSelfCollisions && set.enabledCount == 1 && set.ShouldCollide( 0, 1 );
	const bool frictionPassed = gotFriction && friction.minFriction == 2.5f && friction.maxFriction == 9.0f
		&& friction.timeHold == 0.25f && friction.timeIn == 0.0f && friction.timeOut == 0.0f;
	std::printf( "Loaded ragdoll rules %d, friction %d (packed descriptor %d)\n",
		rulesPassed, frictionPassed, model.isPacked );
	collision.VCollideUnload( &model );
	return rulesPassed && frictionPassed;
}

bool CheckRagdoll( IPhysicsCollision &collision, CPhysCollide *box )
{
	char keyValues[] = R"(
collisionrules
{
	"CollisionPair" "1 , 3"
	"selfcollisions" "1"
	"collisionpair" "2, 4"
}
animatedfriction
{
	"animfrictionmin" "7.5"
	"animfrictionmax" "22.25"
	"animfrictiontimein" "0.125"
	"animfrictiontimehold" "0.5"
	"animfrictiontimeout" "1.25"
}
animatedfriction
{
	"animfrictionmin" "12"
}
animatedfriction
{
	"animfrictionmax" "16"
	"custom" "retain"
}
)";
	const bool rawPassed = CheckRagdollBlocks( collision, collision.VPhysicsKeyParserCreate( keyValues ) );
	vcollide_t model = {};
	model.pKeyValues = keyValues;
	const bool modelPassed = CheckRagdollBlocks( collision, collision.VPhysicsKeyParserCreate( &model ) );
	const bool loadedPassed = CheckLoadedRagdoll( collision, box );
	return rawPassed && modelPassed && loadedPassed;
}

bool CheckParser( IPhysicsCollision &collision, IVPhysicsKeyParser *parser, int expectedContents )
{
	if ( !parser )
		return false;

	bool valid = !parser->Finished() && std::strcmp( parser->GetCurrentBlockName(), "solid" ) == 0;
	if ( valid )
	{
		solid_t solid = {};
		parser->ParseSolid( &solid, nullptr );
		std::printf( "Solid index=%d contents=%d mass=%.3f\n", solid.index, solid.contents, solid.params.mass );
		valid = solid.index == 2 && solid.contents == expectedContents && solid.params.mass == 15.0f && parser->Finished();
	}
	collision.VPhysicsKeyParserDestroy( parser );
	return valid;
}

bool CheckVCollide( IPhysicsCollision &collision, CPhysCollide *box )
{
	char keyValues[] = "solid\n{\n\"index\" \"2\"\n\"mass\" \"15\"\n\"contents\" \"33\"\n}\n";
	const bool rawParserPassed = CheckParser( collision, collision.VPhysicsKeyParserCreate( keyValues ), 0 );
	vcollide_t model = {};
	if ( !LoadCollisionModel( collision, box, keyValues, sizeof( keyValues ), model ) )
	{
		collision.VCollideUnload( &model );
		return false;
	}
	const bool modelParserPassed = CheckParser( collision, collision.VPhysicsKeyParserCreate( &model ), 33 );
	collision.VCollideCheck( &model, "generated collision probe" );

	void *data = collision.VCollideAllocUserData( &model, 11 );
	bool allocationPassed = data && data == model.pUserData;
	if ( allocationPassed )
		std::memset( data, 0x31, 11 );
	data = collision.VCollideAllocUserData( &model, 32 );
	allocationPassed = allocationPassed && data && data == model.pUserData;
	collision.VCollideFreeUserData( &model );
	collision.VCollideFreeUserData( &model );
	allocationPassed = allocationPassed && !model.pUserData;
	collision.VCollideAllocUserData( &model, 16 );
	allocationPassed = allocationPassed && !collision.VCollideAllocUserData( &model, 0 ) && !model.pUserData;
	collision.VCollideAllocUserData( &model, 16 );
	collision.VCollideUnload( &model );
	allocationPassed = allocationPassed && !model.pUserData && !model.solids && !model.pKeyValues;

	std::printf( "Raw parser %d, vcollide parser %d, user data %d\n",
		rawParserPassed, modelParserPassed, allocationPassed );
	return rawParserPassed && modelParserPassed && allocationPassed;
}

bool CheckCompilerConvexParams( IPhysicsCollision &collision )
{
	// Use the caller's Portal 2 layout, just like VBSP. Two 16-unit boxes
	// leave half of the 64-unit span empty when viewed along Y or Z.
	CPhysConvex *pieces[] = {
		collision.BBoxToConvex( Vector( -32, -8, -8 ), Vector( -16, 8, 8 ) ),
		collision.BBoxToConvex( Vector( 16, -8, -8 ), Vector( 32, 8, 8 ) )
	};
	if ( !pieces[0] || !pieces[1] )
	{
		for ( auto *piece : pieces )
			if ( piece ) collision.ConvexFree( piece );
		return false;
	}

	convertconvexparams_t params = {};
	params.Defaults();
	params.buildDragAxisAreas = true;
	params.dragAreaEpsilon = 4.0f;
	CPhysCollide *model = collision.ConvertConvexToCollideParams( pieces, ARRAYSIZE( pieces ), params );
	if ( !model )
		return false;
	const Vector areas = collision.CollideGetOrthographicAreas( model );
	collision.DestroyCollide( model );
	std::printf( "Compiler box projections %.4f %.4f %.4f\n", areas.x, areas.y, areas.z );
	return std::fabs( areas.x - 1.0f ) < 0.001f && std::fabs( areas.y - 0.5f ) < 0.001f &&
		std::fabs( areas.z - 0.5f ) < 0.001f;
}

bool CheckTraces( IPhysicsCollision &collision, CPhysCollide *box )
{
	const Vector origin( 0, 0, 0 );
	const QAngle angles( 0, 0, 0 );
	const Vector mins( -5, -8, -9 );
	const Vector maxs( 11, 8, 9 );
	const Vector farPoint( 120, 0, 0 );
	Ray_t rays[4];
	rays[0].Init( Vector( -120, 0, 0 ), farPoint );
	rays[1].Init( Vector( -120, 0, 0 ), farPoint, mins, maxs );
	rays[2].Init( Vector( -120, 80, 0 ), Vector( 120, 80, 0 ) );
	rays[3].Init( origin, farPoint, mins, maxs );
	const bool expectedHits[] = { true, true, false, true };
	const bool expectedStartSolid[] = { false, false, false, true };

	bool passed = true;
	for ( int i = 0; i < ARRAYSIZE( rays ); ++i )
	{
		trace_t regular;
		trace_t axisAligned;
		collision.TraceBox( rays[i], box, origin, angles, &regular );
		const bool processed = collision.TraceBoxAA( rays[i], box, &axisAligned );
		std::printf( "Trace %d processed=%d hit=%d startsolid=%d fraction=%.6f regular=%.6f\n",
			i, processed, axisAligned.DidHit(), axisAligned.startsolid, axisAligned.fraction, regular.fraction );
		passed = passed && processed && axisAligned.DidHit() == expectedHits[i]
			&& axisAligned.startsolid == expectedStartSolid[i]
			&& std::fabs( regular.fraction - axisAligned.fraction ) < 0.001f;
	}
	return passed;
}
}

int main( int argc, char **argv )
{
	SetErrorMode( SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX );
	std::setvbuf( stdout, nullptr, _IONBF, 0 );
	HMODULE module = LoadLibraryExW( L"vphysics.dll", nullptr,
		LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32 );
	if ( !module )
		return 1;
	auto factory = reinterpret_cast<CreateInterfaceFn>( GetProcAddress( module, "CreateInterface" ) );
	auto *collision = factory ? static_cast<IPhysicsCollision *>( factory( "VPhysicsCollision007", nullptr ) ) : nullptr;
	if ( !collision )
		return 2;
	if ( !CheckCompilerConvexParams( *collision ) )
		return 5;

	const Vector mins( -34, -22, -18 );
	const Vector maxs( 46, 22, 18 );
	CPhysConvex *convex = collision->BBoxToConvex( mins, maxs );
	CPhysCollide *box = convex ? collision->ConvertConvexToCollide( &convex, 1 ) : nullptr;
	if ( !box )
		return 3;

	if ( argc == 3 )
	{
		const bool passed = !std::strcmp( argv[1], "--capture" )
			? CapturePackedFixture( *collision, box, argv[2] )
			: ( !std::strcmp( argv[1], "--packed" ) || !std::strcmp( argv[1], "--read-packed" ) )
				&& CheckPackedFixture( *collision, box, argv[2], !std::strcmp( argv[1], "--read-packed" ) );
		collision->DestroyCollide( box );
		FreeLibrary( module );
		return passed ? 0 : 4;
	}

	const float radius = collision->CollideGetRadius( box );
	std::printf( "Asymmetric box radius %.6f\n", radius );
	const bool tracesPassed = CheckTraces( *collision, box );
	const bool vcollidePassed = CheckVCollide( *collision, box );
	const bool ragdollPassed = CheckRagdoll( *collision, box );
	const bool fallbackPassed = CheckTextFallback( *collision, box );
	collision->DestroyCollide( box );
	FreeLibrary( module );
	const bool radiusPassed = std::fabs( radius - std::sqrt( 40.0f * 40.0f + 22.0f * 22.0f + 18.0f * 18.0f ) ) < 0.001f;
	return tracesPassed && vcollidePassed && radiusPassed && ragdollPassed && fallbackPassed ? 0 : 4;
}

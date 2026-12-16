#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "isaverestore.h"
#include "vphysics_interface.h"

namespace
{
bool Near( float actual, float expected, float tolerance = 0.001f )
{
	return std::fabs( actual - expected ) <= tolerance;
}

// Match the grab controller's shadow update and velocity write, without
// the server's fallback Wake() that can mask a sleeping motion controller.
class CarryController : public IMotionEvent
{
public:
	hlshadowcontrol_params_t target = {};
	bool writeVelocity = true;
	int callbacks = 0;

	simresult_e Simulate( IPhysicsMotionController *, IPhysicsObject *object, float dt,
		Vector &linear, AngularImpulse &angular ) override
	{
		++callbacks;
		linear.Init();
		angular.Init();
		object->ComputeShadowControl( target, dt, dt );
		if ( writeVelocity )
		{
			Vector velocity;
			object->GetVelocity( &velocity, nullptr );
			object->SetVelocityInstantaneous( &velocity, nullptr );
		}
		return SIM_LOCAL_ACCELERATION;
	}
};

bool CheckStationaryCarry( IPhysicsEnvironment &environment )
{
	const float dt = 1.0f / 60.0f;
	environment.SetSimulationTimestep( dt );
	environment.SetGravity( Vector( 0, 0, 0 ) );
	CarryController carry;
	carry.target.targetPosition.Init( 0, 0, 100 );
	carry.target.targetRotation.Init();
	carry.target.maxSpeed = 1000;
	carry.target.maxDampSpeed = 2000;
	carry.target.maxAngular = carry.target.maxDampAngular = 3600;
	carry.target.dampFactor = 1;

	objectparams_t parameters = {};
	parameters.mass = parameters.inertia = 1.0f;
	parameters.pName = "Stationary carry";
	IPhysicsObject *object = environment.CreateSphereObject( 3.0f, 0, carry.target.targetPosition,
		carry.target.targetRotation, &parameters, false );
	if ( !object )
		return false;
	object->EnableCollisions( false );
	IPhysicsMotionController *controller = environment.CreateMotionController( &carry );
	if ( !controller )
		return false;
	controller->AttachObject( object, true );
	object->Wake();

	// Remain still beyond both IVP inactivity checks, then move the target.
	for ( int i = 0; i < 510; ++i )
		environment.Simulate( dt );
	const bool awake = !object->IsAsleep();
	const int before = carry.callbacks;
	carry.target.targetPosition.x = 70;
	for ( int i = 0; i < 30; ++i )
		environment.Simulate( dt );
	const int updates = carry.callbacks - before;
	Vector position;
	object->GetPosition( &position, nullptr );

	// A stationary controller alone must still allow normal sleep.
	carry.writeVelocity = false;
	for ( int i = 0; i < 510; ++i )
		environment.Simulate( dt );
	const bool asleep = object->IsAsleep();
	environment.DestroyMotionController( controller );
	std::printf( "Stationary carry awake=%d updates=%d x=%.3f asleep after writes stop=%d\n",
		awake, updates, position.x, asleep );
	return awake && updates > 0 && Near( position.x, 70.0f, 0.01f ) && asleep;
}

bool CheckDynamics( IPhysicsEnvironment &environment )
{
	environment.SetSimulationTimestep( 0.01f );
	environment.SetGravity( Vector( 0, 0, -600 ) );
	Vector initialAlternate;
	environment.GetAlternateGravity( &initialAlternate );
	environment.SetAlternateGravity( Vector( 0, 0, -200 ) );
	environment.SetGravity( Vector( 0, 0, -600 ) );
	Vector alternateGravity;
	environment.GetAlternateGravity( &alternateGravity );

	const QAngle angles( 0, 0, 0 );
	objectparams_t parameters = {};
	parameters.mass = 10.0f;
	parameters.inertia = 1.0f;
	parameters.pName = "Dynamics probe";
	IPhysicsObject *regular = environment.CreateSphereObject( 3.0f, 0, Vector( -30, 0, 100 ), angles, &parameters, false );
	IPhysicsObject *alternate = environment.CreateSphereObject( 3.0f, 0, Vector( 0, 0, 100 ), angles, &parameters, false );
	IPhysicsObject *disabled = environment.CreateSphereObject( 3.0f, 0, Vector( 30, 0, 100 ), angles, &parameters, false );
	if ( !regular || !alternate || !disabled )
		return false;

	const unsigned defaultHints = regular->GetCollisionHints();
	regular->SetCollisionHints( COLLISION_HINT_DEBRIS | COLLISION_HINT_STATICSOLID );
	const unsigned hints = regular->GetCollisionHints();
	regular->SetCollisionHints( 0 );
	const unsigned clearedHints = regular->GetCollisionHints();
	const float initialRadius = regular->GetSphereRadius();
	regular->SetSphereRadius( 7.5f );
	regular->RecheckContactPoints( true );
	const float grownRadius = regular->GetSphereRadius();
	regular->SetSphereRadius( 2.0f );
	regular->RecheckContactPoints( false );
	const float shrunkRadius = regular->GetSphereRadius();

	alternate->SetUseAlternateGravity( true );
	disabled->EnableGravity( false );
	disabled->SetUseAlternateGravity( true );
	const bool activeGravity = regular->IsGravityEnabled() && alternate->IsGravityEnabled() && !disabled->IsGravityEnabled();
	regular->Wake();
	alternate->Wake();
	disabled->Wake();
	const float initialDelta = environment.GetDeltaFrameTime( 3 );
	const float initialExpectedDelta = environment.GetNextFrameTime() - environment.GetSimulationTime() + 0.03f;
	for ( int i = 0; i < 30; ++i )
		environment.Simulate( 0.01f );

	Vector regularPosition, alternatePosition, disabledPosition;
	regular->GetPosition( &regularPosition, nullptr );
	alternate->GetPosition( &alternatePosition, nullptr );
	disabled->GetPosition( &disabledPosition, nullptr );
	Vector velocity;
	alternate->GetVelocity( &velocity, nullptr );
	const float alternateVelocity = velocity.z;
	alternate->SetUseAlternateGravity( false );
	environment.Simulate( 0.015f );
	alternate->GetVelocity( &velocity, nullptr );
	const float switchedVelocity = velocity.z;
	const float partialDelta = environment.GetDeltaFrameTime( 3 );
	const float partialExpectedDelta = environment.GetNextFrameTime() - environment.GetSimulationTime() + 0.03f;

	IPhysicsObject *toSleep[] = { regular, alternate };
	environment.ForceObjectsToSleep( toSleep, ARRAYSIZE( toSleep ) );
	const bool asleep = regular->IsAsleep() && alternate->IsAsleep();

	std::printf( "Radii %.3f %.3f %.3f, hints %u %u %u\n", initialRadius, grownRadius, shrunkRadius,
		defaultHints, hints, clearedHints );
	std::printf( "Alternate gravity %.3f -> %.3f, enabled=%d, heights %.4f %.4f %.4f, velocity %.4f -> %.4f\n",
		initialAlternate.z, alternateGravity.z, activeGravity, regularPosition.z, alternatePosition.z, disabledPosition.z,
		alternateVelocity, switchedVelocity );
	std::printf( "Three-tick frame time %.5f -> %.5f, expected %.5f -> %.5f, asleep=%d\n",
		initialDelta, partialDelta, initialExpectedDelta, partialExpectedDelta, asleep );
	return Near( initialRadius, 3.0f ) && Near( grownRadius, 7.5f ) && Near( shrunkRadius, 2.0f )
		&& defaultHints == 0 && hints == 3 && clearedHints == 0
		&& Near( initialAlternate.z, -600.0f ) && Near( alternateGravity.z, -200.0f )
		&& activeGravity && Near( regularPosition.z, 70.24f, 0.03f ) && Near( alternatePosition.z, 90.08f, 0.03f )
		&& Near( disabledPosition.z, 100.0f ) && Near( alternateVelocity, -62.0f ) && Near( switchedVelocity, -74.0f )
		&& Near( initialDelta, initialExpectedDelta ) && Near( partialDelta, partialExpectedDelta ) && asleep;
}

bool CheckTransfer( IPhysics &physics, IPhysicsEnvironment &source )
{
	IPhysicsEnvironment *destination = physics.CreateEnvironment();
	if ( !destination )
		return false;
	destination->SetSimulationTimestep( 0.01f );
	destination->SetGravity( Vector( 0, 0, -800 ) );
	destination->SetAlternateGravity( Vector( 0, 0, -100 ) );

	objectparams_t parameters = {};
	parameters.mass = 10.0f;
	parameters.inertia = 1.0f;
	parameters.pName = "Transfer probe";
	const QAngle angles( 0, 0, 0 );
	IPhysicsObject *object = source.CreateSphereObject( 5.0f, 0, Vector( 0, 0, 100 ), angles, &parameters, false );
	bool passed = false;
	if ( object )
	{
		object->SetUseAlternateGravity( true );
		object->SetCollisionHints( COLLISION_HINT_DEBRIS );
		if ( source.TransferObject( object, destination ) )
		{
			for ( int i = 0; i < 10; ++i )
				destination->Simulate( 0.01f );
			Vector position;
			object->GetPosition( &position, nullptr );
			std::printf( "Transferred sphere height %.4f, radius %.3f, hints %u\n",
				position.z, object->GetSphereRadius(), object->GetCollisionHints() );
			passed = Near( object->GetSphereRadius(), 5.0f )
				&& object->GetCollisionHints() == 0 && Near( position.z, 94.72f, 0.15f );
		}
	}
	physics.DestroyEnvironment( destination );
	return passed;
}

bool CheckSync( IPhysicsEnvironment &environment )
{
	objectparams_t parameters = {};
	parameters.mass = 10.0f;
	parameters.inertia = 1.0f;
	parameters.pName = "Sync probe";
	const QAngle angles( 0, 0, 0 );
	IPhysicsObject *source = environment.CreateSphereObject( 5.0f, 0, Vector( -30, 0, 100 ), angles, &parameters, false );
	IPhysicsObject *target = environment.CreateSphereObject( 3.0f, 0, Vector( 30, 0, 200 ), angles, &parameters, false );
	if ( !source || !target )
		return false;

	source->EnableGravity( false );
	target->EnableCollisions( true );
	target->SetCollisionHints( COLLISION_HINT_STATICSOLID );
	const bool unpredicted = !source->GetPredictedInterface() && !target->GetPredictedInterface();
	target->SyncWith( source );
	Vector position;
	target->GetPosition( &position, nullptr );
	const bool first = !target->IsCollisionEnabled() && !target->IsGravityEnabled()
		&& Near( target->GetSphereRadius(), 3.0f ) && Near( position.z, 200.0f )
		&& target->GetCollisionHints() == COLLISION_HINT_STATICSOLID;

	source->EnableGravity( true );
	source->EnableCollisions( true );
	source->EnableMotion( false );
	target->SyncWith( source );
	const bool second = target->IsCollisionEnabled() && target->IsGravityEnabled() && !target->IsMotionEnabled();
	target->SyncWith( target );
	const bool self = target->IsCollisionEnabled() && target->IsGravityEnabled() && !target->IsMotionEnabled();
	std::printf( "Object sync %d %d, self-sync %d, unpredicted %d\n", first, second, self, unpredicted );
	return first && second && self && unpredicted;
}

bool CheckSurfaceProps( IPhysicsSurfaceProps &surfaces )
{
	const char definitions[] = R"(
default
{
	"density" "750"
	"friction" "0.5"
	"gamematerial" "C"
	"stepleft" "Default.Left"
	"stepright" "Default.Right"
}
probe_metal
{
	"base" "default"
	"walkLeft" "Probe.WalkLeft"
	"runRight" "Probe.RunRight"
	"maxspeedfactor" "0.75"
	"jumpfactor" "1.25"
	"gamematerial" "M"
	"climbable" "1"
	"highPitchOcclusion" "0.125"
	"midPitchOcclusion" "0.25"
	"lowPitchOcclusion" "0.375"
	"penetrationmodifier" "1.5"
	"damagemodifier" "0.5"
	"hidetargetid" "1"
	"damageLossPercentPerPenetration" "0.625"
}
)";
	surfaces.ParseSurfaceData( "portal-dynamics-probe.txt", definitions );
	const int index = surfaces.GetSurfaceIndex( "probe_metal" );
	if ( index < 0 )
		return false;
	const surfacedata_t *data = surfaces.GetSurfaceData( index );
	if ( !data )
		return false;

	const auto &game = data->game;
	const auto &audio = data->audio;
	const auto &sounds = data->sounds;
	std::printf( "Surface density %.3f friction %.3f material %u climbable %u speed %.3f jump %.3f\n",
		data->physics.density, data->physics.friction, game.material, game.climbable, game.maxSpeedFactor, game.jumpFactor );
	std::printf( "Surface occlusion %.3f %.3f %.3f, penetration %.3f damage %.3f hide %d loss %.3f\n",
		audio.highPitchOcclusion, audio.midPitchOcclusion, audio.lowPitchOcclusion, game.penetrationModifier,
		game.damageModifier, game.hideTargetID, game.damageLossPercentPerPenetration );
	std::printf( "Surface sounds %s %s %s %s\n", surfaces.GetString( sounds.walkStepLeft ),
		surfaces.GetString( sounds.walkStepRight ), surfaces.GetString( sounds.runStepLeft ), surfaces.GetString( sounds.runStepRight ) );
	const bool layout = Near( data->physics.density, 750.0f ) && Near( data->physics.friction, 0.5f )
		&& game.material == 'M' && game.climbable == 1
		&& Near( game.maxSpeedFactor, 0.75f ) && Near( game.jumpFactor, 1.25f )
		&& Near( audio.highPitchOcclusion, 0.125f ) && Near( audio.midPitchOcclusion, 0.25f )
		&& Near( audio.lowPitchOcclusion, 0.375f ) && Near( game.penetrationModifier, 1.5f )
		&& Near( game.damageModifier, 0.5f ) && game.hideTargetID == 1 && Near( game.damageLossPercentPerPenetration, 0.625f )
		&& !std::strcmp( surfaces.GetString( sounds.walkStepLeft ), "probe.walkleft" )
		&& !std::strcmp( surfaces.GetString( sounds.walkStepRight ), "default.right" )
		&& !std::strcmp( surfaces.GetString( sounds.runStepLeft ), "default.left" )
		&& !std::strcmp( surfaces.GetString( sounds.runStepRight ), "probe.runright" );

	ISaveRestoreOps *ops = surfaces.GetMaterialIndexDataOps();
	if ( !ops )
		return false;
	int value = index;
	const bool validNotEmpty = !ops->IsEmpty( &value );
	ops->MakeEmpty( &value );
	const int empty = value;
	const bool emptyRecognized = ops->IsEmpty( &value );
	const bool known = ops->Parse( &value, "probe_metal" );
	const bool unknown = ops->Parse( &value, "missing_probe_material" );
	std::printf( "Material index %d, empty value %d, valid %d empty %d known %d, unknown %d -> %d\n",
		index, empty, validNotEmpty, emptyRecognized, known, unknown, value );
	return layout && validNotEmpty && empty == 0 && emptyRecognized && !known && !unknown && value == 0;
}
}

int main()
{
	SetErrorMode( SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX );
	std::setvbuf( stdout, nullptr, _IONBF, 0 );
	HMODULE module = LoadLibraryExW( L"vphysics.dll", nullptr,
		LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32 );
	if ( !module )
		return 1;
	auto factory = reinterpret_cast<CreateInterfaceFn>( GetProcAddress( module, "CreateInterface" ) );
	auto *physics = factory ? static_cast<IPhysics *>( factory( VPHYSICS_INTERFACE_VERSION, nullptr ) ) : nullptr;
	if ( !physics )
		return 2;
	IPhysicsEnvironment *environment = physics->CreateEnvironment();
	if ( !environment )
		return 3;
	const bool dynamicsPassed = CheckDynamics( *environment );
	const bool transferPassed = CheckTransfer( *physics, *environment );
	const bool syncPassed = CheckSync( *environment );
	physics->DestroyEnvironment( environment );
	environment = physics->CreateEnvironment();
	if ( !environment )
		return 3;
	const bool carryPassed = CheckStationaryCarry( *environment );
	physics->DestroyEnvironment( environment );
	auto *surfaces = static_cast<IPhysicsSurfaceProps *>( factory( VPHYSICS_SURFACEPROPS_INTERFACE_VERSION, nullptr ) );
	const bool surfacesPassed = surfaces && CheckSurfaceProps( *surfaces );
	FreeLibrary( module );
	return dynamicsPassed && transferPassed && syncPassed && carryPassed && surfacesPassed ? 0 : 4;
}

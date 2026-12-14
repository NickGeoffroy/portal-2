#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "vphysics/constraints.h"
#include "vphysics/player_controller.h"

namespace
{
bool Near( float value, float expected, float tolerance = 0.015f )
{
	return std::fabs( value - expected ) <= tolerance;
}

bool CheckState( const char *label, IPhysicsObject &object, float x, float z, float vx, float vz, bool asleep )
{
	Vector position, velocity;
	object.GetPosition( &position, nullptr );
	object.GetVelocity( &velocity, nullptr );
	std::printf( "%s position %.4f %.4f, velocity %.3f %.3f, asleep %d\n",
		label, position.x, position.z, velocity.x, velocity.z, object.IsAsleep() );
	return Near( position.x, x ) && Near( position.z, z ) && Near( velocity.x, vx )
		&& Near( velocity.z, vz ) && object.IsAsleep() == asleep;
}

bool CheckPrediction( IPhysicsEnvironment &environment )
{
	const bool initial = !environment.IsPredicted() && environment.GetPredictionCommandNum() == -1;
	environment.SetPredictionCommandNum( 9 );
	const bool ignored = environment.GetPredictionCommandNum() == -1;
	environment.SetPredicted( true );
	environment.SetSimulationTimestep( 0.01f );
	environment.SetGravity( Vector( 0, 0, -100 ) );
	environment.SetPredictionCommandNum( 11 );
	objectparams_t parameters = {};
	parameters.mass = 10.0f;
	parameters.inertia = 1.0f;
	parameters.pName = "Prediction probe";
	const QAngle angles( 0, 0, 0 );
	IPhysicsObject *object = environment.CreateSphereObject( 3, 0, Vector( 0, 0, 100 ), angles, &parameters, false );
	IPhysicsObject *stationary = environment.CreateSphereObject( 3, 0, Vector( 30, 0, 100 ), angles, &parameters, true );
	if ( !object || !stationary || !object->GetPredictedInterface() || !stationary->GetPredictedInterface() )
		return false;
	IPredictedPhysicsObject *predicted = object->GetPredictedInterface();
	const Vector initialVelocity( 40, 0, 0 );
	const AngularImpulse initialSpin( 0, 20, 0 );
	object->SetVelocityInstantaneous( &initialVelocity, &initialSpin );
	environment.Simulate( 0.01f );
	const bool first = CheckState( "Command 11", *object, 0.8f, 99.97f, 40.0f, -2.0f, false );
	environment.SetPredictionCommandNum( 12 );
	environment.Simulate( 0.01f );
	const bool second = CheckState( "Command 12", *object, 1.2f, 99.94f, 40.0f, -3.0f, false );
	const float elapsed = environment.GetSimulationTime();
	bool repeated = true;
	for ( int i = 0; i < 3; ++i )
	{
		// An abandoned correction must not affect the next replay of this command.
		if ( i == 1 )
			predicted->SetErrorDelta_Velocity( Vector( 8, 0, 0 ) );
		environment.SetPredictionCommandNum( 12 );
		repeated &= CheckState( "Reselect 12", *object, 0.8f, 99.97f, 40.0f, -2.0f, false );
		environment.RestorePredictedSimulation();
		repeated &= CheckState( "Repeat 12", *object, 1.2f, 99.94f, 40.0f, -3.0f, false );
	}

	environment.SetPredictionCommandNum( 11 );
	const bool rewound = CheckState( "Rewind 11", *object, 0.0f, 100.0f, 0.0f, 0.0f, true );
	environment.RestorePredictedSimulation();
	const bool restored = CheckState( "Replay 11", *object, 0.8f, 99.97f, 0.0f, -2.0f, false );
	AngularImpulse spin;
	object->GetVelocity( nullptr, &spin );
	const bool spinRestored = Near( spin.y, 20.0f );
	environment.SetPredictionCommandNum( 12 );
	environment.RestorePredictedSimulation();
	const bool next = CheckState( "Replay 12", *object, 0.8f, 99.94f, 0.0f, -3.0f, false );
	environment.SetPredictionCommandNum( 11 );
	predicted->SetErrorDelta_Position( Vector( 5, 0, 0 ) );
	predicted->SetErrorDelta_Velocity( Vector( 8, 0, 0 ) );
	const bool correction = CheckState( "Corrected start", *object, 5.0f, 100.0f, 8.0f, 0.0f, true );
	environment.RestorePredictedSimulation();
	const bool corrected = CheckState( "Corrected replay 11", *object, 5.8f, 99.97f, 8.0f, -2.0f, false );
	environment.SetPredictionCommandNum( 12 );
	environment.RestorePredictedSimulation();
	const bool advanced = CheckState( "Corrected replay 12", *object, 5.88f, 99.94f, 8.0f, -3.0f, false );
	environment.DoneReferencingPreviousCommands( 11 );
	environment.SetPredictionCommandNum( 99 );
	environment.RestorePredictedSimulation();
	const bool missing = CheckState( "Missing command 99", *object, 5.88f, 99.94f, 8.0f, -3.0f, false );
	return initial && ignored && environment.IsPredicted() && environment.GetPredictionCommandNum() == 99
		&& first && second && repeated && rewound && restored && spinRestored && next && correction && corrected && advanced
		&& missing && Near( environment.GetSimulationTime(), elapsed, 0.0001f );
}

bool CheckFixedConstraintReplay( IPhysicsEnvironment &environment, bool toggle, bool grouped = false )
{
	environment.SetPredicted( true );
	environment.SetSimulationTimestep( 0.01f );
	environment.SetGravity( Vector( 0, 0, 0 ) );
	environment.SetPredictionCommandNum( 20 );

	objectparams_t parameters = {};
	parameters.mass = 10.0f;
	parameters.inertia = 1.0f;
	parameters.pName = "Fixed constraint replay probe";
	const QAngle angles( 0, 0, 0 );
	IPhysicsObject *reference = environment.CreateSphereObject( 3, 0, Vector( 0, 0, 100 ), angles, &parameters, false );
	IPhysicsObject *attached = environment.CreateSphereObject( 3, 0, Vector( 24, 0, 100 ), angles, &parameters, false );
	if ( !reference || !attached )
		return false;

	constraint_fixedparams_t fixed;
	fixed.constraint.Defaults();
	fixed.attachedRefXform.Init( Vector( 1, 0, 0 ), Vector( 0, 1, 0 ), Vector( 0, 0, 1 ), Vector( 24, 0, 0 ) );
	constraint_groupparams_t groupParams;
	groupParams.Defaults();
	IPhysicsConstraintGroup *group = grouped ? environment.CreateConstraintGroup( groupParams ) : nullptr;
	if ( grouped && !group )
		return false;
	IPhysicsConstraint *constraint = environment.CreateFixedConstraint( reference, attached, group, fixed );
	if ( !constraint )
	{
		if ( group )
			environment.DestroyConstraintGroup( group );
		return false;
	}
	IPhysicsObject *third = nullptr;
	IPhysicsConstraint *secondConstraint = nullptr;
	if ( group )
	{
		third = environment.CreateSphereObject( 3, 0, Vector( 48, 0, 100 ), angles, &parameters, false );
		fixed.attachedRefXform[0][3] = 48.0f;
		if ( third )
			secondConstraint = environment.CreateFixedConstraint( reference, third, group, fixed );
		if ( !secondConstraint )
		{
			environment.DestroyConstraint( constraint );
			environment.DestroyConstraintGroup( group );
			return false;
		}
		group->Activate();
	}
	constraint_breakableparams_t state = {};
	const bool startedActive = constraint->GetConstraintParams( &state ) && state.isActive;

	// Drive only the attached object so the reference moves through the constraint.
	const Vector velocity( 40, 0, 0 );
	attached->SetVelocityInstantaneous( &velocity, nullptr );
	environment.Simulate( 0.01f );
	Vector firstReference, firstAttached, firstThird;
	reference->GetPosition( &firstReference, nullptr );
	attached->GetPosition( &firstAttached, nullptr );
	if ( third )
		third->GetPosition( &firstThird, nullptr );
	environment.SetPredictionCommandNum( 21 );
	bool toggledStatePassed = true;
	if ( toggle )
	{
		constraint->Deactivate();
		toggledStatePassed = constraint->GetConstraintParams( &state ) && !state.isActive;
		const Vector nextVelocity( 80, 0, 0 );
		attached->SetVelocityInstantaneous( &nextVelocity, nullptr );
	}
	environment.Simulate( 0.01f );
	const float elapsed = environment.GetSimulationTime();
	Vector secondReference, secondAttached;
	reference->GetPosition( &secondReference, nullptr );
	attached->GetPosition( &secondAttached, nullptr );

	environment.SetPredictionCommandNum( 20 );
	if ( toggle )
		toggledStatePassed = constraint->GetConstraintParams( &state ) && !state.isActive && toggledStatePassed;
	Vector rewoundReference, rewoundAttached, rewoundThird;
	reference->GetPosition( &rewoundReference, nullptr );
	attached->GetPosition( &rewoundAttached, nullptr );
	if ( third )
		third->GetPosition( &rewoundThird, nullptr );
	environment.RestorePredictedSimulation();
	Vector replayedReference, replayedAttached;
	reference->GetPosition( &replayedReference, nullptr );
	attached->GetPosition( &replayedAttached, nullptr );
	const bool replayTimePassed = Near( environment.GetSimulationTime(), elapsed, 0.0001f );
	if ( toggle )
	{
		toggledStatePassed = constraint->GetConstraintParams( &state ) && !state.isActive && toggledStatePassed;
		environment.SetPredictionCommandNum( 21 );
		environment.RestorePredictedSimulation();
		toggledStatePassed = constraint->GetConstraintParams( &state ) && !state.isActive && toggledStatePassed;
		Vector disabledReplayReference, disabledReplayAttached;
		reference->GetPosition( &disabledReplayReference, nullptr );
		attached->GetPosition( &disabledReplayAttached, nullptr );
		environment.SetPredictionCommandNum( 22 );
		constraint->Activate();
		toggledStatePassed = constraint->GetConstraintParams( &state ) && state.isActive && toggledStatePassed;
		environment.SetPredictionCommandNum( 21 );
		const bool rewindKeptActive = constraint->GetConstraintParams( &state ) && state.isActive;
		environment.RestorePredictedSimulation();
		const bool replayKeptActive = constraint->GetConstraintParams( &state ) && state.isActive;
		std::printf( "Toggled fixed joint disabled throughout replay %d, reactivated across rewind %d and replay %d; "
			"disabled step X %.4f %.4f, replay %.4f %.4f\n",
			toggledStatePassed, rewindKeptActive, replayKeptActive, secondReference.x, secondAttached.x,
			disabledReplayReference.x, disabledReplayAttached.x );
		toggledStatePassed = toggledStatePassed && rewindKeptActive && replayKeptActive
			&& ( secondAttached.x - secondReference.x ) > 24.4f
			&& Near( disabledReplayReference.x, 0.6f ) && Near( disabledReplayAttached.x, 24.2f )
			&& Near( environment.GetSimulationTime(), elapsed, 0.0001f );
	}
	std::printf( "%s fixed constraint X initial step %.4f %.4f, rewind %.4f %.4f, replay %.4f %.4f\n",
		grouped ? "Grouped" : "Standalone", firstReference.x, firstAttached.x, rewoundReference.x,
		rewoundAttached.x, replayedReference.x, replayedAttached.x );
	constexpr float positionToleranceSquared = 0.015f * 0.015f;
	bool groupedStatePassed = true;
	if ( group )
	{
		Vector replayedThird;
		third->GetPosition( &replayedThird, nullptr );
		groupedStatePassed = !group->IsInErrorState()
			&& ( firstThird - firstReference - Vector( 48, 0, 0 ) ).LengthSqr() <= positionToleranceSquared
			&& ( rewoundThird - Vector( 48, 0, 100 ) ).LengthSqr() <= positionToleranceSquared
			&& ( replayedThird - firstThird ).LengthSqr() <= positionToleranceSquared;
		std::printf( "Grouped third body X initial step %.4f, rewind %.4f, replay %.4f\n",
			firstThird.x, rewoundThird.x, replayedThird.x );
		environment.DestroyConstraint( secondConstraint );
	}
	environment.DestroyConstraint( constraint );
	if ( group )
		environment.DestroyConstraintGroup( group );
	return startedActive && toggledStatePassed && groupedStatePassed && replayTimePassed && firstReference.x > 0.1f
		&& ( firstAttached - firstReference - Vector( 24, 0, 0 ) ).LengthSqr() <= positionToleranceSquared
		&& ( rewoundReference - Vector( 0, 0, 100 ) ).LengthSqr() <= positionToleranceSquared
		&& ( rewoundAttached - Vector( 24, 0, 100 ) ).LengthSqr() <= positionToleranceSquared
		&& ( replayedReference - firstReference ).LengthSqr() <= positionToleranceSquared
		&& ( replayedAttached - firstAttached ).LengthSqr() <= positionToleranceSquared;
}

class BreakableConstraintListener : public IPhysicsConstraintEvent
{
public:
	BreakableConstraintListener( IPhysicsEnvironment &environment, IPhysicsConstraint *expected, bool destroy )
		: m_environment( environment ), m_expected( expected ), m_destroy( destroy )
	{
	}

	void ConstraintBroken( IPhysicsConstraint *constraint ) override
	{
		++count;
		correctConstraint = correctConstraint && constraint == m_expected;
		if ( constraint != m_expected )
			return;
		if ( m_destroy )
		{
			m_expected = nullptr;
			destroyed = true;
			m_environment.DestroyConstraint( constraint );
		}
		else
			constraint->Deactivate();
	}

	int count = 0;
	bool correctConstraint = true;
	bool destroyed = false;

private:
	IPhysicsEnvironment &m_environment;
	IPhysicsConstraint *m_expected;
	bool m_destroy;
};

bool CheckBreakableConstraintReplay( IPhysicsEnvironment &environment, bool destroy )
{
	environment.SetPredicted( true );
	environment.SetSimulationTimestep( 0.01f );
	environment.SetGravity( Vector( 0, 0, 0 ) );
	environment.SetPredictionCommandNum( 50 );
	objectparams_t parameters = {};
	parameters.mass = 10.0f;
	parameters.inertia = 1.0f;
	parameters.pName = "Breakable joint replay probe";
	const QAngle angles( 0, 0, 0 );
	IPhysicsObject *reference = environment.CreateSphereObject( 3, 0, Vector( 0, 0, 100 ), angles, &parameters, false );
	IPhysicsObject *attached = environment.CreateSphereObject( 3, 0, Vector( 24, 0, 100 ), angles, &parameters, false );
	if ( !reference || !attached )
		return false;

	constraint_fixedparams_t fixed;
	fixed.constraint.Defaults();
	fixed.constraint.forceLimit = 1.0f;
	fixed.attachedRefXform.Init( Vector( 1, 0, 0 ), Vector( 0, 1, 0 ), Vector( 0, 0, 1 ), Vector( 24, 0, 0 ) );
	IPhysicsConstraint *constraint = environment.CreateFixedConstraint( reference, attached, nullptr, fixed );
	if ( !constraint )
		return false;

	BreakableConstraintListener listener( environment, constraint, destroy );
	environment.SetConstraintEventHandler( &listener );
	const Vector speed( 400, 0, 0 );
	attached->SetVelocityInstantaneous( &speed, nullptr );
	environment.Simulate( 0.01f );
	constraint_breakableparams_t state = {};
	const int initialCount = listener.count;
	const bool broke = initialCount == 1 && listener.correctConstraint;
	const bool inactiveAfterBreak = listener.destroyed || ( constraint->GetConstraintParams( &state ) && !state.isActive );
	environment.SetPredictionCommandNum( 51 );
	environment.Simulate( 0.01f );
	const float elapsed = environment.GetSimulationTime();

	environment.SetPredictionCommandNum( 50 );
	environment.RestorePredictedSimulation();
	const bool replayKeptBroken = listener.destroyed || ( constraint->GetConstraintParams( &state ) && !state.isActive );
	environment.SetPredictionCommandNum( 51 );
	environment.RestorePredictedSimulation();
	const bool replayTimePassed = Near( environment.GetSimulationTime(), elapsed, 0.0001f );
	const int replayCount = listener.count;

	environment.SetPredictionCommandNum( 52 );
	attached->SetVelocityInstantaneous( &speed, nullptr );
	environment.Simulate( 0.01f );
	Vector referencePosition, attachedPosition;
	reference->GetPosition( &referencePosition, nullptr );
	attached->GetPosition( &attachedPosition, nullptr );
	const bool stillBroken = listener.destroyed || ( constraint->GetConstraintParams( &state ) && !state.isActive );
	const int finalCount = listener.count;
	environment.SetConstraintEventHandler( nullptr );
	if ( !listener.destroyed )
		environment.DestroyConstraint( constraint );
	std::printf( "Breakable fixed joint %s in callback: count %d -> %d -> %d, inactive after replay %d and next step %d\n",
		destroy ? "destroyed" : "deactivated", initialCount, replayCount, finalCount, replayKeptBroken, stillBroken );
	return broke && inactiveAfterBreak && replayKeptBroken && stillBroken && replayTimePassed
		&& replayCount == 1 && finalCount == 1 && listener.correctConstraint && destroy == listener.destroyed
		&& attachedPosition.x - referencePosition.x > 26.0f;
}

bool CheckVelocityReplacementReplay( IPhysicsEnvironment &environment, bool startAsleep )
{
	environment.SetPredicted( true );
	environment.SetSimulationTimestep( 0.01f );
	environment.SetGravity( Vector( 0, 0, 0 ) );
	environment.SetPredictionCommandNum( 40 );
	objectparams_t parameters = {};
	parameters.mass = 10.0f;
	parameters.inertia = 1.0f;
	parameters.pName = "Velocity replacement replay probe";
	IPhysicsObject *object = environment.CreateSphereObject( 3, 0, Vector( 0, 0, 100 ), QAngle( 0, 0, 0 ), &parameters, false );
	if ( !object )
		return false;
	const Vector firstVelocity( 40, 0, 0 ), replacementVelocity( 80, 0, 0 );
	if ( !startAsleep )
		object->SetVelocityInstantaneous( &firstVelocity, nullptr );
	environment.Simulate( 0.01f );
	environment.SetPredictionCommandNum( 41 );
	object->SetVelocityInstantaneous( &replacementVelocity, nullptr );
	environment.Simulate( 0.01f );
	environment.SetPredictionCommandNum( 40 );
	environment.RestorePredictedSimulation();
	Vector firstReplay;
	object->GetPosition( &firstReplay, nullptr );
	environment.SetPredictionCommandNum( 41 );
	environment.RestorePredictedSimulation();
	Vector secondReplay, velocity;
	object->GetPosition( &secondReplay, nullptr );
	object->GetVelocity( &velocity, nullptr );
	std::printf( "Velocity replacement replay from %s X %.4f -> %.4f, velocity %.3f\n",
		startAsleep ? "sleep" : "motion", firstReplay.x, secondReplay.x, velocity.x );
	const float expectedFirstX = startAsleep ? 0.0f : 0.8f;
	return Near( firstReplay.x, expectedFirstX ) && Near( secondReplay.x, 0.8f )
		&& Near( velocity.x, 0.0f );
}

struct ControllerReplayCase
{
	const char *label;
	Vector positionDelta;
	Vector velocityDelta;
	bool refreshTarget;
	bool turn;
	Vector expectedPositionOffset;
	Vector expectedVelocity;
	float replayArrival = 0.1f;
	float gravity = 0.0f;
	float commandTime = 0.01f;
};

bool MeasurePlayerControllerReplay( IPhysicsEnvironment &environment, const ControllerReplayCase &test,
	bool verifyReplay )
{
	environment.SetPredicted( true );
	environment.SetSimulationTimestep( 0.01f );
	environment.SetGravity( Vector( 0, 0, test.gravity ) );
	environment.SetPredictionCommandNum( 30 );

	objectparams_t parameters = {};
	parameters.mass = 85.0f;
	parameters.inertia = 1.0f;
	parameters.pName = "Player controller replay probe";
	const Vector origin( 0, 0, 100 );
	IPhysicsObject *object = environment.CreateSphereObject( 3, 0, origin, QAngle( 0, 0, 0 ), &parameters, false );
	IPredictedPhysicsObject *predicted = object ? object->GetPredictedInterface() : nullptr;
	if ( !predicted )
		return false;
	IPhysicsPlayerController *controller = environment.CreatePlayerController( object );
	if ( !controller )
		return false;

	const Vector speed( 80, 0, 0 );
	controller->Update( Vector( 8, 0, 100 ), speed, 0.1f, false, nullptr );
	environment.Simulate( test.commandTime );
	Vector firstPosition, firstVelocity;
	object->GetPosition( &firstPosition, nullptr );
	controller->GetShadowVelocity( &firstVelocity );
	environment.SetPredictionCommandNum( 31 );
	if ( test.turn )
		controller->Update( Vector( 0, 8, 100 ), Vector( 0, 80, 0 ), 0.1f, false, nullptr );
	else
		controller->Update( Vector( 16, 0, 100 ), speed, 0.1f, false, nullptr );
	environment.Simulate( test.commandTime );
	const float elapsed = environment.GetSimulationTime();

	environment.SetPredictionCommandNum( 30 );
	Vector rewoundPosition;
	object->GetPosition( &rewoundPosition, nullptr );
	predicted->SetErrorDelta_Position( test.positionDelta );
	predicted->SetErrorDelta_Velocity( test.velocityDelta );
	if ( test.refreshTarget )
		controller->Update( Vector( 8, 0, 100 ), speed, test.replayArrival, false, nullptr );
	Vector beforeReplay, velocityBeforeReplay;
	object->GetPosition( &beforeReplay, nullptr );
	controller->GetShadowVelocity( &velocityBeforeReplay );
	environment.RestorePredictedSimulation();
	Vector replayedPosition, replayedVelocity, replayedImpulse;
	object->GetPosition( &replayedPosition, nullptr );
	controller->GetShadowVelocity( &replayedVelocity );
	controller->GetLastImpulse( &replayedImpulse );
	std::printf( "Controller %s: replay position %.4f %.4f %.4f, velocity %.3f %.3f %.3f, impulse %.3f %.3f %.3f\n",
		test.label, replayedPosition.x, replayedPosition.y, replayedPosition.z,
		replayedVelocity.x, replayedVelocity.y, replayedVelocity.z,
		replayedImpulse.x, replayedImpulse.y, replayedImpulse.z );
	environment.DestroyPlayerController( controller );

	constexpr float toleranceSquared = 0.015f * 0.015f;
	const bool baseline = firstPosition.x > 0.1f
		&& Near( firstVelocity.x, speed.x )
		&& ( rewoundPosition - origin ).LengthSqr() <= toleranceSquared
		&& ( beforeReplay - origin - test.positionDelta ).LengthSqr() <= toleranceSquared
		&& ( velocityBeforeReplay - test.velocityDelta ).LengthSqr() <= toleranceSquared
		&& Near( environment.GetSimulationTime(), elapsed, 0.0001f );
	if ( !verifyReplay )
		return baseline;

	const Vector expectedImpulse = test.turn ? Vector( 0, 80, 0 ) : Vector( 64, 0, 0 );
	const bool matchesSteam = ( replayedPosition - origin - test.expectedPositionOffset ).LengthSqr() <= toleranceSquared
		&& ( replayedVelocity - test.expectedVelocity ).LengthSqr() <= 0.05f * 0.05f
		&& ( replayedImpulse - expectedImpulse ).LengthSqr() <= 0.05f * 0.05f;
	if ( !matchesSteam )
		std::printf( "Controller replay differs from Steam for %s\n", test.label );
	return baseline && matchesSteam;
}

bool MeasurePlayerControllerReplays( IPhysics &physics, bool verifyReplay )
{
	const Vector zero( 0, 0, 0 );
	const Vector lateralOffset( 0, 3, 0 );
	const Vector lateralVelocity( 0, 10, 0 );
	// Expected position offsets and velocities captured from the Win32 Steam DLL.
	const ControllerReplayCase cases[] = {
		{ "turn without correction", zero, zero, true, true, zero, zero },
		{ "turn with lateral offset", lateralOffset, zero, true, true,
			Vector( 0.3f, 2.6667f, 0 ), Vector( 30, -33.333f, 0 ) },
		{ "turn with forward offset", Vector( 3, 0, 0 ), zero, true, true, Vector( 3, 0, 0 ), zero },
		{ "turn with lateral velocity", zero, lateralVelocity, true, true,
			Vector( 0.1f, 0, 0 ), Vector( 10, 0, 0 ) },
		{ "turn with both corrections", lateralOffset, lateralVelocity, true, true,
			Vector( 0.4f, 2.6667f, 0 ), Vector( 40, -33.333f, 0 ) },
		{ "turn without refreshing target", lateralOffset, lateralVelocity, false, true, Vector( 0, 0, -100 ), zero },
		{ "straight without correction", zero, zero, true, false,
			Vector( 0.8889f, 0, 0 ), Vector( 88.889f, 0, 0 ) },
		{ "straight with both corrections", lateralOffset, lateralVelocity, true, false,
			Vector( 0.8889f, 2.6667f, 0 ), Vector( 88.889f, -33.333f, 0 ) },
		{ "turn with opposing velocity", lateralOffset, Vector( 0, -50, 0 ), true, true,
			Vector( 0.2f, 2.6667f, 0 ), Vector( 20, -33.333f, 0 ) },
		{ "turn with longer arrival", lateralOffset, lateralVelocity, true, true,
			Vector( 0.25f, 2.8421f, 0 ), Vector( 25, -15.789f, 0 ), 0.2f },
		{ "straight at impulse limit", Vector( 0, 12, 0 ), zero, true, false,
			Vector( 0.8889f, 11.2f, 0 ), Vector( 88.889f, -80, 0 ) },
		{ "straight without refreshing target", lateralOffset, lateralVelocity, false, false,
			Vector( 0, 0, -100 ), zero },
		{ "turn under gravity", zero, Vector( 0, 1, 0 ), true, true,
			Vector( 0.01f, 0, -0.05f ), Vector( 1, 0, -5 ), 0.1f, -600.0f },
		{ "turn with partial final step", lateralOffset, lateralVelocity, true, true,
			Vector( -0.2f, 2.4706f, 0 ), Vector( 40, -35.294f, 0 ), 0.1f, 0, 0.015f },
		{ "straight across two steps", lateralOffset, lateralVelocity, true, false,
			Vector( 1.2f, 2.25f, 0 ), Vector( 100, -37.5f, 0 ), 0.1f, 0, 0.02f },
	};
	bool passed = true;
	for ( const auto &test : cases )
	{
		IPhysicsEnvironment *environment = physics.CreateEnvironment();
		if ( !environment )
			return false;
		passed = MeasurePlayerControllerReplay( *environment, test, verifyReplay ) && passed;
		physics.DestroyEnvironment( environment );
	}
	return passed;
}

bool CheckPlayerContactState( IPhysicsEnvironment &environment, bool staticContact )
{
	constexpr uint16 gameFlag = 0x200;
	environment.SetSimulationTimestep( 0.01f );
	environment.SetGravity( Vector( 0, 0, -600 ) );
	objectparams_t parameters = {};
	parameters.mass = 85.0f;
	parameters.inertia = 1.0f;
	parameters.enableCollisions = true;
	parameters.pName = "Player controller contact probe";
	const QAngle angles( 0, 0, 0 );
	IPhysicsObject *player = environment.CreateSphereObject( 3, 0, Vector( 0, 0, 7 ), angles, &parameters, false );
	parameters.mass = 10000.0f;
	IPhysicsObject *other = environment.CreateSphereObject( 3, 0, Vector( 0, 0, 0 ), angles, &parameters, staticContact );
	if ( !player || !other )
		return false;
	other->EnableGravity( false );
	IPhysicsPlayerController *controller = environment.CreatePlayerController( player );
	if ( !controller )
		return false;
	other->SetGameFlags( gameFlag );
	const uint32 empty = controller->GetContactState( gameFlag );
	const Vector velocity( 0, 0, -40 );
	player->SetVelocityInstantaneous( &velocity, nullptr );
	IPhysicsObject *contact = nullptr;
	for ( int i = 0; i < 10 && !contact; ++i )
	{
		environment.Simulate( 0.01f );
		player->GetContactPoint( nullptr, &contact );
	}
	const uint32 matched = controller->GetContactState( gameFlag );
	const uint32 unfiltered = controller->GetContactState( 0 );
	const uint32 unrelated = controller->GetContactState( gameFlag << 1 );
	bool controlledContactPassed = true;
	if ( !staticContact )
	{
		IPhysicsPlayerController *otherController = environment.CreatePlayerController( other );
		controlledContactPassed = otherController
			&& controller->GetContactState( gameFlag ) == PLAYER_CONTACT_GAMEOBJECT
			&& controller->GetContactState( 0 ) == 0;
		std::printf( "Player-controlled contact matched %u, unfiltered %u\n",
			controller->GetContactState( gameFlag ), controller->GetContactState( 0 ) );
		if ( otherController )
			environment.DestroyPlayerController( otherController );
	}
	environment.DestroyPlayerController( controller );
	std::printf( "%s player contact detected %d, empty %u, matched %u, unfiltered %u, unrelated %u\n",
		staticContact ? "Static" : "Dynamic", contact == other, empty, matched, unfiltered, unrelated );
	const uint32 expected = staticContact ? 0u : PLAYER_CONTACT_PHYSICS | PLAYER_CONTACT_GAMEOBJECT;
	return contact == other && empty == 0 && matched == expected
		&& unfiltered == ( expected & PLAYER_CONTACT_PHYSICS ) && unrelated == unfiltered && controlledContactPassed;
}

// Approach a stationary player at 175 units/s, then hold the two targets
// one hull width apart. Compare the contact tick and settled state at 60 Hz.
bool CheckTwoPlayerContact( IPhysicsEnvironment &environment )
{
	const float dt = 1.0f / 60.0f;
	environment.SetSimulationTimestep( dt );
	environment.SetGravity( Vector( 0, 0, 0 ) );
	objectparams_t parameters = {};
	parameters.mass = 85;
	parameters.inertia = 1;
	parameters.enableCollisions = true;
	parameters.pName = "Two-player contact";
	const QAngle angles( 0, 0, 0 );
	const Vector origin( 0, 0, 100 );
	IPhysicsObject *a = environment.CreateSphereObject( 16, 0, origin, angles, &parameters, false );
	IPhysicsObject *b = environment.CreateSphereObject( 16, 0, Vector( 64, 0, 100 ), angles, &parameters, false );
	if ( !a || !b )
		return false;
	IPhysicsPlayerController *first = environment.CreatePlayerController( a );
	IPhysicsPlayerController *second = environment.CreatePlayerController( b );
	bool passed = first && second;
	const Vector limit( 175, 175, 175 );
	for ( int tick = 0; first && second && tick < 60; ++tick )
	{
		const float x = 64 - ( tick + 1 ) * dt * 175;
		first->Update( origin, limit, dt, false, nullptr );
		second->Update( Vector( x < 32.03125f ? 32.03125f : x, 0, 100 ), limit, dt, false, nullptr );
		environment.Simulate( dt );
		Vector pa, pb;
		a->GetPosition( &pa, nullptr );
		b->GetPosition( &pb, nullptr );
		passed &= pb.x - pa.x >= 32;
		if ( tick == 10 )
		{
			Vector va, vb;
			first->GetShadowVelocity( &va );
			second->GetShadowVelocity( &vb );
			std::printf( "Two-player contact X %.5f %.5f velocity %.3f %.3f time %.8f\n",
				pa.x, pb.x, va.x, vb.x, environment.GetSimulationTime() );
			passed &= Near( environment.GetSimulationTime(), 0.2f, 0.000001f )
				&& Near( pa.x, -0.13052f, 0.002f ) && Near( pb.x, 32.1618f, 0.002f )
				&& Near( va.x, -100.373f, 0.05f ) && Near( vb.x, -67.752f, 0.05f );
		}
		if ( tick == 59 )
			passed &= Near( pa.x, -0.17266f ) && Near( pb.x, 32.2039f );
	}
	if ( first )
		environment.DestroyPlayerController( first );
	if ( second )
		environment.DestroyPlayerController( second );
	return passed;
}

bool CheckDeferredCollisionCleanup( IPhysicsEnvironment &environment, IPhysicsCollision &collision )
{
	CPhysConvex *convex = collision.BBoxToConvex( Vector( -8, -8, -8 ), Vector( 8, 8, 8 ) );
	CPhysCollide *model = convex ? collision.ConvertConvexToCollide( &convex, 1 ) : nullptr;
	if ( !model )
		return false;

	objectparams_t parameters = {};
	parameters.mass = 10.0f;
	parameters.inertia = 1.0f;
	parameters.pName = "Deferred cleanup probe";
	IPhysicsObject *object = environment.CreatePolyObject( model, 0, Vector( 0, 0, 100 ), QAngle( 0, 0, 0 ), &parameters );
	if ( !object )
	{
		collision.DestroyCollide( model );
		return false;
	}

	const bool inUse = object->GetCollide() == model;
	environment.EnableDeleteQueue( true );
	environment.DestroyObject( object );
	environment.DestroyCollideOnDeadObjectFlush( model );
	environment.CleanupDeleteList();
	int count = -1;
	environment.GetObjectList( &count );
	std::printf( "Deferred collision cleanup %d\n", inUse && count == 0 );
	return inUse && count == 0;
}
}

int main( int argc, char **argv )
{
	const bool verifyReplay = argc == 2 && !std::strcmp( argv[1], "--verify-controller-replay" );
	if ( argc != 1 && !verifyReplay )
		return 1;
	SetErrorMode( SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX );
	std::setvbuf( stdout, nullptr, _IONBF, 0 );
	HMODULE module = LoadLibraryExW( L"vphysics.dll", nullptr,
		LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32 );
	if ( !module )
		return 1;
	auto factory = reinterpret_cast<CreateInterfaceFn>( GetProcAddress( module, "CreateInterface" ) );
	auto *physics = factory ? static_cast<IPhysics *>( factory( VPHYSICS_INTERFACE_VERSION, nullptr ) ) : nullptr;
	auto *collision = factory ? static_cast<IPhysicsCollision *>( factory( "VPhysicsCollision007", nullptr ) ) : nullptr;
	auto *surfaces = factory ? static_cast<IPhysicsSurfaceProps *>( factory( VPHYSICS_SURFACEPROPS_INTERFACE_VERSION, nullptr ) ) : nullptr;
	if ( !physics || !collision || !surfaces )
		return 2;
	surfaces->ParseSurfaceData( "portal-prediction-probe.txt", "default { friction 0.5 elasticity 0 }" );
	IPhysicsEnvironment *predicted = physics->CreateEnvironment();
	IPhysicsEnvironment *cleanup = physics->CreateEnvironment();
	IPhysicsEnvironment *constrained = physics->CreateEnvironment();
	IPhysicsEnvironment *toggledConstraint = physics->CreateEnvironment();
	IPhysicsEnvironment *groupedConstraint = physics->CreateEnvironment();
	IPhysicsEnvironment *breakableConstraint = physics->CreateEnvironment();
	IPhysicsEnvironment *destroyedConstraint = physics->CreateEnvironment();
	IPhysicsEnvironment *velocityReplacement = physics->CreateEnvironment();
	IPhysicsEnvironment *sleepingReplacement = physics->CreateEnvironment();
	IPhysicsEnvironment *dynamicContact = physics->CreateEnvironment();
	IPhysicsEnvironment *staticContact = physics->CreateEnvironment();
	if ( !predicted || !cleanup || !constrained || !toggledConstraint || !groupedConstraint || !breakableConstraint || !destroyedConstraint
		|| !velocityReplacement || !sleepingReplacement
		|| !dynamicContact || !staticContact )
		return 3;
	const bool predictionPassed = CheckPrediction( *predicted );
	const bool cleanupPassed = CheckDeferredCollisionCleanup( *cleanup, *collision );
	const bool constraintPassed = CheckFixedConstraintReplay( *constrained, false );
	const bool toggledConstraintPassed = CheckFixedConstraintReplay( *toggledConstraint, true );
	const bool groupedConstraintPassed = CheckFixedConstraintReplay( *groupedConstraint, false, true );
	const bool breakableConstraintPassed = CheckBreakableConstraintReplay( *breakableConstraint, false );
	const bool destroyedConstraintPassed = CheckBreakableConstraintReplay( *destroyedConstraint, true );
	const bool replacementPassed = CheckVelocityReplacementReplay( *velocityReplacement, false );
	const bool wakePassed = CheckVelocityReplacementReplay( *sleepingReplacement, true );
	const bool controllerPassed = MeasurePlayerControllerReplays( *physics, verifyReplay );
	const bool dynamicContactPassed = CheckPlayerContactState( *dynamicContact, false );
	const bool staticContactPassed = CheckPlayerContactState( *staticContact, true );
	IPhysicsEnvironment *pair = physics->CreateEnvironment();
	const bool pairPassed = pair && CheckTwoPlayerContact( *pair );
	if ( pair )
		physics->DestroyEnvironment( pair );
	physics->DestroyEnvironment( staticContact );
	physics->DestroyEnvironment( dynamicContact );
	physics->DestroyEnvironment( constrained );
	physics->DestroyEnvironment( toggledConstraint );
	physics->DestroyEnvironment( groupedConstraint );
	physics->DestroyEnvironment( breakableConstraint );
	physics->DestroyEnvironment( destroyedConstraint );
	physics->DestroyEnvironment( velocityReplacement );
	physics->DestroyEnvironment( sleepingReplacement );
	physics->DestroyEnvironment( cleanup );
	physics->DestroyEnvironment( predicted );
	FreeLibrary( module );
	return predictionPassed && cleanupPassed && constraintPassed && toggledConstraintPassed && replacementPassed && wakePassed && controllerPassed
		&& groupedConstraintPassed && breakableConstraintPassed && destroyedConstraintPassed
		&& dynamicContactPassed && staticContactPassed && pairPassed ? 0 : 4;
}

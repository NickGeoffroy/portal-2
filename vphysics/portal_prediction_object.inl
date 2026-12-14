// Included by the isolated wrapper's physics_object.cpp.
#include "portal_prediction_controller.h"

struct PortalPredictionState
{
	Vector position;
	QAngle angles;
	Vector velocity;
	AngularImpulse angularVelocity;
	bool asleep;
};

struct PortalPredictionFrame
{
	int command;
	PortalPredictionState start;
	PortalPredictionState before;
	PortalPredictionState after;
	float duration;
	float commandTime;
	int controllerSteps;
	float controllerTimestep;
	bool started;
	bool simulated;
};

struct PortalObjectPrediction
{
	CUtlVector<PortalPredictionFrame> frames;
	Vector velocityCorrection = Vector( 0, 0, 0 );
	int correctionCommand = -1;
	PortalControllerReplay controller;

	PortalPredictionFrame *Find( int command )
	{
		for ( int i = frames.Count() - 1; i >= 0; --i )
		{
			if ( frames[i].command == command )
				return &frames[i];
		}
		return nullptr;
	}
};

void CPhysicsObject::InitializePortalPrediction()
{
	const CPhysicsEnvironment *environment = GetVPhysicsEnvironment();
	if ( environment->IsPredicted() )
	{
		m_portalPrediction = new PortalObjectPrediction;
		SelectPortalPredictionCommand( environment->GetPredictionCommandNum(), false );
	}
}

void CPhysicsObject::ClearPortalPrediction()
{
	delete m_portalPrediction;
	m_portalPrediction = nullptr;
}

PortalPredictionState CPhysicsObject::CapturePortalPredictionState() const
{
	PortalPredictionState state;
	GetPosition( &state.position, &state.angles );
	GetVelocity( &state.velocity, &state.angularVelocity );
	state.asleep = IsAsleep();
	return state;
}

void CPhysicsObject::ApplyPortalPredictionState( const PortalPredictionState &state )
{
	// A teleport tears down and rebuilds collision contacts. Updating velocity
	// or sleep state alone does not require moving the object.
	Vector position;
	QAngle angles;
	GetPosition( &position, &angles );
	if ( position != state.position || angles != state.angles )
		SetPosition( state.position, state.angles, true );
	if ( !IsStatic() )
	{
		if ( state.asleep )
			Sleep();
		else
			WakeNow();
	}
	// Writing the core velocities keeps a correction on a sleeping object from waking it.
	IVP_Core *core = m_pObject->get_core();
	ConvertPositionToIVP( state.velocity, core->speed );
	ConvertAngularImpulseToIVP( state.angularVelocity, core->rot_speed );
	core->speed_change.set_to_zero();
	core->rot_speed_change.set_to_zero();
}

void CPhysicsObject::SelectPortalPredictionCommand( int command, bool rewind )
{
	if ( !m_portalPrediction || command < 0 )
		return;
	m_portalPrediction->controller = PortalControllerReplay();
	PortalPredictionFrame *frame = m_portalPrediction->Find( command );
	if ( frame )
	{
		if ( rewind )
		{
			m_portalPrediction->velocityCorrection.Init();
			ApplyPortalPredictionState( frame->start );
		}
		return;
	}
	PortalPredictionFrame next = {};
	next.command = command;
	next.start = CapturePortalPredictionState();
	m_portalPrediction->frames.AddToTail( next );
}

void CPhysicsObject::RecordPortalControllerStep( float timestep )
{
	if ( !m_portalPrediction )
		return;
	PortalPredictionFrame *frame = m_portalPrediction->Find( GetVPhysicsEnvironment()->GetPredictionCommandNum() );
	if ( frame && frame->started )
	{
		++frame->controllerSteps;
		frame->controllerTimestep = timestep;
	}
}

bool CPhysicsObject::SetPortalReplayTarget( const Vector &position, const Vector &velocity, float arrival )
{
	if ( !m_portalPrediction )
		return false;
	const PortalPredictionFrame *frame = m_portalPrediction->Find( GetVPhysicsEnvironment()->GetPredictionCommandNum() );
	if ( !frame || !frame->simulated || !frame->controllerSteps )
		return false;
	// A replay update must leave the live controller's limits and impulse intact.
	PortalControllerReplay &controller = m_portalPrediction->controller;
	controller.target = position;
	controller.arrival = MAX( 0.0f, arrival );
	controller.enabled = velocity.LengthSqr() > 0.1f;
	controller.refreshed = true;
	return true;
}

void CPhysicsObject::BeginPortalPredictionStep( int command )
{
	if ( !m_portalPrediction )
		return;
	SelectPortalPredictionCommand( command, false );
	PortalPredictionFrame *frame = m_portalPrediction->Find( command );
	if ( frame && !frame->started )
	{
		frame->before = CapturePortalPredictionState();
		frame->started = true;
	}
	m_portalPrediction->velocityCorrection.Init();
}

void CPhysicsObject::EndPortalPredictionStep( int command, float duration, float commandTime )
{
	if ( !m_portalPrediction )
		return;
	PortalPredictionFrame *frame = m_portalPrediction->Find( command );
	if ( frame && frame->started )
	{
		frame->after = CapturePortalPredictionState();
		frame->duration += duration;
		frame->commandTime += commandTime;
		frame->simulated = true;
	}
}

void CPhysicsObject::RestorePortalPredictionStep( int command )
{
	if ( !m_portalPrediction )
		return;
	const PortalPredictionFrame *frame = m_portalPrediction->Find( command );
	if ( !frame || !frame->simulated )
		return;

	PortalPredictionState state = CapturePortalPredictionState();
	if ( frame->controllerSteps && ( GetCallbackFlags() & CALLBACK_IS_PLAYER_CONTROLLER ) )
	{
		IPhysicsPlayerController *controller = GetVPhysicsEnvironment()->FindPlayerController( this );
		if ( controller )
		{
			Vector gravity( 0, 0, 0 );
			if ( IsGravityEnabled() )
			{
				if ( m_useAlternateGravity )
					GetVPhysicsEnvironment()->GetAlternateGravity( &gravity );
				else
					GetVPhysicsEnvironment()->GetGravity( &gravity );
			}
			// A variable-length command can span several IVP steps. Replace
			// their recorded travel with one command's worth of replay motion.
			m_portalPrediction->controller.Restore( controller, state.position, state.velocity,
				gravity, frame->commandTime, frame->controllerSteps );
			if ( frame->commandTime != frame->controllerTimestep )
			{
				const float previousSteps = ( frame->controllerSteps - 1 ) * frame->controllerTimestep;
				state.position -= frame->after.velocity * previousSteps;
			}
			state.asleep = frame->after.asleep;
			m_portalPrediction->velocityCorrection.Init();
			ApplyPortalPredictionState( state );
			return;
		}
	}
	Vector replayVelocity = state.velocity;
	if ( m_portalPrediction->correctionCommand == command )
		replayVelocity -= m_portalPrediction->velocityCorrection;
	// A wake-up contributes the first movement of a sleeping body. For an
	// already-active body, remove the velocity used by the original step
	// so a replacement velocity issued before that step isn't applied again.
	const Vector &recordedVelocity = frame->start.asleep ? frame->start.velocity : frame->before.velocity;
	state.position += frame->after.position - frame->before.position
		+ ( replayVelocity - recordedVelocity ) * frame->duration;
	m_portalPrediction->velocityCorrection.Init();
	state.velocity += frame->after.velocity - frame->before.velocity;
	state.angularVelocity = frame->after.angularVelocity;
	Quaternion before, after, inverse, delta, current, rotated;
	AngleQuaternion( frame->before.angles, before );
	AngleQuaternion( frame->after.angles, after );
	QuaternionInvert( before, inverse );
	QuaternionMult( after, inverse, delta );
	AngleQuaternion( state.angles, current );
	QuaternionMult( delta, current, rotated );
	QuaternionAngles( rotated, state.angles );
	state.asleep = frame->after.asleep;
	ApplyPortalPredictionState( state );
}

void CPhysicsObject::DiscardPortalPredictionCommands( int command )
{
	if ( !m_portalPrediction )
		return;
	auto &frames = m_portalPrediction->frames;
	int predecessor = -1;
	for ( int i = 0; i < frames.Count(); ++i )
	{
		const int previous = frames[i].command;
		if ( previous < command && previous > predecessor )
			predecessor = previous;
	}
	for ( int i = frames.Count() - 1; i >= 0; --i )
	{
		if ( frames[i].command < predecessor )
			frames.FastRemove( i );
	}
}

void CPhysicsObject::SetErrorDelta_Position( const Vector &delta )
{
	if ( m_portalPrediction )
	{
		PortalPredictionState state = CapturePortalPredictionState();
		state.position += delta;
		ApplyPortalPredictionState( state );
	}
}

void CPhysicsObject::SetErrorDelta_Velocity( const Vector &delta )
{
	if ( m_portalPrediction )
	{
		PortalPredictionState state = CapturePortalPredictionState();
		state.velocity += delta;
		const int command = GetVPhysicsEnvironment()->GetPredictionCommandNum();
		if ( m_portalPrediction->correctionCommand != command )
		{
			m_portalPrediction->velocityCorrection.Init();
			m_portalPrediction->correctionCommand = command;
		}
		m_portalPrediction->velocityCorrection += delta;
		ApplyPortalPredictionState( state );
	}
}

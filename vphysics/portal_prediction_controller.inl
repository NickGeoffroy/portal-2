// Included by the isolated wrapper's physics_shadow.cpp.
#include "portal_prediction_controller.h"

void PortalControllerReplay::Restore( IPhysicsPlayerController *controller, Vector &position, Vector &velocity,
	const Vector &gravity, float timestep, int steps ) const
{
	const auto *player = static_cast<CPlayerController *>( controller );
	float remaining = refreshed ? arrival : player->m_secondsToArrival;
	const bool active = refreshed ? enabled : player->m_enable;

	// Recompute the impulses against the corrected position. Only the final
	// velocity advances the replay position. Never step the live IVP world.
	IVP_U_Float_Point speed, impulse, gravityStep;
	ConvertPositionToIVP( velocity, speed );
	ConvertPositionToIVP( gravity * timestep, gravityStep );
	IVP_U_Float_Point limit = player->m_maxSpeed;
	if ( !refreshed )
	{
		const float length = player->m_lastImpulse.real_length();
		limit.set( length, length, length );
	}
	for ( int step = 0; step < steps; ++step )
	{
		if ( step )
			speed.add( &gravityStep );
		if ( !active )
			continue;
		IVP_U_Float_Point delta;
		ConvertPositionToIVP( target - position, delta );
		if ( delta.quad_length() > player->m_maxDeltaPosition * player->m_maxDeltaPosition )
		{
			position = target;
			continue;
		}
		ComputeController( speed, delta, limit, 1.0f / MAX( timestep, remaining ), player->m_dampFactor, &impulse );
		if ( !step && refreshed )
		{
			const float length = impulse.real_length();
			limit.set( length, length, length );
		}
		remaining -= timestep;
	}
	ConvertPositionToHL( speed, velocity );
	position += velocity * timestep;
}

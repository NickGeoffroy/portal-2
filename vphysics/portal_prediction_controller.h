#pragma once

// Inputs supplied by the game for the current replay only.
struct PortalControllerReplay
{
	Vector target = Vector( 0, 0, 0 );
	float arrival = 0;
	bool refreshed = false;
	bool enabled = false;

	void Restore( IPhysicsPlayerController *controller, Vector &position, Vector &velocity,
		const Vector &gravity, float timestep, int steps ) const;
};

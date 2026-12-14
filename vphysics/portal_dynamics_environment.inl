// Included by the isolated wrapper's physics_environment.cpp.

void CPhysicsEnvironment::SetAlternateGravity( const Vector &gravity )
{
	m_hasAlternateGravity = true;
	IVP_U_Point converted;
	ConvertPositionToIVP( gravity, converted );
	m_pAlternateGravity->set_standard_gravity( &converted );
}

void CPhysicsEnvironment::GetAlternateGravity( Vector *gravity ) const
{
	if ( !m_hasAlternateGravity )
	{
		GetGravity( gravity );
		return;
	}
	ConvertPositionToHL( m_pAlternateGravity->grav_vec, *gravity );
}

float CPhysicsEnvironment::GetDeltaFrameTime( int maxTicks ) const
{
	const double untilNextFrame = m_pPhysEnv->get_next_PSI_time() - m_pPhysEnv->get_current_time();
	return static_cast<float>( untilNextFrame + maxTicks * m_pPhysEnv->get_delta_PSI_time() );
}

void CPhysicsEnvironment::ForceObjectsToSleep( IPhysicsObject **objects, int count )
{
	for ( int i = 0; i < count; ++i )
	{
		if ( objects[i] && !objects[i]->IsStatic() )
			objects[i]->Sleep();
	}
}

#ifdef PORTAL_PREDICTION_BUILD
void CPhysicsEnvironment::SetPredicted( bool enabled )
{
	if ( m_objects.Count() || m_deadObjects.Count() || m_fluids.Count() || m_playerControllers.Count() )
		return;
	m_portalPredicted = enabled;
}

void CPhysicsEnvironment::SetPredictionCommandNum( int command )
{
	if ( !m_portalPredicted )
		return;
	// Several render frames can replay the same unacknowledged command.
	const bool rewind = command <= m_portalCommand;
	m_portalCommand = command;
	FOR_EACH_VEC( m_objects, i )
		static_cast<CPhysicsObject *>( m_objects[i] )->SelectPortalPredictionCommand( command, rewind );
}

void CPhysicsEnvironment::DoneReferencingPreviousCommands( int command )
{
	if ( !m_portalPredicted )
		return;
	FOR_EACH_VEC( m_objects, i )
		static_cast<CPhysicsObject *>( m_objects[i] )->DiscardPortalPredictionCommands( command );
}

void CPhysicsEnvironment::RestorePredictedSimulation()
{
	if ( !m_portalPredicted )
		return;
	FOR_EACH_VEC( m_objects, i )
		static_cast<CPhysicsObject *>( m_objects[i] )->RestorePortalPredictionStep( m_portalCommand );
}

void CPhysicsEnvironment::DestroyCollideOnDeadObjectFlush( CPhysCollide *collide )
{
	if ( !collide )
		return;
	FOR_EACH_VEC( m_deadObjects, i )
	{
		if ( m_deadObjects[i]->GetCollide() == collide )
		{
			if ( !m_portalDeadCollides.HasElement( collide ) )
				m_portalDeadCollides.AddToTail( collide );
			return;
		}
	}
	physcollision->DestroyCollide( collide );
}
#endif

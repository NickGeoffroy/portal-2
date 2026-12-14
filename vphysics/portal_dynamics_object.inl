// Included by the isolated wrapper's physics_object.cpp.

void CPhysicsObject::SetSphereRadius( float radius )
{
	if ( m_collideType != COLLIDE_BALL || !IsFinite( radius ) || radius < 0 )
		return;

	m_pObject->set_extra_radius( ConvertDistanceToIVP( radius ) );
	if ( IsCollisionEnabled() )
		RecheckContactPoints( true );
}

IVP_Controller *CPhysicsObject::GetObjectGravityController() const
{
	if ( m_useAlternateGravity )
		return GetVPhysicsEnvironment()->GetAlternateGravityController();
	return m_pObject->get_environment()->get_gravity_controller();
}

void CPhysicsObject::SetUseAlternateGravity( bool enabled )
{
	if ( IsStatic() || enabled == m_useAlternateGravity )
		return;

	const bool gravityEnabled = IsGravityEnabled();
	if ( gravityEnabled )
		EnableGravity( false );
	m_useAlternateGravity = enabled;
	if ( gravityEnabled )
		EnableGravity( true );
}

void CPhysicsObject::SyncWith( IPhysicsObject *other )
{
	const bool collisions = other->IsCollisionEnabled();
	const bool gravity = other->IsGravityEnabled();
	const bool drag = other->IsDragEnabled();
	const bool motion = other->IsMotionEnabled();
	if ( IsCollisionEnabled() == collisions && IsGravityEnabled() == gravity
		&& IsDragEnabled() == drag && IsMotionEnabled() == motion )
		return;

	EnableCollisions( collisions );
	EnableGravity( gravity );
	EnableDrag( drag );
	EnableMotion( motion );
}

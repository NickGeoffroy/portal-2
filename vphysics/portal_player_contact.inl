// Included by the isolated wrapper's physics_shadow.cpp.

uint32 CPlayerController::GetContactState( uint16 gameFlags )
{
	IVP_Real_Object *player = m_pObject->GetObject();
	if ( !player->flags.collision_detection_enabled )
		return 0;

	uint32 state = 0;
	extern IVP_Real_Object *GetOppositeSynapseObject( IVP_Synapse_Friction *friction );
	for ( IVP_Synapse_Friction *contact = player->get_first_friction_synapse(); contact;
		contact = contact->get_next() )
	{
		IVP_Real_Object *other = GetOppositeSynapseObject( contact );
		if ( !other->flags.collision_detection_enabled || other->get_core()->physical_unmoveable
			|| other->get_core()->pinned )
			continue;
		const CPhysicsObject *object = static_cast<CPhysicsObject *>( other->client_data );
		if ( !object )
			continue;
		if ( !object->IsControlledByGame() )
			state |= PLAYER_CONTACT_PHYSICS;
		if ( object->GetGameFlags() & gameFlags )
			state |= PLAYER_CONTACT_GAMEOBJECT;
	}
	return state;
}

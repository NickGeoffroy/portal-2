// Included by the isolated wrapper's vcollide_parse.cpp.

IVPhysicsKeyParser *CreateVPhysicsKeyParser( const char *keyData, bool readContents )
{
	return new CVPhysicsParse( keyData, readContents );
}

void CVPhysicsParse::ParseCollisionRules( ragdollcollisionrules_t *rules, IVPhysicsKeyHandler *handler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		if ( !Q_stricmp( key, "selfcollisions" ) )
		{
			// Text uses the key as a flag. Packed descriptors store the value.
			rules->bSelfCollisions = m_packedText.empty() ? 0 : atoi( value );
		}
		else if ( !Q_stricmp( key, "collisionpair" ) )
		{
			if ( rules->bSelfCollisions && rules->pCollisionSet )
			{
				char *firstEnd;
				const long first = strtol( value, &firstEnd, 10 );
				const char *separator = firstEnd + strspn( firstEnd, " \t\r\n" );
				if ( firstEnd != value && *separator == ',' )
				{
					char *secondEnd;
					const long second = strtol( separator + 1, &secondEnd, 10 );
					// The Win32 collision set has 32 slots.
					if ( secondEnd != separator + 1 && first >= 0 && first < 32 && second >= 0 && second < 32 )
						rules->pCollisionSet->EnableCollisions( static_cast<int>( first ), static_cast<int>( second ) );
				}
			}
		}
		else if ( handler )
		{
			handler->ParseKeyValue( rules, key, value );
		}
	}
}

void CVPhysicsParse::ParseRagdollAnimatedFriction( ragdollanimatedfriction_t *friction, IVPhysicsKeyHandler *handler )
{
	if ( handler )
		handler->SetDefaults( friction );
	else
		*friction = {};

	static const struct
	{
		const char *key;
		float ragdollanimatedfriction_t::*field;
	} fields[] = {
		{ "animfrictionmin", &ragdollanimatedfriction_t::minFriction },
		{ "animfrictionmax", &ragdollanimatedfriction_t::maxFriction },
		{ "animfrictiontimein", &ragdollanimatedfriction_t::timeIn },
		{ "animfrictiontimeout", &ragdollanimatedfriction_t::timeOut },
		{ "animfrictiontimehold", &ragdollanimatedfriction_t::timeHold },
	};

	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		float ragdollanimatedfriction_t::*field = nullptr;
		for ( const auto &entry : fields )
		{
			if ( !Q_stricmp( key, entry.key ) )
			{
				field = entry.field;
				break;
			}
		}
		if ( field )
			friction->*field = static_cast<float>( atof( value ) );
		else if ( handler )
			handler->ParseKeyValue( friction, key, value );
	}
}

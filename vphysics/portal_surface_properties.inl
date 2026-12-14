// Included by the isolated wrapper's physics_material.cpp.

bool CPhysicsSurfaceProps::ParsePortalProperty( surfacedata_t &data, const char *key, const char *value )
{
	if ( !Q_stricmp( key, "highPitchOcclusion" ) )
		data.audio.highPitchOcclusion = atof( value );
	else if ( !Q_stricmp( key, "midPitchOcclusion" ) )
		data.audio.midPitchOcclusion = atof( value );
	else if ( !Q_stricmp( key, "lowPitchOcclusion" ) )
		data.audio.lowPitchOcclusion = atof( value );
	else if ( !Q_stricmp( key, "penetrationmodifier" ) )
		data.game.penetrationModifier = atof( value );
	else if ( !Q_stricmp( key, "damagemodifier" ) )
		data.game.damageModifier = atof( value );
	else if ( !Q_stricmp( key, "hidetargetid" ) )
		data.game.hideTargetID = atoi( value );
	else if ( !Q_stricmp( key, "damageLossPercentPerPenetration" ) )
		data.game.damageLossPercentPerPenetration = atof( value );
	else if ( !Q_stricmp( key, "walkLeft" ) )
		data.sounds.walkStepLeft = m_strings.AddString( value );
	else if ( !Q_stricmp( key, "walkRight" ) )
		data.sounds.walkStepRight = m_strings.AddString( value );
	else if ( !Q_stricmp( key, "runLeft" ) )
		data.sounds.runStepLeft = m_strings.AddString( value );
	else if ( !Q_stricmp( key, "runRight" ) )
		data.sounds.runStepRight = m_strings.AddString( value );
	else
		return false;
	return true;
}

ISaveRestoreOps *CPhysicsSurfaceProps::GetMaterialIndexDataOps() const
{
	return MaterialIndexDataOps();
}

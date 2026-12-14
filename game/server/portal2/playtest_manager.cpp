//============ Copyright (c) Valve Corporation, All rights reserved. ============
//
//===============================================================================

#include "cbase.h"
#include "cdll_int.h"
#include "init_factory.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// The local client has no DT_PlaytestManager or Workshop demo uploader.
// Keep the map I/O server-only and restrict recording to the local host.
static ConVar sv_record_playtest( "sv_record_playtest", "0", FCVAR_NOT_CONNECTED | FCVAR_DONTRECORD,
	"Record the next local Puzzle Maker playtest. Set before loading the chamber." );

class CPlaytestManager : public CLogicalEntity
{
	DECLARE_CLASS( CPlaytestManager, CLogicalEntity );
	DECLARE_DATADESC();

public:
	CPlaytestManager() : m_bActiveRecording( false ) {}

	virtual void UpdateOnRemove();
	void InputStartRecording( inputdata_t &inputdata );
	void InputStopRecording( inputdata_t &inputdata );

private:
	void StopRecording();

	// Demo ownership belongs to the running session, never to a saved game.
	bool m_bActiveRecording;
};

LINK_ENTITY_TO_CLASS( playtest_manager, CPlaytestManager );

BEGIN_DATADESC( CPlaytestManager )
	DEFINE_INPUTFUNC( FIELD_VOID, "StartRecording", InputStartRecording ),
	DEFINE_INPUTFUNC( FIELD_VOID, "StopRecording", InputStopRecording ),
	DEFINE_INPUTFUNC( FIELD_VOID, "StopRecordingAbrupt", InputStopRecording ),
END_DATADESC()

void CPlaytestManager::InputStartRecording( inputdata_t &inputdata )
{
	if ( !sv_record_playtest.GetBool() || m_bActiveRecording || engine->IsDedicatedServer() )
		return;

	CBasePlayer *pHost = UTIL_GetLocalPlayerOrListenServerHost();
	if ( !pHost || !pHost->edict() )
		return;

	// Leave any demo the user started manually alone.
	factorylist_t factories;
	FactoryList_Retrieve( factories );
	IVEngineClient *pClient = static_cast<IVEngineClient *>( factories.engineFactory( VENGINE_CLIENT_INTERFACE_VERSION, NULL ) );
	if ( !pClient || pClient->IsPlayingDemo() || pClient->IsRecordingDemo() )
		return;

	// Use a generated name, never map or entity text in a console command.
	struct tm time;
	Plat_GetLocalTime( &time );
	char command[128];
	V_snprintf( command, sizeof( command ), "record playtest_%04d_%02d_%02d__%02d_%02d_%02d incremental\n",
		time.tm_year + 1900, time.tm_mon + 1, time.tm_mday, time.tm_hour, time.tm_min, time.tm_sec );
	engine->ServerCommand( command );
	m_bActiveRecording = true;
	sv_record_playtest.SetValue( false );

	// Preview exits bypass the published chamber's end relay. Finish before
	// restart_level resets the tick counter used for the demo duration.
	if ( NameMatches( "@playtest" ) )
	{
		CBaseEntity *pExit = gEntList.FindEntityByName( NULL, "@preview_restart_trigger" );
		CBaseEntityOutput *pTrigger = pExit ? pExit->FindNamedOutput( "OnTrigger" ) : NULL;
		if ( pTrigger )
			pTrigger->ParseEventAction( "@playtest,StopRecording,,0,1" );
	}
}

void CPlaytestManager::UpdateOnRemove()
{
	// Also stop on a map change that bypasses the exit trigger.
	StopRecording();
	BaseClass::UpdateOnRemove();
}

void CPlaytestManager::InputStopRecording( inputdata_t &inputdata )
{
	StopRecording();
}

void CPlaytestManager::StopRecording()
{
	if ( !m_bActiveRecording )
		return;

	m_bActiveRecording = false;
	// The host edict may already have been removed during level shutdown.
	engine->ServerCommand( "stop\n" );
}

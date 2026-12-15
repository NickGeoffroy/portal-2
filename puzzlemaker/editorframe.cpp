#include "editorclient.h"
#include "itemVMFExport.h"
#include "cdll_int.h"
#include "globalvars_base.h"
#include "igameevents.h"
#include "interfaces/interfaces.h"
#include "tier1/convar.h"
#include "vgui/Cursor.h"
#include "vgui/ISurface.h"

extern CGlobalVarsBase *gpGlobals;
extern IVEngineClient *engine;
extern IGameEventManager2 *gameeventmanager;

void CPuzzleMaker::EnableMatQueueMode( bool enable )
{
	static ConVarRef mode( "mat_queue_mode", false );
	if ( enable )
	{
		mode.SetValue( m_savedQueueMode );
		m_savedQueueMode = INT_MAX;
	}
	else
	{
		m_savedQueueMode = mode.GetInt();
		mode.SetValue( 0 );
	}
}

bool CPuzzleMaker::FrameUpdate( bool immediate )
{
	static_assert( offsetof( CPuzzleMaker, m_zoomRatio ) == 0x0c &&
		offsetof( CPuzzleMaker, m_lastFrame ) == 0x14 &&
		offsetof( CPuzzleMaker, m_savedForceUser ) == 0x1c &&
		offsetof( CPuzzleMaker, m_savedQueueMode ) == 0x8c, "Win32 frame state" );

	if ( !m_levelReady )
		return false;
	if ( m_lastFrame == gpGlobals->framecount )
		return IsVisible_Internal();
	m_lastFrame = gpGlobals->framecount;

	const float before = m_visibility;
	const float step = immediate ? 1.0f : gpGlobals->absoluteframetime / 0.4f;
	m_visibility = clamp( before + ( m_visible ? step : -step ), 0.0f, 1.0f );
	const float t = m_visibility;
	const float minZoom = 0.5f;
	m_zoomRatio = minZoom + ( 3.0f - 2.0f * t ) * ( t * t ) * ( 1.0f - minZoom );
	m_window->m_pViewport->SetZoomScale( m_zoomRatio );
	m_zoomRatio /= minZoom;

	// Pause and single-thread materials for the entire fade. Input belongs
	// to the editor only while it is fully open.
	const auto opening = [&]() { return before == 0 && m_visibility > 0; };
	const auto hidden = [&]() { return before > 0 && m_visibility == 0; };
	const auto closing = [&]() { return before == 1 && m_visibility < 1; };
	if ( opening() )
		ClientCmd( "setpause nomsg" );
	else if ( hidden() )
		ClientCmd( "unpause nomsg" );

	if ( opening() )
		EnableMatQueueMode( false );
	else if ( hidden() )
		EnableMatQueueMode( true );

	if ( before < 1 && m_visibility == 1 )
		EnableInput( true );
	else if ( closing() )
		EnableInput( false );
	if ( opening() || closing() )
		m_renderWorld = true;

	ConVarRef forceUser( "in_forceuser" );
	if ( opening() )
	{
		m_savedForceUser = forceUser.GetInt();
		forceUser.SetValue( 0 );
	}
	else if ( closing() && GetActive() && IsInCoopSession() )
		forceUser.SetValue( m_savedForceUser );

	if ( GetActive() && ( hidden() || opening() ) )
	{
		const bool preview = hidden();
		if ( IsInCoopSession() )
		{
			const char *name = preview ? "puzzlemaker_fully_hidden" : "puzzlemaker_showing";
			if ( IGameEvent *event = gameeventmanager->CreateEvent( name ) )
				gameeventmanager->FireEventClientSide( event );
		}
		if ( preview )
		{
			m_previewing = true;
			engine->ExecuteClientCmd( "cl_puzzlemaker_start_previewing" );
		}
		else if ( m_previewing )
			engine->ExecuteClientCmd( "cl_puzzlemaker_start_editing" );
	}

	UpdateQProcesses();
	UpdateSaveAsync();
	if ( !IsVisible_Internal() )
		return false;

	DoAutosave();
	ProcessQtEventQueue();
	CGLStateScope scope;
	m_window->UpdateMainTimer();
	if ( m_visibility != 1 )
		m_frame->SetCursor( vgui::dc_none );
	int width, height;
	g_pVGuiSurface->GetScreenSize( width, height );
	m_window->m_pViewport->resizeGL( width, height );
	return true;
}

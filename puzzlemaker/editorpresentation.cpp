#include "editorclient.h"
#include "itemVMFExport.h"
#include "cdll_int.h"
#include "filesystem.h"
#include "igameevents.h"
#include "interfaces/interfaces.h"
#include "tier1/KeyValues.h"
#include "vgui/ILocalize.h"
#include "vgui/ISurface.h"

extern IVEngineClient *engine;
extern IGameEventManager2 *gameeventmanager;

// The linked Win32 editor uses the client's shared engine interfaces.
void CPuzzleMaker::Connect( IFileSystem *, IVEngineClient *, IMaterialSystem *, CGlobalVarsBase *,
	IMDLCache *, IVModelInfoClient *, IVModelRender *, IStudioRender *, vgui::ISurface *,
	vgui::IInput *, vgui::IVGUILocalize *, IProcessUtils *, ICvar *, IGameEventManager2 * )
{
}

void CPuzzleMaker::ClientCmd( const char *command ) { engine->ClientCmd_Unrestricted( command ); }
bool CPuzzleMaker::IsInCoopSession() { return engine->GetMaxClients() > 1; }

void CPuzzleMaker::GetTextSize( unsigned long font, const wchar_t *text, int &width, int &height )
{
	g_pVGuiSurface->GetTextSize( font, text, width, height );
}

wchar_t *CPuzzleMaker::FindLocalizedString( const char *name ) { return g_pVGuiLocalize->Find( name ); }

void CPuzzleMaker::PrecacheSounds()
{
	KeyValues::AutoDelete sounds( "game_sounds_editor.txt" );
	if ( !sounds->LoadFromFile( g_pFullFileSystem, "scripts/game_sounds_editor.txt", "MOD" ) ) return;
	for ( KeyValues *sound = sounds; sound; sound = sound->GetNextKey() )
		m_frame->PrecacheSound( sound->GetName() );
}

void CPuzzleMaker::PlaySound( const char *name ) { m_frame->PlaySoundEffect( name ); }

void CPuzzleMaker::RestartSounds()
{
	if ( m_active && m_visible && m_levelReady ) PlaySound( "P2Editor.OnEditorStartup" );
}

void CPuzzleMaker::StopSounds()
{
	if ( m_frame ) PlaySound( "P2Editor.OnEditorExit" );
}

void CPuzzleMaker::Show( bool show )
{
	m_visible = show;
	if ( !show )
	{
		PlaySound( "P2Editor.OnEditorExit" );
		m_saving = false;
	}
	else if ( m_levelReady && ConVarRef( "puzzlemaker_play_sounds" ).GetBool() )
		PlaySound( "P2Editor.OnEditorStartup" );
}

void CPuzzleMaker::LevelInitPostEntity()
{
	m_levelReady = true;
	FrameUpdate( true );
	if ( m_visible && ConVarRef( "puzzlemaker_play_sounds" ).GetBool() )
		PlaySound( "P2Editor.OnEditorStartup" );
}

bool CPuzzleMaker::GetActive() const { return m_active; }

void CPuzzleMaker::SetActive( bool active )
{
	static_assert( offsetof( CPuzzleMaker, m_active ) == 5 && offsetof( CPuzzleMaker, m_previewing ) == 0xa8,
		"Win32 editor activation" );
	if ( active == m_active ) return;
	m_active = active;
	ConVarRef( "puzzlemaker_active" ).SetValue( int( active ) );
	if ( m_active )
	{
		engine->ExecuteClientCmd( "cl_puzzlemaker_activate" );
		m_previewing = false;
		return;
	}
	if ( IGameEvent *event = gameeventmanager->CreateEvent( "puzzlemaker_showing" ) )
		gameeventmanager->FireEventClientSide( event );
	m_window->ClearAutoSaveFlag();
	ConVarRef( "in_forceuser" ).SetValue( 0 );
	engine->ExecuteClientCmd( "cl_puzzlemaker_deactivate" );
}

bool CPuzzleMaker::IsVisible_Internal()
{
	static_assert( offsetof( CPuzzleMaker, m_visibility ) == 8 && offsetof( CPuzzleMaker, m_levelReady ) == 0x18,
		"Win32 editor visibility" );
	return m_levelReady && ( m_visible || m_visibility > 0 );
}

// The public query advances the frame. The internal predicate only checks the fade.
bool CPuzzleMaker::IsVisible() { return FrameUpdate( false ); }

bool CPuzzleMaker::ShouldRenderWorld()
{
	static_assert( offsetof( CPuzzleMaker, m_renderWorld ) == 0x88, "Win32 world rendering" );
	return m_renderWorld || !IsVisible();
}

bool CPuzzleMaker::CanShowInGameMenu()
{
	return !m_active || !m_visible || !m_window->m_pViewport->CancelCurrentAction();
}

bool CPuzzleMaker::CanQuitGame()
{
	static_assert( offsetof( CPuzzleMaker, m_quitting ) == 0x19, "Win32 quit state" );
	return m_quitting || !m_active || !engine->IsInGame();
}

bool CPuzzleMaker::RequestQuitGame( PuzzleMakerQuitReason_t reason )
{
	if ( CanQuitGame() ) return true;
	if ( HasUnsavedChanges() )
	{
		m_window->m_pViewport->KeyAction_Quit( reason );
		return false;
	}
	SetActive( false );
	return true;
}

void CPuzzleMaker::QuitGame()
{
	SetActive( false );
	m_quitting = true;
	ClientCmd( "quit" );
}

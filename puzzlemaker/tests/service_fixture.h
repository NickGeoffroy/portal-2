#pragma once
#include <stdlib.h>

// Standalone probes have no game or graphics backend. Fail on unexpected virtual calls.
__declspec(noreturn) static void UnexpectedServiceCall() { abort(); }

CTextureReference::CTextureReference() : m_pTexture( nullptr ) {}
CTextureReference::~CTextureReference() = default;
#ifndef PUZZLEMAKER_TEST_MATERIAL_REFERENCES
CMaterialReference::CMaterialReference( const char *, const char *, bool ) : m_pMaterial( nullptr ) {}
CMaterialReference::~CMaterialReference() = default;
#endif

#ifndef PUZZLEMAKER_TEST_EDITOR_LIFETIME
CPuzzleMaker::CPuzzleMaker() = default;
CPuzzleMaker::~CPuzzleMaker() = default;
#endif
void CPuzzleMaker::ApplySchemeSettings( vgui::IScheme * ) { UnexpectedServiceCall(); }
bool CPuzzleMaker::FrameUpdate( bool ) { UnexpectedServiceCall(); }
void CPuzzleMaker::RenderPuzzleMaker( FlashlightState_t *, CTextureReference *, CTextureReference *, VMatrix * ) { UnexpectedServiceCall(); }
void CPuzzleMaker::RenderPuzzleMakerGlow() { UnexpectedServiceCall(); }
#ifndef PUZZLEMAKER_TEST_EDITOR_OVERLAY
void CPuzzleMaker::RenderPuzzleMakerUI( int, int ) { UnexpectedServiceCall(); }
void CPuzzleMaker::UpdateSnapshot( ITexture * ) { UnexpectedServiceCall(); }
#endif
bool CPuzzleMaker::GetDepthShadowState( FlashlightState_t & ) { UnexpectedServiceCall(); }
void CPuzzleMaker::OnKeyCodeTyped( ButtonCode_t ) { UnexpectedServiceCall(); }
void CPuzzleMaker::OnKeyCodeReleased( ButtonCode_t ) { UnexpectedServiceCall(); }
void CPuzzleMaker::OnMousePressed( ButtonCode_t ) { UnexpectedServiceCall(); }
void CPuzzleMaker::OnMouseReleased( ButtonCode_t ) { UnexpectedServiceCall(); }
void CPuzzleMaker::OnMouseDoublePressed( ButtonCode_t ) { UnexpectedServiceCall(); }
void CPuzzleMaker::OnMouseWheeled( int ) { UnexpectedServiceCall(); }
void CPuzzleMaker::OnCursorMoved( int, int ) { UnexpectedServiceCall(); }
#ifndef PUZZLEMAKER_TEST_EDITOR_FILES
void CPuzzleMaker::NewPuzzle( bool ) { UnexpectedServiceCall(); }
void CPuzzleMaker::LoadPuzzle( const char * ) { UnexpectedServiceCall(); }
void CPuzzleMaker::SavePuzzle( bool ) { UnexpectedServiceCall(); }
void CPuzzleMaker::TakeScreenshotAsync( ScreenshotCallback_t, bool, bool ) { UnexpectedServiceCall(); }
void CPuzzleMaker::SetPuzzleInfo( const PuzzleFilesInfo_t & ) { UnexpectedServiceCall(); }
#endif
void CPuzzleMaker::PostInit( CPuzzleMakerFrame * ) { UnexpectedServiceCall(); }
#ifndef PUZZLEMAKER_TEST_EDITOR_LEVELS
void CPuzzleMaker::LevelInitPreEntity() { UnexpectedServiceCall(); }
void CPuzzleMaker::LevelShutdownPostEntity() { UnexpectedServiceCall(); }
#endif
void CPuzzleMaker::Shutdown() { UnexpectedServiceCall(); }
#ifndef PUZZLEMAKER_TEST_EDITOR_FILES
void CPuzzleMaker::LoadPuzzle_Dev( const char * ) { UnexpectedServiceCall(); }
void CPuzzleMaker::SavePuzzle_Dev( const char * ) { UnexpectedServiceCall(); }
void CPuzzleMaker::ExportPuzzle_Dev( const char * ) { UnexpectedServiceCall(); }
#endif

#ifndef PUZZLEMAKER_TEST_EDITOR_STATE
void CPuzzleMaker::Connect( IFileSystem *, IVEngineClient *, IMaterialSystem *, CGlobalVarsBase *,
		IMDLCache *, IVModelInfoClient *, IVModelRender *, IStudioRender *, vgui::ISurface *,
		vgui::IInput *, vgui::IVGUILocalize *, IProcessUtils *, ICvar *, IGameEventManager2 * ) { UnexpectedServiceCall(); }
void CPuzzleMaker::Show( bool ) { UnexpectedServiceCall(); }
bool CPuzzleMaker::IsVisible() { UnexpectedServiceCall(); }
bool CPuzzleMaker::ShouldRenderWorld() { UnexpectedServiceCall(); }
void CPuzzleMaker::CompilePuzzle() { UnexpectedServiceCall(); }
void CPuzzleMaker::CancelCompile() { UnexpectedServiceCall(); }
bool CPuzzleMaker::IsCompiling() { UnexpectedServiceCall(); }
void CPuzzleMaker::SetActive( bool ) { UnexpectedServiceCall(); }
bool CPuzzleMaker::GetActive() const { UnexpectedServiceCall(); }
bool CPuzzleMaker::HasUnsavedChanges() { UnexpectedServiceCall(); }
bool CPuzzleMaker::HasUncompiledChanges() { UnexpectedServiceCall(); }
bool CPuzzleMaker::HasErrors() { UnexpectedServiceCall(); }
bool CPuzzleMaker::IsOverLimits() { UnexpectedServiceCall(); }
bool CPuzzleMaker::IsSaving() { UnexpectedServiceCall(); }
const PuzzleFilesInfo_t & CPuzzleMaker::GetPuzzleInfo() const { UnexpectedServiceCall(); }
bool CPuzzleMaker::CanShowInGameMenu() { UnexpectedServiceCall(); }
void CPuzzleMaker::RestartSounds() { UnexpectedServiceCall(); }
void CPuzzleMaker::StopSounds() { UnexpectedServiceCall(); }
float CPuzzleMaker::GetCurrentCompileProgress( int *, CUtlString *, PuzzleCompileSteps * ) { UnexpectedServiceCall(); }
void CPuzzleMaker::GetTagsForCurrentPuzzle( CUtlVector<const char *> & ) { UnexpectedServiceCall(); }
bool CPuzzleMaker::RequestQuitGame( PuzzleMakerQuitReason_t ) { UnexpectedServiceCall(); }
bool CPuzzleMaker::CanQuitGame() { UnexpectedServiceCall(); }
void CPuzzleMaker::QuitGame() { UnexpectedServiceCall(); }
void CPuzzleMaker::LevelInitPostEntity() { UnexpectedServiceCall(); }
void CPuzzleMaker::PublishPuzzle_Dev() { UnexpectedServiceCall(); }
void CPuzzleMaker::AutoSave_Dev() { UnexpectedServiceCall(); }
void CPuzzleMaker::UpdateSaveFileVersion( KeyValues *, const char * ) { UnexpectedServiceCall(); }
bool CPuzzleMaker::IsInCoopSession() { UnexpectedServiceCall(); }
#endif

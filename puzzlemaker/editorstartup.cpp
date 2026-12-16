#include "editoruimanager.h"
#include "interfaces/interfaces.h"
#include "texture_group_names.h"
#include "tier1/KeyValues.h"
#include "vgui/IScheme.h"
#include "vgui/ISurface.h"

void CPuzzleMaker::PostInit( CPuzzleMakerFrame *frame )
{
	static_assert( offsetof( CPuzzleMaker, m_frame ) == 0x28 &&
		offsetof( CPuzzleMaker, m_securityLight ) == 0x78 &&
		offsetof( CPuzzleMaker, m_flashlight ) == 0x7c &&
		offsetof( CPuzzleMaker, m_freezeFrame ) == 0x84, "Win32 editor resources" );

	m_frame = frame;
	m_window = new CQP2EditorMainWindow( nullptr );
	m_window->m_pViewport->initializeGL();
	m_window->m_pViewport->OutlineWipeSpeedChanged( 4 );
	m_window->CheckForAutoSave();

	int width, height;
	g_pVGuiSurface->GetScreenSize( width, height );
	m_cursorX = width / 2;
	m_cursorY = height / 2;

	KeyValues *depth = new KeyValues( "DepthWrite" );
	depth->SetInt( "$no_fullbright", 1 );
	depth->SetInt( "$alphatest", 0 );
	depth->SetInt( "$nocull", 0 );
	m_depthMaterial.Init( "DepthWrite", TEXTURE_GROUP_OTHER, depth );
	m_securityLight.Init( "effects/flashlight_security001", TEXTURE_GROUP_OTHER );
	m_flashlight.Init( "effects/flashlight002", TEXTURE_GROUP_OTHER );

	KeyValues *screen = new KeyValues( "UnlitGeneric" );
	screen->SetString( "$basetexture", "_rt_FullScreen" );
	screen->SetInt( "$nocull", 1 );
	screen->SetInt( "$nofog", 1 );
	screen->SetInt( "$ignorez", 1 );
	m_freezeFrame.Init( "FreezeFrame_FullScreen", TEXTURE_GROUP_OTHER, screen );
}

void CPuzzleMaker::ApplySchemeSettings( vgui::IScheme *scheme )
{
	static const struct Font
	{
		UI_TextFont_t slot;
		const char *name;
		bool proportional;
	} fonts[] = {
		{ UI_SMALL_FONT, "FriendsListStatusLine", true },
		{ UI_MEDIUM_FONT, "ConfirmationText", true },
		{ UI_LARGE_FONT, "FriendsList", true },
		{ UI_FIXED_SMALL_FONT, "PuzzleMakerUISmall", false },
		{ UI_FIXED_TINY_FONT, "FriendsListStatusLine", true },
		{ UI_FIXED_SMALL_FONT_ITALIC, "PuzzleMakerUISmallItalic", false },
		{ UI_FIXED_MENU_FONT_BOLD, "PuzzleMakerUIMenuBold", false },
		{ UI_FIXED_MEDIUM_FONT, "PuzzleMakerUIMedium", false }
	};
	for ( const auto &font : fonts )
		g_pUIManager->SetFont( font.slot, QFont( scheme->GetFont( font.name, font.proportional ) ) );

	int width, height;
	g_pVGuiSurface->GetScreenSize( width, height );
	g_pUIManager->Resize( width, height );
}

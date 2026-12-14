#include "editorclient.h"
#include "editoruimanager.h"
#include "editoruibordercontrols.h"
#include "editoruibudgetbar.h"
#include "editoruicallbacks.h"
#include "editoruiconnectionview.h"
#include "editoruidraggablebutton.h"
#include "editoruimenu.h"
#include "editoruitimeritem.h"
#include "editoractions.h"
#include "filesystem.h"
#include "tier1/strtools.h"

extern double g_flCurTime;
CQP2EditorMainWindow *GetMainWindow();


CEditorUIManager::CEditorUIManager()
{
	static_assert( offsetof( CEditorUIManager, m_panels ) == 0x4f0 &&
		offsetof( CEditorUIManager, m_textData ) == 0x51c &&
		offsetof( CEditorUIManager, m_mainMenu ) == 0x56c &&
		offsetof( CEditorUIManager, m_beamType ) == 0x5a8, "Win32 UI field offsets" );
	static_assert( offsetof( CQP2EditorViewport, m_nViewState ) == 0x21c, "Win32 viewport state" );
	SetUpItemPropertyContextMenuStrings();
}

CEditorUIManager::~CEditorUIManager()
{
	m_menus.PurgeAndDeleteElements();
	// The panel base has no virtual destructor. The main controls are
	// also in the panel list, so destroy each through its concrete type once.
	for ( int i = m_panels.Count()-1; i >= 0; --i )
	{
		auto *p = m_panels[i];
		if ( p == m_mainMenu ) delete m_mainMenu;
		else if ( p == m_palette ) delete m_palette;
		else if ( p == m_toolbar ) delete m_toolbar;
		else if ( p == m_budget ) delete m_budget;
		else if ( p == m_connection ) delete m_connection;
		else if ( p == m_border ) delete m_border;
		else if ( auto *drag = dynamic_cast<CEditorUIDraggableButton *>( p ) ) delete drag;
		else if ( auto *button = dynamic_cast<CEditorUIPushButton *>( p ) ) delete button;
		else delete p;
	}
	m_labels.PurgeAndDeleteElements();
	for ( auto *options : m_choices ) delete options;
}

void CEditorUIManager::Initialize( int w, int h )
{
	if ( m_mainMenu ) { Resize( w,h ); return; }
	auto *view = GetViewport();
	m_width = w; m_height = h;
	m_mainMenu = new CEditorUIMainMenu;
	m_panels.AddToTail( m_mainMenu );
	m_palette = new CEditorUIPalette;
	m_panels.AddToTail( m_palette );
	m_toolbar = new CEditorUIToolbar;
	m_panels.AddToTail( m_toolbar );
	m_connection = new CEditorUIConnectionView;
	m_panels.AddToTail( m_connection );
	m_border = new CEditorUIBorderControls;
	m_panels.AddToTail( m_border );
	m_budget = new CEditorUIBudgetBar;
	m_panels.AddToTail( m_budget );
	for ( int i = 0; i <= TOP_MENU_COUNT; ++i )
	{
		auto *menu = new CEditorUIMenu;
		menu->SetVisible( false );
		if ( i == 0 ) m_context = menu;
		else m_top[i-1] = menu;
		m_menus.AddToTail( menu );
	}

	auto texture = [view]( const char *path ) { return view->LoadOpenGLTexture( QString( path ) ); };
	m_undo = texture( "palette/undo_arrow.png" );
	m_redo = texture( "palette/redo_arrow.png" );
	m_checked = texture( "palette/checkbox_checked.png" );
	m_unchecked = texture( "palette/checkbox_unchecked.png" );
	m_partial = texture( "palette/checkbox_partial.png" );
	m_checkMark = texture( "palette/menu_item_checkmark.png" );
	m_extrude = texture( "palette/extrude_icon.png" );
	m_carve = texture( "palette/carve_icon.png" );
	const char *preload[] = { "palette/timer_button_up.png", "palette/timer_button_down.png",
		"palette/flyout_menu_icon.png", "palette/menu_item_radiobutton_unselected.png",
		"palette/item_error_icon.png", "palette/lcd_start.png", "palette/lcdnoreset.png",
		"palette/lcdtimer.png", "palette/lcd_null.png" };
	for ( auto path : preload ) texture( path );
	for ( int i = 0; i < 10; ++i )
	{
		QString path;
		path.Format( "palette/lcd000%d.png", i );
		view->LoadOpenGLTexture( path );
	}
	// The toolbar and palette register more controls during resource loading.
	for ( int i = 0; i < m_panels.Count(); ++i ) m_panels[i]->LoadResources();
	Resize( w,h );
}

CEditorUIPanel *CEditorUIManager::CreateUIPanel()
{
	auto *panel = new CEditorUIPanel;
	m_panels.AddToTail( panel );
	return panel;
}

CEditorUIPushButton *CEditorUIManager::CreateUIPushButton()
{
	auto *button = new CEditorUIPushButton;
	m_panels.AddToTail( button );
	return button;
}

CEditorUIDraggableButton *CEditorUIManager::CreateUIDraggableButton()
{
	auto *button = new CEditorUIDraggableButton( m_palette );
	m_panels.AddToTail( button );
	return button;
}

CEditorUILabel *CEditorUIManager::CreateLabel()
{
	auto *label = new CEditorUILabel;
	m_labels.AddToTail( label );
	return label;
}

CEditorUIMainMenu *CEditorUIManager::GetMainMenu() const { return m_mainMenu; }
CEditorUIPalette *CEditorUIManager::GetPallete() const { return m_palette; }
CEditorUIToolbar *CEditorUIManager::GetToolbar() const { return m_toolbar; }
CEditorUIBorderControls *CEditorUIManager::GetBorderControls() const { return m_border; }
bool CEditorUIManager::IsOverLimits() const { return m_budget->IsOverLimits(); }
void CEditorUIManager::GetMousePos( int &x, int &y ) { x = m_mouseX; y = m_mouseY; }
void CEditorUIManager::UpdateMousePos( int x, int y ) { m_mouseX = x; m_mouseY = y; }
bool CEditorUIManager::IsMouseOverUI() const { return m_overUI; }
void CEditorUIManager::GetViewportSize( int &w, int &h ) { w = m_width; h = m_height; }

void CEditorUIManager::Resize( int w, int h )
{
	m_width = w; m_height = h;
	for ( int i = 0; i < m_labels.Count(); ++i ) m_labels[i]->UpdateSize();
	for ( int i = 0; i < m_panels.Count(); ++i ) m_panels[i]->UpdateSize( w,h );
	for ( int i = 0; i < m_menus.Count(); ++i ) m_menus[i]->UpdateSize( w,h );
}

void CEditorUIManager::Render()
{
	m_textData.Purge();
	for ( int i = 0; i < m_panels.Count(); ++i ) m_panels[i]->Render();
	for ( int i = 0; i < m_menus.Count(); ++i ) m_menus[i]->Render();
	for ( int i = 0; i < m_labels.Count(); ++i ) m_labels[i]->Render();
}

const QVector<TextRenderData_t> &CEditorUIManager::GetTextData() { return m_textData; }
const QFont &CEditorUIManager::GetFont( UI_TextFont_t font ) { return m_fonts[font]; }
void CEditorUIManager::SetFont( UI_TextFont_t font, const QFont &value ) { m_fonts[font] = value; }
void CEditorUIManager::AddText( wchar_t *text, int x, int y, UI_TextFont_t font, const QColor &color )
{
	m_textData.AddToTail( { text,x,y,color,font } );
}

void CEditorUIManager::GetLocalizedString( const QString &text, wchar_t **out, bool localize )
{
	const auto *value = localize ? g_PuzzleMaker.FindLocalizedString( text.Get() ) : nullptr;
	const int count = 1 + ( value ? int( wcslen( value ) ) : text.Length() );
	*out = new wchar_t[count];
	if ( value ) V_wcsncpy( *out, value, count * sizeof(wchar_t) );
	else V_strtowcs( text.Get(), count, *out, count * sizeof(wchar_t) );
}

void CEditorUIManager::SetFocusPanel( CEditorUIPanel *panel )
{
	if ( m_focus ) m_focus->SetFocus( false );
	m_focus = panel;
	if ( m_focus ) m_focus->SetFocus( true );
}

CEditorUIPanel *CEditorUIManager::GetFocusPanel() const { return m_focus; }
void CEditorUIManager::ShowPalette() { m_palette->ShowPalette(); }
void CEditorUIManager::HidePalette()
{
	m_palette->HidePalette( false );
	if ( m_focus && !m_focus->GetEnabled() ) SetFocusPanel( nullptr );
}

void CEditorUIManager::Update()
{
	if ( m_moved )
	{
		m_overUI = false;
		for ( int i = 0; i < m_panels.Count(); ++i )
		{
			auto *p = m_panels[i];
			if ( p->GetEnabled() && p->CanHaveFocus() && p->IsMouseInPanel( m_mouseX,m_mouseY ) )
			{
				m_overUI = true;
				break;
			}
		}
		for ( int i = 0; i < m_menus.Count(); ++i )
			if ( m_menus[i]->GetVisible() && m_menus[i]->IsMouseInPanel( m_mouseX,m_mouseY ) )
			{
				m_overUI = true;
				break;
			}
	}
	for ( int i = 0; i < m_panels.Count(); ++i )
		if ( m_panels[i]->GetVisible() ) m_panels[i]->FrameUpdate();
	for ( int i = 0; i < m_menus.Count(); ++i )
		if ( m_menus[i]->GetVisible() ) m_menus[i]->FrameUpdate();
	UpdateBorderAlphaScale();
}

bool CEditorUIManager::UpdateMouse( const UI_MouseState_t &state )
{
	// An open menu takes all mouse events until it closes.
	CEditorUIMenu *active = nullptr;
	for ( int i = 0; i < m_menus.Count(); ++i )
		if ( m_menus[i]->GetVisible() ) { active = m_menus[i]; break; }
	if ( active ) active->UpdateMouse( state );
	else for ( int i = 0; i < m_panels.Count(); ++i ) m_panels[i]->UpdateMouse( state );
	m_previous = state;
	return m_focus != nullptr;
}

bool CEditorUIManager::MouseMoveEvent( const UI_MouseState_t &state )
{
	if ( state.m_nX != m_mouseX || state.m_nY != m_mouseY ) m_moved = true;
	UpdateMousePos( state.m_nX,state.m_nY );
	return UpdateMouse( state );
}

bool CEditorUIManager::MousePressEvent( const UI_MouseState_t &state )
{
	for ( int i = 0; i < m_menus.Count(); ++i )
	{
		auto *menu = m_menus[i];
		if ( menu->GetVisible() && !menu->IsMouseInPanel( state.m_nX,state.m_nY ) )
		{
			menu->Disable();
			if ( menu == m_context ) DisableContextMenu();
		}
	}
	if ( !m_palette->IsMouseInActivePalette( state.m_nX,state.m_nY ) ) m_palette->HidePalette( true );
	return UpdateMouse( state );
}

void CEditorUIManager::MouseReleaseEvent( const UI_MouseState_t &state ) { UpdateMouse( state ); }

ViewportBorderControls_t CEditorUIManager::GetActiveBorderControl( int x, int y )
{
	auto active = m_border->GetActiveBorderControl( x,y );
	if ( active != BORD_NONE ) return active;
	if ( m_toolbar->IsMouseInPanel( x,y ) ) return BORD_TOOLBAR;
	if ( m_mainMenu->IsMouseInMenu( x,y ) ) return BORD_MENU;
	if ( m_palette->IsMouseInActivePalette( x,y ) ) return BORD_ITEM_PALETTE;
	return BORD_NONE;
}

void CEditorUIManager::SetBorderAlphaScale( float value ) { m_alpha = value; }
float CEditorUIManager::GetBorderAlphaScale() { return IsAnyTopMenuVisible() ? 1.f : m_alpha; }

void CEditorUIManager::UpdateBorderAlphaScale()
{
	if ( !g_pPuzzleMaker->IsVisible() ) { m_alpha = 0; return; }
	const auto state = GetViewport()->m_nViewState;
	if ( ( state == VIEW_READY ) != ( m_lastView == VIEW_READY ) )
	{
		m_fadingIn = state != VIEW_READY;
		m_fadeEnd = float( g_flCurTime + .2f );
	}
	if ( m_fadeEnd > g_flCurTime )
	{
		m_alpha = float( ( m_fadeEnd - g_flCurTime ) / .2f );
		if ( m_fadingIn ) m_alpha = 1.f - m_alpha;
	}
	else if ( ( state != VIEW_READY ) == m_fadingIn ) m_alpha = m_fadingIn ? 1.f : 0.f;
	m_lastView = state;
}


namespace
{
using Callback = void (*)( CEditorUIPanel * );

QString Token( const char *suffix )
{
	QString name( "#PORTAL2_PuzzleEditor_" );
	name += suffix;
	return name;
}

QString ContextToken( const char *suffix )
{
	QString name( "#PORTAL2_PuzzleEditor_ContextMenu_" );
	name += suffix;
	return name;
}

CEditorUISubMenuItem *Row( CEditorUISubMenu *menu, const QString &name, Callback click,
	KeyAction_t shortcut = KEYACTION_NONE )
{
	auto *row = new CEditorUISubMenuItem( name,menu );
	if ( shortcut != KEYACTION_NONE ) row->SetShortcut( shortcut,nullptr );
	if ( click ) row->SetCallback( UI_MOUSE_CLICKED,click );
	return row;
}

void Icon( CEditorUISubMenuItem *row, unsigned texture, Callback click, bool history )
{
	auto *button = new CEditorUIPushButton;
	button->SetTexture( texture );
	button->SetCallback( UI_MOUSE_CLICKED,click );
	button->SetColor( UI_NORMAL_COLOR, QColor( 0xffd2d2d2 ) );
	button->SetColor( UI_MOUSE_HOVER_COLOR, QColor( 0xffe6e6e6 ) );
	button->SetColor( UI_MOUSE_DOWN_COLOR, QColor( 0xffffffff ) );
	if ( history ) button->PlayClickSound( true );
	else button->SetColor( UI_BORDER_COLOR, QColor( 0x80000000 ) );
	row->SetButton( button );
}
}

CEditorUICheckBox *CEditorUIManager::NewCheckBox()
{
	return new CEditorUICheckBox( m_checked,m_partial,m_unchecked );
}

void CEditorUIManager::HideTopMenus()
{
	for ( auto *menu : m_top ) if ( menu ) menu->Clear();
}

bool CEditorUIManager::IsTopMenuVisible( UITopMenus_t menu )
{
	return unsigned(menu) < TOP_MENU_COUNT && m_top[menu] && m_top[menu]->GetVisible();
}

bool CEditorUIManager::IsAnyTopMenuVisible()
{
	for ( auto *menu : m_top ) if ( menu && menu->GetVisible() ) return true;
	return false;
}

void CEditorUIManager::ShowTopMenu( UITopMenus_t menu )
{
	if ( unsigned(menu) >= TOP_MENU_COUNT || !m_top[menu] || IsTopMenuVisible( menu ) ) return;
	HideTopMenus();
	switch ( menu )
	{
	case TOP_MENU_FILE: ShowFileMenu(); break;
	case TOP_MENU_EDIT: ShowEditMenu(); break;
	case TOP_MENU_HELP: ShowHelpMenu(); break;
	}
}

void CEditorUIManager::OpenTopMenu( UITopMenus_t id, CEditorUISubMenu *menu )
{
	m_top[id]->AddSubMenu( menu );
	m_top[id]->Enable( m_mainMenu->GetTopMenuXPos( id ),m_mainMenu->GetTopMenuYPos(),m_width,m_height );
}

void CEditorUIManager::ShowFileMenu()
{
	auto *menu = new CEditorUISubMenu( Token( "MainMenu_FileMenu_Title" ) );
	menu->AddItem( Row( menu,Token( "MainMenu_NewChamber" ),NewChamberMenuItemCallback,KEYACTION_FILE_NEW ) );
	auto *open = Row( menu,Token( "MainMenu_OpenChamber" ),OpenChamberMenuItemCallback,KEYACTION_FILE_OPEN );
	menu->AddItem( open );

	auto *window = GetMainWindow();
	QString pattern;
	pattern.Format( "puzzles/%s/*.p2c", window->GetPuzzleInfo().m_strSteamIDPath.Get() );
	FileFindHandle_t search = FILESYSTEM_INVALID_FIND_HANDLE;
	const char *file = g_pFullFileSystem->FindFirst( pattern.Get(), &search );
	if ( !file ) open->SetGreyedOut( true );
	if ( search != FILESYSTEM_INVALID_FIND_HANDLE ) g_pFullFileSystem->FindClose( search );

	menu->AddItem( Row( menu,Token( "MainMenu_Save" ),SaveMenuItemCallback,KEYACTION_FILE_SAVE ) );
	menu->AddItem( Row( menu,Token( "MainMenu_SaveAs" ),SaveAsMenuItemCallback,KEYACTION_FILE_SAVE_AS ) );
	auto *coop = Row( menu,ContextToken( "coop_puzzle" ),CoopMenuItemCallback );
	auto *box = NewCheckBox();
	box->SetCheckBoxState( window->m_puzzle.m_bIsCoop ? CHECKBOX_CHECKED : CHECKBOX_UNCHECKED );
	coop->SetCheckBox( box );
	menu->AddItem( coop );
	menu->AddSeparator();
	menu->AddItem( Row( menu,Token( "MainMenu_Game_View" ),GameViewButtonCallback,KEYACTION_GAME_VIEW ) );
	menu->AddItem( Row( menu,Token( "MainMenu_Rebuild_Button" ),PreviewMenuItemCallback,KEYACTION_PREVIEW ) );
	menu->AddItem( Row( menu,Token( "MainMenu_Publish" ),PublishMenuItemCallback ) );
	menu->AddSeparator();
	menu->AddItem( Row( menu,Token( "MainMenu_Exit_Button" ),ExitButtonCallback,KEYACTION_QUIT ) );
	OpenTopMenu( TOP_MENU_FILE,menu );
}

void CEditorUIManager::AddHistoryItems( CEditorUISubMenu *menu, bool background )
{
	auto *back = Row( menu, background ? ContextToken( "undo" ) : Token( "MainMenu_Undo_Button" ),
		UndoButtonCallback,KEYACTION_UNDO );
	Icon( back,m_undo,UndoButtonCallback,true );
	menu->AddItem( back );
	auto *next = Row( menu, background ? ContextToken( "redo" ) : Token( "MainMenu_Redo_Button" ),
		RedoButtonCallback,KEYACTION_REDO );
	Icon( next,m_redo,RedoButtonCallback,true );
	menu->AddItem( next );
	menu->AddSeparator();
	menu->AddItem( Row( menu,ContextToken( "select_all" ),SelectAllMenuItemCallback,KEYACTION_SELECT_ALL ) );
}

void CEditorUIManager::ShowEditMenu()
{
	auto *menu = new CEditorUISubMenu( Token( "MainMenu_EditMenu_Title" ) );
	AddHistoryItems( menu,false );
	OpenTopMenu( TOP_MENU_EDIT,menu );
}

CEditorUISubMenu *CEditorUIManager::CreateBackgroundSubMenu()
{
	auto *menu = new CEditorUISubMenu( ContextToken( "chamber" ) );
	AddHistoryItems( menu,true );
	return menu;
}

void CEditorUIManager::ShowHelpMenu()
{
	auto *menu = new CEditorUISubMenu( Token( "MainMenu_HelpMenu_Title" ) );
	menu->AddItem( Row( menu,Token( "HelpMenu_Home" ),PuzzlemakerHomeItemCallback ) );
	menu->AddSeparator();
	menu->AddItem( Row( menu,Token( "HelpMenu_Hints" ),HintMenuItemCallback ) );
	menu->AddItem( Row( menu,Token( "HelpMenu_Keys" ),KeysMenuItemCallback ) );
	menu->AddItem( Row( menu,Token( "HelpMenu_Wiki" ),WikiMenuItemCallback ) );
	OpenTopMenu( TOP_MENU_HELP,menu );
}

void CEditorUIManager::SetUpItemPropertyContextMenuStrings()
{
	auto property = [this]( ItemPropertyType_t id, const char *name, Callback fn )
	{
		m_properties[id] = ContextToken( name );
		m_callbacks[id] = fn;
	};
	property( ITEM_PROPERTY_START_ENABLED,"start_enabled",ItemPropertyToggleCallback );
	property( ITEM_PROPERTY_START_DEPLOYED,"start_deployed",ItemPropertyToggleCallback );
	property( ITEM_PROPERTY_START_OPEN,"start_open",ItemPropertyToggleCallback );
	property( ITEM_PROPERTY_START_REVERSED,"start_reversed",ItemPropertyToggleCallback );
	property( ITEM_PROPERTY_RAIL_OSCILLATE,"rail_oscillate",DisableOthersMenuItemCallback );
	property( ITEM_PROPERTY_RAIL_START_ACTIVE,"rail_start_active",ItemPropertyToggleCallback );
	property( ITEM_PROPERTY_DROPPER_ENABLED,"dropper_enabled",DisableOthersMenuItemCallback );
	property( ITEM_PROPERTY_ALLOW_STREAK_PAINT,"allow_streak_paint",ItemPropertyToggleCallback );
	property( ITEM_PROPERTY_AUTO_DROP_CUBE,"auto_drop_cube",ItemPropertyToggleCallback );
	property( ITEM_PROPERTY_AUTO_RESPAWN_CUBE,"auto_respawn_cube",ItemPropertyToggleCallback );
	property( ITEM_PROPERTY_TIMER_DELAY,"timer_delay",TimerMenuItemCallback );
	property( ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED,"coop_exit_starts_locked",ItemPropertyToggleCallback );

	auto options = [this,&property]( ItemPropertyType_t id, const char *name, const char *values )
	{
		property( id,name,FlyoutMenuItemCallback );
		auto *list = m_choices[id] = new QVector<QString>;
		CSplitString tokens( values," " );
		for ( int i = 0; i < tokens.Count(); ++i ) list->AddToTail( ContextToken( tokens[i] ) );
	};
	options( ITEM_PROPERTY_BUTTON_TYPE,"button_type","button_type_weighted button_type_cube button_type_sphere" );
	options( ITEM_PROPERTY_ANGLED_PANEL_TYPE,"angled_panel_type",
		"angled_panel_type_90 angled_panel_type_60 angled_panel_type_45 angled_panel_type_30" );
	options( ITEM_PROPERTY_PAINT_TYPE,"paint_type","paint_type_bounce paint_type_speed paint_type_conversion paint_type_water" );
	options( ITEM_PROPERTY_PAINT_FLOW_TYPE,"paint_flow_type",
		"paint_flow_type_light paint_flow_type_medium paint_flow_type_heavy paint_flow_type_drip paint_flow_type_bomb" );
	options( ITEM_PROPERTY_CUBE_TYPE,"cube_type",
		"cube_type_standard cube_type_companion cube_type_reflective cube_type_sphere cube_type_frankenturret" );
	options( ITEM_PROPERTY_BARRIER_HAZARD_TYPE,"barrier_hazard_type","hazard_type_fizzler hazard_type_laserfield" );
	options( ITEM_PROPERTY_BARRIER_TYPE,"barrier_type","barrier_type_glass barrier_type_grating" );

	m_errors[INVALID_POSITION] = ContextToken( "error_invalid_position" );
	m_errors[INVALID_SUBMERGED_IN_GOO] = ContextToken( "error_submerged_in_goo" );
	m_errors[INVALID_POSITION_NOT_ALLIGNED] = ContextToken( "error_item_not_aligned" );
	m_errors[INVALID_NO_CONNECTIONS] = ContextToken( "error_no_connections" );
	// The shipped localization keys use this spelling.
	m_visibility[0] = ContextToken( "connection_visibilty_antline" );
	m_visibility[1] = ContextToken( "connection_visibilty_signage" );
	m_visibility[2] = ContextToken( "connection_visibilty_none" );
}

QString CEditorUIManager::GetItemErrorString( InvalidItemState_t state ) const
{
	return unsigned(state) < INVALID_STATE_COUNT ? m_errors[state] : QString();
}

CEditorUISubMenuItem *CEditorUIManager::CreateMenuItemForItemProperty( CEditorItemBase *item,
	CEditorUISubMenu *menu, ItemPropertyType_t id )
{
	if ( unsigned(id) >= ITEM_PROPERTY_COUNT || !m_callbacks[id] ) return nullptr;
	const auto value = item->GetPropertyValue( id );
	if ( id == ITEM_PROPERTY_TIMER_DELAY )
	{
		auto *timer = new CEditorUITimerItem( m_properties[id],menu );
		timer->SetTime( V_atoi( value.Get() ) );
		timer->SetCallback( UI_MOUSE_CLICKED,m_callbacks[id] );
		return timer;
	}
	auto *row = new CEditorUISubMenuItem( m_properties[id],menu );
	if ( auto *list = m_choices[id] )
	{
		auto *fly = new CEditorUISubMenu( m_properties[id] );
		for ( int i = 0; i < list->Count(); ++i )
		{
			auto *option = new CEditorUISubMenuItem( (*list)[i],fly );
			option->SetCallback( UI_MOUSE_ENTER,m_callbacks[id] );
			option->SetItemProperty( id );
			option->SetIsFlyOutMenuItem( true );
			fly->AddItem( option );
		}
		fly->SetCallback( UI_MOUSE_LEAVE,FlyoutMenuRevertToDefaultIndex );
		fly->SetDefaultCheckedItemIndex( V_atoi( value.Get() ) );
		row->SetFlyoutMenu( fly );
	}
	else
	{
		row->SetCallback( UI_MOUSE_CLICKED,m_callbacks[id] );
		row->SetItemProperty( id );
		auto *box = NewCheckBox();
		box->SetCheckBoxState( value == "1" ? CHECKBOX_CHECKED : CHECKBOX_UNCHECKED );
		row->SetCheckBox( box );
	}
	const bool needsDropper = id == ITEM_PROPERTY_ALLOW_STREAK_PAINT || id == ITEM_PROPERTY_AUTO_DROP_CUBE ||
		id == ITEM_PROPERTY_AUTO_RESPAWN_CUBE || ( m_choices[id] && id > ITEM_PROPERTY_DROPPER_ENABLED );
	if ( needsDropper && item->GetPropertyValue( ITEM_PROPERTY_DROPPER_ENABLED ) == "0" )
		row->SetGreyedOut( true );
	if ( id == ITEM_PROPERTY_RAIL_START_ACTIVE && item->GetPropertyValue( ITEM_PROPERTY_RAIL_OSCILLATE ) == "0" )
		row->SetGreyedOut( true );
	return row;
}


CEditorUISubMenuItem *CEditorUIManager::CreateConnectionVisibilityFlyOut( CEditorItemBase *item, CEditorUISubMenu *menu )
{
	const auto title = ContextToken( "connection_visibility" );
	auto *row = new CEditorUISubMenuItem( title,menu );
	auto *fly = new CEditorUISubMenu( title );
	for ( auto &name : m_visibility )
	{
		auto *option = Row( menu,name,ConnectionVisibilityFlyOutItemClicked );
		option->SetCallback( UI_MOUSE_ENTER,ConnectionVisibilityFlyOutItemMouseEnter );
		option->SetIsFlyOutMenuItem( true );
		fly->AddItem( option );
	}
	fly->SetCallback( UI_MOUSE_LEAVE,FlyoutMenuRevertToDefaultIndex );
	fly->SetDefaultCheckedItemIndex( item->GetConnectionVisibility() );
	row->SetFlyoutMenu( fly );
	return row;
}

CEditorUISubMenuItem *CEditorUIManager::CreateConnectionsFlyOut( CEditorItemBase *item, CEditorUISubMenu *menu )
{
	const bool inputs = item->GetInputCountForType( CONNECTION_STANDARD ) ||
		item->GetInputCountForType( CONNECTION_TBEAM_POLARITY );
	if ( !inputs && !item->GetOutputCountForType( CONNECTION_STANDARD ) &&
		!item->GetOutputCountForType( CONNECTION_TBEAM_POLARITY ) ) return nullptr;
	auto *row = new CEditorUISubMenuItem( ContextToken( "remove_connections" ),menu );
	auto *fly = new CEditorUISubMenu( ContextToken( "connections" ) );
	fly->SetIsConnectionsFlyout();
	fly->SetCallback( UI_SUB_MENU_SHOW,ConnectionsMenuVisibleCallback );
	fly->SetCallback( UI_SUB_MENU_HIDE,ConnectionsMenuNotVisibleCallback );
	const auto &links = inputs ? item->GetInputs() : item->GetOutputs();
	for ( int i = 0; i < links.Count(); ++i )
	{
		auto *link = links[i];
		const auto type = link->GetType();
		if ( type != CONNECTION_STANDARD && type != CONNECTION_TBEAM_POLARITY ) continue;
		auto *other = inputs ? link->GetSender() : link->GetReceiver();
		const auto &types = other->m_pItemData->subtypes;
		const int subtype = other->GetSubType();
		if ( !types.IsValidIndex( subtype ) ) continue;
		auto *option = Row( fly,types[subtype].name,ConnectionsMenuItemClickedCallback );
		if ( type == CONNECTION_TBEAM_POLARITY )
		{
			option->GetLabel()->AddText( QString( ", " ),false );
			option->GetLabel()->AddText( ContextToken( "polarity" ),true );
			option->ResizeSubMenuItem();
		}
		option->SetCallback( UI_MOUSE_ENTER,ConnectionsMenuItemEnterCallback );
		option->SetCallback( UI_MOUSE_LEAVE,ConnectionsMenuItemLeaveCallback );
		fly->AddItem( option );
	}
	row->SetFlyoutMenu( fly );
	return row;
}

CEditorUISubMenu *CEditorUIManager::CreateItemSubMenu( int count, CEditorItemBase *item )
{
	const bool single = count == 1;
	QString title;
	if ( single ) title = ContextToken( "item" );
	else title.Format( "%d ",count );
	auto *menu = new CEditorUISubMenu( title );
	if ( !single ) menu->GetTitleLabel()->AddText( ContextToken( "items" ),true );
	if ( single && item )
	{
		menu->SetItem( item );
		const auto &data = *item->m_pItemData;
		const auto &inputs = data.m_inputStrings;
		const auto &outputs = data.m_outputStrings;
		if ( ( inputs.Count() && inputs[0].m_strActivate.Length() ) ||
			 ( outputs.Count() && outputs[0].m_strActivate.Length() ) )
		{
			auto *connect = Row( menu,ContextToken( "connect_to" ),ConnectToMenuItemCallback );
			connect->SetGreyedOut( !item->CanConnect() );
			menu->AddItem( connect );
			menu->AddItem( CreateConnectionVisibilityFlyOut( item,menu ) );
			if ( auto *remove = CreateConnectionsFlyOut( item,menu ) ) menu->AddItem( remove );
			menu->AddSeparator();
		}
		bool added = false;
		for ( int i = 0; i < ITEM_PROPERTY_COUNT; ++i )
		{
			auto id = ItemPropertyType_t( i );
			if ( item->m_Properties.Find( id ) == item->m_Properties.InvalidIndex() ) continue;
			if ( auto *row = CreateMenuItemForItemProperty( item,menu,id ) )
			{
				menu->AddItem( row );
				added = true;
			}
		}
		if ( added ) menu->AddSeparator();
	}
	auto *remove = Row( menu,ContextToken( single ? "delete_item" : "delete_items" ),
		DeleteMenuItemCallback,KEYACTION_DELETE_SELECTED_ITEMS );
	menu->AddItem( remove );
	bool canDelete = item && item->IsDeletable();
	if ( !item )
	{
		QVector<CEditorItemBase *> selection;
		auto &carat = g_TestChamber.m_carat;
		g_ItemManager.GetAnchoredItemsInBound( carat.GetMins(),carat.GetMaxs(),&selection );
		for ( int i = 0; i < selection.Count(); ++i )
			if ( selection[i]->IsDeletable() ) { canDelete = true; break; }
	}
	if ( !canDelete ) remove->SetGreyedOut( true );
	return menu;
}

CEditorUISubMenu *CEditorUIManager::CreateSurfaceSubMenu()
{
	const bool surface = g_TestChamber.m_carat.IsSurfaceSelection();
	auto *menu = new CEditorUISubMenu( ContextToken( surface ? "surface" : "volume" ) );
	auto *portal = Row( menu,ContextToken( "portalable" ),PortalableMenuItemCallback,KEYACTION_PORTALABLE_TOGGLE );
	auto *box = NewCheckBox();
	const float factor = g_TestChamber.SelectionPortalabilityFactor( false );
	box->SetCheckBoxState( factor == 0 ? CHECKBOX_UNCHECKED : factor == 1 ? CHECKBOX_CHECKED : CHECKBOX_PARTIAL );
	portal->SetCheckBox( box );
	menu->AddItem( portal );
	menu->AddSeparator();
	auto *solid = Row( menu,ContextToken( surface ? "extrude" : "fill" ),ExtrudeMenuItemCallback,KEYACTION_MAKE_SOLID );
	auto *empty = Row( menu,ContextToken( surface ? "carve" : "void" ),CarveMenuItemCallback,KEYACTION_MAKE_VOID );
	if ( surface )
	{
		Icon( solid,m_extrude,ExtrudeMenuItemCallback,false );
		Icon( empty,m_carve,CarveMenuItemCallback,false );
	}
	solid->SetGreyedOut( surface ? !g_TestChamber.CanExtrudeSolid() : g_TestChamber.IsSelectingEverything() );
	menu->AddItem( solid );
	menu->AddItem( empty );
	return menu;
}

void CEditorUIManager::ShowContextMenu( CEditorItemBase *item, bool background )
{
	if ( IsAnyTopMenuVisible() )
	{
		for ( auto *menu : m_top )
			if ( menu->GetVisible() && menu->IsMouseInPanel( m_mouseX,m_mouseY ) ) return;
	}
	else if ( m_palette->IsPaletteVisible() && m_palette->IsMouseOnPalette( m_mouseX,m_mouseY ) ) return;

	m_context->Clear();
	auto &carat = g_TestChamber.m_carat;
	const bool inBounds = g_TestChamber.IsBoxInBound( carat.GetMins(),carat.GetMaxs() );
	const int count = item ? 1 : g_TestChamber.SelectionItemCount();
	if ( background || ( !inBounds && !count ) ) m_context->AddSubMenu( CreateBackgroundSubMenu() );
	else
	{
		if ( item )
		{
			item->SetAnimation( ANIM_EDITING_ACTIVATE );
			item->EmitSound( ItemSoundEvent_t( 1 ) );
		}
		if ( count )
		{
			auto *menu = CreateItemSubMenu( count,item );
			menu->SetCallback( UI_SUB_MENU_HIDE,ItemSubMenuDisabled );
			m_context->AddSubMenu( menu );
		}
		m_context->AddSubMenu( CreateSurfaceSubMenu() );
	}
	m_context->Enable( m_mouseX,m_mouseY,m_width,m_height );
}

void CEditorUIManager::DisableContextMenu()
{
	m_context->Clear();
	if ( m_pendingBeam ) CommitTBeamConnection();
}

bool CEditorUIManager::DisableMenus()
{
	bool visible = false;
	for ( int i = 0; i < m_menus.Count(); ++i )
	{
		visible |= m_menus[i]->GetVisible();
		m_menus[i]->MarkForClose();
	}
	if ( m_pendingBeam ) CommitTBeamConnection();
	return visible;
}

void CEditorUIManager::BeginConnectionView()
{
	m_connection->SetEnabled( true );
	m_connection->SetVisible( true );
	m_connection->SetStartItem( g_ItemManager.GetSelectedItem() );
	m_connection->SetEndItem( nullptr );
}

void CEditorUIManager::UpdateConnectionView( CEditorItemBase *item ) { m_connection->SetEndItem( item ); }

void CEditorUIManager::EndConnectionView()
{
	m_connection->SetEnabled( false );
	m_connection->SetVisible( false );
	m_connection->SetStartItem( nullptr );
	m_connection->SetEndItem( nullptr );
}

void CEditorUIManager::ShowTBeamConnectionMenu( CEditorItemBase *a, CEditorItemBase *b )
{
	m_context->Clear();
	m_sender = a;
	m_receiver = b;
	m_pendingBeam = true;
	auto *menu = new CEditorUISubMenu( ContextToken( "Tbeam_connection" ) );
	auto *activate = Row( menu,ContextToken( "tbeam_activate" ),TBeamConnectionMenuItemClickedCallback );
	activate->SetCallback( UI_MOUSE_ENTER,TBeamActivateMenuItemCallback );
	activate->SetChecked( true );
	menu->AddItem( activate );
	auto *polarity = Row( menu,ContextToken( "tbeam_polarity" ),TBeamConnectionMenuItemClickedCallback );
	polarity->SetCallback( UI_MOUSE_ENTER,TBeamPolarityMenuItemCallback );
	menu->AddItem( polarity );
	m_context->AddSubMenu( menu );
	m_context->Enable( m_mouseX,m_mouseY,m_width,m_height );
}

void CEditorUIManager::SetTBeamConnectionType( ConnectionType_t type ) { m_beamType = type; }

void CEditorUIManager::CommitTBeamConnection()
{
	if ( !m_pendingBeam ) return;
	auto *link = g_ItemManager.CreateConnection( m_sender,m_receiver,m_beamType,false,true );
	if ( link ) CActionFactory::Get()->AddAction( new CPlaceConnection( link,true ) );
	m_pendingBeam = false;
	m_sender = m_receiver = nullptr;
	m_beamType = CONNECTION_STANDARD;
}

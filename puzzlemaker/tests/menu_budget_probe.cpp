#include "../editoruimenu.h"
#include "../editoruibudgetbar.h"
#include "../editoruitimeritem.h"
#include <stdio.h>

extern double g_flCurTime, g_flDeltaTime;

static int mouseX = -10, mouseY = -10;
void SetProbeMouse( int x, int y ) { mouseX = x; mouseY = y; }
static bool testingBudget;
void CEditorUIManager::GetViewportSize( int &w, int &h ) { w = 640; h = 480; }
void CQP2EditorViewport::Draw2DLine( int x, int y, int a, int b, const QColor &c )
{
	printf( "line %d %d %d %d %08x\n", x, y, a, b, c.rgba );
}
bool CEditorItemBase::GetInvalidFlag( InvalidItemState_t ) const { return false; }
QString CEditorUIManager::GetItemErrorString( InvalidItemState_t ) const { return QString( "Error" ); }

static void InspectMenu( CEditorUIMenu &menu )
{
	printf( "menu %d %d %d %d %d %d %d\n", menu.GetXPos(), menu.GetYPos(), menu.GetWidth(),
		menu.GetHeight(), menu.GetVisible(), menu.GetEnabled(), menu.GetCurrentColor() );
	menu.Render();
	menu.FrameUpdate();
}

static void TestMenu()
{
	CEditorUIMenu menu;
	menu.AddSubMenu( nullptr );
	InspectMenu( menu );
	menu.Enable( 0, 0, 150, 100 );
	menu.Clear();
	menu.AddSubMenu( new CEditorUISubMenu( QString( "A" ) ) );
	auto *second = new CEditorUISubMenu( QString( "B" ) );
	menu.AddSubMenu( second );
	menu.AddSubMenu( new CEditorUISubMenu( QString( "C" ) ) );
	menu.UpdateSize( 150, 100 );
	const int placements[][4] = {
		{ 0, 0, 150, 100 }, { 83, 67, 150, 100 }, { 84, 68, 150, 100 },
		{ 120, 0, 150, 100 }, { 0, 99, 150, 100 }, { 42, 17, 91, 39 },
		{ 23, 12, 46, 24 }, { 67, 33, 75, 38 }, { -3, -2, 150, 100 }
	};
	for ( int i = 0; i < ARRAYSIZE( placements ); ++i )
	{
		const int *p = placements[i];
		menu.Enable( p[0], p[1], p[2], p[3] );
		InspectMenu( menu );
	}
	second->SetVisible( false );
	for ( int i = 0; i < 6; ++i )
	{
		UI_MouseState_t mouse = { menu.GetXPos(), menu.GetYPos() + i * 10, {} };
		menu.UpdateMouse( mouse );
	}
	menu.SetEnabled( false );
	InspectMenu( menu );
	menu.Disable();
	menu.MarkForClose();
	menu.SetEnabled( true );
	menu.SetVisible( true );
	InspectMenu( menu );
	menu.MarkForClose();
	InspectMenu( menu );
	InspectMenu( menu );
	menu.AddSubMenu( new CEditorUISubMenu( QString( "D" ) ) );
	menu.Enable( 20, 40, 100, 100 );
	InspectMenu( menu );
}

static void SubMenuShow( CEditorUIPanel * ) { puts( "submenu show" ); }
static void SubMenuHide( CEditorUIPanel * ) { puts( "submenu hide" ); }
static void EnterItem( CEditorUIPanel *panel )
{
	printf( "entered %d\n", static_cast<CEditorUISubMenuItem *>( panel )->GetMenuItemIndex() );
}
static void ClickItem( CEditorUIPanel *panel )
{
	printf( "clicked %d\n", static_cast<CEditorUISubMenuItem *>( panel )->GetMenuItemIndex() );
}

static CEditorUISubMenuItem *AddRow( CEditorUISubMenu *sub, const char *name )
{
	auto *row = new CEditorUISubMenuItem( QString( name ), sub );
	sub->AddItem( row );
	row->SetCallback( UI_MOUSE_ENTER, EnterItem );
	row->SetCallback( UI_MOUSE_CLICKED, ClickItem );
	return row;
}

static void Mouse( CEditorUIMenu &menu, int x, int y, bool down )
{
	mouseX = x;
	mouseY = y;
	UI_MouseState_t mouse = { x, y, { down, false, false } };
	menu.UpdateMouse( mouse );
}

static void TestSubMenu( bool animate, bool flip )
{
	g_bAnimateMenus = animate;
	g_flCurTime = 10;
	g_flDeltaTime = 0.05;
	mouseX = mouseY = -10;
	CEditorUIMenu menu;
	auto *sub = new CEditorUISubMenu( QString( "Options" ) );
	menu.AddSubMenu( sub );
	sub->AddSeparator();
	sub->AddItem( nullptr );
	sub->SetCallback( UI_SUB_MENU_SHOW, SubMenuShow );
	sub->SetCallback( UI_SUB_MENU_HIDE, SubMenuHide );
	auto *entry = AddRow( sub, "Options" );
	entry->SetText( QString( "Toggle" ) );
	entry->SetItemProperty( ITEM_PROPERTY_BUTTON_TYPE );
	entry->SetShortcut( KEYACTION_NONE, "Custom" );
	entry->SetShortcut( KEYACTION_FILE_SAVE, nullptr );
	auto *box = new CEditorUICheckBox( 31, 32, 33 );
	entry->SetCheckBox( box );
	sub->AddSeparator();
	auto *more = AddRow( sub, "More" );
	auto *fly = new CEditorUISubMenu( QString( "Details" ) );
	more->SetFlyoutMenu( fly );
	fly->SetIsConnectionsFlyout();
	fly->SetCallback( UI_SUB_MENU_SHOW, SubMenuShow );
	fly->SetCallback( UI_SUB_MENU_HIDE, SubMenuHide );
	auto *first = AddRow( fly, "First" );
	auto *last = AddRow( fly, "Last" );
	first->SetIsFlyOutMenuItem( true );
	last->SetIsFlyOutMenuItem( true );
	fly->SetDefaultCheckedItemIndex( 1 );
	fly->SetCheckedItemIndex( 0 );
	fly->RevertToDefaultItemIndex();
	auto *other = new CEditorUISubMenu( QString( "Tools" ) );
	menu.AddSubMenu( other );
	auto *tool = AddRow( other, "Tool" );
	auto *button = new CEditorUIPushButton;
	button->SetText( QString( "Action" ), UI_SMALL_FONT );
	button->SetParentMenuItem( tool );
	tool->SetButton( button );
	menu.UpdateSize( 640, 480 );
	menu.Enable( flip ? 638 : 1, flip ? 478 : 1, 640, 480 );
	printf( "tree %d %d %d %d %d %d %d %d\n", animate, flip, sub->GetItems().Count(),
		entry->GetItemProperty(), more->GetFlyoutMenu() == fly, fly->IsFlyOut(),
		entry->GetIconControl() == box, sub->GetParentMenu() == &menu );
	for ( int i = 0; i < 5; ++i )
	{
		InspectMenu( menu );
		g_flCurTime += g_flDeltaTime;
	}
	for ( int i = 0; i < sub->GetItems().Count(); ++i )
	{
		auto *row = sub->GetItems()[i];
		int w, h, shortcut;
		row->GetItemSize( w, h, shortcut );
		printf( "row %d pos %d %d size %d %d %d %d\n", row->GetMenuItemIndex(),
			row->GetXPos(), row->GetYPos(), row->GetWidth(), w, h, shortcut );
	}
	entry->SetGreyedOut( true );
	InspectMenu( menu );
	entry->SetGreyedOut( false );
	Mouse( menu, box->GetXPos(), box->GetYPos(), true );
	Mouse( menu, box->GetXPos(), box->GetYPos(), false );
	Mouse( menu, button->GetXPos(), button->GetYPos(), true );
	Mouse( menu, button->GetXPos(), button->GetYPos(), false );
	printf( "checkbox %d title %d text %d\n", box->GetCheckBoxState(),
		sub->GetTitleLabel()->GetVisible(), entry->GetLabel()->GetVisible() );
	Mouse( menu, more->GetXPos() + 50, more->GetYPos() + 5, false );
	for ( int i = 0; i < 12; ++i )
	{
		menu.FrameUpdate();
		printf( "fly %d %d %d %d %d\n", i, fly->GetVisible(), first->GetVisible(), fly->GetXPos(), fly->GetYPos() );
		menu.Render();
		g_flCurTime += g_flDeltaTime;
	}
	more->SetGreyedOut( true );
	menu.Render();
	more->SetGreyedOut( false );
	Mouse( menu, entry->GetXPos() + 50, entry->GetYPos() + 5, false );
	for ( int i = 0; i < 9; ++i )
	{
		menu.FrameUpdate();
		printf( "hide %d %d\n", i, fly->GetVisible() );
		g_flCurTime += g_flDeltaTime;
	}
	Mouse( menu, more->GetXPos() + 50, more->GetYPos() + 5, true );
	menu.FrameUpdate();
	Mouse( menu, more->GetXPos() + 50, more->GetYPos() + 5, false );
	g_flCurTime += 0.5;
	menu.FrameUpdate();
	g_flCurTime += 0.2;
	menu.FrameUpdate();
	const int x = last->GetXPos() + 50, y = last->GetYPos() + 4;
	printf( "nested hit %d %d\n", menu.IsMouseInPanel( x, y ), last->GetVisible() );
	Mouse( menu, x, y, true );
	Mouse( menu, x, y, false );
	menu.FrameUpdate();
	printf( "closed %d\n", !menu.GetVisible() );
	g_pUIManager->SetFocusPanel( nullptr );
}

// This probe reads only the chamber's export counters. Keep the selection
// helpers and their full editor dependencies out of the test executable.
CCarat::CCarat() {}
CVoxelTestChamber g_TestChamber;
// This headless probe supplies its own window without linking the editor UI.
void CQP2EditorMainWindow::closeEvent( QEvent * ) {}
static CQP2EditorMainWindow window;
static bool enabled, numbers, hover;
static CEditorUIPanel icon;
static CEditorUILabel labels[10];
static int nextLabel;
CQP2EditorMainWindow *GetMainWindow() { return &window; }
bool CQP2EditorMainWindow::IsBudgetBarEnabled() { return enabled; }
bool CQP2EditorMainWindow::ShouldShowBudgetNumbers() { return numbers; }
CEditorUILabel toolbarTooltip;
CEditorUILabel paletteLabels[4];
CEditorUILabel *CEditorUIManager::CreateLabel()
{
	static int count;
	if ( testingBudget ) return &labels[nextLabel++];
	if ( count < 4 ) return &paletteLabels[count++];
	return &toolbarTooltip;
}
CEditorUIPanel *CEditorUIManager::CreateUIPanel()
{
	static CEditorUIPanel panels[2];
	static int count;
	if ( testingBudget ) return &icon;
	if ( count >= 2 ) abort();
	return &panels[count++];
}
void CEditorUIManager::GetMousePos( int &x, int &y )
{
	if ( !testingBudget ) { x = mouseX; y = mouseY; return; }
	x = icon.GetXPos() + ( hover ? 0 : icon.GetWidth() );
	y = icon.GetYPos();
}
void qglColor( const QColor &c ) { printf( "gradient %08x\n", c.rgba ); }
float GetPulsingAlpha() { return 0.63f; }
QColor QColorLerp( const QColor &a, const QColor &b, float t )
{
	printf( "lerp %08x %08x %.9g\n", a.rgba, b.rgba, t );
	QColor result = { 0x80000000u | unsigned( int( 255 * t ) ) };
	return result;
}

static void TestBudget()
{
	testingBudget = true;
	CEditorUIBudgetBar bar;
	bar.LoadResources();
	const ExportLimitData_t counts[] = {
		{ 0, 0, 0, 0 }, { 1225, 0, 0, 0 }, { 1226, 0, 0, 0 },
		{ 1750, 8192, 65536, 512 }, { 1751, 8193, 65537, 513 },
		{ 12, 6100, 81000, 380 }, { 1450, 8350, 50100, 335 },
		{ 0, 0, 49000, 0 }, { 0, 0, 0, 600 }, { 500, 300, 450, 15 }
	};
	const int heights[] = { 160, 721, 1080 };
	for ( int pass = 0; pass < ARRAYSIZE( heights ); ++pass )
	{
		GetViewport()->m_nCurHeight = heights[pass];
		bar.UpdateSize( 1280, heights[pass] );
		for ( int i = 0; i < ARRAYSIZE( counts ); ++i )
		{
			enabled = pass != 0 || i != 4;
			numbers = pass == 2;
			hover = pass != 1;
			bar.SetEnabled( pass != 1 );
			bar.SetVisible( i != 6 );
			g_TestChamber.m_exportLimit = counts[i];
			bar.FrameUpdate();
			printf( "bar %d %d over %d icon %d %d %u %d %d %d\n", pass, i, bar.IsOverLimits(),
				icon.GetVisible(), icon.GetEnabled(), icon.GetTexture(), icon.GetXPos(), icon.GetYPos(), icon.GetWidth() );
			for ( int j = 0; j < nextLabel; ++j )
			{
				int x, y;
				labels[j].GetPos( x, y );
				printf( "label %d %d %d %d %08x\n", j, x, y, labels[j].GetVisible(), labels[j].GetTextColor().rgba );
			}
			bar.Render();
		}
	}
}

static void TimerChanged( CEditorUIPanel *panel )
{
	printf( "timer callback %d\n", static_cast<CEditorUITimerItem *>( panel )->GetTime() );
}

static void TestTimer()
{
	CEditorUISubMenu parent( QString( "Options" ) );
	auto *timer = new CEditorUITimerItem( QString( "Timer" ), &parent );
	parent.AddItem( timer );
	timer->SetCallback( UI_MOUSE_CLICKED, TimerChanged );
	timer->UpdateSize( 640, 480 );
	int width, height, shortcut;
	timer->GetItemSize( width, height, shortcut );
	printf( "timer initial %d size %d %d %d\n", timer->GetTime(), width, height, shortcut );
	timer->SetItemPos( 30, 50, 165, 17 );
	timer->SetVisible( true );
	mouseX = mouseY = -1;
	for ( int t = 0; t <= 30; ++t )
	{
		timer->SetTime( t );
		timer->Render();
	}
	const int clicks[][4] = {
		{0,3,1,1}, {3,26,24,1}, {9,4,5,1}, {29,4,5,1}, {30,4,5,1},
		{30,4,29,1}, {10,4,52,1}, {3,4,32,1}, {0,4,32,1},
		{6,4,25,1}, {6,27,5,1}, {6,50,5,1}, {6,4,5,0}, {6,4,5,2}
	};
	for ( const auto &step : clicks )
	{
		timer->SetTime( step[0] );
		timer->SetEnabled( step[3] != 0 );
		timer->SetVisible( step[3] != 2 );
		mouseX = timer->GetXPos() + step[1];
		mouseY = timer->GetYPos() + step[2];
		UI_MouseState_t mouse = { mouseX, mouseY, {} };
		for ( int frame = 0; frame < 4; ++frame )
		{
			mouse.m_Buttons[UI_MOUSE_LEFT] = frame == 1 || frame == 2;
			timer->UpdateMouse( mouse );
			timer->Render();
		}
		printf( "timer step %d %d %d %d result %d color %d\n", step[0], step[1], step[2],
			step[3], timer->GetTime(), timer->GetCurrentColor() );
	}
	g_pUIManager->SetFocusPanel( nullptr );
}

void TestMenusAndBudget()
{
	TestMenu();
	KeyBindings_Initialize();
	TestSubMenu( false, false );
	TestSubMenu( true, true );
	TestTimer();
	TestBudget();
}

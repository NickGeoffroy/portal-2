#include "../editoruidraggablebutton.h"
#include "../editoruibordercontrols.h"
#include "../editoruisubmenu.h"
#include <stdio.h>

static CEditorUIPalette *palette;
static CEditorUIDraggableButton *cells[32];
static int cellCount;
static CEditorItemFactory::ItemData data[2];
extern CEditorUILabel paletteLabels[4];
void TestCallbacks();
void TestMenusAndBudget();
static CEditorUIMainMenu menu;
static CEditorUIToolbar toolbar;
static CEditorUIPushButton buttons[7];
static int buttonCount;
static bool topMenuVisible;
extern CEditorUILabel toolbarTooltip;
void SetProbeMouse( int x, int y );
static float borderScale;
double g_flCurTime, g_flDeltaTime;
ViewportOperationState_t g_nOpState;

// Keep the full editor out of this executable. The client uses utils.obj.
bool IsPointInQuad( int x, int y, int w, int h, int mx, int my )
{
	return mx >= x && mx < x + w && my >= y && my < y + h;
}

unsigned CEditorItemFactory::GetItemDataCount() const { return ARRAYSIZE( data ); }
const CEditorItemFactory::ItemData &CEditorItemFactory::GetItemDataFromIndex( int index ) const { return data[index]; }
CEditorUIDraggableButton *CEditorUIManager::CreateUIDraggableButton()
{
	if ( cellCount == ARRAYSIZE( cells ) ) abort();
	return cells[cellCount++] = new CEditorUIDraggableButton( palette );
}
CEditorUIPushButton *CEditorUIManager::CreateUIPushButton()
{
	if ( buttonCount == ARRAYSIZE( buttons ) ) abort();
	return &buttons[buttonCount++];
}
bool CEditorUIManager::IsAnyTopMenuVisible() { return topMenuVisible; }
void CEditorUIManager::ShowTopMenu( UITopMenus_t id ) { printf( "switch %d\n", id ); }
CEditorUIPalette *CEditorUIManager::GetPallete() const { return palette; }
CEditorUIMainMenu *CEditorUIManager::GetMainMenu() const { return &menu; }
CEditorUIToolbar *CEditorUIManager::GetToolbar() const { return &toolbar; }
float CEditorUIManager::GetBorderAlphaScale() { return borderScale; }
void CEditorUIManager::HidePalette() { puts( "hide" ); }
bool CQP2EditorViewport::ClearSelection() { puts( "clear" ); return false; }
void CQP2EditorViewport::PlaceItemAtMouseCursor( int index, int type )
{
	printf( "place %d %d\n", index, type );
}
void CQP2EditorViewport::StartItemDragCreation( int x, int y, int index, int type )
{
	printf( "drag %d %d %d %d\n", x, y, index, type );
}
unsigned CQP2EditorViewport::LoadOpenGLTexture( const QString &name )
{
	printf( "load %s\n", name.Get() );
	if ( !strcmp( name.Get(), "palette/_blank.png" ) ) return 120;
	if ( !strcmp( name.Get(), "first.png" ) ) return 121;
	if ( !strcmp( name.Get(), "last.png" ) ) return 122;
	if ( !strcmp( name.Get(), "palette/budget_error.png" ) ) return 132;
	if ( !strcmp( name.Get(), "palette/menu_item_checkmark.png" ) ) return 133;
	if ( !strcmp( name.Get(), "palette/menu_item_radiobutton_unselected.png" ) ) return 134;
	if ( !strcmp( name.Get(), "palette/flyout_menu_icon.png" ) ) return 135;
	if ( !strcmp( name.Get(), "palette/timer_button_up.png" ) ) return 136;
	if ( !strcmp( name.Get(), "palette/timer_button_down.png" ) ) return 137;
	if ( !strcmp( name.Get(), "palette/lcd_start.png" ) ) return 138;
	if ( !strcmp( name.Get(), "palette/lcdnoreset.png" ) ) return 139;
	if ( !strcmp( name.Get(), "palette/lcdtimer.png" ) ) return 140;
	if ( !strcmp( name.Get(), "palette/lcd_null.png" ) ) return 141;
	if ( !strcmp( name.Get(), "palette/mainmenu.png" ) ) return 142;
	if ( !strcmp( name.Get(), "palette/toolbar_view.png" ) ) return 143;
	if ( !strcmp( name.Get(), "palette/toolbar_play.png" ) ) return 144;
	if ( !strcmp( name.Get(), "palette/toolbar_undo.png" ) ) return 145;
	if ( !strcmp( name.Get(), "palette/toolbar_redo.png" ) ) return 146;
	int digit;
	if ( sscanf( name.Get(), "palette/lcd000%d.png", &digit ) == 1 ) return 150 + digit;
	return 131;
}
void CQP2EditorViewport::Draw2DTriangleFilled( int x, int y, int a, int b, int c, int d, const QColor &color )
{
	printf( "triangle %d %d %d %d %d %d %08x\n", x, y, a, b, c, d, color.rgba );
}
void glEnable( int mode ) { printf( "enable %x\n", mode ); }
void glDisable( int mode ) { printf( "disable %x\n", mode ); }
void glBindTexture( int mode, int id ) { printf( "bind %x %d\n", mode, id ); }
void glColor4ub( unsigned char r, unsigned char g, unsigned char b, unsigned char a )
{
	printf( "color %d %d %d %d\n", r, g, b, a );
}
void glBegin( int mode, int count ) { printf( "begin %x %d\n", mode, count ); }
void glTexCoord2f( float u, float v ) { printf( "uv %.8f %.8f\n", u, v ); }
void glVertex3f( float x, float y, float z ) { printf( "xyz %.2f %.2f %.2f\n", x, y, z ); }
void glEnd() { puts( "end" ); }

static void TestDrag()
{
	GetViewport()->m_nCurHeight = 721;
	CEditorUIDraggableButton button( palette );
	button.SetPos( 50, 20 );
	button.SetSize( 48, 41 );
	button.SetTexture( 71 );
	QColor color = { 0xab3579ef };
	button.SetColor( UI_NORMAL_COLOR, color );
	g_bAnimateMenus = true;
	g_flCurTime = 10;
	SetProbeMouse( -1, -1 );
	palette->ShowPalette();
	for ( int i = 0; i <= 16; ++i )
	{
		g_flCurTime = 10 + i * .01;
		palette->FrameUpdate();
		printf( "open %.9g %d\n", palette->GetCurrentPaletteWidth(), palette->IsSliding() );
		palette->Render();
		button.Render();
	}
	button.SetAlphaScale( 0.6f );
	for ( int pass = 0; pass < 4; ++pass )
	{
		if ( pass ) button.SetIndex( 1, 1 );
		const struct Step { int x, y, mask; } steps[] = {
			{ 60,30,0 }, { 60,30,1 }, { 68,30,1 }, { 68,30,0 },
			{ 60,30,1 }, { 68,31,1 }, { 80,40,1 }, { 80,40,0 },
			{ 63,36,1 }, { 57,30,1 }, { 57,30,0 }, { 70,30,2 },
			{ 89,30,2 }, { 89,30,0 }, { 0,0,0 }
		};
		for ( int i = 0; i < ARRAYSIZE( steps ); ++i )
		{
			if ( pass == 2 && i == 0 ) palette->HidePalette( true );
			if ( pass == 2 || pass == 3 )
			{
				g_flCurTime += .01;
				palette->FrameUpdate();
				if ( pass == 3 && i == 2 ) palette->ShowPalette();
				if ( pass == 3 && i == 5 ) SetProbeMouse( 90, 240 );
				palette->Render();
			}
			UI_MouseState_t mouse = { steps[i].x, steps[i].y, {} };
			mouse.m_Buttons[UI_MOUSE_LEFT] = steps[i].mask == 1;
			mouse.m_Buttons[UI_MOUSE_RIGHT] = steps[i].mask == 2;
			printf( "move %d %d\n", pass, i );
			button.UpdateMouse( mouse );
			if ( i == 0 || i == 14 ) button.Render();
			if ( i == 0 ) { button.SetVisible( true ); button.Render(); }
		}
	}
	button.SetVisible( false );
	button.Render();
	button.SetVisible( true );
	button.SetEnabled( false );
	button.Render();
	palette->SetActiveItemButton( nullptr );
	palette->HidePalette( false );
}

static void TestTopControls( int width, int height )
{
	menu.UpdateSize( width, height );
	toolbar.UpdateSize( width, height );
	printf( "top %d %d menu %d %d %d %d %d toolbar %d %d %d %d focus %d %d\n",
		width, height, menu.GetWidth(), menu.GetHeight(), menu.GetRightXPos(), menu.GetBottomYPos(),
		menu.GetTopMenuYPos(), toolbar.GetXPos(), toolbar.GetYPos(), toolbar.GetWidth(),
		toolbar.GetHeight(), menu.CanHaveFocus(), toolbar.CanHaveFocus() );
	for ( int i = 0; i < TOP_MENU_COUNT; ++i )
		printf( "popup %d %d\n", i, menu.GetTopMenuXPos( UITopMenus_t( i ) ) );
	const int xs[] = { -1, 0, menu.GetRightXPos() - 1, menu.GetRightXPos() };
	const int ys[] = { -1, 0, menu.GetHeight() - 1, menu.GetHeight() };
	for ( int x : xs )
		for ( int y : ys )
			printf( "hit %d %d %d\n", x, y, menu.IsMouseInMenu( x, y ) );

	topMenuVisible = false;
	for ( int i = 0; i < buttonCount; ++i )
	{
		auto &button = buttons[i];
		int x = button.GetXPos(), y = button.GetYPos();
		printf( "top button %d %d %d %d %d %u\n", i, x, y,
			button.GetWidth(), button.GetHeight(), button.GetTexture() );
		SetProbeMouse( x, y );
		menu.FrameUpdate();
		topMenuVisible = true;
		menu.FrameUpdate();
		for ( int frame = 0; frame < 3; ++frame )
		{
			UI_MouseState_t mouse = { x, y, { frame == 1, false, false } };
			menu.UpdateMouse( mouse );
			toolbar.UpdateMouse( mouse );
			button.UpdateMouse( mouse );
			borderScale = frame == 1 ? 0.64f : 1.f;
			printf( "top color %d %d\n", menu.GetCurrentColor(), toolbar.GetCurrentColor() );
			menu.Render();
			toolbar.Render();
			button.Render();
			toolbarTooltip.Render();
		}
		SetProbeMouse( x + button.GetWidth() - 1, y + button.GetHeight() - 1 );
		menu.FrameUpdate();
		borderScale = 0;
		menu.Render();
		toolbar.Render();
		printf( "fade button %d tooltip %d\n", button.GetVisible(), toolbarTooltip.GetVisible() );
		SetProbeMouse( x + button.GetWidth(), y + button.GetHeight() );
		menu.FrameUpdate();
		borderScale = 1;
		toolbar.Render();
		toolbarTooltip.Render();
	}
	g_pUIManager->SetFocusPanel( nullptr );
}

static void TestBorders( int w, int h )
{
	auto *view = GetViewport();
	view->m_nCurWidth = w;
	view->m_nCurHeight = h;
	view->minCameraDistance = 5;
	view->maxCameraDistance = 55;
	view->cameraDistance = 27;
	palette->UpdateSize( w, h );
	printf( "palette %d %d %d %d %d %d\n", palette->GetPaletteXPos(), palette->GetPaletteWidth(),
		palette->GetTopYPos(), palette->GetBottomYPos(), palette->GetWidth(), palette->GetHeight() );
	for ( auto *cell : cells )
	{
		int index, subtype;
		cell->GetIndex( index, subtype );
		printf( "cell %d %d %d %d %d %u\n", index, subtype, cell->GetXPos(), cell->GetYPos(), cell->GetWidth(), cell->GetTexture() );
	}
	g_bAnimateMenus = false;
	g_nOpState = OPRT_READY;
	const int px = palette->GetPaletteXPos(), py = cells[0]->GetYPos() - 5;
	const int positions[][2] = { {-1,h/2}, {0,h/2}, {px,h/2}, {px+6,py+5},
		{px,py-26}, {px+palette->GetPaletteWidth(),py}, {palette->GetWidth()-1,1}, {w,h} };
	for ( const auto &p : positions )
	{
		int x = p[0], y = p[1];
		SetProbeMouse( x, y );
		UI_MouseState_t mouse = { x, y, { y == 1, false, false } };
		palette->UpdateMouse( mouse );
		cells[0]->UpdateMouse( mouse );
		palette->FrameUpdate();
		printf( "hit palette %d %d %d %d %d %d\n", x, y, palette->IsMouseOnSidebar( x, y ),
			palette->IsMouseOnPalette( x, y ), palette->IsMouseInActivePalette( x, y ), palette->IsPaletteVisible() );
		palette->Render();
		for ( auto &label : paletteLabels ) label.Render();
	}
	palette->HidePalette( false );
	g_bAnimateMenus = true;
	TestTopControls( w, h );
	CEditorUIBorderControls border;
	printf( "border %d %d focus %d\n", w, h, border.CanHaveFocus() );
	border.LoadResources();
	border.UpdateSize( w, h );
	// Record every change of region along the sides and across the toolbar.
	for ( int x = w - h / 40 - 1; x <= w; ++x )
	{
		int last = -1;
		for ( int y = -1; y <= h; ++y )
		{
			int hit = border.GetActiveBorderControl( x, y );
			if ( hit != last ) printf( "vertical %d %d %d\n", x, y, hit );
			last = hit;
		}
	}
	int rows[] = { -1, 0, h / 40, 65, 66, h / 3, 2 * ( h / 3 ), h - 1, h };
	for ( int i = 0; i < ARRAYSIZE( rows ); ++i )
	{
		int last = -1;
		for ( int x = -1; x <= w; ++x )
		{
			int hit = border.GetActiveBorderControl( x, rows[i] );
			if ( hit != last ) printf( "horizontal %d %d %d\n", x, rows[i], hit );
			last = hit;
		}
	}
	for ( int state = VIEW_READY; state <= VIEW_PANZOOM; ++state )
	{
		view->m_nViewState = ViewportViewState_t( state );
		for ( int op = 0; op < 4; ++op )
		{
			g_nOpState = op ? ViewportOperationState_t( 12 + op ) : OPRT_READY;
			borderScale = op ? 0.64f : 1.0f;
			printf( "render %d %d\n", state, g_nOpState );
			border.Render();
		}
	}
	borderScale = 0;
	g_nOpState = OPRT_READY;
	g_flCurTime = 27.1;
	g_flDeltaTime = 0.05;
	border.SetZoomed();
	for ( int i = 0; i < 22; ++i )
	{
		printf( "fade %d\n", i );
		view->cameraDistance = 5.0f + i * 2;
		border.Render();
		g_flCurTime += g_flDeltaTime;
		border.FrameUpdate();
	}
	borderScale = 1;
	border.SetVisible( false );
	border.Render();
	border.SetVisible( true );
	border.SetEnabled( false );
	border.Render();
}

int TestPaletteTab()
{
	CEditorUIPalette grid;
	palette = &grid;
	grid.LoadResources();
	g_bAnimateMenus = false;
	paletteLabels[0].SetText( QString( "Voorwerpen" ), true );
	int width, height;
	paletteLabels[0].GetTextSize( width, height );
	if ( width != 80 ) return 1;
	const int sizes[][2] = { {640,480}, {1280,720}, {1920,1080}, {3840,2160}, {640,480} };
	for ( const auto &size : sizes )
	{
		grid.UpdateSize( size[0], size[1] );
		grid.ShowPalette();
		int x, y;
		paletteLabels[0].GetPos( x, y );
		const int left = grid.GetPaletteXPos();
		const int right = left + ( size[1] == 2160 ? 185 : 96 );
		const int mid = y + height / 2;
		if ( grid.IsSliding() || x - left < 8 || abs( ( x - left ) - ( right - x - width ) ) > 1 ) return 2;
		for ( int i = left - 1; i <= right; ++i )
		{
			const bool inside = i >= left && i < right;
			if ( grid.IsMouseInActivePalette( i, mid ) != inside || grid.IsMouseOnPalette( i, mid ) != inside ) return 3;
		}
		UI_MouseState_t mouse = { right - 1, mid, {} };
		mouse.m_Buttons[UI_MOUSE_LEFT] = true;
		grid.UpdateMouse( mouse );
		if ( !grid.IsPaletteVisible() ) return 4;
		mouse.m_Buttons[UI_MOUSE_LEFT] = false;
		grid.UpdateMouse( mouse );
		printf( "tab %dx%d label %d..%d tab %d..%d\n", size[0], size[1], x, x + width, left, right );
	}
	UI_MouseState_t outside = { grid.GetPaletteXPos() + 96, cells[0]->GetYPos() - 18, {} };
	outside.m_Buttons[UI_MOUSE_LEFT] = true;
	grid.UpdateMouse( outside );
	if ( grid.IsPaletteVisible() || grid.IsMouseInActivePalette( outside.m_nX - 1, outside.m_nY ) ) return 5;
	for ( auto *cell : cells ) delete cell;
	palette = nullptr;
	return 0;
}

void TestViewportControls()
{
	CEditorUIPalette grid;
	palette = &grid;
	data[0].subtypes.AddToTail();
	data[0].subtypes[0].paletteIcon = QString( "first.png" );
	data[0].subtypes[0].paletteName = QString( "First" );
	data[0].subtypes[0].palettePos.Init( 0, 0, 0 );
	data[1].subtypes.AddToTail();
	data[1].subtypes.AddToTail();
	data[1].subtypes[1].paletteIcon = QString( "last.png" );
	data[1].subtypes[1].paletteName = QString( "Last" );
	data[1].subtypes[1].palettePos.Init( 3, 7, 0 );
	grid.LoadResources();
	if ( cellCount != 32 ) abort();
	grid.UpdateSize( 1280, 721 );
	TestCallbacks();
	TestDrag();
	menu.LoadResources();
	toolbar.LoadResources();
	if ( buttonCount != ARRAYSIZE( buttons ) ) abort();
	TestBorders( 640, 480 );
	TestBorders( 1280, 721 );
	TestBorders( 1920, 1080 );
	TestBorders( 3840, 2160 );
	menu.SetVisible( false );
	toolbar.SetVisible( false );
	menu.Render();
	toolbar.Render();
	menu.SetVisible( true );
	toolbar.SetVisible( true );
	menu.SetEnabled( false );
	toolbar.SetEnabled( false );
	menu.Render();
	toolbar.Render();
	// The budget bar queries the palette width during layout.
	TestMenusAndBudget();
	for ( auto *cell : cells ) delete cell;
	palette = nullptr;
}

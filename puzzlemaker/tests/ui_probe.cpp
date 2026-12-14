#include "../editoruisubmenuitem.h"
#include <stdio.h>

#include "service_fixture.h"
CPuzzleMaker g_PuzzleMaker;
CEditorItemFactory g_ItemManager;
// Keep these test doubles independent of the full manager and its services.
CEditorUIManager::CEditorUIManager() = default;
CEditorUIManager::~CEditorUIManager() = default;
static CEditorUIManager manager;
CEditorUIManager *g_pUIManager = &manager;
static CEditorUIPanel *focus;
#include "viewport_fixture.h"
static CQP2EditorViewport viewport;
CQP2EditorViewport *GetViewport() { return &viewport; }
void CEditorUIManager::SetFocusPanel( CEditorUIPanel *panel )
{
	if ( focus ) focus->SetFocus( false );
	focus = panel;
	if ( focus ) focus->SetFocus( true );
	printf( "focus %d\n", focus != nullptr );
}
CEditorUIPanel *CEditorUIManager::GetFocusPanel() const { return focus; }
void CEditorItemFactory::EmitSound( EditorSoundEvent_t sound ) { printf( "sound %d\n", sound ); }

static void PrintText( const wchar_t *text )
{
	if ( !text ) printf( "null" );
	else while ( *text ) printf( "%04x", *text++ );
	puts( "" );
}

static unsigned scale = 1;
const QFont &CEditorUIManager::GetFont( UI_TextFont_t font )
{
	static QFont result;
	result.m_FontHandle = font == UI_FIXED_TINY_FONT ? 0 : ( font + 1 ) * scale;
	printf( "font %d %lu\n", font, result.m_FontHandle );
	return result;
}
void CEditorUIManager::GetLocalizedString( const QString &text, wchar_t **out, bool localize )
{
	printf( "lookup %s %d\n", text.Get(), localize );
	const wchar_t *value = localize ? L"Terug \x2190" : ( text.Length() ? L" abc" : L"" );
	if ( localize && text == "PORTAL2_PuzzleEditor_MainMenu_File" ) value = L"Bestand";
	if ( localize && text == "PORTAL2_PuzzleEditor_MainMenu_Edit" ) value = L"Bewerken";
	if ( localize && text == "PORTAL2_PuzzleEditor_MainMenu_Help" ) value = L"Help";
	if ( localize && text == "Voorwerpen" ) value = L"Voorwerpen";
	*out = new wchar_t[wcslen( value ) + 1];
	wcscpy( *out, value );
}
void CPuzzleMaker::GetTextSize( unsigned long font, const wchar_t *text, int &width, int &height )
{
	width = font * wcslen( text );
	height = 10 + font;
	printf( "measure %lu ", font );
	PrintText( text );
}
void CEditorUIManager::AddText( wchar_t *text, int x, int y, UI_TextFont_t font, const QColor &color )
{
	printf( "draw %d %d %d %08x ", x, y, font, color.rgba );
	PrintText( text );
}
void CQP2EditorViewport::Draw2DBoxOutline( int x, int y, int w, int h, const QColor &c )
{
	printf( "outline %d %d %d %d %08x\n", x, y, w, h, c.rgba );
}
void CQP2EditorViewport::Draw2DQuadFilled( int x, int y, int w, int h, QColor c )
{
	printf( "fill %d %d %d %d %08x\n", x, y, w, h, c.rgba );
}
void CQP2EditorViewport::Draw2DTexturedQuad( int x, int y, int w, int h, unsigned texture, QColor c )
{
	printf( "quad %d %d %d %d %u %08x\n", x, y, w, h, texture, c.rgba );
}
static void ParentClick( CEditorUIPanel * ) { puts( "parent click" ); }
static void Changed( CEditorUIPanel *panel )
{
	printf( "change %d\n", static_cast<CEditorUICheckBox *>( panel )->GetCheckBoxState() );
}

static void Inspect( CEditorUILabel &label )
{
	int x, y, w, h;
	label.GetPos( x, y );
	label.GetTextSize( w, h );
	printf( "label %d %d %d %d %d %d %08x\n", x, y, w, h,
		label.GetVisible(), label.GetDrawBorder(), label.GetTextColor().rgba );
	label.Render();
}

class TestBox : public CEditorUICheckBox
{
public:
	TestBox() : CEditorUICheckBox( 51, 72, 93 ) {}
	void Click() { ButtonClicked(); }
	void SelectTint( int i ) { m_eCurrentColor = UI_ColorTypes_t( i ); }
};

template <UI_CallbackTypes_t event>
static void LogEvent( CEditorUIPanel *panel )
{
	printf( "event %d focus %d color %d\n", event, panel->GetFocus(), panel->GetCurrentColor() );
}

static void InspectPanel( CEditorUIPanel &panel )
{
	int x, y, w, h;
	panel.GetPos( x, y );
	panel.GetSize( w, h );
	printf( "panel %d %d %d %d %d %d %d %d flags %d %d %d %d %d %d texture %u color %d",
		x, y, w, h, panel.GetXPos(), panel.GetYPos(), panel.GetWidth(), panel.GetHeight(),
		panel.GetEnabled(), panel.GetGreyedOut(), panel.GetVisible(), panel.GetBorderVisible(),
		panel.CanHaveFocus(), panel.GetFocus(), panel.GetTexture(), panel.GetCurrentColor() );
	for ( int i = 0; i < UI_COLOR_TYPE_COUNT; ++i )
		printf( " %08x", panel.GetColor( UI_ColorTypes_t( i ) ).rgba );
	puts( "" );
	panel.Render();
}

static void TestMouse( CEditorUIPanel &panel )
{
	panel.SetCallback( UI_MOUSE_CLICKED, LogEvent<UI_MOUSE_CLICKED> );
	panel.SetCallback( UI_MOUSE_PRESSED, LogEvent<UI_MOUSE_PRESSED> );
	panel.SetCallback( UI_MOUSE_DOWN, LogEvent<UI_MOUSE_DOWN> );
	panel.SetCallback( UI_MOUSE_RELEASED, LogEvent<UI_MOUSE_RELEASED> );
	panel.SetCallback( UI_MOUSE_ENTER, LogEvent<UI_MOUSE_ENTER> );
	panel.SetCallback( UI_MOUSE_LEAVE, LogEvent<UI_MOUSE_LEAVE> );
	panel.SetCallback( UI_MOUSE_HOVER, LogEvent<UI_MOUSE_HOVER> );
	panel.SetPos( -3, 10 );
	panel.SetSize( 11, 12 );
	for ( int y = 9; y <= 22; ++y )
	{
		for ( int x = -4; x <= 8; ++x ) printf( "%d", panel.IsMouseInPanel( x, y ) );
		puts( "" );
	}
	// Click, drag off, re-enter held, press elsewhere, overlap buttons and
	// toggle visibility or input handling while the left button is down.
	const struct Step { int x, buttons, flags; } steps[] = {
		{ -3,0 }, { 7,1 }, { 7,1 }, { 7,0 }, { 7,1 }, { 8,1 }, { 8,0 },
		{ 1,1 }, { 8,1 }, { 1,1 }, { 1,0 }, { 8,1 }, { 1,1 }, { 1,0 },
		{ 1,2 }, { 1,4 }, { 1,0 }, { 1,7 }, { 8,0 }, { 1,1 }, { 1,0,1 },
		{ 1,1,1 }, { 1,0,1 }, { 1,1 }, { 8,0,2 }, { 8,0 }, { 1,1 },
		{ 1,0,4 }, { 1,0 }, { 8,0 }
	};
	CEditorUIPanel other;
	for ( int mode = 0; mode < 3; ++mode )
	{
		panel.SetCanHaveFocus( mode == 0 );
		if ( mode == 2 ) manager.SetFocusPanel( &other );
		for ( int i = 0; i < ARRAYSIZE( steps ); ++i )
		{
			const Step &s = steps[i];
			panel.SetVisible( !( s.flags & 1 ) );
			panel.SetGreyedOut( ( s.flags & 2 ) != 0 );
			panel.SetEnabled( !( s.flags & 4 ) );
			UI_MouseState_t mouse = { s.x, 10, {} };
			for ( int j = 0; j < UI_MOUSE_BUTTON_COUNT; ++j )
				mouse.m_Buttons[j] = ( s.buttons & ( 1 << j ) ) != 0;
			printf( "step %d %d\n", mode, i );
			panel.UpdateMouse( mouse );
			InspectPanel( panel );
		}
		manager.SetFocusPanel( nullptr );
	}
}

static void TestControls()
{
	CEditorUIPanel panel;
	InspectPanel( panel );
	panel.SetWidth( 13 );
	panel.SetHeight( 18 );
	panel.SetBorderVisible( true );
	panel.UpdateSize( 200, 300 );
	for ( int i = 0; i < UI_COLOR_TYPE_COUNT; ++i )
	{
		QColor color = { 0xab123400u + i };
		panel.SetColor( UI_ColorTypes_t( i ), color );
		panel.SetCurrentColor( UI_ColorTypes_t( i ) );
		panel.SetTexture( i % 2 ? 19 : 0 );
		InspectPanel( panel );
	}
	TestMouse( panel );

	CEditorUISubMenuItem parent( QString( "Parent" ), nullptr );
	parent.SetCallback( UI_MOUSE_CLICKED, ParentClick );
	CEditorUIPushButton button;
	button.SetTextFont( UI_SMALL_FONT );
	button.UpdateSize( 200, 300 );
	printf( "empty %d %d\n", button.GetLabel() == nullptr, button.GetParentMenuItem() == nullptr );
	button.SetPos( -8, 41 );
	button.SetText( QString( "#Back" ), UI_SMALL_FONT );
	CEditorUILabel *first = button.GetLabel();
	InspectPanel( button );
	Inspect( *first );
	button.SetVisible( true );
	button.SetSize( 24, 32 );
	button.SetPos( 8, 19 );
	InspectPanel( button );
	button.SetText( QString( "#Cancel" ), UI_LARGE_FONT );
	printf( "label reused %d\n", first == button.GetLabel() );
	button.SetTextFont( UI_MEDIUM_FONT );
	scale = 3;
	button.UpdateSize( 300, 400 );
	InspectPanel( button );
	scale = 1;
	button.SetParentMenuItem( &parent );
	button.PlayClickSound( true );
	button.PlayHoverSound( true );
	TestMouse( button );
}

void TestViewportControls();
int TestPaletteTab();

int main( int argc, char **argv )
{
	if ( argc == 2 && !strcmp( argv[1], "-palette" ) ) return TestPaletteTab();
	CEditorUILabel label;
	Inspect( label );
	label.SetVisible( true );
	label.UpdateSize();
	Inspect( label );
	label.SetPos( -11, 37 );
	label.SetText( QString( "#Back" ), true );
	Inspect( label );
	QColor color = { 0x7f102030 };
	label.SetTextColor( color );
	label.SetDrawBorder( true );
	label.AddText( QString( " abc" ), false );
	label.AddText( QString( "#Back" ), true );
	for ( int i = 0; i < UI_TEXT_FONT_COUNT; ++i )
	{
		label.SetTextFont( UI_TextFont_t( i ) );
		Inspect( label );
		scale = 2;
		label.UpdateSize();
		Inspect( label );
		scale = 1;
	}
	label.SetText( QString( "" ), false );
	Inspect( label );
	label.SetVisible( false );
	label.AddText( QString( " abc" ), false );
	Inspect( label );

	TestBox box;
	CEditorUISubMenuItem parent( QString( "Parent" ), nullptr );
	parent.SetCallback( UI_MOUSE_CLICKED, ParentClick );
	printf( "initial %d\n", box.GetCheckBoxState() );
	box.SetCallback( UI_CHECKBOX_CHANGE, Changed );
	box.SetPos( 35, 40 );
	box.SetSize( 77, 99 );
	for ( int flags = 0; flags < 8; ++flags )
	{
		box.SetEnabled( ( flags & 1 ) != 0 );
		box.SetVisible( ( flags & 2 ) != 0 );
		box.SetGreyedOut( ( flags & 4 ) != 0 );
		for ( int i = 0; i < 3; ++i )
		{
			box.SetCheckBoxState( UI_CheckBoxState_t( i ) );
			printf( "box %d %d\n", flags, box.GetCheckBoxState() );
			for ( int j = 0; j < UI_COLOR_TYPE_COUNT; ++j )
			{
				box.SelectTint( j );
				box.Render();
			}
			box.SetParentMenuItem( ( flags & 4 ) ? &parent : nullptr );
			box.Click();
		}
	}
	box.SetGreyedOut( false );
	UI_MouseState_t mouse = { 40, 45, {} };
	for ( int i = 0; i < 4; ++i )
	{
		mouse.m_Buttons[UI_MOUSE_LEFT] = ( i == 1 );
		if ( i == 3 ) mouse.m_nX = 0;
		box.UpdateMouse( mouse );
		box.Render();
	}
	TestControls();
	TestViewportControls();
	return 0;
}

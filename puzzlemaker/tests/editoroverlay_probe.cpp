#include "../editorgraphics.h"
#include "../editoruimanager.h"
#include "viewport_fixture.h"
#define PUZZLEMAKER_TEST_EDITOR_OVERLAY
#include "service_fixture.h"
#include <stdio.h>

static bool passed = true;
#define CHECK( value ) do { if ( !( value ) ) { printf( "Overlay mismatch at line %d\n", __LINE__ ); passed = false; } } while ( 0 )

// Record the Win32 calls without a device or a VGUI panel.
static void *surfaceSlots[131], *systemSlots[114], *contextSlots[114], *materialSlots[29];
static void **surface = surfaceSlots, **systemTable = systemSlots, **context = contextSlots, **material = materialSlots;
vgui::ISurface *g_pVGuiSurface = reinterpret_cast<vgui::ISurface *>( &surface );
IMaterialSystem *materials = reinterpret_cast<IMaterialSystem *>( &systemTable );
static ITexture *snapshot = reinterpret_cast<ITexture *>( &snapshot );
static int scopes, foregrounds, textSteps, begins, ends, releases, copies, fades, rectangles;

CPuzzleMaker g_PuzzleMaker;
GLGlobalState::GLGlobalState() = default;
GLGlobalState::~GLGlobalState() = default;
static GLGlobalState state;
GLGlobalState &CPuzzleMaker::GLState() { return state; }
CGLStateScope::CGLStateScope() { CHECK( !scopes ); ++scopes; }
CGLStateScope::~CGLStateScope() { --scopes; }
void CQP2EditorViewport::DrawForeground() { CHECK( scopes == 1 ); ++foregrounds; }
void CQP2EditorMainWindow::closeEvent( QEvent * ) { abort(); }
void CMaterialReference::Init( IMaterial *m ) { m_pMaterial = m; }

CEditorUIManager::CEditorUIManager() = default;
CEditorUIManager::~CEditorUIManager() = default;
static CEditorUIManager manager;
CEditorUIManager *g_pUIManager = &manager;
static QVector<TextRenderData_t> entries;
const QVector<TextRenderData_t> &CEditorUIManager::GetTextData() { return entries; }
const QFont &CEditorUIManager::GetFont( UI_TextFont_t slot )
{
	static QFont font;
	font.m_FontHandle = 51 + slot;
	return font;
}
unsigned long QFont::GetHandle() const { return m_FontHandle; }
int QColor::red() const { return rgba & 255; }
int QColor::green() const { return ( rgba >> 8 ) & 255; }
int QColor::blue() const { return ( rgba >> 16 ) & 255; }
int QColor::alpha() const { return rgba >> 24; }

static void __fastcall Font( void *, void *, unsigned long font )
{
	CHECK( !scopes && foregrounds == 1 && textSteps % 4 == 0 && font == 51 + textSteps / 4 );
	++textSteps;
}
static void __fastcall ColorText( void *, void *, int r, int g, int b, int a )
{
	CHECK( textSteps % 4 == 1 && r == 1 && g == 2 && b == 3 && a == 4 );
	++textSteps;
}
static void __fastcall Position( void *, void *, int x, int y )
{
	CHECK( textSteps % 4 == 2 && x == 9 + textSteps / 4 && y == -2 );
	++textSteps;
}
static void __fastcall Text( void *, void *, const wchar_t *s, int mode )
{
	CHECK( textSteps % 4 == 3 && mode == 0 && s == entries[textSteps / 4].text );
	++textSteps;
}
static void __fastcall ScreenSize( void *, void *, int &w, int &h ) { w = 800; h = 600; }
static void __fastcall Alpha( void *, void *, float a ) { CHECK( a == .75f ); ++fades; }
static void __fastcall Tint( void *, void *, float r, float g, float b )
{
	CHECK( fades == 1 && r == .75f && g == r && b == r );
	++fades;
}
static void *__fastcall GetContext( void *, void * ) { return &context; }
static void __fastcall Begin( void *, void * ) { CHECK( begins == releases ); ++begins; }
static void __fastcall End( void *, void * ) { CHECK( begins == ends + 1 ); ++ends; }
static int __fastcall Release( void *, void * ) { CHECK( ends == releases + 1 ); ++releases; return 0; }
static void __fastcall Copy( void *, void *, ITexture *dest, int id, void *src, void *dst )
{
	CHECK( begins == 1 && !ends && dest == snapshot && !id && !src && !dst );
	++copies;
}
static void __fastcall Rectangle( void *, void *, void *m, int x, int y, int w, int h,
	float x0, float y0, float x1, float y1, int tw, int th, void *client, int nx, int ny )
{
	CHECK( fades == 2 && begins == 2 && ends == 1 && m == &material );
	CHECK( !x && !y && w == 800 && h == 600 && w == tw && h == th );
	CHECK( x0 == -100 && y0 == -75 && x1 == 899 && y1 == 674 && !client && nx == 1 && ny == 1 );
	++rectangles;
}

struct EditorServiceProbe
{
	static void Check()
	{
		auto &service = g_PuzzleMaker;
		static CQP2EditorMainWindow window;
		static CQP2EditorViewport viewport;
		service.m_window = &window;
		window.m_pViewport = &viewport;
		service.m_freezeFrame.Init( reinterpret_cast<IMaterial *>( &material ) );
		service.m_renderWorld = true;
		service.UpdateSnapshot( snapshot );
		service.UpdateSnapshot( nullptr );
		CHECK( !service.m_renderWorld && copies == 1 && releases == 1 );

		wchar_t first[] = L"one", second[] = L"two";
		entries.AddToTail( { first, 3, 5, QColor( 0x04030201 ), UI_SMALL_FONT } );
		entries.AddToTail( { second, 4, 5, QColor( 0x04030201 ), UI_MEDIUM_FONT } );
		state.colorClears = state.depthClears = state.pickCount = state.batchCount = 9;
		state.pickMilliseconds = 1.5f;
		service.m_visibility = 1;
		service.RenderPuzzleMakerUI( 6, -7 );
		CHECK( !scopes && textSteps == 8 && !fades && !rectangles && releases == 1 );
		CHECK( !state.colorClears && !state.depthClears && !state.pickCount && !state.batchCount && !state.pickMilliseconds );

		g_pUIManager = nullptr;
		service.m_visibility = .25f;
		service.m_zoomRatio = 1.125f;
		service.RenderPuzzleMakerUI( 0, 0 );
		CHECK( !scopes && foregrounds == 2 && textSteps == 8 && rectangles == 1 && releases == 2 );
	}
};

int main()
{
	surfaceSlots[22] = reinterpret_cast<void *>( Font );
	surfaceSlots[24] = reinterpret_cast<void *>( ColorText );
	surfaceSlots[25] = reinterpret_cast<void *>( Position );
	surfaceSlots[42] = reinterpret_cast<void *>( ScreenSize );
	surfaceSlots[130] = reinterpret_cast<void *>( Text );
	materialSlots[27] = reinterpret_cast<void *>( Alpha );
	materialSlots[28] = reinterpret_cast<void *>( Tint );
	systemSlots[113] = reinterpret_cast<void *>( GetContext );
	contextSlots[1] = reinterpret_cast<void *>( Release );
	contextSlots[2] = reinterpret_cast<void *>( Begin );
	contextSlots[3] = reinterpret_cast<void *>( End );
	contextSlots[105] = reinterpret_cast<void *>( Rectangle );
	contextSlots[113] = reinterpret_cast<void *>( Copy );
	EditorServiceProbe::Check();
	if ( !passed ) return 1;
	puts( "Matched snapshot, foreground, text, frame counters and freeze-frame rendering." );
	return 0;
}

#include "itemVMFExport.h"
#include "editorwidgets.h"
#include "interfaces/interfaces.h"
#include "vgui/ISurface.h"
#include "vgui/Cursor.h"
#include "tier1/strtools.h"

unsigned CPuzzleMaker::LoadCustomCursor( const char *path )
{
	return g_pVGuiSurface->CreateCursorFromFile( path, nullptr );
}

void CPuzzleMaker::SetMouseCursor( unsigned shape )
{
	static_assert( offsetof( CPuzzleMaker, m_frame ) == 0x28, "Win32 editor frame" );
	// The first four values are Qt shapes. Other values are VGUI handles.
	if ( shape < 4 )
	{
		static const vgui::HCursor standard[] = {
			vgui::dc_arrow, vgui::dc_crosshair, vgui::dc_waitarrow, vgui::dc_arrow
		};
		shape = standard[shape];
	}
	m_frame->SetCursor( shape );
}

QVector<Qt::CursorShape> &QApplication::Stack()
{
	static QVector<Qt::CursorShape> s_CursorStack;
	if ( !s_CursorStack.size() ) s_CursorStack.push_back( Qt::ArrowCursor );
	return s_CursorStack;
}

void QApplication::setOverrideCursor( Qt::CursorShape shape )
{
	Stack().push_back( shape );
	g_PuzzleMaker.SetMouseCursor( shape );
}

void QApplication::restoreOverrideCursor()
{
	auto &stack = Stack();
	if ( stack.size() > 1 ) stack.pop_back();
	g_PuzzleMaker.SetMouseCursor( stack.last() );
}

QPixmap::QPixmap( const QString &path ) : m_path( path ) {}
QPixmap::~QPixmap() = default;

QCursor::QCursor( Qt::CursorShape shape ) : m_shape( shape ) {}
unsigned QCursor::shape() const { return m_shape; }

QCursor::QCursor( const QPixmap &pixmap, int, int )
{
	// On Windows the cursor file contains the hotspot.
	char path[4096] = {};
	V_StrSubst( pixmap.m_path.Get(), ".png", ".cur", path, sizeof( path ), false );
	m_shape = g_PuzzleMaker.LoadCustomCursor( path );
}

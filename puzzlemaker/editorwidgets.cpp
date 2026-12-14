#include "itemVMFExport.h"
#include "editorwidgets.h"
#include "editoruimanager.h"
#include "interfaces/interfaces.h"
#include "vgui/ISurface.h"
#include "vgui/Cursor.h"
#include "tier1/strtools.h"

void qglColor( const QColor & );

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

QWidget::QWidget() : m_width( 640 ), m_height( 480 ) {}
int QWidget::width() const { return m_width; }
int QWidget::height() const { return m_height; }
void QWidget::resize( int width, int height ) { m_width = width; m_height = height; }
void QWidget::setCursor( const QCursor &cursor ) { g_PuzzleMaker.SetMouseCursor( cursor.shape() ); }

// The game frame owns focus, drag handling and the graphics context.
void QWidget::setFocus() {}
void QWidget::enterEvent( QEvent * ) {}
void QWidget::leaveEvent( QEvent * ) {}
void QWidget::setMouseTracking( bool ) {}
void QWidget::setAcceptDrops( bool ) {}
QGLFormat::QGLFormat( int ) {}
void QGLFormat::setSamples( int ) {}
void QGLFormat::setSwapInterval( int ) {}
QGLWidget::QGLWidget( QWidget * ) {}
void QGLWidget::updateGL() {}
void QGLWidget::makeCurrent() {}
void QGLWidget::resizeGL( int width, int height ) { resize( width, height ); }
void QGLWidget::qglColor( const QColor &color ) { ::qglColor( color ); }
void QGLWidget::setFormat( const QGLFormat & ) {}

QTimer::QTimer( void * ) {}
void QTimer::setInterval( float interval ) { m_interval = interval; }
QElapsedTimer::QElapsedTimer() : m_start( -1.0 ) {}
void QElapsedTimer::start() { m_start = Plat_FloatTime(); }
int64 QElapsedTimer::elapsed() { return int64( ( Plat_FloatTime() - m_start ) * 1000.0 ); }

QFont::QFont( unsigned long handle ) : m_FontHandle( handle ) {}
QFont::QFont( const QFont &other ) : m_FontHandle( other.m_FontHandle ) {}
unsigned long QFont::GetHandle() const { return m_FontHandle; }

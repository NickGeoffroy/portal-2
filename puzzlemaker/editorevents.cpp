#include "editorevents.h"

// The service constructor and destructor in puzzlemaker_internal.s call
// the Win32 queue constructor, Pop and Purge by their decorated names.
template class CTSQueue<IQEvent *>;

QPoint::QPoint() : m_x( 0 ), m_y( 0 ) {}
QPoint::QPoint( int x, int y ) : m_x( x ), m_y( y ) {}
int QPoint::x() const { return m_x; }
int QPoint::y() const { return m_y; }

QPoint operator-( const QPoint &a, const QPoint &b )
{
	return QPoint( a.x() - b.x(), a.y() - b.y() );
}

IQEvent::IQEvent() = default;
QEvent::QEvent( Type type ) : m_type( type ) {}
QEvent::~QEvent() = default;
QEvent::Type QEvent::type() { return m_type; }
bool QEvent::IsReady() { return true; }

// The in-game event layer has no acceptance flag.
void QEvent::accept() {}

QInputEvent::QInputEvent( Type type, Qt::KeyboardModifiers modifiers ) :
	QEvent( type ), m_modifiers( modifiers ) {}
QInputEvent::~QInputEvent() = default;
Qt::KeyboardModifiers QInputEvent::modifiers() const { return m_modifiers; }
void QInputEvent::setModifiers( Qt::KeyboardModifiers value ) { m_modifiers = value; }

// The Win32 key payload has no auto-repeat field.
QKeyEvent::QKeyEvent( Type type, Qt::Key key, Qt::KeyboardModifiers modifiers, bool ) :
	QInputEvent( type, modifiers ), m_key( key ) {}
QKeyEvent::~QKeyEvent() = default;
Qt::Key QKeyEvent::key() const { return m_key; }

QMouseEvent::QMouseEvent( Type type, const QPoint &position, Qt::MouseButtons button,
	Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers ) :
	QInputEvent( type, modifiers ), m_position( position ), m_button( button ), m_buttons( buttons ) {}
QMouseEvent::~QMouseEvent() = default;
const QPoint &QMouseEvent::pos() const { return m_position; }
Qt::MouseButtons QMouseEvent::button() const { return m_button; }
Qt::MouseButtons QMouseEvent::buttons() const { return m_buttons; }

QWheelEvent::QWheelEvent( const QPoint &position, int delta, Qt::KeyboardModifiers modifiers ) :
	QInputEvent( Wheel, modifiers ), m_position( position ), m_delta( delta ) {}
QWheelEvent::~QWheelEvent() = default;
const QPoint &QWheelEvent::pos() const { return m_position; }
int QWheelEvent::delta() const { return m_delta; }

QContextMenuEvent::QContextMenuEvent( Qt::KeyboardModifiers modifiers ) :
	QInputEvent( ContextMenu, modifiers ) {}
QContextMenuEvent::~QContextMenuEvent() = default;

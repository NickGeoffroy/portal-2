#pragma once
#include "keybindings.h"

// IQEvent has two virtual slots. The virtual destructor first appears on QEvent.
class IQEvent
{
public:
	IQEvent();
	virtual void Process() = 0;
	virtual bool IsReady() = 0;
};

class QEvent : public IQEvent
{
public:
	enum Type
	{
		None = 0, MousePress = 2, MouseRelease, MouseDoubleClick, MouseMove, KeyPress, KeyRelease,
		Enter = 10, Leave, Close = 19, Wheel = 31, ContextMenu = 82
	};
	explicit QEvent( Type );
	virtual ~QEvent();
	void Process() override;
	bool IsReady() override;
	Type type();
	void accept();
	Type m_type;
};

class QInputEvent : public QEvent
{
public:
	QInputEvent( Type, Qt::KeyboardModifiers );
	~QInputEvent() override;
	Qt::KeyboardModifiers modifiers() const;
	void setModifiers( Qt::KeyboardModifiers );
	Qt::KeyboardModifiers m_modifiers;
};

class QKeyEvent : public QInputEvent
{
public:
	QKeyEvent( Type, Qt::Key, Qt::KeyboardModifiers, bool );
	~QKeyEvent() override;
	Qt::Key key() const;
	Qt::Key m_key;
};

namespace Qt
{
	enum MouseButtons { NoButton = 0, LeftButton = 1, RightButton = 2, MiddleButton = 4 };
}

class QPoint
{
public:
	QPoint();
	QPoint( int x, int y );
	int x() const;
	int y() const;

private:
	int m_x, m_y;
};
QPoint operator-( const QPoint &, const QPoint & );

class QMouseEvent : public QInputEvent
{
public:
	QMouseEvent( Type, const QPoint &, Qt::MouseButtons, Qt::MouseButtons, Qt::KeyboardModifiers );
	~QMouseEvent() override;
	const QPoint &pos() const;
	Qt::MouseButtons button() const;
	Qt::MouseButtons buttons() const;
	QPoint m_position;
	Qt::MouseButtons m_button, m_buttons;
};

class QWheelEvent : public QInputEvent
{
public:
	QWheelEvent( const QPoint &, int, Qt::KeyboardModifiers );
	~QWheelEvent() override;
	const QPoint &pos() const;
	int delta() const;
	QPoint m_position;
	int m_delta;
};

class QContextMenuEvent : public QInputEvent
{
public:
	explicit QContextMenuEvent( Qt::KeyboardModifiers );
	~QContextMenuEvent() override;
};

static_assert( sizeof( IQEvent ) == 4 && sizeof( QEvent ) == 8 && offsetof( QEvent, m_type ) == 4 &&
	sizeof( QInputEvent ) == 12 && offsetof( QInputEvent, m_modifiers ) == 8, "Win32 input event layout" );
static_assert( sizeof( QPoint ) == 8 && sizeof( QContextMenuEvent ) == 12 &&
	sizeof( QWheelEvent ) == 24 && offsetof( QWheelEvent, m_delta ) == 20,
	"Win32 wheel and context menu layout" );
static_assert( sizeof( QKeyEvent ) == 16 && offsetof( QKeyEvent, m_key ) == 12 &&
	sizeof( QMouseEvent ) == 28 && offsetof( QMouseEvent, m_position ) == 12 &&
	offsetof( QMouseEvent, m_button ) == 20 && offsetof( QMouseEvent, m_buttons ) == 24,
	"Win32 event payload layout" );

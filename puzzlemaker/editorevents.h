#pragma once
#include "keybindings.h"

// Events constructed here share the dispatch table used by the Win32 viewport.
// IQEvent has two slots. The virtual destructor first appears on QEvent.
class IQEvent
{
public:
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
	Type m_type;
};

class QInputEvent : public QEvent
{
public:
	Qt::KeyboardModifiers m_modifiers;
};

class QKeyEvent : public QInputEvent
{
public:
	QKeyEvent( Type, Qt::Key, Qt::KeyboardModifiers, bool );
	Qt::Key m_key;
};

namespace Qt
{
	enum MouseButtons { NoButton = 0, LeftButton = 1, RightButton = 2, MiddleButton = 4 };
}

class QPoint
{
public:
	int x, y;
};

class QMouseEvent : public QInputEvent
{
public:
	QMouseEvent( Type, const QPoint &, Qt::MouseButtons, Qt::MouseButtons, Qt::KeyboardModifiers );
	QPoint m_position;
	Qt::MouseButtons m_button, m_buttons;
};

class QWheelEvent : public QInputEvent
{
public:
	QWheelEvent( const QPoint &, int, Qt::KeyboardModifiers );
	QPoint m_position;
	int m_delta;
};

class QContextMenuEvent : public QInputEvent
{
public:
	explicit QContextMenuEvent( Qt::KeyboardModifiers );
};

static_assert( sizeof( QEvent ) == 8 && sizeof( QContextMenuEvent ) == 12 &&
	sizeof( QWheelEvent ) == 24 && offsetof( QWheelEvent, m_delta ) == 20,
	"Win32 wheel and context menu layout" );
static_assert( sizeof( QKeyEvent ) == 16 && offsetof( QKeyEvent, m_key ) == 12 &&
	sizeof( QMouseEvent ) == 28 && offsetof( QMouseEvent, m_position ) == 12 &&
	offsetof( QMouseEvent, m_button ) == 20, "Win32 event payload layout" );

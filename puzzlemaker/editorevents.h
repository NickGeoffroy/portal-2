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
	enum Type { MousePress = 2, MouseRelease, MouseDoubleClick, MouseMove, KeyPress, KeyRelease };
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

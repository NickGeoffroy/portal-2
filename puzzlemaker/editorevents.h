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

#pragma once
#include "itemVMFExport.h"
#include "editorfiles.h"
#include "editorkeyvalues.h"
#include "filesystem.h"

CQP2EditorMainWindow *GetMainWindow();

namespace ChamberFile
{
	enum { AppID = 644, Version = 14 };
	static const char *const fields[] = { "Solid", "Portal0", "Portal1", "Portal2" };

	struct WaitCursor
	{
		WaitCursor() { QApplication::setOverrideCursor( Qt::WaitCursor ); }
		~WaitCursor() { QApplication::restoreOverrideCursor(); }
	};
}

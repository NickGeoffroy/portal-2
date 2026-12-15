#pragma once
// Enable the engine-facing IPuzzleMaker interface before the shared editor
// declares CPuzzleMaker and its Win32 virtual overrides.
class IVEngineClient;
class CGlobalVarsBase;
class IMDLCache;
class IVModelInfoClient;
class IVModelRender;
class IStudioRender;
class IProcessUtils;
namespace vgui { class IInput; class IVGUILocalize; }
#define PORTAL2_PUZZLEMAKER
class IFileSystem;
namespace vgui { class ISurface; }
#include "tier1/utlstring.h"
#include "puzzlemaker/puzzlemaker.h"

// The original graphics scope saves and restores the global render state.
class CGLStateScope
{
public:
	CGLStateScope();
	~CGLStateScope();
	void ValidateMatrixStack();
};

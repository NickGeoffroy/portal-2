#pragma once
// Enable the engine-facing IPuzzleMaker interface before the shared editor
// headers include the metadata-only version of puzzlemaker.h.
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

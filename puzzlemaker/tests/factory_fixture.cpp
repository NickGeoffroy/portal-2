#include "../itemVMFExport.h"

// Offline probes supply their own factory and callbacks. Keep the fixture
// independent of either library's chamber, viewport and registration code.
CEditorItemFactory::CEditorItemFactory() = default;
CEditorItemFactory::~CEditorItemFactory() = default;
CEditorItemFactory::ItemSubType::ItemSubType() = default;

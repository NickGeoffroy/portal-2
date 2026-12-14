#pragma once
#include "itemVMFExport.h"

class CItemLightStrip : public CEditorItemBase
{
public:
	CItemLightStrip();
	~CItemLightStrip();

protected:
	void RecomputeCollisionVoxels() override;
};

static_assert( sizeof( CItemLightStrip ) == 516, "Unexpected Win32 light strip layout" );

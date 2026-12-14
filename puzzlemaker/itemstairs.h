#pragma once
#include "itemVMFExport.h"

class CItemStairs : public CEditorItemBase
{
public:
	CItemStairs();
	~CItemStairs();
	void AddInput( CEditorItemConnection *, bool ) override;
	void RemoveInput( CEditorItemConnection * ) override;
	void RenderOpaque() override;
	void RecomputeCollisionVoxels() override;
};

static_assert( sizeof( CItemStairs ) == 516, "Unexpected Win32 stairs layout" );

#pragma once
#include "itemVMFExport.h"

class CItemBaseDropper : public CEditorItemBase
{
	friend class CItemCube;
	friend class CItemPaintSplat;
public:
	CItemBaseDropper();
	void MarkAsDeleted( bool deleted ) override;

protected:
	void RecomputeConnectionPoints() override;
	void RecomputeCollisionVoxels() override;
	bool m_bEnabled;
};

static_assert( sizeof( CItemBaseDropper ) == 520 && sizeof( CEditorItemFactory::OccupiedVoxel ) == 44,
	"Unexpected Win32 dropper layout" );

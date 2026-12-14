#pragma once
#include "editoritemconnectionantline.h"

class CItemButtonFloor : public CEditorItemBase
{
public:
	CItemButtonFloor();
	~CItemButtonFloor();
	void Export( ExportLimitData_t &limits, QString *out ) override;

private:
	bool IsButtonOnPortalableSurface();
};

class CItemPedestalButton : public CEditorItemBase
{
public:
	CItemPedestalButton();
	~CItemPedestalButton();
	void OnPreExport() override;
	void Export( ExportLimitData_t &limits, QString *out ) override;
	unsigned m_nOverlayFace;

private:
	void ExportPedestal( ExportLimitData_t &limits, QString *out );
};

static_assert( sizeof( CItemButtonFloor ) == 516 && sizeof( CItemPedestalButton ) == 520,
	"Unexpected Win32 button layout" );

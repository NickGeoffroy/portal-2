#pragma once
#include "itemVMFExport.h"

class CItemLaserEmitter : public CEditorItemBase
{
public:
	CItemLaserEmitter();
	~CItemLaserEmitter();
	void AddInput( CEditorItemConnection *, bool ) override;
	void RemoveInput( CEditorItemConnection * ) override;
	void RenderTranslucent() override;
};

class CItemTBeam : public CEditorItemBase
{
public:
	CItemTBeam();
	~CItemTBeam();
	void AddInput( CEditorItemConnection *, bool ) override;
	void RemoveInput( CEditorItemConnection * ) override;
	void RenderTranslucent() override;
	void OnPreExport() override;
	void Export( ExportLimitData_t &, QString * ) override;
};

static_assert( sizeof( CItemLaserEmitter ) == 516 && sizeof( CItemTBeam ) == 516, "Unexpected Win32 beam layout" );

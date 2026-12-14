#pragma once
#include "editoruipanel.h"

bool UTIL_CanConnectItems( CEditorItemBase *, CEditorItemBase *, bool );

class CEditorUIConnectionView : public CEditorUIPanel
{
public:
	CEditorUIConnectionView();
	void SetStartItem( CEditorItemBase *item );
	void SetEndItem( CEditorItemBase *item );
	void FrameUpdate() override;
	void Render() override;

private:
	void ComputeStartPos();
	int m_nStartX, m_nStartY;
	CEditorItemBase *m_pStartItem, *m_pEndItem;
};
static_assert( sizeof( CEditorUIConnectionView ) == 120, "Win32 connection preview" );

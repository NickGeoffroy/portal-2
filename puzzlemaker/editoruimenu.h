#pragma once
#include "editoruisubmenu.h"

class CEditorUIMenu : public CEditorUIPanel
{
public:
	CEditorUIMenu();
	~CEditorUIMenu();
	void AddSubMenu( CEditorUISubMenu *menu );
	void Enable( int x, int y, int screenWidth, int screenHeight );
	void Disable();
	void MarkForClose();
	void Clear();
	void Render() override;
	void UpdateMouse( const UI_MouseState_t &mouse ) override;
	void UpdateSize( int width, int height ) override;
	bool IsMouseInPanel( int x, int y ) override;
	void FrameUpdate() override;
	void SetVisible( bool visible ) override;

private:
	friend struct UIManagerProbe;
	CEditorUIMenu( const CEditorUIMenu & ) = delete;
	CEditorUIMenu &operator=( const CEditorUIMenu & ) = delete;
	void ComputeMenuSize();
	void ShowMenu( int x, int y, int growX, int growY );
	int m_nMaxItemWidth, m_nMaxShortcutWidth;
	bool m_bMarkForClose;
	CUtlVector<CEditorUISubMenu *> m_pSubMenus;
};

static_assert( sizeof( CEditorUIMenu ) == 136 && sizeof( CEditorUISubMenu ) == 240, "Win32 editor menus" );

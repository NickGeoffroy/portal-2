#pragma once
#include "editoruipushbutton.h"

enum UITopMenus_t : int { TOP_MENU_FILE, TOP_MENU_EDIT, TOP_MENU_HELP, TOP_MENU_COUNT };

class CEditorUIMainMenu : public CEditorUIPanel
{
public:
	CEditorUIMainMenu();
	~CEditorUIMainMenu();
	void LoadResources() override;
	void UpdateSize( int width, int height ) override;
	void FrameUpdate() override;
	void Render() override;
	int GetRightXPos() const;
	int GetBottomYPos() const;
	int GetTopMenuYPos() const;
	int GetTopMenuXPos( UITopMenus_t menu );
	bool IsMouseInMenu( int x, int y );

protected:
	void OnMouseEnter( const UI_MouseState_t & ) override;
	void OnMouseLeave( const UI_MouseState_t & ) override;
	void OnMousePressed( int, int, UI_MouseButtons ) override;
	void OnMouseReleased( int, int, UI_MouseButtons ) override;

private:
	CEditorUIMainMenu( const CEditorUIMainMenu & ) = delete;
	CEditorUIMainMenu &operator=( const CEditorUIMainMenu & ) = delete;
	unsigned m_uiLogo;
	int m_nLogoX, m_nLogoY, m_nLogoWidth, m_nLogoHeight;
	int m_reserved;
	int m_nBarHeight, m_nBevel;
	UITopMenus_t m_hover;
	CEditorUILabel *m_labels[TOP_MENU_COUNT];
	CEditorUIPushButton *m_buttons[TOP_MENU_COUNT];
};
static_assert( sizeof( CEditorUIMainMenu ) == 164, "Win32 editor main menu" );

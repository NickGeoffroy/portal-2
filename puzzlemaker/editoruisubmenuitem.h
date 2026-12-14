#pragma once
#include "editoruicheckbox.h"
#include "keybindings.h"

class CEditorUISubMenu;

class CEditorUISubMenuItem : public CEditorUIPanel
{
public:
	CEditorUISubMenuItem( const QString &text, CEditorUISubMenu *parent );
	~CEditorUISubMenuItem();
	void SetVisible( bool ) override;
	void SetEnabled( bool ) override;
	void SetGreyedOut( bool ) override;
	void UpdateSize( int, int ) override;
	void UpdateMouse( const UI_MouseState_t & ) override;
	void FrameUpdate() override;
	void Render() override;
	virtual void SetItemPos( int x, int y, int itemWidth, int shortcutWidth );
	virtual void ButtonClicked( CEditorUIPushButton * );
	virtual void ResizeSubMenuItem();
	void CheckBoxClicked( UI_CheckBoxState_t );
	void SetText( const QString &text );
	void SetShortcut( KeyAction_t action, const char *text );
	CEditorUILabel *GetLabel() const;
	CEditorUISubMenu *GetParentSubMenu() const;
	CEditorUISubMenu *GetFlyoutMenu() const;
	void SetFlyoutMenu( CEditorUISubMenu *menu );
	void SetIsFlyOutMenuItem( bool );
	void SetCheckBox( CEditorUICheckBox * );
	void SetButton( CEditorUIPushButton * );
	CEditorUIPanel *GetIconControl() const;
	void GetItemSize( int &item, int &height, int &shortcut );
	void SetMenuItemIndex( int );
	int GetMenuItemIndex() const;
	void SetItemProperty( ItemPropertyType_t );
	ItemPropertyType_t GetItemProperty() const;
	void Check();
	void SetChecked( bool );

protected:
	void OnMouseEnter( const UI_MouseState_t & ) override;
	void OnMouseLeave( const UI_MouseState_t & ) override;
	void OnMouseHover( const UI_MouseState_t & ) override;
	void OnMousePressed( int, int, UI_MouseButtons ) override;
	void OnMouseReleased( int, int, UI_MouseButtons ) override;
	bool ShouldHighlight();

	CEditorUILabel *m_pTextLabel;
	int m_nItemWidth, m_nShortcutWidth;
	bool m_bMousePressedOnItem;
	CEditorUISubMenu *m_pParentSubMenu;
	CEditorUILabel *m_pShortcutLabel;
	CEditorUIPanel *m_pIconControl;
	CEditorUICheckBox *m_pCheckBox;
	CEditorUIPushButton *m_pButton;
	CEditorUISubMenu *m_pFlyoutMenu;
	float m_flFlyOutShowTime, m_flFlyOutHideTime;
	ItemPropertyType_t m_ePropertyType;
	int m_nMenuItemIndex;
	bool m_bChecked, m_bIsMouseOver, m_bIsFlyOutMenuItem;
	unsigned m_uiCheckMarkTexture, m_uiUnselectedRadioButtonTexture, m_uiFlyoutTexture;

private:
	CEditorUISubMenuItem( const CEditorUISubMenuItem & ) = delete;
	CEditorUISubMenuItem &operator=( const CEditorUISubMenuItem & ) = delete;
	void ShowFlyOutMenu();
	void HideFlyOutMenu();
	bool ShouldHideFlyOutMenu();
};
static_assert( sizeof( CEditorUISubMenuItem ) == 176, "Win32 submenu item" );

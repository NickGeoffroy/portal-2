#pragma once
#include "editoruipanel.h"

class CEditorUIMenu;
class CEditorUISubMenuItem;
extern bool g_bAnimateMenus;

class CEditorUISubMenu : public CEditorUIPanel
{
public:
	explicit CEditorUISubMenu( const QString &title );
	~CEditorUISubMenu();
	CEditorUILabel *GetTitleLabel() const;
	void SetParentMenu( CEditorUIMenu *menu );
	CEditorUIMenu *GetParentMenu() const;
	void SetParentMenuItem( CEditorUISubMenuItem *item );
	void SetIsConnectionsFlyout();
	bool IsFlyOut() const;
	void AddItem( CEditorUISubMenuItem *item );
	void AddSeparator();
	const QVector<CEditorUISubMenuItem *> &GetItems() const;
	void SetItem( CEditorItemBase *item );
	CEditorItemBase *GetItem() const { return m_pItem; }
	void ItemClicked();
	void SetCheckedItemIndex( int index );
	void SetDefaultCheckedItemIndex( int index );
	void RevertToDefaultItemIndex();
	void GetSubMenuSize( int &width, int &height, int &itemWidth, int &shortcutWidth );
	void SetMaxSizes( int itemWidth, int shortcutWidth );
	void ShowMenu( int x, int y, int growX, int growY );
	void HideMenu();
	void RenderFlyOuts();
	void Render() override;
	void SetPos( int, int ) override;
	void UpdateSize( int, int ) override;
	void SetEnabled( bool ) override;
	void SetVisible( bool ) override;
	void UpdateMouse( const UI_MouseState_t & ) override;
	bool IsMouseInPanel( int, int ) override;
	void FrameUpdate() override;

private:
	CEditorUISubMenu( const CEditorUISubMenu & ) = delete;
	CEditorUISubMenu &operator=( const CEditorUISubMenu & ) = delete;
	void UpdateSubMenuSize();
	void CheckItemForErrors();
	void RenderErrors();
	void FinishOpening();
	int GetHeightAtIndex( int index );
	bool m_bShouldUpdateSize;
	int m_nMaxItemWidth, m_nMaxShortcutWidth;
	CEditorUILabel *m_pTitleLabel;
	int m_nTitleBarHeight;
	QVector<CEditorUISubMenuItem *> m_pSubMenuItems;
	QVector<int> m_SeparatorIndices;
	CEditorUIMenu *m_pParentMenu;
	CEditorUISubMenuItem *m_pParentMenuItem;
	bool m_bIsFlyOut;
	float m_flGrowTimer, m_flGrowRateX, m_flGrowRateY, m_flCurWidth, m_flCurHeight;
	int m_nGrowX, m_nGrowY;
	bool m_bFullyVisible, m_bIsConnectionsFlyout;
	int m_nInitialCheckedIndex;
	CEditorItemBase *m_pItem;
	unsigned m_uiErrorTexture;
	QVector<CEditorUILabel *> m_vErrorLabels;
};
static_assert( sizeof( CEditorUISubMenu ) == 240, "Win32 submenu" );

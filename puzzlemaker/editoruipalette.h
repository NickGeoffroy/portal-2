#pragma once
#include "editoruipanel.h"

enum UI_PaletteTabs_t { PALETTE_ITEMS };
float EaseOutCubic( float elapsed, float start, float change, float duration );

class CEditorUIPalette : public CEditorUIPanel
{
public:
	CEditorUIPalette();
	void LoadResources() override;
	void UpdateSize( int width, int height ) override;
	void FrameUpdate() override;
	void Render() override;
	void ShowPalette();
	void HidePalette( bool animate );
	bool IsPaletteVisible();
	bool IsSliding();
	bool IsMouseOnPalette( int x, int y );
	bool IsMouseOnSidebar( int x, int y );
	bool IsMouseInActivePalette( int x, int y );
	void SetActiveItemButton( CEditorUIDraggableButton *button );
	int GetPaletteXPos();
	int GetPaletteWidth();
	float GetCurrentPaletteWidth();
	int GetTopYPos() const;
	int GetBottomYPos() const;

protected:
	void OnMouseEnter( const UI_MouseState_t & ) override;
	void OnMouseLeave( const UI_MouseState_t & ) override;
	void OnMouseHover( const UI_MouseState_t & ) override;
	void OnMousePressed( int, int, UI_MouseButtons ) override;

private:
	enum { Columns = 4, Rows = 8, TabHeight = 26 };
	void InitTab( UI_PaletteTabs_t, const QString & );
	void UpdateTabs();
	void InitFooter();
	void UpdateFooter( int x, int y );
	void UpdateOrderNumber( QString &text );
	int GetNewItemCost( int index );
	void FadePalette( float scale );
	void CalculateCurrentPaletteWidth();
	void FinishSlide();
	bool IsMouseOnSidebarButton( int x, int y );
	bool IsMouseOnTabButtons( int x, int y );
	int m_sideWidth, m_sideHeight, m_sideX, m_sideY, m_sideBevel;
	int m_handleX, m_handleY, m_handleWidth, m_handleHeight, m_handleBevel, m_reserved;
	int m_gridX, m_gridY, m_gridWidth, m_gridHeight;
	float m_alpha;
	CEditorUIPanel *m_pGrid;
	int m_slide;
	float m_duration, m_endTime, m_currentWidth, m_leaveTime;
	CEditorUILabel *m_pName, *m_pCost, *m_pOrder;
	bool m_drawFooter;
	unsigned m_orderNumber;
	CUtlVector<CEditorUIDraggableButton *> m_buttons;
	CEditorUIDraggableButton *m_pActive;
	int m_cell;
	bool m_open;
	CEditorUILabel *m_pTabLabel;
	UI_PaletteTabs_t m_tab;
	CEditorUIPanel *m_pTab;
};
static_assert( sizeof( CEditorUIPalette ) == 256, "Win32 item palette" );

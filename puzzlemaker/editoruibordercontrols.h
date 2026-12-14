#pragma once
#include "editoruitoolbar.h"
#include "editoruimainmenu.h"

enum ViewportBorderControls_t : int
{
	BORD_NONE, BORD_ORBIT, BORD_PAN, BORD_ZOOM, BORD_TOOLBAR, BORD_ITEM_PALETTE, BORD_MENU
};

class CEditorUIBorderControls : public CEditorUIPanel
{
public:
	CEditorUIBorderControls();
	void UpdateSize( int width, int height ) override;
	void LoadResources() override;
	void Render() override;
	void FrameUpdate() override;
	ViewportBorderControls_t GetActiveBorderControl( int x, int y );
	void SetZoomed();

private:
	struct Area { int x, y, width, height; };
	ViewportBorderControls_t m_eMousedOverControl;
	int m_nThinBorderHeight;
	int m_nThinBorderTopLeftStartX, m_nThinBorderTopLeftEndX;
	int m_nThinBorderTopRightStartX, m_nThinBorderTopRightEndX;
	int m_nThinBorderLeftTopStartY, m_nThinBorderLeftTopEndY;
	int m_nThinBorderLeftBottomStartY, m_nThinBorderLeftBottomEndY;
	unsigned m_uiRoundedEdge;
	int m_nRoundedEdgeX, m_nRoundedEdgeY, m_nRoundedEdgeSize, m_nToolbarHeight;
	Area m_panTop, m_panRight, m_zoom;
	int m_nZoomBarX, m_nZoomBarWidth, m_nZoomBarMaxHeight;
	bool m_bDrawZoomBar;
	float m_flZoomEndTime;
	int m_nZoomBarAlpha;
	Area m_orbitBottom, m_orbitRight;
};

static_assert( sizeof( CEditorUIBorderControls ) == 268, "Win32 border controls" );

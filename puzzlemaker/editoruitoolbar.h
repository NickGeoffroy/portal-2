#pragma once
#include "editoruipushbutton.h"

class CEditorUIToolbar : public CEditorUIPanel
{
public:
	CEditorUIToolbar();
	void LoadResources() override;
	void UpdateSize( int width, int height ) override;
	void Render() override;

protected:
	void OnMouseEnter( const UI_MouseState_t & ) override;
	void OnMouseLeave( const UI_MouseState_t & ) override;

private:
	enum Button { Rebuild, Undo, Redo, Play, ButtonCount };
	CEditorUIPushButton *m_buttons[ButtonCount];
	QString m_tooltips[ButtonCount];
	CEditorUILabel *m_pTooltip;
	int m_nBarX, m_nBarY, m_nBarWidth, m_nBarHeight, m_nBevel;
};
static_assert( sizeof( CEditorUIToolbar ) == 208, "Win32 toolbar" );

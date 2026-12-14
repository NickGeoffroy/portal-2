#pragma once
#include "editoruisubmenuitem.h"

class CEditorUITimerItem : public CEditorUISubMenuItem
{
public:
	CEditorUITimerItem( const QString &text, CEditorUISubMenu *parent );
	~CEditorUITimerItem();
	void SetTime( int seconds );
	int GetTime() const;
	void SetVisible( bool ) override;
	void SetEnabled( bool ) override;
	void SetItemPos( int x, int y, int itemWidth, int shortcutWidth ) override;
	void UpdateMouse( const UI_MouseState_t & ) override;
	void ButtonClicked( CEditorUIPushButton * ) override;
	void Render() override;

protected:
	void ResizeSubMenuItem() override;
	void OnMouseHover( const UI_MouseState_t & ) override;
	void OnMousePressed( int, int, UI_MouseButtons ) override;
	void OnMouseReleased( int, int, UI_MouseButtons ) override;

private:
	void CreateTimerControls();
	void SetButtonColors( CEditorUIPushButton *button );
	void LoadTimerTextures();
	void SetTimeString();
	void SetTimerPos();
	bool OverButton( int x, int y ) const;
	CEditorUIPushButton *m_pUp, *m_pDown;
	int m_nTime;
	unsigned m_start, m_timer, m_noReset, m_digits[10], m_blank;
	int m_nTens, m_nOnes, m_nTimerX, m_nTimerY;
};
static_assert( sizeof( CEditorUITimerItem ) == 260, "Win32 timer item" );

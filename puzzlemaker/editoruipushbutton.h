#pragma once
#include "editoruipanel.h"

enum UI_CheckBoxState_t { CHECKBOX_UNCHECKED, CHECKBOX_PARTIAL, CHECKBOX_CHECKED };
enum UI_ButtonState_t { BUTTON_NONE, BUTTON_HOVER, BUTTON_PRESSED };

class CEditorUISubMenuItem;

class CEditorUIPushButton : public CEditorUIPanel
{
public:
	CEditorUIPushButton();
	~CEditorUIPushButton();
	void Render() override;
	void SetPos( int, int ) override;
	void UpdateSize( int, int ) override;
	void SetVisible( bool ) override;
	void SetText( const QString &text, UI_TextFont_t font );
	void SetTextFont( UI_TextFont_t font );
	CEditorUILabel *GetLabel() const;
	void SetParentMenuItem( CEditorUISubMenuItem *parent );
	CEditorUISubMenuItem *GetParentMenuItem();
	void PlayClickSound( bool play );
	void PlayHoverSound( bool play );

protected:
	void OnMouseEnter( const UI_MouseState_t & ) override;
	void OnMouseLeave( const UI_MouseState_t & ) override;
	void OnMouseHover( const UI_MouseState_t & ) override;
	void OnMousePressed( int, int, UI_MouseButtons ) override;
	void OnMouseReleased( int, int, UI_MouseButtons ) override;
	virtual void ButtonClicked();

	UI_ButtonState_t m_eButtonState;
	bool m_bAutoSize;
	int m_nTextWidth, m_nTextHeight;
	CEditorUILabel *m_pTextLabel;
	CEditorUISubMenuItem *m_pParentMenuItem;
	bool m_bPlayClickSound, m_bPlayHoverSound;
private:
	CEditorUIPushButton( const CEditorUIPushButton & ) = delete;
	CEditorUIPushButton &operator=( const CEditorUIPushButton & ) = delete;
	void SetTextPos();
	void SizeButtonUsingText();
};

static_assert( sizeof( CEditorUIPushButton ) == 132, "Win32 push button" );

#pragma once
#include "editoruipushbutton.h"

class CEditorUICheckBox : public CEditorUIPushButton
{
public:
	CEditorUICheckBox( unsigned checkedTexture, unsigned partialTexture, unsigned uncheckedTexture );
	void SetCheckBoxState( UI_CheckBoxState_t state );
	UI_CheckBoxState_t GetCheckBoxState();
	void SetSize( int, int );
	void SetParentMenuItem( CEditorUISubMenuItem *parent );
	void Render() override;

protected:
	void ButtonClicked() override;

private:
	UI_CheckBoxState_t m_eCheckBoxState;
	unsigned m_uiCheckedTexture, m_uiUncheckedTexture, m_uiPartialTexture;
	// Separate from the push button's parent.
	CEditorUISubMenuItem *m_pParentMenuItem;
};

static_assert( sizeof( CEditorUICheckBox ) == 152, "Win32 checkbox" );

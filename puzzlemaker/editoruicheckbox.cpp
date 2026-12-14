#include "editoruicheckbox.h"
#include "editoruisubmenuitem.h"

CEditorUICheckBox::CEditorUICheckBox( unsigned checkedTexture, unsigned partialTexture, unsigned uncheckedTexture ) :
	m_eCheckBoxState( CHECKBOX_UNCHECKED ), m_uiCheckedTexture( checkedTexture ),
	m_uiUncheckedTexture( uncheckedTexture ), m_uiPartialTexture( partialTexture ), m_pParentMenuItem( nullptr )
{
	m_nWidth = m_nHeight = 16;
	m_Colors[UI_BORDER_COLOR].rgba = 0xff000000;
	m_Colors[UI_NORMAL_COLOR].rgba = m_Colors[UI_BACKGROUND_COLOR].rgba = 0xffc8c8c8;
	m_Colors[UI_MOUSE_HOVER_COLOR].rgba = 0xffdcdcdc;
	m_Colors[UI_MOUSE_DOWN_COLOR].rgba = 0xffffffff;
	m_eCurrentColor = UI_BACKGROUND_COLOR;
}

void CEditorUICheckBox::SetSize( int, int ) {} // Fixed-size control.
void CEditorUICheckBox::SetParentMenuItem( CEditorUISubMenuItem *parent ) { m_pParentMenuItem = parent; }
void CEditorUICheckBox::SetCheckBoxState( UI_CheckBoxState_t state ) { m_eCheckBoxState = state; }
UI_CheckBoxState_t CEditorUICheckBox::GetCheckBoxState() { return m_eCheckBoxState; }

void CEditorUICheckBox::ButtonClicked()
{
	m_eCheckBoxState = m_eCheckBoxState == CHECKBOX_UNCHECKED ? CHECKBOX_CHECKED : CHECKBOX_UNCHECKED;
	if ( m_pParentMenuItem )
		m_pParentMenuItem->CheckBoxClicked( m_eCheckBoxState );
	EmitCallback( UI_CHECKBOX_CHANGE );
}

void CEditorUICheckBox::Render()
{
	if ( !m_bEnabled || !m_bVisible ) return;
	QColor tint = m_Colors[m_eCurrentColor];
	if ( m_bGreyedOut ) tint.rgba = 0xff969696;
	unsigned texture = m_uiCheckedTexture;
	if ( m_eCheckBoxState == CHECKBOX_UNCHECKED ) texture = m_uiUncheckedTexture;
	if ( m_eCheckBoxState == CHECKBOX_PARTIAL ) texture = m_uiPartialTexture;
	GetViewport()->Draw2DTexturedQuad( m_nX, m_nY, m_nWidth, m_nHeight, texture, tint );
}

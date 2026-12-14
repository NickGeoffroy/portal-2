#pragma once
#include "editoruipushbutton.h"
#include "editoruipalette.h"

class CEditorUIDraggableButton : public CEditorUIPushButton
{
public:
	explicit CEditorUIDraggableButton( CEditorUIPalette *palette );
	~CEditorUIDraggableButton();
	void SetIndex( int index, int subType );
	void GetIndex( int &index, int &subType ) const;
	void SetAlphaScale( float scale );
	void SetVisible( bool visible ) override;
	void Render() override;

protected:
	void ButtonClicked() override;
	void OnMousePressed( int x, int y, UI_MouseButtons button ) override;
	void OnMouseHover( const UI_MouseState_t &mouse ) override;
	void OnMouseEnter( const UI_MouseState_t &mouse ) override;
	void OnMouseLeave( const UI_MouseState_t &mouse ) override;

private:
	int m_nMousePressX, m_nMousePressY;
	bool m_bIsMouseOver;
	float m_flAlphaScale;
	int m_nItemDataIndex, m_nItemSubType;
	CEditorUIPalette *m_pPalette;
};

static_assert( sizeof( CEditorUIDraggableButton ) == 160, "Win32 draggable button" );

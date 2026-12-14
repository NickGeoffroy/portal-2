#pragma once
#include "editoruilabel.h"

enum UI_ColorTypes_t
{
	UI_NORMAL_COLOR, UI_MOUSE_HOVER_COLOR, UI_MOUSE_DOWN_COLOR, UI_BORDER_COLOR,
	UI_BACKGROUND_COLOR, UI_COLOR_TYPE_COUNT
};
enum UI_CallbackTypes_t
{
	UI_MOUSE_CLICKED, UI_MOUSE_PRESSED, UI_MOUSE_RELEASED, UI_MOUSE_DOWN, UI_MOUSE_ENTER,
	UI_MOUSE_LEAVE, UI_MOUSE_HOVER, UI_CHECKBOX_CHANGE, UI_SUB_MENU_SHOW, UI_SUB_MENU_HIDE,
	UI_CALLBACK_COUNT
};

class CEditorUIPanel
{
public:
	CEditorUIPanel();
	virtual void LoadResources();
	virtual void Render();
	virtual void SetPos( int, int );
	virtual void SetWidth( int );
	virtual void UpdateSize( int, int );
	virtual void SetEnabled( bool );
	virtual void SetGreyedOut( bool );
	virtual void SetVisible( bool );
	virtual void UpdateMouse( const UI_MouseState_t & );
	virtual bool IsMouseInPanel( int, int );
	virtual void FrameUpdate() {}
	void SetCallback( UI_CallbackTypes_t, void (*)( CEditorUIPanel * ) );

	void GetPos( int &x, int &y ) const;
	int GetXPos() const;
	int GetYPos() const;
	void SetSize( int width, int height );
	void GetSize( int &width, int &height ) const;
	int GetWidth() const;
	void SetHeight( int height );
	int GetHeight() const;
	bool GetVisible() const;
	bool GetEnabled() const;
	bool GetGreyedOut() const;
	void SetBorderVisible( bool visible );
	bool GetBorderVisible() const;
	void SetColor( UI_ColorTypes_t type, const QColor &color );
	QColor GetColor( UI_ColorTypes_t type ) const;
	void SetCurrentColor( UI_ColorTypes_t type );
	UI_ColorTypes_t GetCurrentColor() const;
	void SetTexture( unsigned texture );
	unsigned GetTexture() const;
	void SetCanHaveFocus( bool canFocus );
	bool CanHaveFocus() const;
	void SetFocus( bool focus );
	bool GetFocus() const;

protected:
	virtual void OnMouseEnter( const UI_MouseState_t & );
	virtual void OnMouseLeave( const UI_MouseState_t & );
	virtual void OnMouseHover( const UI_MouseState_t & );
	virtual void OnMousePressed( int, int, UI_MouseButtons );
	virtual void OnMouseReleased( int, int, UI_MouseButtons );
	virtual void OnMouseDown( int, int, UI_MouseButtons );
	void EmitCallback( UI_CallbackTypes_t );

	void (*m_pCallbackFuncs[UI_CALLBACK_COUNT])( CEditorUIPanel * );
	bool m_bEnabled, m_bGreyedOut;
	int m_nX, m_nY, m_nWidth, m_nHeight;
	bool m_bVisible, m_bDrawBorder;
	unsigned m_uiTextureID;
	QColor m_Colors[UI_COLOR_TYPE_COUNT];
	UI_ColorTypes_t m_eCurrentColor;
	bool m_bPrevMouseButtons[UI_MOUSE_BUTTON_COUNT];
	bool m_bPrevMouseInPanel, m_bHasFocus, m_bCanHaveFocus;
};

static_assert( sizeof( CEditorUIPanel ) == 104, "Win32 editor panel" );

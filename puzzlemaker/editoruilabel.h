#pragma once
#include "editoruimanager.h"

class CEditorUILabel
{
public:
	CEditorUILabel();
	~CEditorUILabel();
	void SetText( const QString &text, bool localize );
	void AddText( const QString &text, bool localize );
	void SetTextColor( const QColor &color );
	QColor GetTextColor() const;
	void SetTextFont( UI_TextFont_t font );
	void SetPos( int x, int y );
	void GetPos( int &x, int &y );
	void SetVisible( bool visible );
	bool GetVisible() const;
	void SetDrawBorder( bool border );
	bool GetDrawBorder() const;
	void GetTextSize( int &width, int &height );
	void UpdateSize();
	void Render();

private:
	friend struct UIManagerProbe;
	CEditorUILabel( const CEditorUILabel & ) = delete;
	CEditorUILabel &operator=( const CEditorUILabel & ) = delete;
	void SetTextSize();
	QColor m_TextColor;
	UI_TextFont_t m_TextFont;
	wchar_t *m_pwcsLocalizedText;
	int m_nXPos, m_nYPos, m_nWidth, m_nHeight;
	bool m_bVisible, m_bDrawBorder;
};
static_assert( sizeof( CEditorUILabel ) == 32, "Win32 editor label" );

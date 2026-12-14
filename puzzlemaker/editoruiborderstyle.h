#pragma once
#include "editoruipanel.h"

namespace EditorBorder
{
	const int NormalAlpha = 28, HoverAlpha = 52, ActiveAlpha = 88;
	const int TextAlpha = 156, ActiveTextAlpha = 200;
	inline int Bevel( int thickness ) { return int( thickness * 1.0352762f ); }
	inline QColor BorderColor( int alpha ) { return QColor( unsigned( alpha ) << 24 ); }

	inline QColor Fade( QColor color, float scale )
	{
		const unsigned alpha = unsigned( int( ( color.rgba >> 24 ) * scale ) );
		return QColor( ( color.rgba & 0x00ffffff ) | ( alpha << 24 ) );
	}

	inline void SetPanelColors( CEditorUIPanel &panel )
	{
		panel.SetColor( UI_NORMAL_COLOR, BorderColor( NormalAlpha ) );
		panel.SetColor( UI_MOUSE_HOVER_COLOR, BorderColor( HoverAlpha ) );
		panel.SetColor( UI_MOUSE_DOWN_COLOR, BorderColor( ActiveAlpha ) );
	}
}

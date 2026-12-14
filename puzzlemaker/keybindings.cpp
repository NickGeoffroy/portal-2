#include "keybindings.h"

// Order matters for actions with more than one shortcut. The first entry
// supplies the label shown by the editor.
KeyBinding_t s_DefaultKeyBindings[] =
{
	{ KEYACTION_FILE_SAVE_AS, "file_save_as", false, Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier },
	{ KEYACTION_FILE_SAVE, "file_save", false, Qt::Key_S, Qt::ControlModifier },
	{ KEYACTION_FILE_OPEN, "file_open", false, Qt::Key_O, Qt::ControlModifier },
	{ KEYACTION_FILE_NEW, "file_new", false, Qt::Key_N, Qt::ControlModifier },
	{ KEYACTION_PREVIEW, "export_preview", false, Qt::Key_F9, Qt::NoModifier },
	{ KEYACTION_EXPORT_AGAIN, "export_again", false, Qt::Key_F11, Qt::NoModifier },
	{ KEYACTION_QUIT, "quit", false, Qt::Key_Q, Qt::ControlModifier },
	{ KEYACTION_UNDO, "undo", false, Qt::Key_Z, Qt::ControlModifier },
	{ KEYACTION_REDO, "redo", false, Qt::Key_Y, Qt::ControlModifier },
	{ KEYACTION_SELECT_ALL, "select_all", false, Qt::Key_A, Qt::ControlModifier },
	{ KEYACTION_CANCEL_CURRENT_ACTION, "cancel_current_action", false, Qt::Key_Escape, Qt::NoModifier },
	{ KEYACTION_GAME_VIEW, "switch_to_game_view", false, Qt::Key_Tab, Qt::NoModifier },
	{ KEYACTION_CONTEXT_MENU, "context_menu", false, Qt::Key_Menu, Qt::NoModifier },
	{ KEYACTION_MAKE_SOLID, "make_solid", false, Qt::Key_Plus, Qt::NoModifier },
	{ KEYACTION_MAKE_SOLID, "make_solid", false, Qt::Key_Equal, Qt::NoModifier },
	{ KEYACTION_MAKE_SOLID, "make_solid", false, Qt::Key_Enter, Qt::NoModifier },
	{ KEYACTION_MAKE_VOID, "make_void", false, Qt::Key_Minus, Qt::NoModifier },
	{ KEYACTION_MAKE_VOID, "make_void", false, Qt::Key_Minus, Qt::ShiftModifier },
	{ KEYACTION_MAKE_VOID, "make_void", false, Qt::Key_Underscore, Qt::NoModifier },
	{ KEYACTION_PORTALABLE_TOGGLE, "portalable_toggle", false, Qt::Key_P, Qt::NoModifier },
	{ KEYACTION_PORTALABLE_INVERT, "portalable_invert", false, Qt::Key_O, Qt::NoModifier },
	{ KEYACTION_PORTALABLE_TRUE, "portalable_true", false, Qt::Key_BracketLeft, Qt::NoModifier },
	{ KEYACTION_PORTALABLE_FALSE, "portalable_false", false, Qt::Key_BracketRight, Qt::NoModifier },
	{ KEYACTION_DELETE_SELECTED_ITEMS, "delete_selected_items", false, Qt::Key_Delete, Qt::NoModifier },
	{ KEYACTION_DELETE_SELECTED_ITEMS, "delete_selected_items", false, Qt::Key_Backspace, Qt::NoModifier },
	{ KEYACTION_CONNECT_SELECTED_TO, "connect_selected_to", false, Qt::Key_K, Qt::NoModifier },
	{ KEYACTION_CONNECT_SELECTED_TO, "connect_selected_to", false, Qt::Key_Asterisk, Qt::NoModifier },
	{ KEYACTION_CONNECT_SELECTED_TO, "connect_selected_to", false, Qt::Key_8, Qt::ShiftModifier },
	{ KEYACTION_CURSOR_LEFT, "cursor_left", false, Qt::Key_Left, Qt::NoModifier },
	{ KEYACTION_CURSOR_RIGHT, "cursor_right", false, Qt::Key_Right, Qt::NoModifier },
	{ KEYACTION_CURSOR_UP, "cursor_up", false, Qt::Key_Up, Qt::NoModifier },
	{ KEYACTION_CURSOR_DOWN, "cursor_down", false, Qt::Key_Down, Qt::NoModifier },
	{ KEYACTION_CURSOR_IN, "cursor_in", false, Qt::Key_PageUp, Qt::NoModifier },
	{ KEYACTION_CURSOR_OUT, "cursor_out", false, Qt::Key_PageDown, Qt::NoModifier },
	{ KEYACTION_VIEW_RESET, "view_reset", false, Qt::Key_Home, Qt::NoModifier },
	{ KEYACTION_VIEW_RESET, "view_reset", false, Qt::Key_H, Qt::NoModifier },
	{ KEYACTION_VIEW_UP, "view_up", false, Qt::Key_W, Qt::NoModifier },
	{ KEYACTION_VIEW_DOWN, "view_down", false, Qt::Key_S, Qt::NoModifier },
	{ KEYACTION_VIEW_LEFT, "view_left", false, Qt::Key_A, Qt::NoModifier },
	{ KEYACTION_VIEW_RIGHT, "view_right", false, Qt::Key_D, Qt::NoModifier },
	{ KEYACTION_VIEW_ORBIT_UP, "view_orbit_up", false, Qt::Key_R, Qt::NoModifier },
	{ KEYACTION_VIEW_ORBIT_DOWN, "view_orbit_down", false, Qt::Key_F, Qt::NoModifier },
	{ KEYACTION_VIEW_ORBIT_LEFT, "view_orbit_left", false, Qt::Key_Q, Qt::NoModifier },
	{ KEYACTION_VIEW_ORBIT_RIGHT, "view_orbit_right", false, Qt::Key_E, Qt::NoModifier },
	{ KEYACTION_ITEM_0, "item_0", false, Qt::Key_0, Qt::NoModifier },
	{ KEYACTION_ITEM_1, "item_1", false, Qt::Key_1, Qt::NoModifier },
	{ KEYACTION_ITEM_2, "item_2", false, Qt::Key_2, Qt::NoModifier },
	{ KEYACTION_ITEM_3, "item_3", false, Qt::Key_3, Qt::NoModifier },
	{ KEYACTION_ITEM_4, "item_4", false, Qt::Key_4, Qt::NoModifier },
	{ KEYACTION_ITEM_5, "item_5", false, Qt::Key_5, Qt::NoModifier },
	{ KEYACTION_ITEM_6, "item_6", false, Qt::Key_6, Qt::NoModifier },
	{ KEYACTION_ITEM_7, "item_7", false, Qt::Key_7, Qt::NoModifier },
	{ KEYACTION_ITEM_8, "item_8", false, Qt::Key_8, Qt::NoModifier },
	{ KEYACTION_ITEM_9, "item_9", false, Qt::Key_9, Qt::NoModifier },
	{ KEYACTION_ITEM_DUPLICATE, "item_duplicate", false, Qt::Key_D, Qt::ControlModifier },
	{ KEYACTION_ITEM_DUPLICATE, "item_duplicate", false, Qt::Key_C, Qt::NoModifier },
	{ KEYACTION_TOGGLE_DEBUG_INFO, "toggle_debug_info", true, Qt::Key_F3, Qt::ShiftModifier },
	{ KEYACTION_TOGGLE_AMBIENT_FLOOR, "toggle_ambient_floor", true, Qt::Key_F4, Qt::ShiftModifier },
	{ KEYACTION_TOGGLE_AMBIENT_WALLS, "toggle_ambient_walls", true, Qt::Key_F5, Qt::ShiftModifier },
	{ KEYACTION_TOGGLE_VERTICAL_CUE, "toggle_vertical_cue", true, Qt::Key_F6, Qt::ShiftModifier },
	{ KEYACTION_TOGGLE_FOG, "toggle_fog", true, Qt::Key_F7, Qt::ShiftModifier },
	{ KEYACTION_TOGGLE_PROFILE_LINES, "toggle_profile_lines", true, Qt::Key_F8, Qt::ShiftModifier },
	{ KEYACTION_TOGGLE_DROP_SHADOWS, "toggle_drop_shadows", true, Qt::Key_F9, Qt::ShiftModifier },
	{ KEYACTION_TOGGLE_VISIBLE_SELECTION, "toggle_visible_selection", true, Qt::Key_F12, Qt::ShiftModifier },
};

QVector<KeyBinding_t> g_KeyBindings;

static const char *SpecialKeyName( Qt::Key key )
{
	switch ( key )
	{
	case Qt::Key_Escape: return "Escape";
	case Qt::Key_Tab: return "Tab";
	case Qt::Key_Backspace: return "Backspace";
	case Qt::Key_Enter: return "Enter";
	case Qt::Key_Insert: return "Insert";
	case Qt::Key_Delete: return "Delete";
	case Qt::Key_Pause: return "Pause";
	case Qt::Key_Print: return "Print";
	case Qt::Key_Home: return "Home";
	case Qt::Key_End: return "End";
	case Qt::Key_Left: return "Left";
	case Qt::Key_Up: return "Up";
	case Qt::Key_Right: return "Right";
	case Qt::Key_Down: return "Down";
	case Qt::Key_PageUp: return "PageUp";
	case Qt::Key_PageDown: return "PageDown";
	case Qt::Key_Shift: return "Shift";
	case Qt::Key_Control: return "Control";
	case Qt::Key_Alt: return "Alt";
	case Qt::Key_F1: return "F1";
	case Qt::Key_F2: return "F2";
	case Qt::Key_F3: return "F3";
	case Qt::Key_F4: return "F4";
	case Qt::Key_F5: return "F5";
	case Qt::Key_F6: return "F6";
	case Qt::Key_F7: return "F7";
	case Qt::Key_F8: return "F8";
	case Qt::Key_F9: return "F9";
	case Qt::Key_F10: return "F10";
	case Qt::Key_F11: return "F11";
	case Qt::Key_F12: return "F12";
	case Qt::Key_Menu: return "Menu";
	default: return "key";
	}
}

void KeyBindings_Initialize()
{
	// Preserve the editor's append behavior if initialization is repeated.
	for ( auto &binding : s_DefaultKeyBindings )
	{
		auto &label = binding.shortcutString;
		if ( binding.modifiers & Qt::ControlModifier ) label += "Ctrl+";
		if ( binding.modifiers & Qt::AltModifier ) label += "Alt+";
		if ( binding.modifiers & Qt::ShiftModifier ) label += "Shift+";
		if ( binding.modifiers & Qt::MetaModifier ) label += "Space+";
		if ( binding.key >= Qt::Key_Space && binding.key <= Qt::Key_Underscore )
			label += char( binding.key );
		else
			label += SpecialKeyName( binding.key );
		g_KeyBindings.AddToTail( binding );
	}
}

KeyAction_t KeyBindings_GetKeyActionForKey( Qt::Key key, Qt::KeyboardModifiers modifiers )
{
	KeyAction_t fallback = KEYACTION_NONE;
	for ( int i = 0; i < g_KeyBindings.Count(); ++i )
	{
		const auto &binding = g_KeyBindings[i];
		if ( binding.key != key ) continue;
		if ( !binding.modifiers ) fallback = binding.action;
		else if ( binding.modifiers == modifiers ) return binding.action;
	}
	return fallback;
}

KeyAction_t KeyBindings_GetKeyActionForName( const char *name )
{
	for ( int i = 0; i < g_KeyBindings.Count(); ++i )
		if ( !V_stricmp( name, g_KeyBindings[i].name ) ) return g_KeyBindings[i].action;
	return KEYACTION_NONE;
}

QString KeyBinding_GetShortcutStringForKeyAction( KeyAction_t action )
{
	for ( int i = 0; i < g_KeyBindings.Count(); ++i )
		if ( g_KeyBindings[i].action == action ) return g_KeyBindings[i].shortcutString;
	return QString( "key" );
}

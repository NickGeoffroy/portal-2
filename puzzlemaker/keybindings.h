#pragma once
#include "itemVMFExport.h"

// Key values used by the Win32 editor's Qt compatibility layer.
namespace Qt
{
	enum KeyboardModifiers
	{
		NoModifier = 0, ShiftModifier = 0x02000000, ControlModifier = 0x04000000,
		AltModifier = 0x08000000, MetaModifier = 0x10000000
	};

	enum Key
	{
		Key_Space = 32,
		Key_Apostrophe = 39,
		Key_Asterisk = 42,
		Key_Plus = 43,
		Key_Minus = 45,
		Key_Slash = 47,
		Key_0 = 48,
		Key_1 = 49,
		Key_2 = 50,
		Key_3 = 51,
		Key_4 = 52,
		Key_5 = 53,
		Key_6 = 54,
		Key_7 = 55,
		Key_8 = 56,
		Key_9 = 57,
		Key_Semicolon = 59,
		Key_Equal = 61,
		Key_A = 65,
		Key_B = 66,
		Key_C = 67,
		Key_D = 68,
		Key_E = 69,
		Key_F = 70,
		Key_G = 71,
		Key_H = 72,
		Key_I = 73,
		Key_J = 74,
		Key_K = 75,
		Key_L = 76,
		Key_M = 77,
		Key_N = 78,
		Key_O = 79,
		Key_P = 80,
		Key_Q = 81,
		Key_R = 82,
		Key_S = 83,
		Key_T = 84,
		Key_U = 85,
		Key_V = 86,
		Key_W = 87,
		Key_X = 88,
		Key_Y = 89,
		Key_Z = 90,
		Key_BracketLeft = 91,
		Key_Backslash = 92,
		Key_BracketRight = 93,
		Key_Underscore = 95,
		Key_Escape = 0x1000000,
		Key_Tab = 0x1000001,
		Key_Backspace = 0x1000003,
		Key_Enter = 0x1000005,
		Key_Insert = 0x1000006,
		Key_Delete = 0x1000007,
		Key_Pause = 0x1000008,
		Key_Print = 0x1000009,
		Key_Home = 0x1000010,
		Key_End = 0x1000011,
		Key_Left = 0x1000012,
		Key_Up = 0x1000013,
		Key_Right = 0x1000014,
		Key_Down = 0x1000015,
		Key_PageUp = 0x1000016,
		Key_PageDown = 0x1000017,
		Key_Shift = 0x1000020,
		Key_Control = 0x1000021,
		Key_Alt = 0x1000023,
		Key_F1 = 0x1000030,
		Key_F2 = 0x1000031,
		Key_F3 = 0x1000032,
		Key_F4 = 0x1000033,
		Key_F5 = 0x1000034,
		Key_F6 = 0x1000035,
		Key_F7 = 0x1000036,
		Key_F8 = 0x1000037,
		Key_F9 = 0x1000038,
		Key_F10 = 0x1000039,
		Key_F11 = 0x100003a,
		Key_F12 = 0x100003b,
		Key_Menu = 0x1000055,
	};
}

enum KeyAction_t : int
{
	KEYACTION_NONE,
	KEYACTION_FILE_SAVE,
	KEYACTION_FILE_SAVE_AS,
	KEYACTION_FILE_OPEN,
	KEYACTION_FILE_NEW,
	KEYACTION_PREVIEW,
	KEYACTION_EXPORT_AGAIN,
	KEYACTION_QUIT,
	KEYACTION_UNDO,
	KEYACTION_REDO,
	KEYACTION_SELECT_ALL,
	KEYACTION_CANCEL_CURRENT_ACTION,
	KEYACTION_GAME_VIEW,
	KEYACTION_CONTEXT_MENU,
	KEYACTION_MAKE_SOLID,
	KEYACTION_MAKE_VOID,
	KEYACTION_PORTALABLE_TOGGLE,
	KEYACTION_PORTALABLE_INVERT,
	KEYACTION_PORTALABLE_TRUE,
	KEYACTION_PORTALABLE_FALSE,
	KEYACTION_DELETE_SELECTED_ITEMS,
	KEYACTION_CONNECT_SELECTED_TO,
	KEYACTION_CURSOR_LEFT,
	KEYACTION_CURSOR_RIGHT,
	KEYACTION_CURSOR_UP,
	KEYACTION_CURSOR_DOWN,
	KEYACTION_CURSOR_IN,
	KEYACTION_CURSOR_OUT,
	KEYACTION_VIEW_RESET,
	KEYACTION_VIEW_UP,
	KEYACTION_VIEW_DOWN,
	KEYACTION_VIEW_LEFT,
	KEYACTION_VIEW_RIGHT,
	KEYACTION_VIEW_ORBIT_UP,
	KEYACTION_VIEW_ORBIT_DOWN,
	KEYACTION_VIEW_ORBIT_LEFT,
	KEYACTION_VIEW_ORBIT_RIGHT,
	KEYACTION_ITEM_0,
	KEYACTION_ITEM_1,
	KEYACTION_ITEM_2,
	KEYACTION_ITEM_3,
	KEYACTION_ITEM_4,
	KEYACTION_ITEM_5,
	KEYACTION_ITEM_6,
	KEYACTION_ITEM_7,
	KEYACTION_ITEM_8,
	KEYACTION_ITEM_9,
	KEYACTION_ITEM_DUPLICATE,
	KEYACTION_TOGGLE_VERTICAL_CUE,
	KEYACTION_TOGGLE_DROP_SHADOWS,
	KEYACTION_TOGGLE_PROFILE_LINES,
	KEYACTION_TOGGLE_AMBIENT_FLOOR,
	KEYACTION_TOGGLE_AMBIENT_WALLS,
	KEYACTION_TOGGLE_FOG,
	KEYACTION_TOGGLE_DEBUG_INFO,
	KEYACTION_TOGGLE_VISIBLE_SELECTION,
	KEYACTION_MAX,
};

struct KeyBinding_t
{
	KeyAction_t action;
	const char *name;
	bool developerOnly;
	Qt::Key key;
	int modifiers;
	QString shortcutString;
};

static_assert( sizeof( KeyBinding_t ) == 36, "Unexpected Win32 shortcut layout" );
extern KeyBinding_t s_DefaultKeyBindings[64];
extern QVector<KeyBinding_t> g_KeyBindings;
void KeyBindings_Initialize();
KeyAction_t KeyBindings_GetKeyActionForKey( Qt::Key key, Qt::KeyboardModifiers modifiers );
KeyAction_t KeyBindings_GetKeyActionForName( const char *name );
QString KeyBinding_GetShortcutStringForKeyAction( KeyAction_t action );

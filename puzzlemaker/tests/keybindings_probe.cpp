#include "../keybindings.h"
#include <stdio.h>

static void TestLookup()
{
	printf( "bindings %d\n", g_KeyBindings.Count() );
	for ( int i = 0; i <= KEYACTION_MAX; ++i )
		printf( "shortcut %d %s\n", i, KeyBinding_GetShortcutStringForKeyAction( KeyAction_t( i ) ).Get() );
	for ( int i = 0; i < g_KeyBindings.Count(); ++i )
	{
		const auto &b = g_KeyBindings[i];
		printf( "default %d %s %d %x %x [%s]\n", b.action, b.name, b.developerOnly, b.key, b.modifiers, b.shortcutString.Get() );
		printf( "name %d keys", KeyBindings_GetKeyActionForName( b.name ) );
		for ( int mask = 0; mask < 16; ++mask )
			printf( " %d", KeyBindings_GetKeyActionForKey( b.key, Qt::KeyboardModifiers( mask << 25 ) ) );
		puts( "" );
	}
	printf( "missing %d %d case %d\n", KeyBindings_GetKeyActionForKey( Qt::Key( 0 ), Qt::NoModifier ),
		KeyBindings_GetKeyActionForName( "unknown_action" ), KeyBindings_GetKeyActionForName( "FiLe_SaVe" ) );
}

int main()
{
	TestLookup();
	KeyBindings_Initialize();
	TestLookup();
	KeyBindings_Initialize();
	TestLookup();
	// Exercise all special-key slots, including unassigned codes, with
	// combinations absent from the shipped defaults. Only this process
	// sees the modified table.
	for ( int pass = 0; pass < 2; ++pass )
	{
		g_KeyBindings.Purge();
		for ( int i = 0; i < ARRAYSIZE( s_DefaultKeyBindings ); ++i )
		{
			auto &b = s_DefaultKeyBindings[i];
			b.key = Qt::Key( Qt::Key_Escape + pass * 64 + i );
			b.modifiers = ( i % 16 ) << 25;
			b.shortcutString = QString();
		}
		KeyBindings_Initialize();
		for ( int i = 0; i < g_KeyBindings.Count(); ++i )
			printf( "special %x %s\n", g_KeyBindings[i].key, g_KeyBindings[i].shortcutString.Get() );
	}
	return 0;
}

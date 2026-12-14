// Standalone test. Run in a fresh process so the initial symbol table is empty.
#include "tier0/logging.h"
#include "tier1/keyvalues.h"
#include "vstdlib/ikeyvaluessystem.h"
#include <stdio.h>
#include <string.h>

class CConditionalLog : public ILoggingListener
{
public:
	CConditionalLog() : m_nUnknownSymbols( 0 ) {}

	virtual void Log( const LoggingContext_t *, const tchar *pMessage )
	{
		if ( strstr( pMessage, "KV Conditional: Unknown symbol" ) )
			++m_nUnknownSymbols;
	}

	int m_nUnknownSymbols;
};

static bool CheckLayout( bool bDeck )
{
	KeyValues::AutoDelete keys( "Layout" );
	const char *pResource =
		"\"Layout\" {\n"
		"\"Desktop\" \"1\" [!$DECK]\n"
		"\"Handheld\" \"1\" [$DECK]\n"
		"}\n";
	return keys->LoadFromBuffer( "deck_conditionals.res", pResource )
		&& keys->GetInt( "Desktop" ) == ( bDeck ? 0 : 1 )
		&& keys->GetInt( "Handheld" ) == ( bDeck ? 1 : 0 );
}

int main()
{
	CConditionalLog log;
	LoggingSystem_PushLoggingState();
	LoggingSystem_RegisterLoggingListener( &log );
	IKeyValuesSystem *pSystem = KeyValuesSystem();
	bool desktop = !pSystem->GetKeyValuesExpressionSymbol( "$deck" ) && CheckLayout( false );
	pSystem->SetKeyValuesExpressionSymbol( "$DECK", true );
	bool deck = CheckLayout( true );
	pSystem->SetKeyValuesExpressionSymbol( "DECK", false );
	bool reset = CheckLayout( false );
	int layoutWarnings = log.m_nUnknownSymbols;
	bool unknown = pSystem->GetKeyValuesExpressionSymbol( "DECK_TEST_UNKNOWN" );
	bool diagnostics = !unknown && log.m_nUnknownSymbols == layoutWarnings + 1;
	LoggingSystem_PopLoggingState();
	printf( "desktop=%d deck=%d reset=%d warnings=%d diagnostics=%d\n",
		desktop, deck, reset, layoutWarnings, diagnostics );
	return desktop && deck && reset && !layoutWarnings && diagnostics ? 0 : 1;
}

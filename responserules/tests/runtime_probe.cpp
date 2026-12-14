#include <ctype.h>
#include <new>
#include "interfaces/interfaces.h"
#include "tier1/interface.h"
#include "responserules/response_types_internal.h"
#include "tier0/icommandline.h"
#include "vstdlib/random.h"
#include <stdio.h>
using namespace ResponseRules;

static IFileSystem *fs;
class TestHost : public IEngineEmulator
{
	CUniformRandomStream stream;

  public:
	const char *ParseFile( const char *p, char *out, int size ) override
	{
		out[0] = 0;
		if ( !p )
			return nullptr;
		// Mirror the server's lower-case tokenizer, including quoted names,
		// comment lines and context separators.
		for ( ;; )
		{
			p += strspn( p, " \t\r\n" );
			if ( strncmp( p, "//", 2 ) )
				break;
			p += strcspn( p, "\n" );
		}
		if ( !*p )
			return nullptr;
		const bool quoted = *p == '"';
		if ( quoted )
			++p;
		int n = quoted ? strcspn( p, "\"" ) : strcspn( p, " \t\r\n{}()':" );
		if ( !quoted && !n )
			n = 1;
		if ( n >= size )
			return nullptr;
		memcpy( out, p, n );
		out[n] = 0;
		V_strlower( out );
		return p + n + ( quoted && p[n] == '"' );
	}
	IFileSystem *GetFilesystem() override
	{
		return fs;
	}
	IUniformRandomStream *GetRandomStream() override
	{
		return &stream;
	}
	ICommandLine *GetCommandLine() override
	{
		return CommandLine();
	}
	byte *LoadFileForMe( const char *, int * ) override
	{
		return nullptr;
	}
	void FreeFile( byte * ) override
	{
	}
};
static TestHost host;
IEngineEmulator *IEngineEmulator::s_pSingleton = &host;
class TestRules : public CResponseSystem
{
  public:
	void Release() override
	{
	}
	void PrecacheResponses( bool ) override
	{
	}
	const char *GetScriptFile() override
	{
		return "fixture.txt";
	}
};
static void PrintIndices( const CUtlVectorConservative<unsigned short> &values )
{
	printf( " [" );
	for ( int i = 0; i < values.Count(); ++i )
		printf( "%s%u", i ? "," : "", values[i] );
	printf( "]" );
}

static void CheckResponseTypes()
{
	Criteria criterion;
	Rule rule;
	ParserResponse parsed;
	Matcher &m = criterion.matcher;
	printf( "type sizes %u %u %u %u\n", sizeof( m ), sizeof( criterion ), sizeof( rule ), sizeof( parsed ) );
	printf( "matcher defaults [%s] [%s] %.1f %.1f %d%d%d%d%d%d%d\n", m.GetToken(), m.GetRaw(),
			m.minval, m.maxval, m.valid, m.isnumeric, m.notequal, m.usemin, m.minequals, m.usemax, m.maxequals );
	printf( "criterion defaults %d %d %.1f %d %d\n", criterion.nameSym.IsValid(), criterion.value == nullptr,
			criterion.weight.GetFloat(), criterion.required, criterion.IsSubCriteriaType() );
	printf( "rule defaults %d %d %d %d %d %d %d\n", rule.IsEnabled(), rule.IsMatchOnce(),
			rule.IsApplyContextToWorld(), rule.m_nForceWeight, rule.GetContext() == nullptr,
			rule.m_Criteria.Count(), rule.m_Responses.Count() );
	printf( "parser defaults %d %d %.1f %d %d %d %d %d\n", parsed.GetType(), parsed.value == nullptr,
			parsed.weight.GetFloat(), parsed.depletioncount, parsed.first, parsed.last,
			parsed.m_followup.IsValid(), parsed.m_followup.HasBeenFired() );

	criterion.nameSym = CriteriaSet::ComputeCriteriaSymbol( "count" );
	char expression[] = ">=3";
	criterion.value = expression;
	criterion.weight.SetFloat( 1.75f );
	criterion.required = true;
	criterion.subcriteria.AddToTail( 7 );
	criterion.subcriteria.AddToTail( 9 );
	m.SetRaw( expression );
	m.SetToken( "Three" );
	m.minval = 3;
	m.maxval = 8;
	m.valid = m.isnumeric = m.usemin = m.minequals = m.usemax = true;
	Criteria copied( criterion ), assigned;
	assigned.subcriteria.AddToTail( 2 );
	assigned = criterion;
	assigned = assigned;
	expression[2] = '4';
	m.SetToken( "three" );
	criterion.subcriteria[0] = 11;
	printf( "criterion copy %s %s %.2f %d %s %s %s %.1f %.1f %d%d%d%d%d%d%d",
			CriteriaSet::SymbolToStr( copied.nameSym ), copied.value, copied.weight.GetFloat(), copied.required,
			copied.matcher.GetToken(), assigned.matcher.GetRaw(), m.GetToken(), copied.matcher.minval,
			copied.matcher.maxval, copied.matcher.valid, copied.matcher.isnumeric, copied.matcher.notequal,
			copied.matcher.usemin, copied.matcher.minequals, copied.matcher.usemax, copied.matcher.maxequals );
	PrintIndices( copied.subcriteria );
	PrintIndices( assigned.subcriteria );
	printf( "\n" );

	rule.m_Criteria.AddToTail( 4 );
	rule.m_Responses.AddToTail( 12 );
	rule.m_Responses.AddToTail( 15 );
	rule.Disable();
	rule.m_bMatchOnce = rule.m_bApplyContextToWorld = true;
	rule.m_nForceWeight = 8;
	char context[] = "seen:1";
	rule.SetContext( context );
	context[5] = '0';
	Rule clone( rule ), updated;
	updated.m_Criteria.AddToTail( 3 );
	updated.m_Responses.AddToTail( 6 );
	updated = rule;
	updated = updated;
	rule.SetContext( nullptr );
	rule.m_Responses[0] = 21;
	printf( "rule copy %s %s %d %d %d %d %d", clone.GetContext(), updated.GetContext(),
			rule.GetContext() == nullptr, clone.IsEnabled(), clone.IsMatchOnce(),
			updated.IsApplyContextToWorld(), updated.m_nForceWeight );
	PrintIndices( clone.m_Criteria );
	PrintIndices( clone.m_Responses );
	PrintIndices( updated.m_Criteria );
	PrintIndices( updated.m_Responses );
	printf( "\n" );

	char line[] = "answer";
	parsed.value = line;
	parsed.type = RESPONSE_PRINT;
	parsed.weight.SetFloat( 2.5f );
	parsed.first = 1;
	parsed.depletioncount = 9;
	parsed.params.flags = ResponseParams::RG_ODDS;
	parsed.params.odds = 73;
	parsed.params.m_pFollowup = &parsed.m_followup;
	AI_ResponseFollowup &f = parsed.m_followup;
	f.followup_concept = "next";
	f.followup_contexts = "busy:1";
	f.followup_target = "other";
	f.followup_delay = 1.25f;
	f.followup_entityiotarget = "door";
	f.followup_entityioinput = "open";
	f.followup_entityiodelay = 2.75f;
	f.SetFired( true );
	ParserResponse first( parsed ), second;
	second = parsed;
	second.m_followup.SetFired( true );
	second = parsed;
	second = second;
	line[0] = 'X';
	printf( "parser copy %s %d %.1f %d %d %d %d %d %d\n", first.value, first.GetType(),
			first.weight.GetFloat(), first.depletioncount, first.first, first.last, first.params.flags,
			first.params.odds, first.params.m_pFollowup == &parsed.m_followup );
	const AI_ResponseFollowup &follow = first.m_followup;
	printf( "followup %s %s %s %.2f %s %s %.2f %d %d\n", follow.followup_concept,
			follow.followup_contexts, follow.followup_target, follow.followup_delay, follow.followup_entityiotarget,
			follow.followup_entityioinput, follow.followup_entityiodelay, follow.bFired, second.m_followup.bFired );
}

static bool CheckPartitions( TestRules &system )
{
	ResponseRulePartition &parts = system.m_RulePartitions;
	printf( "partition count %d\n", parts.Count() );
	int visited = 0;
	for ( auto idx = parts.First(); parts.IsValid( idx ); idx = parts.Next( idx ) )
	{
		Rule &rule = parts[idx];
		auto &dict = parts.GetDictForRule( &system, &rule );
		const char *name = parts.GetElementName( idx );
		printf( "partition rule %s %u %u\n", name, parts.BucketFromIdx( idx ), parts.PartFromIdx( idx ) );
		if ( parts.IndexFromDictElem( &dict, dict.Find( name ) ) != idx )
			return false;
		++visited;
	}

	CUtlVectorFixed<ResponseRulePartition::tRuleDict *, 2> dicts;
	const char *queries[] = { "", "concept:hello", "who:bot,concept:chat,subject:cube",
							  "who:bot,concept:chat,subject:button", "who:bot,concept:chat" };
	for ( const char *query : queries )
	{
		CriteriaSet criteria;
		criteria.Merge( query );
		parts.GetDictsForCriteria( &dicts, criteria );
		if ( dicts.Count() != 2 )
			return false;
		printf( "lookup [%s]", query );
		for ( int i = 0; i < dicts.Count(); ++i )
			printf( " %u/%d", parts.BucketFromIdx( parts.IndexFromDictElem( dicts[i], 0 ) ), dicts[i]->Count() );
		printf( "\n" );
	}
	return visited == 5 && visited == parts.Count();
}

static void CheckSelection()
{
	TestRules rules;
	rules.LoadFromBuffer( "selection.txt",
		"enumeration rank\n{\n mid 3\n}\n"
		"criterion test concept test required\n"
		"criterion range count \">=[rank::mid],<6\" weight 2 required\n"
		"response order odds 65\n{\n sequential\n print one speakonce\n print two odds 25\n}\n"
		"response nested\n{\n response order\n}\n"
		"response cycle\n{\n print last displaylast\n print middle\n print first displayfirst\n}\n"
		"rule check\n{\n criteria test range\n response nested\n}\n" );
	for ( int i = 2; i <= 6; ++i )
	{
		CriteriaSet set( "concept", "test" );
		set.AppendCriteria( "count", (float)i, 1.5f );
		CRR_Response r;
		r.SetMatchScore( 0 );
		bool ok = rules.FindBestResponse( set, r );
		printf( "nested %d %d %s %.2f %d %d\n", i, ok, r.m_szResponseName, r.GetMatchScore(),
				r.GetOdds(), r.GetSpeakOnce() );
	}
	for ( int i = 0; i < 6; ++i )
	{
		CResponseSystem::ResponseSearchResult result;
		bool ok = rules.ResolveResponse( result, 0, "cycle" );
		printf( "cycle %d %s\n", i, ok ? result.action->value : "none" );
	}
}

static bool CheckGameScripts( const char *path )
{
	fs->AddSearchPath( path, "GAME" );
	const char *file = "scripts/talker/response_rules.txt";
	CUtlBuffer data;
	if ( !fs->ReadFile( file, "GAME", data ) )
		return false;
	data.PutChar( 0 );
	TestRules rules;
	rules.LoadFromBuffer( file, (const char *)data.Base() );
	auto &parts = rules.m_RulePartitions;
	printf( "game data %d rules %d criteria %d groups\n", parts.Count(), rules.m_Criteria.Count(),
			rules.m_Responses.Count() );
	int hits = 0, followups = 0;
	for ( auto idx = parts.First(); parts.IsValid( idx ); idx = parts.Next( idx ) )
	{
		// The shipped gesture rules have simple equality and !=1 criteria.
		// Build one matching request from each rule and compare what actually wins.
		Rule &rule = parts[idx];
		CriteriaSet input;
		for ( int i = 0; i < rule.m_Criteria.Count(); ++i )
		{
			Criteria &c = rules.m_Criteria[rule.m_Criteria[i]];
			if ( c.nameSym.IsValid() && c.value )
				input.AppendCriteria( c.nameSym, c.matcher.notequal ? "0" : c.value );
		}
		CRR_Response response;
		if ( !rules.FindBestResponse( input, response ) || response.IsEmpty() )
		{
			printf( "miss %s\n", parts.GetElementName( idx ) );
			continue;
		}
		++hits;
		printf( "game %s %s %.2f %d %s", parts.GetElementName( idx ), response.m_szMatchingRule,
				response.GetMatchScore(), response.GetType(), response.m_szResponseName );
		const auto *f = response.GetParams()->m_pFollowup;
		if ( f && f->IsValid() )
		{
			++followups;
			printf( " then %s %s %s %.2f", f->followup_target, f->followup_concept,
					f->followup_contexts, f->followup_delay );
		}
		printf( "\n" );
	}
	printf( "game matches %d followups %d\n", hits, followups );
	return hits == parts.Count() && hits >= 60 && followups > 0;
}

static bool CheckRules( const char *game )
{
	CommandLine()->CreateCmdLine( "runtime_probe" );
	CSysModule *module = Sys_LoadModule( "filesystem_stdio.dll" );
	if ( !module )
		return false;
	fs = (IFileSystem *)Sys_GetFactory( module )( FILESYSTEM_INTERFACE_VERSION, nullptr );
	if ( !fs )
		return false;
	TestRules rules;
	CheckResponseTypes();
	CheckSelection();
	rules.LoadFromBuffer( "fixture.txt", "criterion greeting concept hello required\n"
										 "criterion blue speaker blue required\n"
										 "response reply\n{\n print welcome\n}\n"
										 "rule greet\n{\n criteria greeting blue\n response reply\n}\n"
										 "criterion progress concept advance required\n"
										 "criterion enough count >=3 required\n"
										 "response reward\n{\n print unlocked\n}\n"
										 "rule unlock\n{\n criteria progress enough\n response reward\n"
										 "applycontext \"opened:1\"\n applycontexttoworld\n matchonce\n}\n"
										 "criterion talk concept chat required\n"
										 "criterion bot who bot required\n"
										 "criterion cube subject cube required\n"
										 "criterion button subject button\n"
										 "criterion exclude subject !=wall required\n"
										 "rule specific\n{\n criteria talk bot cube\n response reply\n}\n"
										 "rule optional\n{\n criteria talk bot button\n response reply\n}\n"
										 "rule negative\n{\n criteria talk bot exclude\n response reply\n}\n" );
	const char *speakers[] = { "blue", "orange", "blue" };
	const char *concepts[] = { "hello", "hello", "missing" };
	bool ok = CheckPartitions( rules );
	for ( int i = 0; i < 3; i++ )
	{
		CriteriaSet criteria( "speaker", speakers[i] );
		criteria.AppendCriteria( "concept", concepts[i] );
		CRR_Response response;
		bool matched = rules.FindBestResponse( criteria, response );
		char name[64];
		response.GetName( name, sizeof( name ) );
		printf( "rule %s %s %d [%s]\n", speakers[i], concepts[i], matched, name );
		if ( matched != ( i == 0 ) || ( matched && strcmp( name, "welcome" ) ) )
			ok = false;
	}
	// A failed check must leave the one-shot rule available at the boundary.
	for ( int count = 2; count <= 4; ++count )
	{
		CriteriaSet criteria( "concept", "advance" );
		criteria.AppendCriteria( "count", (float)count );
		CRR_Response response;
		bool matched = rules.FindBestResponse( criteria, response );
		const char *context = response.GetContext() ? response.GetContext() : "";
		char name[64];
		response.GetName( name, sizeof( name ) );
		printf( "threshold %d %d [%s] [%s] %d\n", count, matched, name, context,
				response.IsApplyContextToWorld() );
		if ( matched != ( count == 3 ) ||
			 ( matched && ( strcmp( name, "unlocked" ) || strcmp( context, "opened:1" ) ||
							!response.IsApplyContextToWorld() ) ) )
			ok = false;
	}
	rules.Clear();
	printf( "cleared partitions %d\n", rules.m_RulePartitions.Count() );
	return ok && rules.m_RulePartitions.Count() == 0 && CheckGameScripts( game );
}
class ICvar;
ICvar *g_pCVar = nullptr;

extern const char *SplitContext( const char *, char *, int, char *, int, float *, const char * );

void PrintSet( const CriteriaSet &s )
{
	printf( "count %d", s.GetCount() );
	for ( int i = s.Head(); i >= 0; i = s.Next( i ) )
		printf( " %d:%s=%s@%.2f", i, s.GetName( i ), s.GetValue( i ), s.GetWeight( i ) );
	printf( "\n" );
}
void PrintResponse( CRR_Response &r )
{
	char n[64], v[64];
	r.GetName( n, sizeof( n ) );
	r.GetResponse( v, sizeof( v ) );
	printf( "%d %s %s [%s] [%s] %d %d %d %d %d %d %d %.2f %.2f %.2f %.2f %.2f\n", r.GetType(), n, v,
			r.m_szMatchingRule, r.GetContext() ? r.GetContext() : "NULL", r.IsEmpty(),
			r.IsApplyContextToWorld(), r.GetSoundLevel(), r.GetOdds(), r.GetSpeakOnce(), r.ShouldntUseScene(),
			r.ShouldBreakOnNonIdle(), r.GetDelay(), r.GetPreDelay(), r.GetRespeakDelay(), r.GetWeaponDelay(),
			r.GetMatchScore() );
}
int main( int argc, char **argv )
{
	setvbuf( stdout, 0, _IONBF, 0 );
	printf( "sizes %u %u %u\n", sizeof( CRR_Concept ), sizeof( CriteriaSet ), sizeof( CRR_Response ) );
	CRR_Concept a( "Line" ), b( "line" ), c( "Other" );
	printf( "concepts %s %s %s %d %d %d\n", a.GetStringConcept(), b.GetStringConcept(),
			CRR_Concept::GetStringForGenericId( c.m_iConcept ), a == b, a == "liNe", c == "missing" );
	printf( "global symbol table %d\n", g_RS.AddString( "Test" ) == g_RS.AddString( "test" ) );
	// Give the reference constructors consistent storage across runs.
	static CriteriaSet s( "Speaker", "BLUE" );
	s.AppendCriteria( "speaker", "orange", 2 );
	s.AppendCriteria( "Amount", 12.5f );
	s.AppendCriteria( "$alpha", "new", 3.5f );
	s.AppendCriteria( "last", "ok" );
	PrintSet( s );
	printf( "lookup %d %d %d\n", s.FindCriterionIndex( "SPEAKER" ), s.FindCriterionIndex( "absent" ),
			s.FindCriterionIndex( "amount" ) );
	s.OverrideOnAppend( false );
	s.AppendCriteria( "Speaker", "unwanted" );
	static CriteriaSet copy( s );
	copy.OverrideOnAppend( true );
	copy.AppendCriteria( "Speaker", "copy" );
	PrintSet( copy );
	s.OverrideOnAppend( true );
	static CriteriaSet world;
	int count = CriteriaSet::InterceptWorldSetContexts( &s, &world );
	printf( "world %d ", count );
	PrintSet( s );
	PrintSet( world );
	s.Merge( "foo:bar:2.5,count:4,other:TEST" );
	PrintSet( s );
	s.RemoveCriteria( "foo" );
	s.AppendCriteria( "extra", "1" );
	PrintSet( s );
	s.Reset();
	s.Merge( &world );
	PrintSet( s );
	char key[64], value[64];
	const char *raw = "key:val:1.75,other:one";
	for ( const char *p = raw; p && *p; )
	{
		float duration = -1;
		p = SplitContext( p, key, sizeof( key ), value, sizeof( value ), &duration, raw );
		printf( "split [%s] [%s] %.3f %s\n", key, value, duration, p ? p : "NULL" );
	}
	for ( int i = 0; i < NUM_RESPONSES; i++ )
		printf( "%s\n", CRR_Response::DescribeResponse( (ResponseType_t)i ) );
	CRR_Response r;
	r.SetMatchScore( 0 );
	PrintResponse( r );
	RandomSeed( 620 );
	ResponseParams param;
	param.flags = 511;
	param.odds = 37;
	param.soundlevel = 89;
	param.delay.start = 2;
	param.delay.range = 1;
	param.predelay.start = 4;
	param.respeakdelay.start = 5;
	param.weapondelay.start = 6;
	param.m_pFollowup = 0;
	r.Init( RESPONSE_SCENE, "scene", param, "rule", "context:present", true );
	r.SetMatchScore( 8.5f );
	// The supplied library can fault when the destination storage is nonzero.
	// Use a zero-initialized reference and also test dirty storage on the rebuild.
	static CRR_Response copied( r );
	if ( argc == 3 && !strcmp( argv[1], "candidate" ) )
	{
		alignas( CRR_Response ) unsigned char storage[sizeof( CRR_Response )];
		memset( storage, 0xCD, sizeof( storage ) );
		CRR_Response *copy = ::new ( storage ) CRR_Response( r );
		bool independent = copy->GetContext() && copy->GetContext() != r.GetContext() &&
						   !strcmp( copy->GetContext(), r.GetContext() );
		copy->~CRR_Response();
		if ( !independent )
			return 2;
	}
	CRR_Response assigned;
	assigned = r;
	r.SetContext( "changed" );
	PrintResponse( r );
	PrintResponse( copied );
	PrintResponse( assigned );
	r.Invalidate();
	PrintResponse( r );
	copied.SetContext( "" );
	PrintResponse( copied );
	{
		static CriteriaSet set( "x", "old" ), other( "x", "new" );
		set.AppendCriteria( "z", "extra" );
		set.OverrideOnAppend( false );
		set.Merge( &other );
		PrintSet( set );
		set.Reset();
		set.AppendCriteria( "x", "value" );
		set.AppendCriteria( "x", "changed" );
		PrintSet( set );
		set.AppendCriteria( "$A", "a" );
		set.AppendCriteria( "$B", "b" );
		set.AppendCriteria( "last", "end" );
		PrintSet( set );
		static CriteriaSet world( "old", "present" );
		printf( "world intercepted %d\n", CriteriaSet::InterceptWorldSetContexts( &set, &world ) );
		PrintSet( set );
		PrintSet( world );
		printf( "world intercepted %d\n", CriteriaSet::InterceptWorldSetContexts( &set, &world ) );
		PrintSet( world );
		printf( "invalid %s %s %.2f\n", set.GetName( -1 ), set.GetValue( -1 ), set.GetWeight( -1 ) );
		const char *tests[] = { " foo : bar :2 ,b:hi",
								"a:1:2.5",
								"foo",
								"irrelevant,rr:1",
								"a:,b:two",
								"abc:123456789,xyz:a",
								"key:val:2:4",
								"X:y,z:v,",
								"foo:hello world",
								"a:1;b:2",
								0 };
		for ( int i = 0; tests[i]; i++ )
		{
			char key[8] = {}, value[8] = {};
			float duration = 5;
			const char *p =
				SplitContext( tests[i], key, sizeof( key ), value, sizeof( value ), &duration, tests[i] );
			printf( "raw %s split [%s] [%s] %.3f %s\n", tests[i], key, value, duration, p ? p : "NULL" );
		}
	}
	return argc == 3 && CheckRules( argv[2] ) ? 0 : 1;
}

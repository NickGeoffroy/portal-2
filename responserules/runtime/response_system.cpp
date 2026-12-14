//========= Copyright Valve Corporation, All rights reserved. ============//
// Win32 response runtime. Matcher and selection logic adapted from the local
// source-engine/game/server/AI_ResponseSystem.cpp for the partitioned rules API.
#include <ctype.h>
#include "responserules/response_types_internal.h"
#include "tier1/convar.h"
#include "tier1/generichash.h"
#include "vstdlib/random.h"

ConVar rr_debugresponses( "rr_debugresponses", "0", FCVAR_NONE, "Print response matches and scoring." );
ConVar rr_debugrule( "rr_debugrule", "", FCVAR_NONE, "Show scoring for one named rule." );
ConVar rr_debugresponseconcept( "rr_debugresponseconcept", "", FCVAR_NONE,
								"Limit debug output to a concept." );
ConVar rr_dumpresponses( "rr_dumpresponses", "0", FCVAR_NONE, "Dump response rules when loading scripts." );

namespace ResponseRules
{
IEngineEmulator *IEngineEmulator::Get()
{
	return s_pSingleton;
}

const char *ResponseCopyString( const char *s )
{
	if ( !s || !*s )
		return s ? "" : nullptr;
	// The dictionaries use 16-bit indices. Spread the pool across the same
	// number of shards as the original library and keep strings alive across reloads.
	struct Pool : CStringPool
	{
		Pool() : CStringPool( StringPoolCaseSensitive )
		{
		}
	};
	static Pool pools[64];
	return pools[RR_HASH( s ) % ARRAYSIZE( pools )].Allocate( s );
}

unsigned ResponseRulePartition::GetBucketForSpeakerAndConcept( const char *, const char *conceptName,
															   const char *subject )
{
	// Speaker is tested while scoring. Only concept and subject select a bucket.
	unsigned hash = conceptName ? HashStringCaseless( conceptName ) : 0;
	if ( subject )
		hash ^= HashStringCaseless( subject ) >> 3;
	return hash % N_RESPONSE_PARTITIONS;
}

const Criteria *Rule::RecursiveGetPointerForRuleCriterionByName( CResponseSystem *system, const Criteria *c,
																 const CUtlSymbol &key )
{
	if ( c->nameSym == key )
		return c;
	for ( int i = 0; i < c->subcriteria.Count(); ++i )
	{
		const Criteria *match =
			RecursiveGetPointerForRuleCriterionByName( system, &system->m_Criteria[c->subcriteria[i]], key );
		if ( match )
			return match;
	}
	return nullptr;
}

const char *Rule::RecursiveGetValueForRuleCriterionByName( CResponseSystem *system, const Criteria *c,
														   const CUtlSymbol &key )
{
	const Criteria *match = RecursiveGetPointerForRuleCriterionByName( system, c, key );
	return match ? match->value : nullptr;
}

const Criteria *Rule::GetPointerForRuleCriterionByName( CResponseSystem *system, const CUtlSymbol &key )
{
	for ( int i = 0; i < m_Criteria.Count(); ++i )
	{
		const Criteria *match =
			RecursiveGetPointerForRuleCriterionByName( system, &system->m_Criteria[m_Criteria[i]], key );
		if ( match )
			return match;
	}
	return nullptr;
}

const char *Rule::GetValueForRuleCriterionByName( CResponseSystem *system, const CUtlSymbol &key )
{
	const Criteria *match = GetPointerForRuleCriterionByName( system, key );
	return match ? match->value : nullptr;
}

CResponseSystem::ExcludeList_t CResponseSystem::m_DebugExcludeList;

CON_COMMAND( rr_debugresponseconcept_exclude, "Exclude concepts from response debugging. Use ! to reset." )
{
	auto &excluded = CResponseSystem::m_DebugExcludeList;
	for ( int i = 1; i < args.ArgC(); ++i )
	{
		if ( !strcmp( args[i], "!" ) )
		{
			excluded.RemoveAll();
			continue;
		}
		CRR_Concept entry( args[i] );
		if ( !excluded.IsValidIndex( excluded.Find( entry ) ) )
			excluded.AddToTail( entry );
	}
	FOR_EACH_LL( excluded, i )
		Msg( "%s\n", excluded[i].GetStringConcept() );
}

CResponseSystem::CResponseSystem()
	: m_pParseRuleName( nullptr ), m_bParseRuleValid( false ), m_bUnget( false ), m_bCustomManagable( false ),
	  m_FileDispatch( DefLessFunc( unsigned ) ), m_RuleDispatch( DefLessFunc( unsigned ) ),
	  m_ResponseDispatch( DefLessFunc( unsigned ) ), m_ResponseGroupDispatch( DefLessFunc( unsigned ) ),
	  m_RootCommandHashes( 0, 0, DefLessFunc( unsigned ) )
{
	token[0] = 0;
	BuildDispatchTables();
}

CResponseSystem::~CResponseSystem() = default;

void CResponseSystem::Clear()
{
	m_RulePartitions.RemoveAll();
	m_Criteria.RemoveAll();
	m_Responses.RemoveAll();
	m_Enumerations.RemoveAll();
	m_IncludedFiles.FreeAll();
	m_FakedDepletes.RemoveAll();
	m_ScriptStack.RemoveAll();
	m_bUnget = false;
}

void CResponseSystem::GetCurrentScript( char *buf, size_t buflen )
{
	Assert( buf );
	buf[0] = 0;
	if ( m_ScriptStack.Count() <= 0 )
		return;
	if ( IEngineEmulator::Get()->GetFilesystem()->String( m_ScriptStack[0].name, buf, buflen ) )
	{
		return;
	}
	buf[0] = 0;
}

void CResponseSystem::PushScript( const char *scriptfile, unsigned char *buffer )
{
	ScriptEntry e;
	e.name = IEngineEmulator::Get()->GetFilesystem()->FindOrAddFileName( scriptfile );
	e.buffer = buffer;
	e.currenttoken = (char *)e.buffer;
	e.tokencount = 0;
	m_ScriptStack.AddToHead( e );
}

void CResponseSystem::PopScript( void )
{
	Assert( m_ScriptStack.Count() >= 1 );
	if ( m_ScriptStack.Count() <= 0 )
		return;
	m_ScriptStack.Remove( 0 );
}

float CResponseSystem::LookupEnumeration( const char *name, bool &found )
{
	int idx = m_Enumerations.Find( name );
	if ( idx == m_Enumerations.InvalidIndex() )
	{
		found = false;
		return 0.0f;
	}
	found = true;
	return m_Enumerations[idx].value;
}

void CResponseSystem::ResolveToken( Matcher &matcher, char *token, size_t bufsize, char const *rawtoken )
{
	if ( rawtoken[0] != '[' )
	{
		Q_strncpy( token, rawtoken, bufsize );
		return;
	}
	bool found = false;
	float f = LookupEnumeration( rawtoken, found );
	if ( !found )
	{
		Q_strncpy( token, rawtoken, bufsize );
		ResponseWarning( "No such enumeration '%s'\n", token );
		return;
	}
	Q_snprintf( token, bufsize, "%f", f );
}

static bool AppearsToBeANumber( char const *token )
{
	if ( atof( token ) != 0.0f )
		return true;
	char const *p = token;
	while ( *p )
	{
		if ( *p != '0' )
			return false;
		p++;
	}
	return true;
}

void CResponseSystem::ComputeMatcher( Criteria *c, Matcher &matcher )
{
	const char *s = c->value;
	if ( !s )
	{
		matcher.valid = false;
		return;
	}
	const char *in = s;
	char token[128];
	char rawtoken[128];
	token[0] = 0;
	rawtoken[0] = 0;
	size_t n = 0;
	bool gt = false;
	bool lt = false;
	bool eq = false;
	bool nt = false;
	bool done = false;
	while ( !done )
	{
		switch ( *in )
		{
		case '>': {
			gt = true;
			Assert( !lt ); // Can't be both
		}
		break;
		case '<': {
			lt = true;
			Assert( !gt ); // Can't be both
		}
		break;
		case '=': {
			eq = true;
		}
		break;
		case ',':
		case '\0': {
			if ( n >= sizeof( rawtoken ) )
			{
				matcher.valid = false;
				return;
			}
			rawtoken[n] = 0;
			n = 0;
			ResolveToken( matcher, token, sizeof( token ), rawtoken );
			if ( gt )
			{
				matcher.usemin = true;
				matcher.minequals = eq;
				matcher.minval = (float)atof( token );
				matcher.isnumeric = true;
			}
			else if ( lt )
			{
				matcher.usemax = true;
				matcher.maxequals = eq;
				matcher.maxval = (float)atof( token );
				matcher.isnumeric = true;
			}
			else
			{
				if ( *in == ',' )
				{
					Assert( 0 );
				}
				matcher.notequal = nt;
				matcher.isnumeric = AppearsToBeANumber( token );
			}
			gt = lt = eq = nt = false;
			if ( !( *in ) )
			{
				done = true;
			}
		}
		break;
		case '!':
			nt = true;
			break;
		default:
			if ( n < sizeof( rawtoken ) )
				rawtoken[n++] = *in;
			break;
		}
		in++;
	}
	matcher.SetToken( token );
	matcher.SetRaw( rawtoken );
	matcher.valid = true;
}

bool CResponseSystem::CompareUsingMatcher( const char *setValue, Matcher &m, bool verbose /*=false*/ )
{
	if ( !m.valid )
		return false;
	float v = (float)atof( setValue );
	if ( setValue[0] == '[' )
	{
		bool found = false;
		v = LookupEnumeration( setValue, found );
	}
	int minmaxcount = 0;
	if ( m.usemin )
	{
		if ( m.minequals )
		{
			if ( v < m.minval )
				return false;
		}
		else
		{
			if ( v <= m.minval )
				return false;
		}
		++minmaxcount;
	}
	if ( m.usemax )
	{
		if ( m.maxequals )
		{
			if ( v > m.maxval )
				return false;
		}
		else
		{
			if ( v >= m.maxval )
				return false;
		}
		++minmaxcount;
	}
	if ( minmaxcount >= 1 )
	{
		return true;
	}
	if ( m.notequal )
	{
		if ( m.isnumeric )
		{
			if ( v == (float)atof( m.GetToken() ) )
				return false;
		}
		else
		{
			if ( !Q_stricmp( setValue, m.GetToken() ) )
				return false;
		}
		return true;
	}
	if ( m.isnumeric )
	{
		if ( !setValue || !setValue[0] )
			return false;
		return v == (float)atof( m.GetToken() );
	}
	return !Q_stricmp( setValue, m.GetToken() ) ? true : false;
}

bool CResponseSystem::Compare( const char *setValue, Criteria *c, bool verbose /*= false*/ )
{
	Assert( c );
	Assert( setValue );
	bool bret = CompareUsingMatcher( setValue, c->matcher, verbose );
	if ( verbose )
	{
		DevMsg( "'%20s' vs. '%20s' = ", setValue, c->value );
	}
	return bret;
}

float CResponseSystem::RecursiveScoreSubcriteriaAgainstRule( const CriteriaSet &set, Criteria *parent,
															 bool &exclude, bool verbose /*=false*/ )
{
	float score = 0.0f;
	int subcount = parent->subcriteria.Count();
	for ( int i = 0; i < subcount; i++ )
	{
		int icriterion = parent->subcriteria[i];
		bool excludesubrule = false;
		if ( verbose )
		{
			DevMsg( "\n" );
		}
		score += ScoreCriteriaAgainstRuleCriteria( set, icriterion, excludesubrule, verbose );
	}
	exclude = ( parent->required && score == 0.0f ) ? true : false;
	return score * parent->weight.GetFloat();
}

float CResponseSystem::RecursiveLookForCriteria( const CriteriaSet &criteriaSet, Criteria *pParent )
{
	float flScore = 0.0f;
	int nSubCount = pParent->subcriteria.Count();
	for ( int iSub = 0; iSub < nSubCount; ++iSub )
	{
		int iCriteria = pParent->subcriteria[iSub];
		flScore += LookForCriteria( criteriaSet, iCriteria );
	}
	return flScore;
}

float CResponseSystem::LookForCriteria( const CriteriaSet &criteriaSet, int iCriteria )
{
	Criteria *pCriteria = &m_Criteria[iCriteria];
	if ( pCriteria->IsSubCriteriaType() )
	{
		return RecursiveLookForCriteria( criteriaSet, pCriteria );
	}
	int iIndex = criteriaSet.FindCriterionIndex( pCriteria->nameSym );
	if ( iIndex == -1 )
		return 0.0f;
	Assert( criteriaSet.GetValue( iIndex ) );
	if ( Q_stricmp( criteriaSet.GetValue( iIndex ), pCriteria->value ) )
		return 0.0f;
	return 1.0f;
}

float CResponseSystem::ScoreCriteriaAgainstRuleCriteria( const CriteriaSet &set, int icriterion,
														 bool &exclude, bool verbose /*=false*/ )
{
	Criteria *c = &m_Criteria[icriterion];
	if ( c->IsSubCriteriaType() )
	{
		return RecursiveScoreSubcriteriaAgainstRule( set, c, exclude, verbose );
	}
	if ( verbose )
	{
		DevMsg( "  criterion '%25s':'%15s' ", m_Criteria.GetElementName( icriterion ),
				CriteriaSet::SymbolToStr( c->nameSym ) );
	}
	exclude = false;
	float score = 0.0f;
	const char *actualValue = "";
	int found = set.FindCriterionIndex( c->nameSym );
	if ( found != -1 )
	{
		actualValue = set.GetValue( found );
		if ( !actualValue )
		{
			Assert( 0 );
			return score;
		}
	}
	Assert( actualValue );
	if ( Compare( actualValue, c, verbose ) )
	{
		float w = set.GetWeight( found );
		score = w * c->weight.GetFloat();
		if ( verbose )
		{
			DevMsg( "matched, weight %4.2f (s %4.2f x c %4.2f)", score, w, c->weight.GetFloat() );
		}
	}
	else
	{
		if ( c->required )
		{
			exclude = true;
			if ( verbose )
			{
				DevMsg( "failed (+exclude rule)" );
			}
		}
		else
		{
			if ( verbose )
			{
				DevMsg( "failed" );
			}
		}
	}
	return score;
}

float CResponseSystem::ScoreCriteriaAgainstRule( const CriteriaSet &set,
												 ResponseRulePartition::tRuleDict &dict, int irule,
												 bool verbose /*=false*/ )
{
	Rule *rule = dict[irule];
	float score = 0.0f;
	bool bBeingWatched = false;
	const char *pszText = rr_debugrule.GetString();
	if ( pszText && pszText[0] && !Q_stricmp( pszText, dict.GetElementName( irule ) ) )
	{
		bBeingWatched = true;
	}
	if ( !rule->IsEnabled() )
	{
		if ( bBeingWatched )
		{
			DevMsg( "Rule '%s' is disabled.\n", dict.GetElementName( irule ) );
		}
		return 0.0f;
	}
	if ( bBeingWatched )
	{
		verbose = true;
	}
	if ( verbose )
	{
		DevMsg( "Scoring rule '%s' (%i)\n{\n", dict.GetElementName( irule ), irule + 1 );
	}
	int count = rule->m_Criteria.Count();
	int i;
	for ( i = 0; i < count; i++ )
	{
		int icriterion = rule->m_Criteria[i];
		bool exclude = false;
		score += ScoreCriteriaAgainstRuleCriteria( set, icriterion, exclude, verbose );
		if ( verbose )
		{
			DevMsg( ", score %4.2f\n", score );
		}
		if ( exclude )
		{
			score = 0.0f;
			break;
		}
	}
	if ( verbose )
	{
		DevMsg( "}\n" );
	}
	return score > 0 && rule->m_nForceWeight ? rule->m_nForceWeight : score;
}

void CResponseSystem::DebugPrint( int depth, const char *fmt, ... )
{
	int indentchars = 3 * depth;
	char *indent = (char *)_alloca( indentchars + 1 );
	indent[indentchars] = 0;
	while ( --indentchars >= 0 )
	{
		indent[indentchars] = ' ';
	}
	va_list argptr;
	char szText[1024];
	va_start( argptr, fmt );
	Q_vsnprintf( szText, sizeof( szText ), fmt, argptr );
	va_end( argptr );
	DevMsg( "%s%s", indent, szText );
}

void CResponseSystem::ResetResponseGroups()
{
	int i;
	int c = m_Responses.Count();
	for ( i = 0; i < c; i++ )
	{
		m_Responses[i].Reset();
	}
}

int CResponseSystem::GetCurrentToken() const
{
	if ( m_ScriptStack.Count() <= 0 )
		return -1;
	return m_ScriptStack[0].tokencount;
}

void CResponseSystem::ResponseWarning( const char *fmt, ... )
{
	va_list argptr;
	char string[1024];

	va_start( argptr, fmt );
	Q_vsnprintf( string, sizeof( string ), fmt, argptr );
	va_end( argptr );
	char cur[256];
	GetCurrentScript( cur, sizeof( cur ) );
	DevMsg( 1, "%s(token %i) : %s", cur, GetCurrentToken(), string );
}

void CResponseSystem::FakeDepletes( ResponseGroup *g, IResponseFilter *filter )
{
	m_FakedDepletes.RemoveAll();
	if ( !filter || !g->ShouldCheckRepeats() )
		return;
	for ( int i = 0; i < g->group.Count(); ++i )
	{
		ParserResponse &r = g->group[i];
		if ( r.depletioncount != g->GetDepletionCount() && !filter->IsValidResponse( r.GetType(), r.value ) )
		{
			m_FakedDepletes.AddToTail( i );
			g->MarkResponseUsed( i );
		}
	}
}

void CResponseSystem::RevertFakedDepletes( ResponseGroup *g )
{
	for ( int i = 0; i < m_FakedDepletes.Count(); ++i )
		g->group[m_FakedDepletes[i]].depletioncount = 0;
	m_FakedDepletes.RemoveAll();
}

int CResponseSystem::SelectWeightedResponseFromResponseGroup( ResponseGroup *g, IResponseFilter *pFilter )
{
	int c = g->group.Count();
	if ( !c )
	{
		Assert( !"Expecting response group with >= 1 elements" );
		return -1;
	}
	int i;

	FakeDepletes( g, pFilter );
	if ( !g->HasUndepletedChoices() )
	{
		g->ResetDepletionCount();
		FakeDepletes( g, pFilter );
		if ( !g->HasUndepletedChoices() )
		{
			RevertFakedDepletes( g );
			return -1;
		}
		if ( g->IsNoRepeat() )
		{
			RevertFakedDepletes( g );
			g->SetEnabled( false );
			return -1;
		}
	}
	bool checkrepeats = g->ShouldCheckRepeats();
	int depletioncount = g->GetDepletionCount();
	float totalweight = 0.0f;
	int slot = -1;
	if ( checkrepeats )
	{
		int check = -1;
		if ( g->HasUndepletedFirst( check ) && check != -1 )
		{
			slot = check;
		}
		if ( slot == -1 && g->HasUndepletedLast( check ) && check != -1 )
		{
			for ( i = 0; i < c; i++ )
			{
				ParserResponse *r = &g->group[i];
				if ( checkrepeats && ( r->depletioncount == depletioncount ) )
				{
					continue;
				}
				if ( r->last )
				{
					Assert( i == check );
					continue;
				}
				break;
			}
			if ( i >= c )
			{
				slot = check;
			}
		}
	}
	if ( slot == -1 )
	{
		for ( i = 0; i < c; i++ )
		{
			ParserResponse *r = &g->group[i];
			if ( checkrepeats && ( r->depletioncount == depletioncount ) )
			{
				continue;
			}
			if ( checkrepeats && r->last )
				continue;
			int prevSlot = slot;
			if ( !totalweight )
			{
				slot = i;
			}
			totalweight += r->weight.GetFloat();
			if ( !totalweight || IEngineEmulator::Get()->GetRandomStream()->RandomFloat( 0, totalweight ) <
									 r->weight.GetFloat() )
			{
				slot = i;
			}
			if ( !checkrepeats && slot != prevSlot && pFilter &&
				 !pFilter->IsValidResponse( r->GetType(), r->value ) )
			{
				slot = prevSlot;
				totalweight -= r->weight.GetFloat();
			}
		}
	}
	if ( slot != -1 )
		g->MarkResponseUsed( slot );
	RevertFakedDepletes( g );
	return slot;
}

bool CResponseSystem::ResolveResponse( ResponseSearchResult &searchResult, int depth, const char *name,
									   bool verbose /*= false*/, IResponseFilter *pFilter )
{
	if ( depth > 32 )
		return false;
	int responseIndex = m_Responses.Find( name );
	if ( responseIndex == m_Responses.InvalidIndex() )
		return false;
	ResponseGroup *g = &m_Responses[responseIndex];
	if ( !g->IsEnabled() )
		return false;
	int c = g->group.Count();
	if ( !c )
		return false;
	int idx = 0;
	if ( g->IsSequential() )
	{
		int initialIndex = g->GetCurrentIndex();
		bool bFoundValid = false;
		do
		{
			idx = g->GetCurrentIndex();
			g->SetCurrentIndex( idx + 1 );
			if ( idx >= c )
			{
				if ( g->IsNoRepeat() )
				{
					g->SetEnabled( false );
					return false;
				}
				idx = 0;
				g->SetCurrentIndex( 0 );
			}
			if ( !pFilter || pFilter->IsValidResponse( g->group[idx].GetType(), g->group[idx].value ) )
			{
				bFoundValid = true;
				break;
			}
		} while ( g->GetCurrentIndex() != initialIndex );
		if ( !bFoundValid )
			return false;
	}
	else
	{
		idx = SelectWeightedResponseFromResponseGroup( g, pFilter );
		if ( idx < 0 )
			return false;
	}
	if ( verbose )
	{
		DebugPrint( depth, "%s\n", m_Responses.GetElementName( responseIndex ) );
		DebugPrint( depth, "{\n" );
		DescribeResponseGroup( g, idx, depth );
	}
	bool bret = true;
	ParserResponse *result = &g->group[idx];
	if ( result->type == RESPONSE_RESPONSE )
	{
		bret = ResolveResponse( searchResult, depth + 1, result->value, verbose, pFilter );
	}
	else
	{
		searchResult.action = result;
		searchResult.group = g;
	}
	if ( verbose )
	{
		DebugPrint( depth, "}\n" );
	}
	return bret;
}

void CResponseSystem::DescribeResponseGroup( ResponseGroup *group, int selected, int depth )
{
	int c = group->group.Count();
	for ( int i = 0; i < c; i++ )
	{
		ParserResponse *r = &group->group[i];
		DebugPrint( depth + 1, "%s%20s : %40s %5.3f\n", i == selected ? "-> " : "   ",
					CRR_Response::DescribeResponse( r->GetType() ), r->value, r->weight.GetFloat() );
	}
}

bool CResponseSystem::GetBestResponse( ResponseSearchResult &result, Rule *rule, bool verbose,
									   IResponseFilter *filter )
{
	if ( !rule->m_Responses.Count() )
		return false;
	int slot = IEngineEmulator::Get()->GetRandomStream()->RandomInt( 0, rule->m_Responses.Count() - 1 );
	return ResolveResponse( result, 0, m_Responses.GetElementName( rule->m_Responses[slot] ), verbose,
							filter );
}

ResponseRulePartition::tIndex CResponseSystem::FindBestMatchingRule( const CriteriaSet &set, bool verbose,
																	 float &score )
{
	CUtlVectorFixed<ResponseRulePartition::tRuleDict *, 2> dictionaries;
	m_RulePartitions.GetDictsForCriteria( &dictionaries, set );
	CUtlVector<ResponseRulePartition::tIndex> best;
	float threshold = 0.001f;
	score = 0;
	for ( int i = 0; i < dictionaries.Count(); ++i )
	{
		auto &dict = *dictionaries[i];
		for ( int j = 0; j < dict.Count(); ++j )
		{
			float s = ScoreCriteriaAgainstRule( set, dict, j, verbose );
			if ( s < threshold )
				continue;
			if ( s > threshold )
				best.RemoveAll();
			threshold = s;
			best.AddToTail( m_RulePartitions.IndexFromDictElem( &dict, j ) );
		}
	}
	if ( !best.Count() )
		return ResponseRulePartition::InvalidIdx();
	score = threshold;
	int index =
		best.Count() == 1 ? 0 : IEngineEmulator::Get()->GetRandomStream()->RandomInt( 0, best.Count() - 1 );
	return best[index];
}

bool CResponseSystem::FindBestResponse( const CriteriaSet &set, CRR_Response &response,
										IResponseFilter *filter )
{
	int debug = rr_debugresponses.GetInt();
	float score = 0;
	auto idx = FindBestMatchingRule( set, debug == 3, score );
	Rule *rule = m_RulePartitions.IsValid( idx ) ? &m_RulePartitions[idx] : nullptr;
	ResponseParams params;
	params.m_pFollowup = nullptr;
	ResponseSearchResult result;
	if ( rule )
	{
		if ( GetBestResponse( result, rule, debug == 1 || debug == 2, filter ) )
		{
			params = result.action->params;
			params.m_pFollowup = &result.action->m_followup;
		}
		if ( rule->IsMatchOnce() )
			rule->Disable();
	}
	response.Init( result.action ? result.action->GetType() : RESPONSE_NONE,
				   result.action ? result.action->value : "", params,
				   rule ? m_RulePartitions.GetElementName( idx ) : "", rule ? rule->GetContext() : nullptr,
				   rule && rule->IsApplyContextToWorld() );
	response.SetMatchScore( score );
	if ( debug == 2 || ( debug == 1 && rule ) )
	{
		const char *conceptName = set.GetValue( set.FindCriterionIndex( "concept" ) );
		if ( ( !rr_debugresponseconcept.GetString()[0] ||
			   !V_stricmp( conceptName, rr_debugresponseconcept.GetString() ) ) &&
			 !m_DebugExcludeList.IsValidIndex( m_DebugExcludeList.Find( CRR_Concept( conceptName ) ) ) )
			response.Describe( &set );
	}
	return rule != nullptr;
}

void CResponseSystem::GetAllResponses( CUtlVector<CRR_Response> *responses )
{
	for ( int i = 0; i < m_Responses.Count(); ++i )
	{
		auto &group = m_Responses[i].group;
		for ( int j = 0; j < group.Count(); ++j )
		{
			ParserResponse &r = group[j];
			if ( r.GetType() == RESPONSE_RESPONSE )
				continue;
			int slot = responses->AddToTail();
			( *responses )[slot].Init( r.GetType(), r.value, r.params, "", nullptr, false );
		}
	}
}

// Root keywords and per-block modifiers have independent dispatch tables.
// Both the server and the fixture host pass lower-case tokens.
void CResponseSystem::BuildDispatchTables()
{
	const struct
	{
		const char *name;
		pfnResponseDispatch fn;
	} roots[] = { { "#include", &CResponseSystem::ParseInclude },
				  { "criterion", &CResponseSystem::ParseCriterion },
				  { "criteria", &CResponseSystem::ParseCriterion },
				  { "rule", &CResponseSystem::ParseRule },
				  { "response", &CResponseSystem::ParseResponse },
				  { "enumeration", &CResponseSystem::ParseEnumeration } };
	for ( const auto &root : roots )
	{
		unsigned key = RR_HASH( root.name );
		m_FileDispatch.Insert( key, root.fn );
		m_RootCommandHashes.Insert( key );
	}
	m_RuleDispatch.Insert( RR_HASH( "criteria" ), &CResponseSystem::ParseRule_Criteria );
	m_RuleDispatch.Insert( RR_HASH( "criterion" ), &CResponseSystem::ParseRule_Criteria );
	m_RuleDispatch.Insert( RR_HASH( "response" ), &CResponseSystem::ParseRule_Response );
	m_RuleDispatch.Insert( RR_HASH( "matchonce" ), &CResponseSystem::ParseRule_MatchOnce );
	m_RuleDispatch.Insert( RR_HASH( "applycontext" ), &CResponseSystem::ParseRule_ApplyContext );
	m_RuleDispatch.Insert( RR_HASH( "applycontexttoworld" ),
						   &CResponseSystem::ParseRule_ApplyContextToWorld );
	m_ResponseGroupDispatch.Insert( RR_HASH( "{" ), &CResponseSystem::ParseResponseGroup_Start );
#define REGISTER_PARAM( key, handler )                                                                       \
	m_ResponseDispatch.Insert( RR_HASH( key ), &CResponseSystem::ParseResponse_##handler );                  \
	m_ResponseGroupDispatch.Insert( RR_HASH( key ), &CResponseSystem::ParseResponseGroup_##handler )
	REGISTER_PARAM( "predelay", PreDelay );
	REGISTER_PARAM( "nodelay", NoDelay );
	REGISTER_PARAM( "defaultdelay", DefaultDelay );
	REGISTER_PARAM( "delay", Delay );
	REGISTER_PARAM( "speakonce", SpeakOnce );
	REGISTER_PARAM( "noscene", NoScene );
	REGISTER_PARAM( "stop_on_nonidle", StopOnNonIdle );
	REGISTER_PARAM( "odds", Odds );
	REGISTER_PARAM( "respeakdelay", RespeakDelay );
	REGISTER_PARAM( "weapondelay", WeaponDelay );
	REGISTER_PARAM( "soundlevel", Soundlevel );
#undef REGISTER_PARAM
	m_ResponseDispatch.Insert( RR_HASH( "weight" ), &CResponseSystem::ParseResponse_Weight );
	m_ResponseDispatch.Insert( RR_HASH( "displayfirst" ), &CResponseSystem::ParseResponse_DisplayFirst );
	m_ResponseDispatch.Insert( RR_HASH( "displaylast" ), &CResponseSystem::ParseResponse_DisplayLast );
	m_ResponseDispatch.Insert( RR_HASH( "then" ), &CResponseSystem::ParseResponse_Then );
	m_ResponseDispatch.Insert( RR_HASH( "fire" ), &CResponseSystem::ParseResponse_Fire );
}

bool CResponseSystem::Dispatch( const char *, unsigned hash, DispatchMap_t &map )
{
	int i = map.Find( hash );
	if ( i == map.InvalidIndex() )
		return false;
	( this->*map[i] )();
	return true;
}

bool CResponseSystem::DispatchParseRule( const char *, unsigned hash, ParseRuleDispatchMap_t &map,
										 Rule &rule )
{
	int i = map.Find( hash );
	if ( i == map.InvalidIndex() )
		return false;
	( this->*map[i] )( rule );
	return true;
}

bool CResponseSystem::DispatchParseResponse( const char *, unsigned hash, ParseResponseDispatchMap_t &map,
											 ParserResponse &r, ResponseGroup &g, ResponseParams *params )
{
	int i = map.Find( hash );
	if ( i == map.InvalidIndex() )
		return false;
	( this->*map[i] )( r, g, params );
	return true;
}

bool CResponseSystem::DispatchParseResponseGroup( const char *, unsigned hash,
												  ParseResponseGroupDispatchMap_t &map, const char *name,
												  ResponseGroup &g, ResponseParams &params )
{
	int i = map.Find( hash );
	if ( i == map.InvalidIndex() )
		return false;
	( this->*map[i] )( name, g, params );
	return true;
}

void CResponseSystem::ParseInclude()
{
	if ( !ParseToken() )
		return;
	char path[512];
	V_snprintf( path, sizeof( path ), "scripts/%s", token );
	if ( m_IncludedFiles.Find( path ) )
		return;
	CUtlBuffer data;
	if ( !IEngineEmulator::Get()->GetFilesystem()->ReadFile( path, "GAME", data ) )
	{
		ResponseWarning( "Unable to load #included script %s\n", path );
		return;
	}
	data.PutChar( 0 );
	LoadFromBuffer( path, (const char *)data.Base() );
}

void CResponseSystem::LoadFromBuffer( const char *file, const char *buffer )
{
	if ( !buffer )
		return;
	m_IncludedFiles.Allocate( file );
	PushScript( file, (unsigned char *)buffer );
	while ( ParseToken() )
	{
		if ( !Dispatch( token, RR_HASH( token ), m_FileDispatch ) )
		{
			ResponseWarning( "Unknown response command '%s'\n", token );
			break;
		}
	}
	if ( m_ScriptStack.Count() == 1 && rr_dumpresponses.GetBool() )
		DumpRules();
	PopScript();
}

void CResponseSystem::LoadRuleSet( const char *path )
{
	int size = 0;
	auto *host = IEngineEmulator::Get();
	byte *data = host->LoadFileForMe( path, &size );
	if ( data )
	{
		if ( size > 0 )
			LoadFromBuffer( path, (const char *)data );
		host->FreeFile( data );
	}
	else
		DevMsg( 1, "Failed to load response rules '%s'\n", path );
}

void CResponseSystem::SetCurrentScript( const char *path )
{
	if ( m_ScriptStack.Count() )
		m_ScriptStack[0].name = IEngineEmulator::Get()->GetFilesystem()->FindOrAddFileName( path );
}

void CResponseSystem::ParseResponse()
{
	if ( !ParseToken() )
		return;
	const char *name = ResponseCopyString( token );
	ResponseGroup group;
	ResponseParams defaults;
	defaults.m_pFollowup = nullptr;
	while ( ParseToken() )
	{
		unsigned hash = RR_HASH( token );
		if ( IsRootCommand( hash ) )
		{
			Unget();
			break;
		}
		bool block = token[0] == '{';
		// The Win32 parser consumes group modifiers but both call sites start
		// each action with its own parameters, including single-line responses.
		if ( !DispatchParseResponseGroup( token, hash, m_ResponseGroupDispatch, name, group, defaults ) )
			ParseOneResponse( name, group );
		if ( block )
			break;
	}
	m_Responses.Insert( name, group );
}

void CResponseSystem::ParseResponseGroup_Start( const char *name, ResponseGroup &group,
												ResponseParams &params )
{
	while ( ParseToken() && strcmp( token, "}" ) )
	{
		if ( !strcmp( token, "permitrepeats" ) )
			group.m_bDepleteBeforeRepeat = false;
		else if ( !strcmp( token, "sequential" ) )
			group.SetSequential( true );
		else if ( !strcmp( token, "norepeat" ) )
			group.SetNoRepeat( true );
		else
			ParseOneResponse( name, group );
	}
}

static ResponseType_t ComputeResponseType( const char *type )
{
	if ( !strcmp( type, "scene" ) )
		return RESPONSE_SCENE;
	if ( !strcmp( type, "sentence" ) )
		return RESPONSE_SENTENCE;
	if ( !strcmp( type, "speak" ) )
		return RESPONSE_SPEAK;
	if ( !strcmp( type, "response" ) )
		return RESPONSE_RESPONSE;
	if ( !strcmp( type, "print" ) )
		return RESPONSE_PRINT;
	if ( !strcmp( type, "entityio" ) || !strcmp( type, "ent_fire" ) )
		return RESPONSE_ENTITYIO;
	return RESPONSE_NONE;
}

void CResponseSystem::ParseOneResponse( const char *name, ResponseGroup &group, ResponseParams *defaults )
{
	ResponseType_t type = ComputeResponseType( token );
	if ( type == RESPONSE_NONE )
	{
		ResponseWarning( "Unknown response type '%s' in %s\n", token, name );
		return;
	}
	if ( !ParseToken() )
		return;
	int slot = group.group.AddToTail();
	ParserResponse &r = group.group[slot];
	r.type = type;
	r.value = ResponseCopyString( token );
	if ( defaults )
		r.params = *defaults;
	while ( TokenWaiting() && ParseToken() )
		if ( !DispatchParseResponse( token, RR_HASH( token ), m_ResponseDispatch, r, group, &r.params ) )
			ResponseWarning( "Unknown modifier '%s' in %s\n", token, name );
}

static byte ParseSoundLevel( const char *text )
{
	if ( !V_strnicmp( text, "sndlvl_", 7 ) )
		text += 7;
	if ( !V_stricmp( text, "norm" ) )
		return SNDLVL_NORM;
	if ( !V_stricmp( text, "talking" ) )
		return SNDLVL_TALKING;
	if ( !V_stricmp( text, "idle" ) )
		return SNDLVL_IDLE;
	if ( !V_stricmp( text, "static" ) )
		return SNDLVL_STATIC;
	if ( !V_stricmp( text, "gunfire" ) )
		return SNDLVL_GUNFIRE;
	return (byte)clamp( atoi( text ), 0, 255 );
}

// Group defaults and per-action overrides use the same parameter handlers.
void CResponseSystem::ParseResponseGroup_PreDelay( const char *, ResponseGroup &, ResponseParams &p )
{
	if ( ParseToken() )
	{
		p.flags |= ResponseParams::RG_DELAYBEFORESPEAK;
		p.predelay.FromInterval( ReadInterval( token ) );
	}
}

void CResponseSystem::ParseResponse_PreDelay( ParserResponse &, ResponseGroup &g, ResponseParams *params )
{
	ParseResponseGroup_PreDelay( nullptr, g, *params );
}

void CResponseSystem::ParseResponseGroup_NoDelay( const char *, ResponseGroup &, ResponseParams &p )
{
	p.flags |= ResponseParams::RG_DELAYAFTERSPEAK;
	p.delay.start = 0;
	p.delay.range = 0;
}

void CResponseSystem::ParseResponse_NoDelay( ParserResponse &, ResponseGroup &g, ResponseParams *params )
{
	ParseResponseGroup_NoDelay( nullptr, g, *params );
}

void CResponseSystem::ParseResponseGroup_DefaultDelay( const char *, ResponseGroup &, ResponseParams &p )
{
	p.flags |= ResponseParams::RG_DELAYAFTERSPEAK;
	p.delay.start = AIS_DEF_MIN_DELAY;
	p.delay.range = AIS_DEF_MAX_DELAY - AIS_DEF_MIN_DELAY;
}

void CResponseSystem::ParseResponse_DefaultDelay( ParserResponse &, ResponseGroup &g, ResponseParams *params )
{
	ParseResponseGroup_DefaultDelay( nullptr, g, *params );
}

void CResponseSystem::ParseResponseGroup_Delay( const char *, ResponseGroup &, ResponseParams &p )
{
	if ( ParseToken() )
	{
		p.flags |= ResponseParams::RG_DELAYAFTERSPEAK;
		p.delay.FromInterval( ReadInterval( token ) );
	}
}

void CResponseSystem::ParseResponse_Delay( ParserResponse &, ResponseGroup &g, ResponseParams *params )
{
	ParseResponseGroup_Delay( nullptr, g, *params );
}

void CResponseSystem::ParseResponseGroup_SpeakOnce( const char *, ResponseGroup &, ResponseParams &p )
{
	p.flags |= ResponseParams::RG_SPEAKONCE;
}

void CResponseSystem::ParseResponse_SpeakOnce( ParserResponse &, ResponseGroup &g, ResponseParams *params )
{
	ParseResponseGroup_SpeakOnce( nullptr, g, *params );
}

void CResponseSystem::ParseResponseGroup_NoScene( const char *, ResponseGroup &, ResponseParams &p )
{
	p.flags |= ResponseParams::RG_DONT_USE_SCENE;
}

void CResponseSystem::ParseResponse_NoScene( ParserResponse &, ResponseGroup &g, ResponseParams *params )
{
	ParseResponseGroup_NoScene( nullptr, g, *params );
}

void CResponseSystem::ParseResponseGroup_StopOnNonIdle( const char *, ResponseGroup &, ResponseParams &p )
{
	p.flags |= ResponseParams::RG_STOP_ON_NONIDLE;
}

void CResponseSystem::ParseResponse_StopOnNonIdle( ParserResponse &, ResponseGroup &g,
												   ResponseParams *params )
{
	ParseResponseGroup_StopOnNonIdle( nullptr, g, *params );
}

void CResponseSystem::ParseResponseGroup_Odds( const char *, ResponseGroup &, ResponseParams &p )
{
	if ( ParseToken() )
	{
		p.flags |= ResponseParams::RG_ODDS;
		p.odds = clamp( atoi( token ), 0, 100 );
	}
}

void CResponseSystem::ParseResponse_Odds( ParserResponse &, ResponseGroup &g, ResponseParams *params )
{
	ParseResponseGroup_Odds( nullptr, g, *params );
}

void CResponseSystem::ParseResponseGroup_RespeakDelay( const char *, ResponseGroup &, ResponseParams &p )
{
	if ( ParseToken() )
	{
		p.flags |= ResponseParams::RG_RESPEAKDELAY;
		p.respeakdelay.FromInterval( ReadInterval( token ) );
	}
}

void CResponseSystem::ParseResponse_RespeakDelay( ParserResponse &, ResponseGroup &g, ResponseParams *params )
{
	ParseResponseGroup_RespeakDelay( nullptr, g, *params );
}

void CResponseSystem::ParseResponseGroup_WeaponDelay( const char *, ResponseGroup &, ResponseParams &p )
{
	if ( ParseToken() )
	{
		p.flags |= ResponseParams::RG_WEAPONDELAY;
		p.weapondelay.FromInterval( ReadInterval( token ) );
	}
}

void CResponseSystem::ParseResponse_WeaponDelay( ParserResponse &, ResponseGroup &g, ResponseParams *params )
{
	ParseResponseGroup_WeaponDelay( nullptr, g, *params );
}

void CResponseSystem::ParseResponseGroup_Soundlevel( const char *, ResponseGroup &, ResponseParams &p )
{
	if ( ParseToken() )
	{
		p.flags |= ResponseParams::RG_SOUNDLEVEL;
		p.soundlevel = ParseSoundLevel( token );
	}
}

void CResponseSystem::ParseResponse_Soundlevel( ParserResponse &, ResponseGroup &g, ResponseParams *params )
{
	ParseResponseGroup_Soundlevel( nullptr, g, *params );
}

void CResponseSystem::ParseResponse_Weight( ParserResponse &r, ResponseGroup &, ResponseParams * )
{
	if ( ParseToken() )
		r.weight.SetFloat( (float)atof( token ) );
}

void CResponseSystem::ParseResponse_DisplayFirst( ParserResponse &r, ResponseGroup &g, ResponseParams * )
{
	r.first = 1;
	g.m_bHasFirst = true;
}

void CResponseSystem::ParseResponse_DisplayLast( ParserResponse &r, ResponseGroup &g, ResponseParams * )
{
	r.last = 1;
	g.m_bHasLast = true;
}

void CResponseSystem::ParseResponse_Fire( ParserResponse &r, ResponseGroup &, ResponseParams * )
{
	if ( !TokenWaiting() || !ParseToken() )
		return;
	r.m_followup.followup_entityiotarget = ResponseCopyString( token );
	if ( !TokenWaiting() || !ParseToken() )
		return;
	r.m_followup.followup_entityioinput = ResponseCopyString( token );
	if ( TokenWaiting() && ParseToken() )
		r.m_followup.followup_entityiodelay = (float)atof( token );
}

void CResponseSystem::ParseResponse_Then( ParserResponse &r, ResponseGroup &, ResponseParams * )
{
	// Colons are separate tokens in the game host. Rejoin everything between
	// the concept and the final delay into the context expression.
	if ( !TokenWaiting() || !ParseToken() )
		return;
	r.m_followup.followup_target = ResponseCopyString( token );
	if ( !TokenWaiting() || !ParseToken() )
		return;
	r.m_followup.followup_concept = ResponseCopyString( token );
	if ( !TokenWaiting() || !ParseToken() )
		return;
	char contexts[4096] = {};
	while ( TokenWaiting() )
	{
		V_strncat( contexts, token, sizeof( contexts ) );
		if ( !ParseToken() )
			return;
	}
	r.m_followup.followup_contexts = ResponseCopyString( contexts );
	r.m_followup.followup_delay = (float)atof( token );
}

int CResponseSystem::ParseOneCriterion( const char *criterionName )
{
	char key[128];
	char value[128];
	Criteria newCriterion;
	bool gotbody = false;
	while ( ( !gotbody || TokenWaiting() ) && ParseToken() )
	{
		if ( IsRootCommand() )
		{
			Unget();
			break;
		}
		if ( !Q_stricmp( token, "{" ) )
		{
			gotbody = true;
			while ( ParseToken() )
			{
				if ( !Q_stricmp( token, "}" ) )
					break;
				int idx = m_Criteria.Find( token );
				if ( idx != m_Criteria.InvalidIndex() )
				{
					newCriterion.subcriteria.AddToTail( idx );
				}
				else
				{
					ResponseWarning( "Skipping unrecongized subcriterion '%s' in '%s'\n", token,
									 criterionName );
				}
			}
			continue;
		}
		else if ( !Q_stricmp( token, "required" ) )
		{
			newCriterion.required = true;
		}
		else if ( !Q_stricmp( token, "weight" ) )
		{
			ParseToken();
			newCriterion.weight.SetFloat( (float)atof( token ) );
		}
		else
		{
			Assert( newCriterion.subcriteria.Count() == 0 );
			Q_strncpy( key, token, sizeof( key ) );
			ParseToken();
			Q_strncpy( value, token, sizeof( value ) );
			newCriterion.nameSym = CriteriaSet::ComputeCriteriaSymbol( key );
			newCriterion.value = ResponseCopyString( value );
			gotbody = true;
		}
	}
	if ( !newCriterion.IsSubCriteriaType() )
	{
		ComputeMatcher( &newCriterion, newCriterion.matcher );
	}
	if ( m_Criteria.Find( criterionName ) != m_Criteria.InvalidIndex() )
	{
		ResponseWarning( "Multiple definitions for criteria '%s'\n", criterionName );
		return m_Criteria.InvalidIndex();
	}
	int idx = m_Criteria.Insert( criterionName, newCriterion );
	return idx;
}

void CResponseSystem::ParseCriterion( void )
{
	char criterionName[128];
	ParseToken();
	Q_strncpy( criterionName, token, sizeof( criterionName ) );
	ParseOneCriterion( criterionName );
}

void CResponseSystem::ParseEnumeration( void )
{
	char enumerationName[128];
	ParseToken();
	Q_strncpy( enumerationName, token, sizeof( enumerationName ) );
	ParseToken();
	if ( Q_stricmp( token, "{" ) )
	{
		ResponseWarning( "Expecting '{' in enumeration '%s', got '%s'\n", enumerationName, token );
		return;
	}
	while ( 1 )
	{
		ParseToken();
		if ( !Q_stricmp( token, "}" ) )
			break;
		if ( Q_strlen( token ) <= 0 )
		{
			ResponseWarning( "Expecting more tokens in enumeration '%s'\n", enumerationName );
			break;
		}
		char key[128];
		Q_strncpy( key, token, sizeof( key ) );
		ParseToken();
		float value = (float)atof( token );
		char sz[128];
		Q_snprintf( sz, sizeof( sz ), "[%s::%s]", enumerationName, key );
		Q_strlower( sz );
		Enumeration newEnum;
		newEnum.value = value;
		if ( m_Enumerations.Find( sz ) == m_Enumerations.InvalidIndex() )
		{
			m_Enumerations.Insert( sz, newEnum );
		}
	}
}

void CResponseSystem::ParseRule_MatchOnce( Rule &rule )
{
	rule.m_bMatchOnce = true;
}

void CResponseSystem::ParseRule_ApplyContextToWorld( Rule &rule )
{
	rule.m_bApplyContextToWorld = true;
}

void CResponseSystem::ParseRule_ApplyContext( Rule &rule )
{
	if ( !ParseToken() )
		return;
	if ( !rule.GetContext() )
		rule.SetContext( token );
	else
	{
		char combined[4096];
		V_snprintf( combined, sizeof( combined ), "%s,%s", rule.GetContext(), token );
		rule.SetContext( combined );
	}
}

void CResponseSystem::ParseRule_Criteria( Rule &rule )
{
	while ( TokenWaiting() && ParseToken() )
	{
		int idx = m_Criteria.Find( token );
		if ( idx != m_Criteria.InvalidIndex() )
			rule.m_Criteria.AddToTail( idx );
		else
		{
			ResponseWarning( "Unknown criterion '%s' in %s\n", token, m_pParseRuleName );
			m_bParseRuleValid = false;
		}
	}
}

void CResponseSystem::ParseRule_Response( Rule &rule )
{
	while ( TokenWaiting() && ParseToken() )
	{
		int idx = m_Responses.Find( token );
		if ( idx != m_Responses.InvalidIndex() )
			rule.m_Responses.AddToTail( idx );
		else
		{
			ResponseWarning( "Unknown response '%s' in %s\n", token, m_pParseRuleName );
			m_bParseRuleValid = false;
		}
	}
}

void CResponseSystem::ParseRule()
{
	if ( !ParseToken() )
		return;
	m_pParseRuleName = ResponseCopyString( token );
	if ( !ParseToken() || strcmp( token, "{" ) )
		return;
	m_bParseRuleValid = true;
	Rule rule;
	while ( ParseToken() && strcmp( token, "}" ) )
	{
		if ( DispatchParseRule( token, RR_HASH( token ), m_RuleDispatch, rule ) )
			continue;
		char key[256];
		V_snprintf( key, sizeof( key ), "[%s%03i]", m_pParseRuleName, m_Criteria.Count() + 1 );
		Unget();
		int idx = ParseOneCriterion( key );
		if ( idx != m_Criteria.InvalidIndex() )
			rule.m_Criteria.AddToTail( idx );
		else
			m_bParseRuleValid = false;
	}
	if ( !m_bParseRuleValid || strcmp( token, "}" ) )
		return;
	auto &dict = m_RulePartitions.GetDictForRule( this, &rule );
	if ( dict.Find( m_pParseRuleName ) == dict.InvalidIndex() )
		dict.Insert( m_pParseRuleName, new Rule( rule ) );
}

static int CopyCriterion( CResponseSystem *source, int idx, CResponseSystem *dest )
{
	const char *key = source->m_Criteria.GetElementName( idx );
	int existing = dest->m_Criteria.Find( key );
	if ( existing != dest->m_Criteria.InvalidIndex() )
		return existing;
	Criteria copy( source->m_Criteria[idx] );
	for ( int i = 0; i < copy.subcriteria.Count(); ++i )
		copy.subcriteria[i] = CopyCriterion( source, copy.subcriteria[i], dest );
	return dest->m_Criteria.Insert( key, copy );
}

void CResponseSystem::CopyCriteriaFrom( Rule *src, Rule *dst, CResponseSystem *system )
{
	for ( int i = 0; i < src->m_Criteria.Count(); ++i )
		dst->m_Criteria.AddToTail( CopyCriterion( this, src->m_Criteria[i], system ) );
}

void CResponseSystem::CopyResponsesFrom( Rule *src, Rule *dst, CResponseSystem *system )
{
	for ( int i = 0; i < src->m_Responses.Count(); ++i )
	{
		int idx = src->m_Responses[i];
		const char *key = m_Responses.GetElementName( idx );
		int target = system->m_Responses.Find( key );
		if ( target == system->m_Responses.InvalidIndex() )
			target = system->m_Responses.Insert( key, m_Responses[idx] );
		dst->m_Responses.AddToTail( target );
	}
}

void CResponseSystem::CopyEnumerationsFrom( CResponseSystem *system )
{
	for ( int i = 0; i < m_Enumerations.Count(); ++i )
		system->m_Enumerations.Insert( m_Enumerations.GetElementName( i ), m_Enumerations[i] );
}

void CResponseSystem::CopyRuleFrom( Rule *src, ResponseRulePartition::tIndex idx, CResponseSystem *system )
{
	Rule *copy = new Rule( *src );
	copy->m_Criteria.RemoveAll();
	copy->m_Responses.RemoveAll();
	CopyCriteriaFrom( src, copy, system );
	CopyResponsesFrom( src, copy, system );
	auto &dict = system->m_RulePartitions.GetDictForRule( system, copy );
	dict.Insert( m_RulePartitions.GetElementName( idx ), copy );
}

void CResponseSystem::DumpDictionary( const char *name )
{
	Msg( "Dictionary %s\n", name );
	for ( auto idx = m_RulePartitions.First(); m_RulePartitions.IsValid( idx );
		  idx = m_RulePartitions.Next( idx ) )
	{
		Rule &rule = m_RulePartitions[idx];
		Msg( "%s (%d criteria, %d responses)\n", m_RulePartitions.GetElementName( idx ),
			 rule.m_Criteria.Count(), rule.m_Responses.Count() );
	}
}

void CResponseSystem::DumpRules()
{
	DumpDictionary( GetScriptFile() );
	for ( int i = 0; i < m_Responses.Count(); ++i )
	{
		DebugPrint( 0, "%s\n", m_Responses.GetElementName( i ) );
		DescribeResponseGroup( &m_Responses[i], -1, 0 );
	}
}
} // namespace ResponseRules

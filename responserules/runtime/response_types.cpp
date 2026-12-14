#include <ctype.h>
#include "responserules/response_types_internal.h"

namespace ResponseRules
{
Matcher::Matcher()
	: maxval( 0 ), minval( 0 ), valid( false ), isnumeric( false ), notequal( false ),
	  usemin( false ), minequals( false ), usemax( false ), maxequals( false )
{
}

void Matcher::SetToken( const char *s )
{
	token = g_RS.AddString( s );
}

void Matcher::SetRaw( const char *s )
{
	rawtoken = g_RS.AddString( s );
}

const char *Matcher::GetToken()
{
	return token.IsValid() ? g_RS.String( token ) : "";
}

const char *Matcher::GetRaw()
{
	return rawtoken.IsValid() ? g_RS.String( rawtoken ) : "";
}

void Matcher::Describe()
{
	if ( !valid )
	{
		DevMsg( "    invalid!\n" );
		return;
	}
	if ( !usemin && !usemax )
	{
		DevMsg( "    matcher:  %s%s\n", notequal ? "!=" : "==", GetToken() );
		return;
	}

	char lower[64] = {}, upper[64] = {};
	if ( usemin )
		V_snprintf( lower, sizeof( lower ), ">%s%.3f", minequals ? "=" : "", minval );
	if ( usemax )
		V_snprintf( upper, sizeof( upper ), "<%s%.3f", maxequals ? "=" : "", maxval );
	DevMsg( "    matcher:  %s%s%s\n", lower, usemin && usemax ? " and " : "", upper );
}

// ResponseCopyString stores strings in the response system's pool.
Criteria::Criteria() : value( nullptr ), required( false )
{
	weight.SetFloat( 1.0f );
}

Criteria::Criteria( const Criteria &src ) : Criteria()
{
	*this = src;
}

Criteria::~Criteria() = default;

Criteria &Criteria::operator=( const Criteria &src )
{
	if ( this == &src )
		return *this;

	nameSym = src.nameSym;
	value = ResponseCopyString( src.value );
	weight = src.weight;
	required = src.required;
	matcher = src.matcher;
	// Like Rule, assignment extends the existing index list in the Win32 runtime.
	subcriteria.AddVectorToTail( src.subcriteria );
	return *this;
}

Rule::Rule() : m_szContext( nullptr ), m_nForceWeight( 0 ), m_bApplyContextToWorld( false ),
	m_bMatchOnce( false ), m_bEnabled( true )
{
}

Rule::Rule( const Rule &src ) : Rule()
{
	*this = src;
}

Rule::~Rule() = default;

void Rule::SetContext( const char *context )
{
	m_szContext = ResponseCopyString( context );
}

Rule &Rule::operator=( const Rule &src )
{
	if ( this == &src )
		return *this;

	m_Criteria.AddVectorToTail( src.m_Criteria );
	m_Responses.AddVectorToTail( src.m_Responses );
	SetContext( src.GetContext() );
	m_nForceWeight = src.m_nForceWeight;
	m_bApplyContextToWorld = src.m_bApplyContextToWorld;
	m_bMatchOnce = src.m_bMatchOnce;
	m_bEnabled = src.m_bEnabled;
	return *this;
}

ParserResponse::ParserResponse()
	: value( nullptr ), depletioncount( 0 ), type( RESPONSE_NONE ), first( 0 ), last( 0 )
{
	weight.SetFloat( 1.0f );
	params.m_pFollowup = nullptr;
}

ParserResponse::ParserResponse( const ParserResponse &src ) : ParserResponse()
{
	*this = src;
}

ParserResponse::~ParserResponse() = default;

ParserResponse &ParserResponse::operator=( const ParserResponse &src )
{
	if ( this == &src )
		return *this;

	params = src.params;
	value = ResponseCopyString( src.value );
	weight = src.weight;
	depletioncount = src.depletioncount;
	type = src.type;
	first = src.first;
	last = src.last;

	// bFired belongs to this instance. A new copy starts unfired and assignment
	// preserves the destination's state. The pointer in params remains borrowed.
	const AI_ResponseFollowup &f = src.m_followup;
	m_followup.followup_concept = ResponseCopyString( f.followup_concept );
	m_followup.followup_contexts = ResponseCopyString( f.followup_contexts );
	m_followup.followup_target = ResponseCopyString( f.followup_target );
	m_followup.followup_delay = f.followup_delay;
	m_followup.followup_entityiotarget = ResponseCopyString( f.followup_entityiotarget );
	m_followup.followup_entityioinput = ResponseCopyString( f.followup_entityioinput );
	m_followup.followup_entityiodelay = f.followup_entityiodelay;
	return *this;
}
}

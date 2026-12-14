#include "responserules/response_types.h"

namespace ResponseRules
{
CRR_Response::CRR_Response()
	: m_Type( RESPONSE_NONE ), m_fMatchScore( 0 ), m_szContext( nullptr ), m_bApplyContextToWorld( false )
{
	m_szResponseName[0] = m_szMatchingRule[0] = 0;
	m_Params.m_pFollowup = nullptr;
}

CRR_Response::CRR_Response( const CRR_Response &src ) : CRR_Response()
{
	*this = src;
}

CRR_Response &CRR_Response::operator=( const CRR_Response &src )
{
	if ( this != &src )
	{
		Init( src.GetType(), src.m_szResponseName, src.m_Params, src.m_szMatchingRule,
			src.m_szContext, src.m_bApplyContextToWorld );
		m_fMatchScore = src.m_fMatchScore;
	}
	return *this;
}

CRR_Response::~CRR_Response()
{
	delete[] m_szContext;
}

void CRR_Response::operator delete( void *ptr )
{
	::operator delete( ptr );
}

void CRR_Response::SetContext( const char *context )
{
	char *copy = nullptr;
	if ( context )
	{
		const size_t size = strlen( context ) + 1;
		copy = new char[size];
		memcpy( copy, context, size );
	}
	delete[] m_szContext;
	m_szContext = copy;
}

void CRR_Response::Init( ResponseType_t type, const char *name, const ResponseParams &params,
	const char *rule, const char *context, bool world )
{
	m_Type = type;
	V_strncpy( m_szResponseName, name ? name : "", sizeof( m_szResponseName ) );
	V_strncpy( m_szMatchingRule, rule ? rule : "", sizeof( m_szMatchingRule ) );
	m_Params = params;
	SetContext( context );
	m_bApplyContextToWorld = world;
}

void CRR_Response::Invalidate()
{
	m_Type = RESPONSE_NONE;
	m_szResponseName[0] = 0;
	SetContext( nullptr );
}

void CRR_Response::GetName( char *buf, size_t size ) const
{
	if ( size )
		V_strncpy( buf, m_szResponseName, size );
}

void CRR_Response::GetResponse( char *buf, size_t size ) const
{
	GetName( buf, size );
}

const char *CRR_Response::DescribeResponse( ResponseType_t type )
{
	static const char *const names[NUM_RESPONSES] = {
		"RESPONSE_NONE", "RESPONSE_SPEAK", "RESPONSE_SENTENCE", "RESPONSE_SCENE",
		"RESPONSE_RESPONSE", "RESPONSE_PRINT", "RESPONSE_ENTITYIO"
	};
	return type >= 0 && type < NUM_RESPONSES ? names[type] : "???AI_Response bogus index";
}

void CRR_Response::Describe( const CriteriaSet *criteria )
{
	if ( criteria )
		criteria->Describe();
	DevMsg( "Rule '%s' response %s = '%s'\n", m_szMatchingRule, DescribeResponse( GetType() ), m_szResponseName );
}

soundlevel_t CRR_Response::GetSoundLevel() const
{
	return m_Params.flags & ResponseParams::RG_SOUNDLEVEL ? (soundlevel_t)m_Params.soundlevel : SNDLVL_TALKING;
}

int CRR_Response::GetOdds() const
{
	return m_Params.flags & ResponseParams::RG_ODDS ? m_Params.odds : 100;
}

bool CRR_Response::GetSpeakOnce() const { return ( m_Params.flags & ResponseParams::RG_SPEAKONCE ) != 0; }
bool CRR_Response::ShouldntUseScene() const { return ( m_Params.flags & ResponseParams::RG_DONT_USE_SCENE ) != 0; }
bool CRR_Response::ShouldBreakOnNonIdle() const { return ( m_Params.flags & ResponseParams::RG_STOP_ON_NONIDLE ) != 0; }

float CRR_Response::GetDelay() const
{
	return m_Params.flags & ResponseParams::RG_DELAYAFTERSPEAK ? m_Params.delay.Random() : 0;
}

float CRR_Response::GetPreDelay() const
{
	return m_Params.flags & ResponseParams::RG_DELAYBEFORESPEAK ? m_Params.predelay.Random() : 0;
}

float CRR_Response::GetRespeakDelay() const
{
	return m_Params.flags & ResponseParams::RG_RESPEAKDELAY ? m_Params.respeakdelay.Random() : 0;
}

float CRR_Response::GetWeaponDelay() const
{
	return m_Params.flags & ResponseParams::RG_WEAPONDELAY ? m_Params.weapondelay.Random() : 0;
}
}

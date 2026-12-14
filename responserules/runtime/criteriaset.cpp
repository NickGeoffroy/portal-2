#include "responserules/response_types.h"

// The same parser is called directly by game/server/ai_criteria.h users.
const char *SplitContext( const char *raw, char *key, int keySize, char *value, int valueSize,
	float *duration, const char * /*entireContext*/ )
{
	if ( !raw || keySize <= 0 || valueSize <= 0 )
		return nullptr;

	key[0] = value[0] = 0;
	const char *colon = strchr( raw, ':' );
	if ( !colon )
		return nullptr;

	const char *start = colon + 1;
	const char *comma = strchr( start, ',' );
	const char *end = comma ? comma : start + strlen( start );
	const char *time = (const char *)memchr( start, ':', end - start );
	V_strncpy( key, raw, MIN( keySize, int( colon - raw ) + 1 ) );
	V_strncpy( value, start, MIN( valueSize, int( ( time ? time : end ) - start ) + 1 ) );
	if ( duration )
		*duration = time ? (float)atof( time + 1 ) : 0;
	return comma ? comma + 1 : nullptr;
}

namespace ResponseRules
{
CUtlSymbolTable CriteriaSet::sm_CriteriaSymbols( 0, 16, true );

CriteriaSet::CriteriaSet() : m_Lookup( 0, 0, CritEntry_t::LessFunc ),
	m_nNumPrefixedContexts( 0 ), m_bOverrideOnAppend( true )
{
}

CriteriaSet::CriteriaSet( const CriteriaSet &src ) : CriteriaSet()
{
	Merge( &src );
}

CriteriaSet::CriteriaSet( const char *name, const char *value ) : CriteriaSet()
{
	AppendCriteria( name, value );
}

CriteriaSet::CritSymbol_t CriteriaSet::ComputeCriteriaSymbol( const char *name )
{
	return sm_CriteriaSymbols.AddString( name );
}

int CriteriaSet::GetCount() const { return m_Lookup.Count(); }

int CriteriaSet::FindCriterionIndex( CritSymbol_t name ) const
{
	CritEntry_t entry;
	entry.criterianame = name;
	return m_Lookup.Find( entry );
}

int CriteriaSet::FindCriterionIndex( const char *name ) const
{
	return FindCriterionIndex( ComputeCriteriaSymbol( name ) );
}

CriteriaSet::CritSymbol_t CriteriaSet::GetNameSymbol( int i ) const
{
	return IsValidIndex( i ) ? m_Lookup[i].criterianame : CritSymbol_t();
}

const char *CriteriaSet::GetName( int i ) const
{
	return IsValidIndex( i ) ? SymbolToStr( m_Lookup[i].criterianame ) : "";
}

const char *CriteriaSet::GetValue( int i ) const
{
	return IsValidIndex( i ) ? m_Lookup[i].value : "";
}

float CriteriaSet::GetWeight( int i ) const
{
	return IsValidIndex( i ) ? m_Lookup[i].weight : 1.0f;
}

void CriteriaSet::AppendCriteria( CritSymbol_t name, const char *value, float weight )
{
	int i = FindCriterionIndex( name );
	if ( i >= 0 )
	{
		if ( m_bOverrideOnAppend )
		{
			m_Lookup[i].SetValue( value );
			m_Lookup[i].weight = weight;
		}
		return;
	}

	CritEntry_t entry;
	entry.criterianame = name;
	entry.SetValue( value );
	entry.weight = weight;
	m_Lookup.Insert( entry );
	if ( SymbolToStr( name )[0] == kAPPLYTOWORLDPREFIX )
		++m_nNumPrefixedContexts;
}

void CriteriaSet::AppendCriteria( const char *name, const char *value, float weight )
{
	AppendCriteria( ComputeCriteriaSymbol( name ), value, weight );
}

void CriteriaSet::AppendCriteria( const char *name, float value, float weight )
{
	char text[64];
	V_snprintf( text, sizeof( text ), "%f", value );
	AppendCriteria( name, text, weight );
}

void CriteriaSet::RemoveCriteria( int i, bool checkPrefix )
{
	if ( i < 0 )
		return;
	if ( checkPrefix && SymbolToStr( m_Lookup[i].criterianame )[0] == kAPPLYTOWORLDPREFIX )
		--m_nNumPrefixedContexts;
	m_Lookup.RemoveAt( i );
}

void CriteriaSet::RemoveCriteria( const char *name )
{
	RemoveCriteria( FindCriterionIndex( name ), true );
}

void CriteriaSet::Reset()
{
	m_Lookup.Purge();
	m_nNumPrefixedContexts = 0;
}

void CriteriaSet::Merge( const CriteriaSet *other )
{
	if ( !other || other == this )
		return;
	for ( int i = other->Head(); i >= 0; i = other->Next( i ) )
	{
		const CritEntry_t &entry = other->m_Lookup[i];
		AppendCriteria( entry.criterianame, entry.value, entry.weight );
	}
}

void CriteriaSet::Merge( const char *modifiers )
{
	char key[256], value[64];
	for ( const char *p = modifiers; p && *p; )
	{
		p = SplitContext( p, key, sizeof( key ), value, sizeof( value ), nullptr, modifiers );
		if ( key[0] )
			AppendCriteria( key, value );
	}
}

int CriteriaSet::InterceptWorldSetContexts( CriteriaSet *from, CriteriaSet *world )
{
	if ( !from->m_nNumPrefixedContexts )
		return 0;

	// Rebuild in symbol order so that renamed keys keep their traversal slots.
	const CriteriaSet pending( *from );
	from->Reset();
	from->EnsureCapacity( pending.GetCount() );
	for ( int i = pending.Head(); i >= 0; i = pending.Next( i ) )
	{
		const CritEntry_t &entry = pending.m_Lookup[i];
		const char *name = SymbolToStr( entry.criterianame );
		if ( name[0] != kAPPLYTOWORLDPREFIX )
		{
			from->AppendCriteria( entry.criterianame, entry.value, entry.weight );
			continue;
		}
		++name;
		char renamed[256];
		V_snprintf( renamed, sizeof( renamed ), "world%s", name );
		world->AppendCriteria( name, entry.value, entry.weight );
		from->AppendCriteria( renamed, entry.value, entry.weight );
	}
	return world->GetCount();
}

void CriteriaSet::WriteToEntity( CBaseEntity * )
{
	// Empty in the supplied Win32 runtime. Entity contexts are applied by the host.
}

void CriteriaSet::Describe() const
{
	for ( int i = Head(); i >= 0; i = Next( i ) )
		DevMsg( "%s = '%s' (weight %.2f)\n", GetName( i ), GetValue( i ), GetWeight( i ) );
}
}

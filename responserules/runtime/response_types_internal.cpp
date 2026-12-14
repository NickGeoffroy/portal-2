#include <ctype.h>
#include "responserules/response_types_internal.h"

namespace ResponseRules
{
ResponseRulePartition::ResponseRulePartition() = default;

ResponseRulePartition::~ResponseRulePartition()
{
	RemoveAll();
}

ResponseRulePartition::tRuleDict &ResponseRulePartition::GetDictForRule( CResponseSystem *system, Rule *rule )
{
	static const CUtlSymbol whoKey = CriteriaSet::ComputeCriteriaSymbol( "Who" );
	static const CUtlSymbol conceptKey = CriteriaSet::ComputeCriteriaSymbol( "Concept" );
	static const CUtlSymbol subjectKey = CriteriaSet::ComputeCriteriaSymbol( "Subject" );

	const char *who = rule->GetValueForRuleCriterionByName( system, whoKey );
	const char *conceptName = rule->GetValueForRuleCriterionByName( system, conceptKey );
	const Criteria *criterion = rule->GetPointerForRuleCriterionByName( system, subjectKey );

	// Only required subjects beginning with an ASCII letter narrow the search.
	// Optional subjects and expressions such as !=wall use the fallback bucket.
	const char *subject = nullptr;
	if ( criterion && criterion->required && criterion->value )
	{
		const char c = criterion->value[0];
		if ( ( c >= 'A' && c <= 'Z' ) || ( c >= 'a' && c <= 'z' ) )
			subject = criterion->value;
	}
	return m_RuleParts[GetBucketForSpeakerAndConcept( who, conceptName, subject )];
}

static const char *LookupValue( const CriteriaSet &criteria, const char *name )
{
	const int idx = criteria.FindCriterionIndex( name );
	return idx < 0 ? nullptr : criteria.GetValue( idx );
}

void ResponseRulePartition::GetDictsForCriteria( CUtlVectorFixed<tRuleDict *, 2> *result,
	const CriteriaSet &criteria )
{
	const char *who = LookupValue( criteria, "Who" );
	const char *conceptName = LookupValue( criteria, "Concept" );
	const char *subject = LookupValue( criteria, "Subject" );

	// The Win32 caller expects two entries even when both refer to the same dictionary.
	result->RemoveAll();
	result->AddToTail( &m_RuleParts[GetBucketForSpeakerAndConcept( who, conceptName, subject )] );
	result->AddToTail( &m_RuleParts[GetBucketForSpeakerAndConcept( who, conceptName, nullptr )] );
}

ResponseRulePartition::tIndex ResponseRulePartition::IndexFromDictElem( tRuleDict *dict, int elem )
{
	const tIndex bucket = static_cast<tIndex>( dict - m_RuleParts );
	Assert( bucket < N_RESPONSE_PARTITIONS );
	return ( bucket << 16 ) | ( elem & kIDX_ELEM_MASK );
}

const char *ResponseRulePartition::GetElementName( const tIndex &idx ) const
{
	Assert( IsValid( idx ) );
	return m_RuleParts[BucketFromIdx( idx )].GetElementName( PartFromIdx( idx ) );
}

int ResponseRulePartition::Count()
{
	int count = 0;
	for ( const auto &dict : m_RuleParts )
		count += dict.Count();
	return count;
}

void ResponseRulePartition::RemoveAll()
{
	for ( auto &dict : m_RuleParts )
	{
		FOR_EACH_MAP( dict, i )
			delete dict[i];
		dict.RemoveAll();
	}
}
}

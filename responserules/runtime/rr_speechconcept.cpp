#include "responserules/rr_speechconcept.h"

CRR_ConceptSymbolTable *g_pRRConceptTable = nullptr;

static CRR_ConceptSymbolTable &Concepts()
{
	static CRR_ConceptSymbolTable table( 0, 16, true );
	g_pRRConceptTable = &table;
	return table;
}

namespace ResponseRules
{
CRR_Concept::CRR_Concept( const char *name )
{
	*this = name;
}

CRR_Concept &CRR_Concept::operator=( const char *name )
{
	m_iConcept = name ? Concepts().AddString( name ) : tGenericId();
	return *this;
}

const char *CRR_Concept::GetStringConcept() const
{
	return GetStringForGenericId( m_iConcept );
}

const char *CRR_Concept::GetStringForGenericId( tGenericId id )
{
	return id.IsValid() ? Concepts().String( id ) : "";
}

bool CRR_Concept::operator==( const char *name )
{
	return name && m_iConcept.IsValid() && m_iConcept == Concepts().Find( name );
}
}

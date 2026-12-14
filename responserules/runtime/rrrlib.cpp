#include "responserules/response_types.h"

// Match tokens preserve case. Criteria and speech concepts have independent
// case-insensitive tables.
CUtlSymbolTable ResponseRules::g_RS;

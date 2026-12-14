#pragma once

class CKeyValues;
class QString;

void UpdateVersionFrom9to10( CKeyValues * );
void UpdateVersionFrom10to11( CKeyValues * );
void UpdateVersionFrom11to12( CKeyValues * );
void UpdateVersionFrom12to13( CKeyValues * );
void UpdateVersionFrom13to14( CKeyValues * );
void UpdateSaveFileVersionInternal( CKeyValues *, const QString &filename );

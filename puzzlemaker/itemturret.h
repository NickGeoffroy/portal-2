#pragma once
#include "itemVMFExport.h"

// Translucent placement preview in the puzzle editor.
class CItemTurret : public CEditorItemBase
{
public:
	CItemTurret();
	~CItemTurret();
	void SweepLine( int angle, int radius, QVector3D &inner, QVector3D &outer );
	void RenderTranslucent() override;
};

static_assert( sizeof( CItemTurret ) == 516, "Unexpected Win32 editor turret layout" );

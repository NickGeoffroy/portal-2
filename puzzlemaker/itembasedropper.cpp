#include "itembasedropper.h"
#include "editoractions.h"

CItemBaseDropper::CItemBaseDropper() : m_bEnabled( true ) {}

void CItemBaseDropper::MarkAsDeleted( bool deleted )
{
	// The first delete disables the dispenser while keeping its partner intact.
	if ( deleted && m_bEnabled )
	{
		DeleteAllConnectionsOfType( CONNECTION_STANDARD );
		CActionFactory::Get()->AddAction( new CSetItemProperty( this, ITEM_PROPERTY_DROPPER_ENABLED, QString( "0" ) ) );
		return;
	}
	CEditorItemBase::MarkAsDeleted( deleted );
}

void CItemBaseDropper::RecomputeConnectionPoints()
{
	if ( m_bEnabled )
		CEditorItemBase::RecomputeConnectionPoints();
}

void CItemBaseDropper::RecomputeCollisionVoxels()
{
	if ( m_bEnabled )
		CEditorItemBase::RecomputeCollisionVoxels();
	else
		SetTransformedCollisionVoxels( QVector<CEditorItemFactory::OccupiedVoxel>() );
}

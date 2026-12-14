#include "itemstairs.h"

CItemStairs::CItemStairs() = default;
CItemStairs::~CItemStairs() = default;

void CItemStairs::AddInput( CEditorItemConnection *connection, bool loading )
{
	CEditorItemBase::AddInput( connection, loading );
	if ( !loading && GetInputCount() == 1 )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_DEPLOYED, QString( "0" ) );
}

void CItemStairs::RemoveInput( CEditorItemConnection *connection )
{
	CEditorItemBase::RemoveInput( connection );
	if ( !GetInputCount() )
		g_ItemManager.SetItemProperty( this, ITEM_PROPERTY_START_DEPLOYED, QString( "1" ) );
}

void CItemStairs::RenderOpaque()
{
	auto color = GetRenderColor();
	int index = GetPropertyValue( ITEM_PROPERTY_START_DEPLOYED ) == "1" ? 0 : 1;
	GetViewport()->DrawDisplayListModel( GetModel( index ), color, GetPos(), m_ivAng, 9, m_ID, 0, 0.f );
}

void CItemStairs::RecomputeCollisionVoxels()
{
	RecomputeDeployableCollisionVoxels();
}

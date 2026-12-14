#include "itemgoo.h"

CItemGoo::CItemGoo() = default;
CItemGoo::~CItemGoo() = default;

void CItemGoo::OnCreated() { g_TestChamber.FloodFillGoo( GetVoxelPos() ); }
void CItemGoo::OnUnDeleted()
{
	if ( IsValid() ) g_TestChamber.FloodFillGoo( GetVoxelPos() );
}

void CItemGoo::Flood( bool includeSelf )
{
	// Refill every remaining pool because separate sources can share a basin.
	g_TestChamber.ClearAllGoo();
	QVector<CEditorItemBase *> sources;
	g_ItemManager.GetItemsOfDataType( QString( "ITEM_GOO" ), sources );
	for ( int i = 0; i < sources.Count(); ++i )
	{
		auto *source = sources[i];
		if ( source->IsValid() && ( includeSelf || source != this ) )
			g_TestChamber.FloodFillGoo( source->GetVoxelPos() );
	}
	if ( !g_ItemManager.m_bDisableItemsNeedUpdating ) g_ItemManager.m_bItemsNeedUpdating = true;
}

void CItemGoo::OnDeleted()
{
	CEditorItemBase::OnDeleted();
	Flood( false );
}
void CItemGoo::OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
	const IntVector3D &, const QVector3D &, const IntVector3D & )
{
	Flood( true );
}
void CItemGoo::OnWorldChanged()
{
	CEditorItemBase::OnWorldChanged();
	Flood( true );
}
void CItemGoo::Validate()
{
	bool valid = IsValid();
	CEditorItemBase::Validate();
	SetInvalidFlag( INVALID_SUBMERGED_IN_GOO, false );
	if ( valid != IsValid() ) Flood( true );
}

void CItemGoo::RenderOpaque()
{
	GetViewport()->DrawDisplayListModel( GetModel( 0 ), GetRenderColor(), GetPos(), {0,0,1}, 9, m_ID, 0, 0.f );
}
void CItemGoo::RenderTranslucent()
{
	if ( GetViewport()->m_iEnabledGeometryTypes & 8 )
		GetViewport()->DrawDisplayListModel( GetModel( 1 ), GetRenderColor(), GetPos(), {0,0,1}, 4, m_ID, 0, 0.f );
}

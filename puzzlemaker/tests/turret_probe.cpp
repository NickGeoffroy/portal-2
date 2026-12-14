#include "../itemturret.h"
#include <stdio.h>

void TestTurret( CEditorItemFactory::ItemData &a, CEditorItemFactory::ItemData &b )
{
	CItemTurret item, other;
	item.m_ID = 1501;
	other.m_ID = 1502;
	item.m_pItemData = &a;
	other.m_pItemData = &b;
	a.m_strType = QString( "ITEM_TURRET" );
	item.m_vecLocalPos = {{ 3.125f, -2.25f, .5f }};
	const float yaw[] = { 0, 45, 90, 180, -22.5f, 372.125f };
	for ( float rotation : yaw )
	{
		item.m_vFacingOffset = {{ 23, rotation, 19 }};
		for ( int angle = -90; angle <= 90; angle += 5 )
		{
			QVector3D inner, outer;
			item.SweepLine( angle, 7, inner, outer );
			printf( "preview %g %d %.9g %.9g %.9g %.9g %.9g %.9g\n", rotation, angle,
				inner.v[0], inner.v[1], inner.v[2], outer.v[0], outer.v[1], outer.v[2] );
		}
	}
	for ( int mode = 0; mode < 4; ++mode )
	{
		b.m_strType = QString( mode == 2 ? "ITEM_TURRET" : "ITEM_BUTTON_FLOOR" );
		g_ItemManager.SetSelectedItem( mode == 0 ? nullptr : mode == 1 ? &item : &other );
		for ( int state = 0; state < 4; ++state )
		{
			printf( "selection %d %d\n", mode, state );
			item.m_selectState = SelectState_t( state );
			GetViewport()->m_iEnabledGeometryTypes = 0;
			item.RenderTranslucent();
			GetViewport()->m_iEnabledGeometryTypes = 8;
			item.RenderTranslucent();
		}
	}
	g_ItemManager.SetSelectedItem( nullptr );
}

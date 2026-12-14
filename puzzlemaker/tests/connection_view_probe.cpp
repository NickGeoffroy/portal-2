#include "../editoruiconnectionview.h"
#include <stdio.h>
#include <stdlib.h>

// Use the item probe's real item layouts and record the viewport calls.
// Keep these test doubles independent of the full manager and its services.
CEditorUIManager::CEditorUIManager() = default;
CEditorUIManager::~CEditorUIManager() = default;
static CEditorUIManager manager;
CEditorUIManager *g_pUIManager = &manager;
static int mouseX, mouseY;
void CEditorUIManager::GetMousePos( int &x, int &y ) { x = mouseX; y = mouseY; }
void CEditorUIManager::SetFocusPanel( CEditorUIPanel * ) { abort(); }
void CQP2EditorViewport::Draw2DBoxOutline( int, int, int, int, const QColor & ) { abort(); }
void CQP2EditorViewport::Draw2DTexturedQuad( int, int, int, int, unsigned, QColor ) { abort(); }
void CQP2EditorViewport::Draw2DQuadFilled( int x, int y, int w, int h, QColor c )
{
	printf( "marker %d %d %d %d %08x\n", x, y, w, h, c.rgba );
}
void CQP2EditorViewport::Draw2DLineThickAxisAligned( int x, int y, int a, int b, int width, const QColor &c )
{
	printf( "segment %d %d %d %d %d %08x\n", x, y, a, b, width, c.rgba );
}
QVector3D CQP2EditorViewport::ProjectPointToScreen( const QVector3D &pos, bool flag ) const
{
	printf( "project %.9g %.9g %.9g %d\n", pos.v[0], pos.v[1], pos.v[2], flag );
	return {{ 10 * pos.v[0] + pos.v[2], 10 * pos.v[1] - pos.v[2], 0 }};
}
bool UTIL_CanConnectItems( CEditorItemBase *start, CEditorItemBase *end, bool flag )
{
	printf( "connect %u %u %d\n", start->GetID(), end->GetID(), flag );
	return start != end;
}

void TestConnectionView()
{
	CEditorItemBase start, end;
	start.m_ID = 11;
	end.m_ID = 12;
	CEditorUIConnectionView view;
	view.FrameUpdate();
	view.Render();
	const IntVector3D normals[] = { {0,0,1}, {0,0,-1}, {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0} };
	const int cursors[][2] = { {-80,-80}, {80,-80}, {-80,80}, {80,80}, {39,-24} };
	for ( const auto &up : normals )
	{
		start.m_ivUp = up;
		start.m_vecLocalPos = {{ 3.25f, -2.75f, 2.125f }};
		view.SetStartItem( &start );
		CEditorItemBase *targets[] = { nullptr, &start, &end };
		for ( auto *target : targets )
		{
			view.SetEndItem( target );
			for ( const auto &cursor : cursors )
			{
				mouseX = cursor[0];
				mouseY = cursor[1];
				view.Render();
			}
		}
		start.m_vecLocalPos.v[0] -= 10;
		view.SetVisible( false );
		view.FrameUpdate();
		view.Render();
		view.SetVisible( true );
		view.SetEnabled( false );
		view.Render();
		view.SetEnabled( true );
		view.Render();
		view.SetStartItem( nullptr );
		view.Render();
	}
}

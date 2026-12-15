#pragma once
#include "window_compile_probe.h"
#include "window_services_probe.h"
#include "../editorevents.h"
#include "../editoractions.h"
#include "../itemcatapulttarget.h"
#include "../editorwidgets.h"
#include "../editoruimanager.h"
#include "vgui/Cursor.h"
#include "vgui/IInput.h"
#include <new>
#include <string.h>

// Run synchronously on the editor thread in a disposable session. All test
// events are consumed here and tool launches are intercepted by Recorder.
struct EditorServiceProbe
{
	struct Tool : WindowServicesProbe::Process
	{
		int readyAt = 1, code = 0;
		bool IsComplete() override { return ++polls >= readyAt; }
		int GetExitCode() override { cleanup = cleanup * 10 + 1; return code; }
	};

	struct Launcher : WindowCompileProbe::Recorder
	{
		Tool vis, light;
		IProcess *StartProcess( const char *line, int options, const char *cwd ) override
		{
			Recorder::StartProcess( line, options, cwd );
			if ( calls == 1 && V_strstr( line, "vvis.exe" ) ) return &vis;
			if ( calls == 2 && V_strstr( line, "vrad.exe" ) ) return &light;
			return nullptr;
		}
	};

	static void CheckTools( CPuzzleMaker &service )
	{
		MainWindowProbe::TestWindow window{};
		CQP2EditorMainWindow *previous = service.m_window;
		service.m_window = &window;
		Launcher launcher;
		Tool bsp, publish;
		bsp.readyAt = 3;
		launcher.light.code = 8;
		double timer = 0;
		window.m_compileTimer = &timer;
		window.m_compilePath = QString( "probe" );
		window.m_step = PUZZLE_COMPILE_VBSP;
		window.m_vbsp = new QProcess( nullptr );
		window.m_vbsp->m_process = &bsp;
		QApplication::setOverrideCursor( Qt::WaitCursor );
		const bool pending = service.UpdateQProcesses() && bsp.polls == 2 &&
			!launcher.calls && window.m_vbsp && !window.m_vvis;
		const bool complete = !service.UpdateQProcesses() && launcher.calls == 2 &&
			!window.m_vbsp && !window.m_vvis && !window.m_vrad && window.m_step == PUZZLE_COMPILE_NONE;
		window.m_publish = new QProcess( nullptr );
		window.m_publish->m_process = &publish;
		const bool closed = !service.UpdateQProcesses() && !window.m_publish && publish.cleanup == 123;
		service.m_window = previous;
		Msg( "LINKED_FLOW pending=%d cascade=%d failure=%d cleaned=%d publish=%d\n", pending, complete,
			window.m_failed && window.m_failedProcess == "VRAD" && window.m_errorCode == 8,
			bsp.cleanup == 123 && launcher.vis.cleanup == 123 && launcher.light.cleanup == 123, closed );
	}

	struct Event : IQEvent
	{
		int *order;
		int id, checks = 0;
		Event( int *result, int index ) : order( result ), id( index ) {}
		bool IsReady() override { return ++checks > 1 || id == 2; }
		void Process() override { *order = *order * 10 + id; }
	};

	static void CheckQueue( CPuzzleMaker &service )
	{
		int order = 0;
		for ( int i = 1; i <= 3; ++i )
			service.m_events.PushItem( new Event( &order, i ) );
		service.ProcessQtEventQueue();
		const bool deferred = order == 2 && service.m_events.Count() == 2;
		service.ProcessQtEventQueue();
		Msg( "LINKED_FLOW deferred=%d order=%d empty=%d\n", deferred, order,
			!service.m_events.Count() );
	}

	static void CheckKeys( CPuzzleMaker &service )
	{
		service.m_inputEnabled = false;
		service.QueueKeyEvent( QEvent::KeyRelease, KEY_A );
		const bool gated = !service.m_events.Count();
		service.m_inputEnabled = true;
		// Release does not toggle the game view, even when Tab is bound.
		unsigned hash = 2166136261u;
		int count = 0;
		bool valid = true;
		for ( int value = BUTTON_CODE_NONE; value <= MOUSE_LEFT; ++value )
		{
			service.QueueKeyEvent( QEvent::KeyRelease, ButtonCode_t( value ) );
			IQEvent *event;
			if ( !service.m_events.PopItem( &event ) ) continue;
			auto *key = static_cast<QKeyEvent *>( event );
			valid &= key->m_type == QEvent::KeyRelease && key->m_modifiers == service.GetKeyboardModifiers();
			hash = ( hash ^ value ) * 16777619u;
			hash = ( hash ^ key->m_key ) * 16777619u;
			++count;
			::operator delete( event );
		}
		Msg( "LINKED_FLOW gated=%d keys=%d hash=%08x payload=%d\n", gated, count, hash, valid );
	}

	static void CheckMouse( CPuzzleMaker &service )
	{
		const int oldX = service.m_cursorX, oldY = service.m_cursorY;
		service.m_cursorX = service.m_cursorY = -9999;
		service.QueueMouseEvent( QEvent::MousePress, MOUSE_LEFT );
		service.QueueMouseEvent( QEvent::MouseMove, MOUSE_MIDDLE );
		service.QueueMouseEvent( QEvent::MouseMove, MOUSE_RIGHT );
		service.QueueMouseEvent( QEvent::MouseMove, MOUSE_4 );
		const int buttons[] = { Qt::NoButton, Qt::LeftButton, Qt::MiddleButton, Qt::RightButton };
		int count = 0;
		bool valid = true;
		IQEvent *event;
		while ( service.m_events.PopItem( &event ) )
		{
			auto *mouse = static_cast<QMouseEvent *>( event );
			valid &= count < 4 && mouse->m_button == buttons[count] &&
				mouse->m_type == ( count == 1 ? QEvent::MousePress : QEvent::MouseMove ) &&
				mouse->pos().x() == service.m_cursorX && mouse->pos().y() == service.m_cursorY &&
				mouse->m_modifiers == service.GetKeyboardModifiers();
			++count;
			::operator delete( event );
		}
		service.m_cursorX = oldX;
		service.m_cursorY = oldY;
		Msg( "LINKED_FLOW mouse=%d payload=%d\n", count, valid );
	}

	// Keep the live camera state for CGLStateScope, but record the virtual
	// callbacks on a local viewport so the probe cannot edit the chamber.
	struct Viewport : CQP2EditorViewport
	{
		// Picking rebuilds the depth order. Give the copy its own list so a
		// probe cannot purge the live viewport's allocation.
		using SortedItems = QVector<CEditorItemBase *>;
		explicit Viewport( const CQP2EditorViewport &source ) : CQP2EditorViewport( source )
		{
			new ( sortedItemStorage ) SortedItems;
		}
		~Viewport() { reinterpret_cast<SortedItems *>( sortedItemStorage )->~SortedItems(); }
		Viewport( const Viewport & ) = delete;
		Viewport &operator=( const Viewport & ) = delete;
		CUtlString routes;
		bool valid = true;
		int moves = 0, wheels = 0;

		void enterEvent( QEvent *e ) override { routes += "E"; valid &= e->m_type == QEvent::Enter; }
		void leaveEvent( QEvent *e ) override { routes += "L"; valid &= e->m_type == QEvent::Leave; }
		void keyPressEvent( QKeyEvent *e ) override { routes += "K"; valid &= e->m_key == Qt::Key_A; }
		void keyReleaseEvent( QKeyEvent *e ) override { routes += "k"; valid &= e->m_key == Qt::Key_A; }
		void mousePressEvent( QMouseEvent *e ) override { routes += "P"; valid &= e->m_button == Qt::LeftButton; }
		void mouseDoubleClickEvent( QMouseEvent *e ) override { routes += "D"; valid &= e->m_button == Qt::MiddleButton; }
		void mouseReleaseEvent( QMouseEvent *e ) override { routes += "R"; valid &= e->m_button == Qt::RightButton; }
		void contextMenuEvent( QContextMenuEvent *e ) override { routes += "C"; valid &= e->m_type == QEvent::ContextMenu; }

		void mouseMoveEvent( QMouseEvent *e ) override
		{
			// A button can also sample a fresh physical cursor position.
			if ( e->pos().x() == -17 && e->pos().y() == 42 )
			{
				routes += "M";
				++moves;
				valid &= e->m_button == Qt::NoButton;
			}
		}

		void wheelEvent( QWheelEvent *e ) override
		{
			routes += "W";
			valid &= e->pos().x() == -17 && e->pos().y() == 42;
			valid &= e->m_delta == ( wheels == 0 ? 240 : -120 );
			++wheels;
		}
	};

	struct Window : MainWindowProbe::TestWindow
	{
		int closes = 0;
		void closeEvent( QEvent *e ) override
		{
			if ( e->m_type == QEvent::Close ) ++closes;
		}
	};

	static void CheckPayloads()
	{
		const QPoint origin, end( -21, 47 );
		const QPoint difference = end - QPoint( 3, 60 );
		const bool points = !origin.x() && !origin.y() && difference.x() == -24 && difference.y() == -13;
		QInputEvent input( QEvent::Enter, Qt::ShiftModifier );
		input.accept();
		const bool ready = input.IsReady() && input.type() == QEvent::Enter &&
			input.modifiers() == Qt::ShiftModifier;
		input.setModifiers( Qt::ControlModifier );
		QKeyEvent key( QEvent::KeyRelease, Qt::Key_F9, input.modifiers(), true );
		const bool keys = key.type() == QEvent::KeyRelease && key.key() == Qt::Key_F9 &&
			key.modifiers() == Qt::ControlModifier;
		const auto held = Qt::MouseButtons( Qt::LeftButton | Qt::RightButton );
		QMouseEvent mouse( QEvent::MousePress, end, Qt::RightButton, held, Qt::AltModifier );
		const bool buttons = mouse.type() == QEvent::MousePress && mouse.button() == Qt::RightButton &&
			mouse.buttons() == held && mouse.modifiers() == Qt::AltModifier &&
			mouse.pos().x() == -21 && mouse.pos().y() == 47;
		QWheelEvent wheel( end, -240, Qt::ShiftModifier );
		const bool scroll = wheel.type() == QEvent::Wheel && wheel.pos().x() == -21 &&
			wheel.pos().y() == 47 && wheel.delta() == -240 && wheel.modifiers() == Qt::ShiftModifier;
		QEvent *menu = new QContextMenuEvent( Qt::ControlModifier );
		const bool context = menu->IsReady() && menu->type() == QEvent::ContextMenu &&
			static_cast<QContextMenuEvent *>( menu )->modifiers() == Qt::ControlModifier;
		delete menu;
		Msg( "LINKED_FLOW points=%d ready=%d key=%d buttons=%d wheel=%d menu=%d\n",
			points, ready, keys, buttons, scroll, context );
	}

	static void CheckDispatch( CPuzzleMaker &service )
	{
		IPuzzleMaker *input = g_pPuzzleMaker;
		const int oldX = service.m_cursorX, oldY = service.m_cursorY;
		CQP2EditorMainWindow *live = service.m_window;
		Viewport viewport( *live->m_pViewport );
		Window window{};
		window.m_pViewport = &viewport;
		service.m_window = &window;
		service.m_inputEnabled = false;
		input->OnKeyCodeTyped( KEY_A );
		input->OnKeyCodeReleased( KEY_A );
		input->OnMousePressed( MOUSE_LEFT );
		input->OnMouseDoublePressed( MOUSE_MIDDLE );
		input->OnMouseReleased( MOUSE_RIGHT );
		input->OnCursorMoved( -17, 42 );
		input->OnMouseWheeled( 1 );
		const bool gated = !service.m_events.Count() && service.m_cursorX == oldX && service.m_cursorY == oldY;

		service.EnableInput( true );
		input->OnKeyCodeTyped( KEY_A );
		input->OnKeyCodeReleased( KEY_A );
		input->OnCursorMoved( -17, 42 );
		input->OnCursorMoved( -17, 42 );
		input->OnMouseWheeled( 2 );
		input->OnMouseWheeled( -1 );
		input->OnMousePressed( MOUSE_LEFT );
		input->OnMouseDoublePressed( MOUSE_MIDDLE );
		input->OnMouseReleased( MOUSE_RIGHT );
		service.EnableInput( false );
		service.m_events.PushItem( new QEvent( QEvent::None ) );
		// The Win32 shutdown hook queues Close and drains the queue synchronously.
		input->Shutdown();
		service.m_window = live;
		service.m_cursorX = oldX;
		service.m_cursorY = oldY;
		Msg( "LINKED_FLOW gated=%d routes=%s payload=%d moves=%d wheels=%d closes=%d empty=%d\n",
			gated, viewport.routes.Get(), viewport.valid, viewport.moves, viewport.wheels,
			window.closes, !service.m_events.Count() );
	}

	static void CheckCursors( CPuzzleMaker &service )
	{
		auto *frame = service.m_frame;
		const auto saved = frame->GetCursor();
		const vgui::HCursor expected[] = { vgui::dc_arrow, vgui::dc_crosshair, vgui::dc_waitarrow, vgui::dc_arrow };
		bool mapped = true;
		for ( unsigned i = 0; i < ARRAYSIZE( expected ); ++i )
		{
			service.SetMouseCursor( i );
			mapped &= frame->GetCursor() == expected[i];
		}
		service.SetMouseCursor( vgui::dc_hand );
		mapped &= frame->GetCursor() == vgui::dc_hand;
		QApplication::setOverrideCursor( Qt::CrossCursor );
		QApplication::setOverrideCursor( Qt::WaitCursor );
		bool nested = frame->GetCursor() == vgui::dc_waitarrow;
		QApplication::restoreOverrideCursor();
		nested &= frame->GetCursor() == vgui::dc_crosshair;
		QApplication::restoreOverrideCursor();
		QApplication::restoreOverrideCursor();
		nested &= frame->GetCursor() == vgui::dc_arrow;

		QGLWidget widget( nullptr );
		bool helpers = widget.width() == 640 && widget.height() == 480;
		widget.resizeGL( 321, 123 );
		widget.setCursor( QCursor( Qt::CrossCursor ) );
		helpers &= widget.width() == 321 && widget.height() == 123 && frame->GetCursor() == vgui::dc_crosshair;
		QElapsedTimer clock;
		clock.start();
		QTimer timer( nullptr );
		timer.setInterval( 12.5f );
		QFont font( 1234 );
		QFont copy( font );
		helpers &= timer.m_interval == 12.5f && clock.elapsed() >= 0 && copy.GetHandle() == 1234;
		// Backdate the Win32 timer to exercise a millisecond count beyond 32 bits.
		const double earlier = Plat_FloatTime() - 5000000.0;
		memcpy( &clock, &earlier, sizeof( earlier ) );
		const int64 duration = clock.elapsed();
		helpers &= duration >= 4999999999LL && duration < 5000010000LL;

		auto *live = service.m_window->m_pViewport;
		const int loaded = reinterpret_cast<QVector<QCursor> *>( live->cursorStorage )->size();
		Viewport viewport( *live );
		// Mark only the expected slot on a private list, even if cursor files
		// are unavailable and the surface returned identical handles.
		using List = QVector<QCursor>;
		auto *list = new ( viewport.cursorStorage ) List;
		for ( int i = 0; i < 31; ++i ) list->append( QCursor( Qt::ArrowCursor ) );
		auto &camera = viewport.m_camera;
		camera.cameraX = camera.cameraY = 0;
		camera.cameraVertical = 1;
		camera.cameraRight = QVector3D{ 1, 0, 0 };
		camera.cameraUp = QVector3D{ 0, 1, 0 };
		// Rounded sine samples at nine-degree intervals. Cosine is ten slots ahead.
		static const int sine[] = {
			0, 156, 309, 454, 588, 707, 809, 891, 951, 988,
			1000, 988, 951, 891, 809, 707, 588, 454, 309, 156,
			0, -156, -309, -454, -588, -707, -809, -891, -951, -988,
			-1000, -988, -951, -891, -809, -707, -588, -454, -309, -156
		};
		int directions = 0;
		for ( int i = 0; i < 40; ++i )
		{
			auto &slot = list->at( 11 + i % 20 );
			slot = QCursor( Qt::CrossCursor );
			frame->SetCursor( vgui::dc_arrow );
			viewport.SetDirectionalCursor( IntVector3D( sine[i], sine[( i + 10 ) % 40], 19 ) );
			directions += frame->GetCursor() == vgui::dc_crosshair;
			slot = QCursor( Qt::ArrowCursor );
		}
		// SetExtrudeCursor reads the global selection even on a copied viewport.
		auto &selection = g_TestChamber.m_carat;
		const CCarat savedSelection = selection;
		selection.SetStartCarat( { IntVector3D( 1, 1, 1 ), ORIENTATION_X_POS } );
		selection.SetCurrentCarat( { IntVector3D( 2, 2, 2 ), ORIENTATION_Y_POS } );
		list->at( 1 ) = QCursor( Qt::CrossCursor );
		list->at( 21 ) = QCursor( Qt::WaitCursor );
		viewport.m_extrusionDirection.Init( 0, 0, 0 );
		viewport.m_nViewState = VIEW_PAN;
		viewport.m_nHoverState = 0;
		viewport.SetExtrudeCursor();
		bool extrude = frame->GetCursor() == vgui::dc_crosshair && viewport.m_nHoverState == 3 &&
			viewport.m_nViewState == VIEW_READY;
		viewport.m_extrusionDirection.Init( 1, 0, 0 );
		viewport.SetExtrudeCursor();
		extrude &= frame->GetCursor() == vgui::dc_waitarrow;
		list->at( 11 ) = QCursor( Qt::CrossCursor );
		for ( int side = 0; side < ORIENTATION_COUNT; ++side )
		{
			const CaratData_t face = { IntVector3D( 1, 1, 1 ), side };
			selection.SetStartCarat( face );
			selection.SetCurrentCarat( face );
			// Look along Y for the Z faces so every normal projects onto the screen.
			const bool z = side % 3 == 2;
			camera.cameraY = z ? 1 : 0;
			camera.cameraVertical = z ? 0 : 1;
			camera.cameraUp = z ? QVector3D{ 0, 0, 1 } : QVector3D{ 0, 1, 0 };
			frame->SetCursor( vgui::dc_arrow );
			viewport.SetExtrudeCursor();
			extrude &= frame->GetCursor() == ( side % 3 == 0 ? vgui::dc_waitarrow : vgui::dc_crosshair );
		}
		selection = savedSelection;
		list->~List();
		frame->SetCursor( saved );
		Msg( "LINKED_FLOW mapped=%d nested=%d helpers=%d loaded=%d directions=%d extrude=%d\n",
			mapped, nested, helpers, loaded, directions, extrude );
	}

	static void CheckViewportStartup( CPuzzleMaker &service )
	{
		auto *live = service.m_window->m_pViewport;
		Viewport viewport( *live );
		const bool ui = g_pUIManager == reinterpret_cast<CEditorUIManager *>( live->uiStorage ) &&
			live->m_lastWidth > 0 && live->m_lastHeight > 0;
		const int width = viewport.m_nCurWidth, height = viewport.m_nCurHeight;
		viewport.CQP2EditorViewport::resizeGL( 0, -4 );
		bool resize = viewport.m_widgetWidth == 0 && viewport.m_widgetHeight == 1;
		viewport.CQP2EditorViewport::resizeGL( 321, 240 );
		resize &= viewport.m_widgetWidth == 321 && viewport.m_widgetHeight == 240 &&
			viewport.m_nCurWidth == width && viewport.m_nCurHeight == height;

		using Map = CQP2EditorViewport::ResourceMap;
		const auto &textures = *reinterpret_cast<const Map *>( live->textureStorage );
		const auto &models = *reinterpret_cast<const Map *>( live->modelStorage );
		const unsigned textureCount = textures.Count(), modelCount = models.Count();
		auto cached = []( const Map &map, const QString &name, unsigned handle ) {
			const auto i = map.Find( name );
			return i != map.InvalidIndex() && map[i] == handle;
		};
		bool grids = cached( textures, QString( "grate_surface.png" ), live->gratingTexture ) &&
			cached( textures, QString( "aperturelogo.png" ), live->logoTexture );
		for ( int i = 0; i < 2; ++i )
		{
			const auto &grid = *reinterpret_cast<const QVector<unsigned> *>( live->gridStorage[i] );
			grids &= grid.Count() == 4;
			for ( int j = 0; j < grid.Count() && j < 4; ++j )
			{
				char name[16];
				V_snprintf( name, sizeof( name ), "grid%d%s.png", j, i ? "b" : "" );
				grids &= cached( textures, QString( name ), grid[j] );
			}
		}

		auto pair = [&]( const QString &name, const ModelHandle_t &handle ) {
			QString selection( "selection_" );
			selection += name;
			return !handle.nTexture && cached( models, name, handle.nRenderModel ) &&
				cached( models, selection, handle.nSelectModel );
		};
		const struct { const char *name; ModelHandle_t handle; } handles[] = {
			{ "handle_grip_sphere.3ds", live->gripSphere }, { "handle_grip_diamond.3ds", live->gripDiamond },
			{ "handle_grip_square.3ds", live->gripSquare }, { "handle_grip_arrow.3ds", live->gripArrow },
			{ "rotationgrip.3ds", live->rotationGrip }, { "rotation.3ds", live->rotation },
			{ "rotation45.3ds", live->rotation45 }, { "handle_pos_4way.3ds", live->position4Way },
			{ "handle5way.3ds", live->handle5Way }, { "handle6way.3ds", live->handle6Way },
			{ "handle6waygrip.3ds", live->grip6Way }, { "handle_grip_resize.3ds", live->gripResize }
		};
		int grips = 0, items = 0, matches = 0;
		for ( const auto &entry : handles ) grips += pair( QString( entry.name ), entry.handle );
		for ( unsigned i = 0; i < g_ItemManager.GetItemDataCount(); ++i )
		{
			const auto &data = g_ItemManager.GetItemDataFromIndex( i );
			for ( int j = 0; j < data.subtypes.Count(); ++j )
			{
				const auto &list = data.subtypes[j].models;
				for ( int k = 0; k < list.Count(); ++k )
				{
					++items;
					matches += pair( list[k].m_strModelName, list[k].m_modelHandle );
				}
			}
		}
		const auto grip = live->LoadOpenGLModel( QString( handles[0].name ), QString( "buttonweight.png" ) );
		const bool reuse = grip.nRenderModel == live->gripSphere.nRenderModel &&
			grip.nSelectModel == live->gripSphere.nSelectModel && !grip.nTexture &&
			live->LoadOpenGLTexture( QString( "aperturelogo.png" ) ) == live->logoTexture &&
			textureCount == textures.Count() && modelCount == models.Count() && live->GetTextureCount() == textureCount;
		Msg( "LINKED_FLOW ui=%d resize=%d grids=%d grips=%d models=%d/%d reuse=%d\n",
			ui, resize, grids, grips, matches, items, reuse );
	}

	static void CheckColors()
	{
		QColor color( 257, 99, -1, 200 );
		bool channels = color.red() == 1 && color.green() == 99 && color.blue() == 255 && color.alpha() == 200;
		const float unit = 1.0f / 255;
		channels &= color.redF() == unit && color.greenF() == 99 * unit &&
			color.blueF() == 1.0f && color.alphaF() == 200 * unit;
		const bool lighter = color.lighter( 150 ).rgba == 0xc8ff9502 && color.lighter( -50 ).rgba == 0xc8000000;
		color.setAlphaF( 0.5f );
		bool alpha = color.rgba == 0x7fff6301;
		color.setAlphaF( 1.0f );
		alpha &= color.rgba == 0xffff6301;
		Msg( "LINKED_FLOW channels=%d lighter=%d alpha=%d\n", channels, lighter, alpha );
	}

	static bool Near( float a, float b )
	{
		const float difference = a - b;
		return difference > -0.0001f && difference < 0.0001f;
	}

	static void CheckVectors()
	{
		QVector2D point;
		point.setX( -3 );
		point.setY( 4 );
		const bool planar = point.x() == -3 && point.y() == 4 && point.length() == 5;
		QVector3D a( 3, 0, 0 ), b( 0, 4, 0 );
		const QVector3D cross = QVector3D::crossProduct( a, b );
		const QVector3D sum = a + b;
		const auto unit = sum.normalized();
		QVector3D zero;
		zero.normalize();
		bool vectors = cross.x() == 0 && cross.y() == 0 && cross.z() == 12 &&
			QVector3D::dotProduct( a, b ) == 0 && sum.lengthSquared() == 25 && sum.length() == 5 &&
			Near( unit.x(), 0.6f ) && Near( unit.y(), 0.8f ) && zero.lengthSquared() == 0;
		const auto xyz = QVector4D( 1, -2, 3, 4 ).toVector3D();
		auto product = ( sum * xyz ) - 2.0f * a;
		product.setZ( 7 );
		vectors &= xyz.z() == 3 && product.x() == -3 && product.y() == -8 && product.z() == 7;
		Msg( "LINKED_FLOW planar=%d vectors=%d\n", planar, vectors );
	}

	static void CheckTransforms( CPuzzleMaker &service )
	{
		QMatrix4x4 matrix;
		matrix.translate( QVector3D( 2, 3, 5 ) );
		matrix.rotate( 90, QVector3D( 0, 0, 1 ) );
		bool ok = false;
		const auto inverse = matrix.inverted( &ok );
		const auto translation = matrix.column( 3 ).toVector3D();
		const bool transform = ok && Near( matrix.row( 0 ).v[1], -1 ) && Near( matrix.constData()[4], 1 ) &&
			( translation - QVector3D( 2, 3, 5 ) ).lengthSquared() == 0 &&
			Near( inverse.m[0][3], -3 ) && Near( inverse.m[1][3], 2 ) && Near( inverse.m[2][3], -5 );
		matrix.setToIdentity();
		matrix.m[2][2] = 0;
		matrix.inverted( &ok );

		Camera_t camera;
		camera.Update( QVector3D( 2, 3, 5 ), 10, 0, 0, 90, 90, 2, 150, 1000, 1000 );
		const float expected[5][4] = {
			{ 0, 1, 0, -5 }, { 0, 2, -2, -24 }, { 2, 2, 0, -10 },
			{ 0, 2, 2, -4 }, { -2, 2, 0, -18 }
		};
		bool planes = Near( camera.pixelScale, 0.002f );
		for ( int i = 0; i < 5; ++i )
		{
			const auto &plane = camera.clipPlanes[i];
			for ( int j = 0; j < 3; ++j ) planes &= Near( plane.normal.v[j], expected[i][j] );
			planes &= Near( plane.distance, expected[i][3] );
		}
		camera.Update( QVector3D( 2, -3, 5 ), 17, 26, -38, 65, 40, 1, 150, 800, 500 );
		Msg( "LINKED_FLOW matrix=%d singular=%d planes=%d eye=%.3f,%.3f,%.3f sides=%.3f,%.3f,%.3f,%.3f\n",
			transform, !ok, planes, camera.position.x(), camera.position.y(), camera.position.z(),
			camera.clipPlanes[1].distance, camera.clipPlanes[2].distance,
			camera.clipPlanes[3].distance, camera.clipPlanes[4].distance );

		Viewport view( *service.m_window->m_pViewport );
		view.m_camera.pivot = camera.pivot;
		view.cameraDistance = 20;
		view.SetZoomScale( 1.5f );
		view.m_cameraPitch = 30;
		view.m_cameraYaw = -40;
		auto &shadow = view.m_shadowCamera;
		shadow.width = 512;
		shadow.height = 256;
		QVector3D eye, right, up, forward;
		float fov = 0, nearClip = 0, farClip = 0;
		QColor color( 0 );
		bool valid = view.GetShadowMapParams( matrix, eye, right, up, forward, fov, nearClip, farClip, color );
		valid &= shadow.width == 512 && shadow.height == 512 && color.rgba == 0xffffffffu &&
			fov == shadow.fovX && fov == shadow.fovY && nearClip == shadow.nearPlane && farClip == shadow.farPlane &&
			!memcmp( matrix.m, shadow.viewMatrix.m, sizeof( matrix.m ) ) &&
			( eye - shadow.position ).lengthSquared() == 0 && ( right - shadow.cameraRight ).lengthSquared() == 0 &&
			( up - shadow.cameraUp ).lengthSquared() == 0 && ( forward - shadow.clipPlanes[0].normal ).lengthSquared() == 0;
		Msg( "LINKED_FLOW shadow=%d eye=%.3f,%.3f,%.3f fov=%.3f clip=%.3f,%.3f\n",
			valid, eye.x(), eye.y(), eye.z(), fov, nearClip, farClip );
	}

	static void CheckProjection( CPuzzleMaker &service )
	{
		Viewport view( *service.m_window->m_pViewport );
		view.m_widgetWidth = 801;
		view.m_widgetHeight = 501;
		view.m_camera.Update( QVector3D( 2, 3, 5 ), 10, 0, 0, 90, 90, 1, 150, 800, 500 );
		view.m_shadowCamera.Update( QVector3D( 1, 2, 3 ), 12, 30, 40, 35, 35, 1, 60, 512, 512 );
		view.m_currentCamera = &view.m_shadowCamera;
		const QPoint mouse( 450, 225 );
		const auto screen = view.ProjectPointToScreen( QVector3D( 4, 3, 6 ), true );
		const auto world = view.ProjectMousePointToWorld( mouse, 10, true );
		const auto shadow = view.ProjectMousePointToWorld( mouse, 12, false );
		const auto projected = view.ProjectPointToScreen( shadow, false );
		const bool projection = Near( screen.x(), 450 ) && Near( screen.y(), 225 ) && Near( screen.z(), 10 ) &&
			Near( world.x(), 3.98f ) && Near( world.y(), 3 ) && Near( world.z(), 6.02f ) &&
			Near( view.ComputePixelWidthAtPoint( world, true ), 0.04f ) &&
			Near( view.ComputePixelWidthAtPoint( shadow, false ), 12 * view.m_shadowCamera.pixelScale ) &&
			Near( projected.x(), 449.5f ) && Near( projected.y(), 224.5f ) && Near( projected.z(), 12 );
		const auto point = view.m_camera.pivot;
		const QVector3D normal( 0, 1, 0 );
		const IntVector3D axis( 1, 0, 0 );
		const auto plane = view.GetMouseOnPlaneModelSpace( mouse, point, normal );
		const auto drag = view.GetDraggingPosition( mouse, point, axis );
		const float distance = view.GetMouseDistanceRelativeToPoint( mouse, point, normal, axis );
		const bool parallel = view.GetMouseOnPlaneModelSpace( mouse, point, QVector3D() ).lengthSquared() == 0;
		Msg( "LINKED_FLOW projection=%d parallel=%d plane=%.3f,%.3f,%.3f drag=%.3f,%.3f,%.3f distance=%.3f\n",
			projection, parallel, plane.x(), plane.y(), plane.z(), drag.x(), drag.y(), drag.z(), distance );

		const auto size = g_TestChamber.m_ivChamberSize;
		unsigned visibility = 2166136261u;
		int surfaces = 0;
		for ( int z = 0; z < size.z(); ++z )
		for ( int y = 0; y < size.y(); ++y )
		for ( int x = 0; x < size.x(); ++x )
		for ( int side = 0; side < ORIENTATION_COUNT; ++side )
		{
			const IntVector3D cell( x, y, z );
			if ( g_TestChamber.HasSurface( cell, Orientation_t( side ) ) ) ++surfaces;
			for ( int mode = 0; mode < 3; ++mode )
			{
				view.m_iEnabledGeometryTypes = mode == 2 ? 0x40 : 0;
				view.m_outlineWipeSpeed = mode == 0 ? 0 : 1;
				float opacity = -2;
				const bool visible = view.IsSurfaceVisible( cell, Orientation_t( side ), &opacity );
				visibility = ( visibility ^ unsigned( int( opacity * 1000 ) * 2 + visible ) ) * 16777619u;
			}
		}
		Msg( "LINKED_FLOW surfaces=%d visibility=%08x\n", surfaces, visibility );

		// Run the actual selection pass on a copy with the live viewport dimensions.
		Viewport pick( *service.m_window->m_pViewport );
		CGLStateScope scope;
		const QPoint center( pick.m_widgetWidth / 2, pick.m_widgetHeight / 2 );
		const auto face = pick.GetFaceIDAtPosition( center );
		const auto hit = pick.ProjectMousePointToWorld( center, 0, false );
		const auto miss = pick.ProjectMousePointToWorld( QPoint( -10000, -10000 ), 0, true );
		Msg( "LINKED_FLOW face=%d hit=%.3f,%.3f,%.3f miss=%.3f,%.3f,%.3f\n",
			int( face ), hit.x(), hit.y(), hit.z(), miss.x(), miss.y(), miss.z() );
	}

	static void CheckCursorSteps( CPuzzleMaker &service )
	{
		Viewport view( *service.m_window->m_pViewport );
		auto &carat = g_TestChamber.m_carat;
		const auto saved = carat;
		auto *actions = CActionFactory::Get();
		const bool ignore = actions->m_bIgnoreNewActions;
		actions->m_bIgnoreNewActions = true;
		unsigned hash = 2166136261u;
		int cases = 0;
		const int angles[] = { 0, 44, 45, 46, 135, 180, 225, 270, 315, 316 };
		const int pitches[] = { -46, -45, 0, 45, 46 };
		const IntVector3D cells[] = { IntVector3D(), IntVector3D( 1, 1, 1 ),
			g_TestChamber.m_ivChamberSize - IntVector3D( 1, 1, 1 ) };
		for ( const auto &cell : cells )
		for ( int yaw : angles )
		for ( int pitch : pitches )
		for ( int i = 0; i < 12; ++i )
		{
			carat.SetStartCarat( { IntVector3D( 1, 0, 0 ), ORIENTATION_X_POS } );
			carat.SetCurrentCarat( { cell, ORIENTATION_Y_NEG } );
			view.m_cameraYaw = float( yaw );
			view.m_cameraPitch = float( pitch );
			const bool extend = i >= 6;
			switch ( i % 6 )
			{
			case 0: view.NudgeCursorIn( extend ); break;
			case 1: view.NudgeCursorOut( extend ); break;
			case 2: view.NudgeCursorUpAlongFloor( extend ); break;
			case 3: view.NudgeCursorDownAlongFloor( extend ); break;
			case 4: view.NudgeCursorZPos( extend ); break;
			case 5: view.NudgeCursorZNeg( extend ); break;
			}
			const CaratData_t ends[] = { carat.GetStartCarat(), carat.GetCurrentCarat() };
			for ( const auto &end : ends )
			{
				const auto &p = end.m_ivVoxelPos;
				hash = ( hash ^ unsigned( p.x() + 32 * p.y() + 1024 * p.z() + 32768 * end.m_planeSide ) ) * 16777619u;
			}
			++cases;
		}
		actions->m_bIgnoreNewActions = ignore;
		carat = saved;
		Msg( "LINKED_FLOW cursor=%d bounds=%08x\n", cases, hash );
	}

	// Run after the file probes. Only use a disposable new chamber since these
	// checks exercise the actual action history and change a floor voxel.
	struct MouseRoutes : Viewport
	{
		explicit MouseRoutes( const CQP2EditorViewport &source ) : Viewport( source ) {}
		void MousePressLMB( QMouseEvent * ) override { routes += "L"; }
		void MousePressRMB( QMouseEvent * ) override { routes += "R"; }
		void MousePressMMB( QMouseEvent * ) override { routes += "M"; }
		void MouseReleaseLMB( QMouseEvent * ) override { routes += "l"; }
		void MouseReleaseRMB( QMouseEvent * ) override { routes += "r"; }
		void MouseReleaseMMB( QMouseEvent * ) override { routes += "m"; }
	};

	static void CheckKeyMovement( Viewport &view )
	{
		auto &carat = g_TestChamber.m_carat;
		auto *actions = CActionFactory::Get();
		const bool ignore = actions->m_bIgnoreNewActions;
		actions->m_bIgnoreNewActions = true;
		const int angles[] = { 0, 40, 41, 45, 49, 50, 90, 130, 131, 135, 139, 140, 180,
			220, 221, 225, 229, 230, 270, 310, 311, 315, 319, 320, 359 };
		const int pitches[] = { -46, -45, 0, 45, 46 };
		const IntVector3D cells[] = { IntVector3D(), IntVector3D( 2, 2, 1 ),
			g_TestChamber.m_ivChamberSize - IntVector3D( 1, 1, 1 ) };
		unsigned hash = 2166136261u;
		int cases = 0;
		for ( const auto &cell : cells )
		for ( int yaw : angles )
		for ( int pitch : pitches )
		for ( int flags = 0; flags < 16; ++flags )
		for ( int action = KEYACTION_CURSOR_LEFT; action <= KEYACTION_CURSOR_OUT; ++action )
		{
			carat.SetStartCarat( { IntVector3D( 1, 1, 1 ), ORIENTATION_X_POS } );
			carat.SetCurrentCarat( { cell, ORIENTATION_Y_NEG } );
			view.m_cameraYaw = float( yaw );
			view.m_cameraPitch = float( pitch );
			view.m_shiftHeld = ( flags & 1 ) != 0;
			view.m_bShowBackfaces = ( flags & 2 ) != 0;
			view.m_diagonalNudge = ( flags & 4 ) != 0;
			view.m_screenSpaceNudge = ( flags & 8 ) != 0;
			view.ExecuteKeyAction( KeyAction_t( action ) );
			const CaratData_t ends[] = { carat.GetStartCarat(), carat.GetCurrentCarat() };
			for ( const auto &end : ends )
			{
				const auto &p = end.m_ivVoxelPos;
				hash = ( hash ^ unsigned( p.x() + 32 * p.y() + 1024 * p.z() + 32768 * end.m_planeSide ) ) * 16777619u;
			}
			++cases;
		}
		actions->m_bIgnoreNewActions = ignore;
		Msg( "LINKED_FLOW key_steps=%d bounds=%08x\n", cases, hash );
	}

	static void CheckRenderPasses()
	{
		const auto op = g_nOpState;
		CGLStateScope scope;
		Viewport view( *g_PuzzleMaker.m_window->m_pViewport );
		view.EnableShadowMap( true, 512 );
		bool shadows = view.ShadowsEnabled() && view.m_shadowCamera.height == 512;
		const unsigned masks[] = { 15, 17, 33, 65, 1 };
		const unsigned bits[] = { 8, 16, 32, 64, 0 };
		bool geometry = true, cameras = true, reset = true;
		for ( int i = 0; i < 5; ++i )
		{
			view.m_iEnabledGeometryTypes = 128;
			view.StartRenderPass( RenderPass_t( i ) );
			cameras &= view.m_currentCamera == ( i == 3 ? &view.m_shadowCamera : &view.m_camera );
			geometry &= view.m_renderPass == i && view.m_allowedGeometry == masks[i] &&
				view.m_iEnabledGeometryTypes == ( 128 | bits[i] );
			view.EnableGeometry( GeometryTypeFlag_t( 127 ) );
			geometry &= view.m_iEnabledGeometryTypes == ( 128 | masks[i] );
			view.DisableGeometry( GeometryTypeFlag_t( 7 ) );
			geometry &= !view.IsGeometryEnabled( GeometryTypeFlag_t( 7 ) );
			view.EndRenderPass();
			reset &= !view.m_currentCamera && view.m_renderPass == -1 &&
				!view.m_allowedGeometry && view.m_iEnabledGeometryTypes == 128;
		}
		view.EnableShadowMap( false, 512 );
		shadows &= !view.ShadowsEnabled() && !view.m_shadowCamera.height;
		Msg( "LINKED_FLOW render_geometry=%d cameras=%d reset=%d shadows=%d\n", geometry, cameras, reset, shadows );

		view.m_bShowBackfaces = false;
		view.m_nForceBackfaceSurfaceRendering = 0;
		bool obscured = true;
		for ( int i = 0; i <= 18; ++i )
		{
			g_nOpState = ViewportOperationState_t( i );
			obscured &= view.ShouldDrawObscured() == ( i == 4 || i == 13 );
		}
		view.m_bShowBackfaces = true;
		obscured &= view.ShouldDrawObscured();
		view.m_bShowBackfaces = false;
		view.m_nForceBackfaceSurfaceRendering = 1;
		obscured &= view.ShouldDrawObscured();
		g_nOpState = op;
		view.ShowInGameUI();
		view.SetAutoSaving( true );
		bool overlay = view.m_updateUI && view.m_autoSaving;
		view.HideInGameUI();
		view.SetAutoSaving( false );
		view.m_dragDelta = QVector2D( 12, 34 );
		view.DrawForeground();
		overlay &= !view.m_updateUI && !view.m_autoSaving && !view.m_dragDelta.length();
		Msg( "LINKED_FLOW render_obscured=%d overlay=%d\n", obscured, overlay );
	}

	static void CheckPlacement()
	{
		auto &service = g_PuzzleMaker;
		auto &carat = g_TestChamber.m_carat;
		const auto saved = carat;
		const auto op = g_nOpState;
		const auto cursor = service.m_frame->GetCursor();
		auto *actions = CActionFactory::Get();
		const bool mark = actions->m_bMarkUndoAtFrameEnd;
		CGLStateScope scope;
		Viewport view( *service.m_window->m_pViewport );
		view.m_updateUI = view.m_uiPressed = false;
		view.m_currentCamera = &view.m_camera;
		const QPoint center( view.m_widgetWidth / 2, view.m_widgetHeight / 2 );
		const int index = g_ItemManager.GetItemDataFromType( QString( "ITEM_BUTTON_PEDESTAL" ) ).m_nItemIndex;
		const auto model = g_ItemManager.GetModelHandleFromIndex( index, 0 );
		const IntVector3D floor( 2, 2, 0 ), up( 0, 0, 1 );
		g_nOpState = OPRT_READY;
		g_ItemManager.SetSelectedItem( nullptr );
		actions->MarkUndoPointNow();
		carat.SetStartCarat( { floor, ORIENTATION_Z_POS } );
		carat.SetCurrentCarat( { floor, ORIENTATION_Z_POS } );
		view.m_previewIndex = -1;
		view.PlaceItemAtMouseCursor( index, 0 );
		const bool preview = g_nOpState == VWPT_PALETTE_SUPPRESSED && view.m_placementIndex == index &&
			view.m_previewIndex == -1 && model.nRenderModel && view.m_previewModel.nRenderModel == model.nRenderModel;
		bool locked = view.PlaceItemLandOnSurface();
		auto *item = g_ItemManager.GetSelectedItem();
		locked &= item && g_nOpState == VWPT_PRESS_PIECE_LOCK && !view.m_previewModel.nRenderModel &&
			g_ItemManager.GetFirstItemAt( floor, up ) == item;
		const bool occupied = !view.PlaceItemLandOnSurface() && g_ItemManager.GetSelectedItem() == item;
		view.CommitItemDragCreation();
		bool replay = false;
		if ( item )
		{
			const unsigned id = item->GetID();
			actions->MarkUndoPointNow();
			view.ExecuteKeyAction( KEYACTION_UNDO );
			replay = !g_ItemManager.GetItemByID( id );
			view.ExecuteKeyAction( KEYACTION_REDO );
			replay &= g_ItemManager.GetItemByID( id ) == item;
			view.ExecuteKeyAction( KEYACTION_UNDO );
		}
		Msg( "LINKED_FLOW placement_preview=%d locked=%d occupied=%d replay=%d\n", preview, locked, occupied, replay );

		view.ClearCarat();
		view.StartItemDragCreation( -10000, -10000, index, 0 );
		const bool outside = g_nOpState == VWPT_CREATE_ITEM && view.m_previewIndex == index &&
			view.m_previewModel.nRenderModel == model.nRenderModel;
		view.UpdateItemDragCreation( center.x(), center.y() );
		item = g_ItemManager.GetSelectedItem();
		const bool created = item && g_nOpState == VWPT_PRESS_PIECE && !view.m_previewModel.nRenderModel &&
			view.m_dragDelta.x() == center.x() + 10000 && view.m_dragDelta.y() == center.y() + 10000;
		bool moved = false;
		if ( created )
		{
			const auto from = item->GetVoxelPos();
			view.UpdateItemDragCreation( center.x() + 100, center.y() );
			moved = item == g_ItemManager.GetSelectedItem() && !( item->GetVoxelPos() == from );
		}
		view.CommitItemDragCreation();
		const bool committed = g_nOpState == OPRT_READY && view.m_previewIndex == -1 && view.m_previewSubType == -1;
		Msg( "LINKED_FLOW placement_drag=%d created=%d moved=%d committed=%d\n", outside, created, moved, committed );
		actions->AbortPending();

		// Drag via the target so the viewport must find the plate through its input link.
		const auto plateIndex = g_ItemManager.GetItemDataIndexFromType( QString( "ITEM_CATAPULT" ) );
		bool linked = false, dragged = false;
		if ( plateIndex != ~0u )
		{
			carat.SetStartCarat( { floor, ORIENTATION_Z_POS } );
			carat.SetCurrentCarat( { floor, ORIENTATION_Z_POS } );
			view.PlaceItemAtMouseCursor( plateIndex, 0 );
			if ( view.PlaceItemLandOnSurface() )
			{
				auto *plate = static_cast<CItemCatapult *>( g_ItemManager.GetSelectedItem() );
				view.CommitItemDragCreation();
				auto *target = plate ? plate->m_pTarget : nullptr;
				if ( target )
				{
					target->SetValidPos( IntVector3D( 4, 2, 0 ), up );
					target->OnMoveEnd();
					g_ItemManager.SetSelectedItem( target );
					linked = target->GetPartner() == plate && plate->GetPartner() == target;
					g_nOpState = VWPT_DRAG_ITEM_HANDLE;
					view.m_dragOrigin = plate->GetCatapultHandlePosition();
					const float before = plate->m_flCatapultHeight;
					const QPoint mouse( center.x(), center.y() - 80 );
					const auto point = view.GetDraggingPosition( mouse, view.m_dragOrigin, up );
					const float height = plate->ComputeCatapultApexHeightFromHandle( point );
					view.DragCatapultHandle( mouse );
					const float delta = plate->m_flCatapultHeight - ( height < 0.5f ? 0.5f : height );
					dragged = plate->m_flCatapultHeight != before && delta > -0.0001f && delta < 0.0001f;
				}
			}
			actions->AbortPending();
		}
		Msg( "LINKED_FLOW placement_linked=%d handle=%d\n", linked, dragged );
		carat = saved;
		g_nOpState = op;
		actions->m_bMarkUndoAtFrameEnd = mark;
		service.m_frame->SetCursor( cursor );
	}

	static void CheckKeyboard()
	{
		auto &service = g_PuzzleMaker;
		auto &carat = g_TestChamber.m_carat;
		const auto saved = carat;
		const auto op = g_nOpState;
		const auto cursor = service.m_frame->GetCursor();
		auto *actions = CActionFactory::Get();
		const bool mark = actions->m_bMarkUndoAtFrameEnd;
		Viewport view( *service.m_window->m_pViewport );
		view.m_updateUI = view.m_bExtrudeModifier = view.m_controlHeld = view.m_stampCopy = false;
		view.m_freeMouseX = view.m_widgetWidth / 2;
		view.m_freeMouseY = view.m_widgetHeight / 2;
		g_nOpState = OPRT_READY;
		CGLStateScope scope;
		CheckKeyMovement( view );

		view.m_fogMode = 0;
		view.m_itemFog = view.m_verticalCue = view.m_profileLines = view.m_dropShadows = false;
		view.m_ambientFloor = view.m_ambientWalls = view.m_voxelDataDirty = false;
		view.m_visibleSelection = view.m_itemDebugInfo = false;
		for ( int i = KEYACTION_TOGGLE_VERTICAL_CUE; i <= KEYACTION_TOGGLE_VISIBLE_SELECTION; ++i )
			view.ExecuteKeyAction( KeyAction_t( i ) );
		bool display = view.m_verticalCue && view.m_profileLines && view.m_dropShadows && view.m_ambientFloor &&
			view.m_ambientWalls && view.m_voxelDataDirty && view.m_visibleSelection && view.m_itemDebugInfo &&
			view.m_fogMode == 1 && !view.m_itemFog;
		view.m_controlHeld = true;
		view.ExecuteKeyAction( KEYACTION_TOGGLE_FOG );
		display &= view.m_itemFog && view.m_fogMode == 1;
		view.m_controlHeld = false;

		auto press = [&]( Qt::Key key, Qt::KeyboardModifiers mods ) {
			QKeyEvent event( QEvent::KeyPress, key, mods, false );
			view.CQP2EditorViewport::keyPressEvent( &event );
			return event.modifiers();
		};
		auto release = [&]( Qt::Key key, Qt::KeyboardModifiers mods ) {
			QKeyEvent event( QEvent::KeyRelease, key, mods, false );
			view.CQP2EditorViewport::keyReleaseEvent( &event );
		};
		view.ZeroKineticMotion();
		press( Qt::Key_W, Qt::NoModifier );
		bool camera = view.m_zoomVelocity.y() > 0;
		press( Qt::Key_W, Qt::ShiftModifier );
		camera &= view.m_panVelocity.y() < 0;
		press( Qt::Key_D, Qt::ShiftModifier );
		camera &= view.m_orbitVelocity.x() < 0;
		const auto space = press( Qt::Key_Space, Qt::NoModifier );
		bool modifiers = view.m_bExtrudeModifier && ( space & Qt::MetaModifier );
		release( Qt::Key_Space, Qt::NoModifier );
		modifiers &= !view.m_bExtrudeModifier;
		Msg( "LINKED_FLOW key_camera=%d display=%d space=%d\n", camera, display, modifiers );

		const IntVector3D floor( 2, 2, 0 );
		carat.SetStartCarat( { floor, ORIENTATION_Z_POS } );
		carat.SetCurrentCarat( { floor, ORIENTATION_Z_POS } );
		press( Qt::Key_BracketLeft, Qt::NoModifier );
		bool surfaces = g_TestChamber.SelectionPortalabilityFactor( false ) == 1;
		press( Qt::Key_P, Qt::NoModifier );
		surfaces &= g_TestChamber.SelectionPortalabilityFactor( false ) == 0;
		press( Qt::Key_O, Qt::NoModifier );
		surfaces &= g_TestChamber.SelectionPortalabilityFactor( false ) == 1;
		press( Qt::Key_BracketRight, Qt::NoModifier );
		surfaces &= g_TestChamber.SelectionPortalabilityFactor( false ) == 0;
		press( Qt::Key_A, Qt::ControlModifier );
		const bool all = g_TestChamber.IsSelectingEverything();
		press( Qt::Key_Escape, Qt::NoModifier );
		Msg( "LINKED_FLOW key_surfaces=%d select_all=%d cancel=%d\n", surfaces, all, !carat.IsValid() );

		// Copy a temporary pedestal at the end of the session so its history is isolated.
		auto *item = g_ItemManager.CreateItem( QString( "ITEM_BUTTON_PEDESTAL" ), floor, IntVector3D() );
		bool copied = false, repeat = false, stamp = false, duplicate = false, replay = false;
		if ( item )
		{
			item->SetDroppedIn( true );
			item->m_ivUp = IntVector3D( 0, 0, 1 );
			g_ItemManager.SetSelectedItem( item );
			carat.SetStartCarat( { floor, ORIENTATION_Z_POS } );
			carat.SetCurrentCarat( { floor, ORIENTATION_Z_POS } );
			actions->MarkUndoPointNow();
			g_nOpState = VWPT_PRESS_PIECE;
			view.m_controlHeld = view.m_moveCopy = view.m_stampCopy = false;
			press( Qt::Key_Control, Qt::ControlModifier );
			auto *copy = g_ItemManager.GetSelectedItem();
			copied = view.m_moveCopy && copy && copy != item;
			press( Qt::Key_Control, Qt::ControlModifier );
			repeat = !view.m_stampCopy && copy == g_ItemManager.GetSelectedItem();
			release( Qt::Key_Control, Qt::NoModifier );
			press( Qt::Key_Control, Qt::ControlModifier );
			stamp = view.m_stampCopy && g_ItemManager.GetSelectedItem() != copy;
			release( Qt::Key_Control, Qt::NoModifier );
			stamp &= !view.m_stampCopy;
			g_nOpState = OPRT_READY;
			actions->AbortPending();
			g_ItemManager.SetSelectedItem( item );
			view.m_moveCopy = view.m_duplicatePending = false;
			press( Qt::Key_D, Qt::ControlModifier );
			duplicate = view.m_duplicatePending && g_nOpState == VWPT_PRESS_PIECE_LOCK &&
				g_ItemManager.GetSelectedItem() && g_ItemManager.GetSelectedItem() != item;
			actions->AbortPending();
			g_nOpState = OPRT_READY;
			g_ItemManager.SetSelectedItem( item );
			const unsigned id = item->GetID();
			view.ExecuteKeyAction( KEYACTION_DELETE_SELECTED_ITEMS );
			const bool deleted = !g_ItemManager.GetItemByID( id );
			view.ExecuteKeyAction( KEYACTION_UNDO );
			const bool restored = g_ItemManager.GetItemByID( id ) == item;
			view.ExecuteKeyAction( KEYACTION_REDO );
			replay = deleted && restored && !g_ItemManager.GetItemByID( id );
		}
		Msg( "LINKED_FLOW key_copy=%d repeat=%d stamp=%d duplicate=%d replay=%d\n",
			copied, repeat, stamp, duplicate, replay );
		carat = saved;
		g_nOpState = op;
		actions->m_bMarkUndoAtFrameEnd = mark;
		service.m_frame->SetCursor( cursor );
	}

	static void CheckWheel()
	{
		auto &service = g_PuzzleMaker;
		Viewport view( *service.m_window->m_pViewport );
		const auto saved = g_nOpState;
		const auto center = g_TestChamber.m_ivChamberSize.ToQVector3D() * 0.5f;
		view.m_widgetWidth = 800;
		view.m_widgetHeight = 600;
		view.minCameraDistance = 10;
		view.maxCameraDistance = 40;
		view.m_bExtrudeModifier = false;
		auto wheel = [&]( int mode, int delta, int x, bool ctrl ) {
			view.m_zoomToMouseMode = mode;
			QWheelEvent event( QPoint( x, 240 ), delta, ctrl ? Qt::ControlModifier : Qt::NoModifier );
			view.CQP2EditorViewport::wheelEvent( &event );
		};

		view.cameraDistance = 20;
		g_nOpState = VWPT_PRESS_ORBIT;
		wheel( 0, 120, 400, true );
		bool gated = view.cameraDistance == 20 && view.m_controlHeld;
		g_nOpState = VWPT_PRESS_PAN;
		wheel( 0, -120, 400, false );
		gated &= view.cameraDistance == 20 && !view.m_controlHeld;

		g_nOpState = OPRT_READY;
		view.m_camera.Update( center, 20, 0, 0, 26, 20, 1, 150, 800, 600 );
		wheel( 0, 240, 460, false );
		bool limits = view.cameraDistance == 17 && ( view.m_camera.pivot - center ).lengthSquared() == 0;
		view.cameraDistance = 11;
		wheel( 0, 120, 460, false );
		limits &= view.cameraDistance == 10;
		view.cameraDistance = 39;
		wheel( 0, -240, 460, false );
		limits &= view.cameraDistance == 40;

		unsigned mask = 0;
		auto sample = [&]( int mode, int delta, int x, bool ctrl ) {
			view.cameraDistance = 20;
			view.m_camera.Update( center, 20, 0, 0, 26, 20, 1, 150, 800, 600 );
			wheel( mode, delta, x, ctrl );
			mask = 2 * mask + ( ( view.m_camera.pivot - center ).lengthSquared() > 0.00001f );
		};
		sample( 0, 120, 500, true );
		sample( 2, 120, 500, false );
		sample( 2, 120, 500, true );
		sample( 1, 120, 500, false );
		sample( 1, -120, 519, false );
		sample( 1, -120, 539, false );
		sample( 1, 60, 540, false );
		sample( 1, 60, 560, false );
		Msg( "LINKED_FLOW wheel_gates=%d limits=%d targets=%02x distance=%.4f pivot=%.4f,%.4f,%.4f\n",
			gated, limits, mask, view.cameraDistance, view.m_camera.pivot.x(), view.m_camera.pivot.y(), view.m_camera.pivot.z() );
		g_nOpState = saved;
	}

	static void CheckClicks()
	{
		auto &service = g_PuzzleMaker;
		auto &source = *service.m_window->m_pViewport;
		const auto state = g_nOpState, before = g_nOpState_BeforeView;
		const auto cursor = service.m_frame->GetCursor();
		auto &carat = g_TestChamber.m_carat;
		const auto saved = carat;
		auto *actions = CActionFactory::Get();
		const bool mark = actions->m_bMarkUndoAtFrameEnd;
		CGLStateScope scope;
		Viewport view( source );
		// A shallow copy must never purge the live viewport's face history.
		auto *history = new( view.m_faceHistory ) QVector<int>();
		double timer = -1;
		view.m_pickTimer = &timer;
		view.m_updateUI = view.m_uiPressed = view.m_bExtrudeModifier = view.m_backgroundOrbit = false;
		const QPoint center( source.m_widgetWidth / 2, source.m_widgetHeight / 2 );
		const IntVector3D floor( 2, 2, 0 );
		auto anchor = [&]() {
			carat.SetStartCarat( { floor, ORIENTATION_Z_POS } );
			carat.SetCurrentCarat( { floor, ORIENTATION_Z_POS } );
		};
		auto button = [&]( bool press, Qt::MouseButtons which, const QPoint &where, bool shift = false ) {
			QMouseEvent event( press ? QEvent::MousePress : QEvent::MouseRelease, where, which,
				press ? which : Qt::NoButton, shift ? Qt::ShiftModifier : Qt::NoModifier );
			if ( press ) view.CQP2EditorViewport::mousePressEvent( &event );
			else view.CQP2EditorViewport::mouseReleaseEvent( &event );
		};

		g_nOpState = g_nOpState_BeforeView = OPRT_READY;
		view.ClearCarat();
		button( true, Qt::LeftButton, center );
		bool selected = g_nOpState == VWPT_SELECT && view.m_pressedFace == RENDER_NAME_SURFACE &&
			history->Count() == 1 && history->at( 0 ) == RENDER_NAME_SURFACE && carat.IsValid();
		actions->m_bMarkUndoAtFrameEnd = false;
		button( false, Qt::LeftButton, center );
		selected &= actions->m_bMarkUndoAtFrameEnd && g_nOpState == OPRT_READY;
		anchor();
		button( true, Qt::LeftButton, center, true );
		bool extended = history->Count() == 2 && carat.GetStartCarat().m_ivVoxelPos == floor;
		button( false, Qt::LeftButton, center, true );
		Msg( "LINKED_FLOW click_select=%d extend=%d history=%d\n", selected, extended, history->Count() );

		unsigned left = 0, right = 0;
		const QPoint outside( -10000, -10000 );
		for ( int distance = 6; distance <= 8; ++distance )
		{
			anchor();
			const QPoint end( outside.x() + distance, outside.y() );
			button( true, Qt::LeftButton, outside );
			button( false, Qt::LeftButton, end );
			left = left * 2 + !carat.IsValid();
			button( true, Qt::RightButton, outside );
			button( false, Qt::RightButton, end );
			right = right * 2 + ( view.m_menuOpen && view.m_backgroundMenu );
		}
		view.m_backgroundOrbit = false;
		button( true, Qt::RightButton, center );
		button( false, Qt::RightButton, center );
		const bool menu = view.m_menuOpen && !view.m_backgroundMenu && carat.IsValid();
		button( true, Qt::RightButton, center );
		view.m_dragDelta = QVector2D( 3, 0 );
		button( false, Qt::RightButton, center );
		Msg( "LINKED_FLOW click_left=%u right=%u menu=%d flick=%d\n", left, right, menu, !view.m_menuOpen );

		view.m_backgroundOrbit = false;
		anchor();
		view.m_pressedFace = RENDER_NAME_HANDLE_CARAT_MINS;
		view.DragResizeHandleStart( view.m_pressedFace );
		carat.SetCurrentCarat( { IntVector3D( 3, 3, 1 ), ORIENTATION_Z_NEG } );
		button( false, Qt::LeftButton, center );
		const bool restored = carat.GetCurrentCarat().m_ivVoxelPos == floor;
		view.m_pressedFace = RENDER_NAME_HANDLE_CARAT_MAXS;
		view.DragResizeHandleStart( view.m_pressedFace );
		const IntVector3D high( 3, 3, 1 );
		carat.SetCurrentCarat( { high, ORIENTATION_Z_NEG } );
		button( false, Qt::LeftButton, center );
		const bool committed = carat.GetCurrentCarat().m_ivVoxelPos == high;
		g_nOpState = VWPT_DRAG_EXTRUDE;
		view.m_extrusionDirection = IntVector3D( 1, 0, 0 );
		button( false, Qt::LeftButton, center );
		const bool extrude = view.m_extrusionDirection.isNull() && g_nOpState == OPRT_READY;
		g_nOpState = VWPT_CREATE_ITEM;
		view.m_previewModel = { 7, 8, 9 };
		view.m_previewIndex = view.m_previewSubType = 3;
		button( false, Qt::LeftButton, center );
		const bool preview = !view.m_previewModel.nRenderModel && view.m_previewIndex == -1 &&
			view.m_previewSubType == -1 && g_nOpState == OPRT_READY;
		Msg( "LINKED_FLOW click_restore=%d commit=%d extrude=%d preview=%d\n", restored, committed, extrude, preview );
		history->~QVector();
		carat = saved;
		actions->m_bMarkUndoAtFrameEnd = mark;
		g_nOpState = state;
		g_nOpState_BeforeView = before;
		service.m_frame->SetCursor( cursor );
	}

	static void CheckMouse()
	{
		auto &service = g_PuzzleMaker;
		auto &source = *service.m_window->m_pViewport;
		const auto state = g_nOpState, before = g_nOpState_BeforeView;
		const auto cursor = service.m_frame->GetCursor();
		auto &carat = g_TestChamber.m_carat;
		const auto saved = carat;
		double timer = -1;
		g_nOpState = OPRT_READY;
		MouseRoutes route( source );
		route.m_pickTimer = &timer;
		route.m_updateUI = false;
		route.m_previewModel = { 7, 8, 9 };
		g_nOpState = VWPT_PALETTE_SUPPRESSED;
		route.CQP2EditorViewport::enterEvent( nullptr );
		bool focus = route.m_previewModel.nRenderModel == 7;
		g_nOpState = OPRT_READY;
		route.CQP2EditorViewport::enterEvent( nullptr );
		focus &= !route.m_previewModel.nSelectModel;
		route.m_previewModel = { 7, 8, 9 };
		route.m_nViewState = VIEW_PAN;
		route.CQP2EditorViewport::leaveEvent( nullptr );
		focus &= !route.m_previewModel.nTexture && route.m_nViewState == VIEW_READY;
		const QPoint center( source.m_widgetWidth / 2, source.m_widgetHeight / 2 );
		for ( int i = 1; i < 8; ++i )
		{
			QMouseEvent press( QEvent::MousePress, center, Qt::LeftButton, Qt::MouseButtons( i ), Qt::ShiftModifier );
			route.CQP2EditorViewport::mousePressEvent( &press );
			QMouseEvent release( QEvent::MouseRelease, center, Qt::MouseButtons( i ), Qt::LeftButton, Qt::ControlModifier );
			route.CQP2EditorViewport::mouseReleaseEvent( &release );
		}
		Msg( "LINKED_FLOW mouse_routes=%s focus=%d press=%d\n", route.routes.Get(), focus,
			timer >= 0 && route.m_pressX == center.x() && route.m_pressY == center.y() &&
			route.m_controlHeld && !route.m_shiftHeld && !route.m_uiPressed );

		CGLStateScope scope;
		Viewport view( source );
		view.m_updateUI = view.m_uiPressed = view.m_doubleClick = view.m_bExtrudeModifier = false;
		view.m_pickTimer = &timer;
		view.m_lastDragX = center.x();
		view.m_lastDragY = center.y();
		QMouseEvent middle( QEvent::MousePress, center, Qt::MiddleButton, Qt::MiddleButton, Qt::NoModifier );
		view.CQP2EditorViewport::mousePressEvent( &middle );
		bool orbit = g_nOpState == VWPT_PRESS_ORBIT && view.m_nViewState == VIEW_ORBIT_BACKGROUND;
		view.m_backgroundOrbit = true;
		const float yaw = view.m_cameraYaw;
		QMouseEvent move( QEvent::MouseMove, QPoint( center.x() + 3, center.y() ), Qt::NoButton,
			Qt::MiddleButton, Qt::NoModifier );
		view.CQP2EditorViewport::mouseMoveEvent( &move );
		orbit &= view.m_backgroundOrbit && view.m_dragDelta.x() == 3 && view.m_cameraYaw > yaw;
		move.m_position = QPoint( center.x() + 4, center.y() + 2 );
		view.CQP2EditorViewport::mouseMoveEvent( &move );
		orbit &= !view.m_backgroundOrbit && view.m_dragDelta.x() == 1;
		QMouseEvent up( QEvent::MouseRelease, center, Qt::MiddleButton, Qt::NoButton, Qt::NoModifier );
		view.CQP2EditorViewport::mouseReleaseEvent( &up );
		orbit &= g_nOpState == OPRT_READY && view.m_orbitVelocity.y() == 2;
		middle.m_modifiers = Qt::ShiftModifier;
		view.CQP2EditorViewport::mousePressEvent( &middle );
		bool pan = g_nOpState == VWPT_PRESS_PAN && view.m_nViewState == VIEW_PAN;
		view.CQP2EditorViewport::mouseReleaseEvent( &up );
		QMouseEvent right( QEvent::MousePress, center, Qt::RightButton, Qt::RightButton, Qt::NoModifier );
		view.CQP2EditorViewport::mousePressEvent( &right );
		pan &= g_nOpState == VWPT_PRESS_PAN && view.m_backgroundOrbit;
		view.DragPanEnd();
		Msg( "LINKED_FLOW mouse_orbit=%d mouse_pan=%d\n", orbit, pan );

		Viewport pick( source );
		pick.m_updateUI = pick.m_uiPressed = pick.m_doubleClick = pick.m_bExtrudeModifier = false;
		pick.m_pickTimer = &timer;
		g_nOpState = OPRT_READY;
		pick.ClearCarat();
		const auto hit = pick.GetFaceIDAtPositionUpdateCarat( center, true, true );
		const auto anchor = carat.GetStartCarat();
		bool anchored = carat.IsValid();
		g_nOpState = VWPT_EXTEND_SELECTION;
		timer = Plat_FloatTime() + 60;
		pick.CQP2EditorViewport::mouseMoveEvent( &move );
		bool throttled = timer > Plat_FloatTime();
		timer = -1;
		pick.CQP2EditorViewport::mouseMoveEvent( &move );
		throttled &= timer >= 0;
		anchored &= carat.GetStartCarat().m_ivVoxelPos == anchor.m_ivVoxelPos;
		const auto end = carat.GetCurrentCarat();
		Msg( "LINKED_FLOW pick=%d anchored=%d throttle=%d cell=%d,%d,%d side=%d\n", int( hit ), anchored,
			throttled, end.m_ivVoxelPos.x(), end.m_ivVoxelPos.y(), end.m_ivVoxelPos.z(), int( end.m_planeSide ) );

		g_nOpState = OPRT_READY;
		QMouseEvent twice( QEvent::MouseDoubleClick, center, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier );
		pick.m_pressedFace = RENDER_NAME_BACKGROUND;
		pick.CQP2EditorViewport::mouseDoubleClickEvent( &twice );
		bool blocked = pick.m_doubleClick && g_nOpState == OPRT_READY;
		timer = -1;
		g_nOpState = VWPT_SELECT;
		pick.CQP2EditorViewport::mouseMoveEvent( &move );
		blocked &= timer == -1;
		pick.m_doubleClick = false;
		g_nOpState = OPRT_READY;
		pick.m_pressedFace = hit;
		pick.CQP2EditorViewport::mouseDoubleClickEvent( &twice );
		Msg( "LINKED_FLOW double_click=%d suppress_move=%d\n", g_nOpState == VWPT_SELECT && pick.m_dragState == 2, blocked );
		carat = saved;
		g_nOpState = state;
		g_nOpState_BeforeView = before;
		service.m_frame->SetCursor( cursor );
	}

	static void CheckSelection()
	{
		auto &service = g_PuzzleMaker;
		Viewport view( *service.m_window->m_pViewport );
		view.m_currentCamera = &view.m_camera;
		const auto state = g_nOpState, before = g_nOpState_BeforeView;
		const auto cursor = service.m_frame->GetCursor();
		auto &carat = g_TestChamber.m_carat;
		const auto saved = carat;
		g_nOpState = OPRT_READY;
		view.m_bExtrudeModifier = false;
		QKeyEvent space( QEvent::KeyPress, Qt::Key_Space, Qt::ControlModifier, false );
		view.UpdateModifiers_KeyEvent( &space, true );
		bool modifiers = view.m_controlHeld && view.m_bExtrudeModifier && ( space.modifiers() & Qt::MetaModifier );
		QMouseEvent event( QEvent::MouseMove, QPoint( 31, 47 ), Qt::NoButton,
			Qt::MouseButtons( Qt::LeftButton | Qt::MiddleButton ), Qt::KeyboardModifiers( Qt::ShiftModifier | Qt::AltModifier ) );
		view.UpdateModifiers( &event );
		UI_MouseState_t buttons;
		view.GetMouseState( buttons, &event );
		modifiers &= view.m_shiftHeld && view.m_bShowBackfaces && !view.m_controlHeld &&
			( event.modifiers() & Qt::MetaModifier ) && buttons.m_nX == 31 && buttons.m_nY == 47 &&
			buttons.m_Buttons[UI_MOUSE_LEFT] && !buttons.m_Buttons[UI_MOUSE_RIGHT] && buttons.m_Buttons[UI_MOUSE_MID];
		view.m_lastDragX = 25;
		view.m_lastDragY = 50;
		const auto speed = view.UpdateDragSpeed( event.pos() );
		view.ZeroDragSpeed();
		bool drag = speed.x() == 6 && speed.y() == -3 && view.m_dragDelta.length() == 0;
		drag &= view.UpdateDragSpeed( QPoint( 33, 47 ) ).x() == 2;
		view.BeginDragOrOrbit();
		drag &= g_nOpState == VWPT_PRESS_PAN && view.m_nViewState == VIEW_PAN;
		QKeyEvent release( QEvent::KeyRelease, Qt::Key_Space, Qt::NoModifier, false );
		view.UpdateModifiers_KeyEvent( &release, false );
		modifiers &= !view.m_bExtrudeModifier && !view.m_shiftHeld && !view.m_bShowBackfaces;
		g_nOpState = OPRT_READY;
		view.BeginDragOrOrbit();
		drag &= g_nOpState == VWPT_PRESS_ORBIT && view.m_backgroundOrbit && view.m_nViewState == VIEW_ORBIT_BACKGROUND;
		g_nOpState = OPRT_READY;
		Msg( "LINKED_FLOW modifiers=%d drag_start=%d\n", modifiers, drag );

		const IntVector3D floor( 2, 2, 0 );
		carat.SetStartCarat( { floor, ORIENTATION_Z_POS } );
		carat.SetCurrentCarat( { floor, ORIENTATION_Z_POS } );
		view.m_pHoveringItem = g_ItemManager.GetItemAtIndex( 0 );
		bool hover = view.m_pHoveringItem && view.GetHoveringItem() == view.m_pHoveringItem;
		view.m_bExtrudeModifier = true;
		hover &= view.CanDragExtrude() && !view.GetHoveringItem();
		unsigned gates = 2166136261u;
		for ( int i = 0; i <= 20; ++i )
		for ( int mask = 0; mask < 4; ++mask )
		{
			g_nOpState = ViewportOperationState_t( i );
			view.m_iEnabledGeometryTypes = ( mask & 1 ? 8 : 0 ) | ( mask & 2 ? 32 : 0 );
			const int flags = view.CanDragExtrude() + 2 * view.ShouldDrawCarat() + 4 * ( view.GetHoveringItem() != nullptr );
			gates = ( gates ^ flags ) * 16777619u;
		}
		g_nOpState = OPRT_READY;
		{
			Viewport live( *service.m_window->m_pViewport );
			live.m_updateUI = false;
			live.m_bExtrudeModifier = true;
			CGLStateScope scope;
			live.Hover( live.m_widgetWidth / 2, live.m_widgetHeight / 2, false );
			hover &= live.m_nHoverState == RENDER_NAME_HANDLE_EXTRUDE && live.m_nViewState == VIEW_READY;
		}
		Msg( "LINKED_FLOW hover=%d gates=%08x\n", hover, gates );

		view.m_widgetWidth = 800;
		view.m_widgetHeight = 600;
		unsigned axes = 2166136261u;
		for ( int pitch = -90; pitch <= 90; pitch += 30 )
		for ( int yaw = 0; yaw < 360; yaw += 30 )
		{
			view.m_camera.Update( QVector3D( 2, 2, 1 ), 12, float( pitch ), float( yaw ), 26, 20, 1, 150, 800, 600 );
			view.m_dragOrigin = QVector3D( 2, 2, 1 );
			const auto normal = view.GetMostFacingPlaneNormal();
			axes = ( axes ^ unsigned( normal.x() + 3 * normal.y() + 9 * normal.z() ) ) * 16777619u;
			for ( int x = -1; x <= 1; ++x )
			for ( int y = -1; y <= 1; ++y )
			{
				const auto side = view.GetExtrusionSideFromProjectedAxes( QPoint( 400 + x * 65, 300 + y * 40 ) );
				axes = ( axes ^ unsigned( side ) ) * 16777619u;
			}
		}
		view.m_camera.Update( QVector3D( 2, 2, 1 ), 12, 0, 0, 26, 20, 1, 150, 800, 600 );
		bool threshold = view.IsExtrudableDirection( QVector3D( 0, 0.969f, 0 ) ) &&
			!view.IsExtrudableDirection( QVector3D( 0, -0.97f, 0 ) );
		unsigned resize = 2166136261u;
		for ( int handle = RENDER_NAME_HANDLE_CARAT_MINS; handle <= RENDER_NAME_HANDLE_CARAT_MAXS; ++handle )
		{
			carat.SetStartCarat( { IntVector3D( 1, 1, 1 ), ORIENTATION_Z_POS } );
			carat.SetCurrentCarat( { IntVector3D( 3, 3, 2 ), ORIENTATION_Z_NEG } );
			view.m_pressedFace = RenderName_t( handle );
			view.DragResizeHandleStart( handle );
			for ( int x = 0; x <= 800; x += 100 )
			{
				view.DragResizeHandle( QPoint( x, 300 ) );
				const IntVector3D bounds[] = { carat.GetMins(), carat.GetMaxs() };
				for ( const auto &p : bounds )
					resize = ( resize ^ unsigned( p.x() + 32 * p.y() + 1024 * p.z() ) ) * 16777619u;
			}
		}
		Msg( "LINKED_FLOW threshold=%d axes=%08x resize=%08x\n", threshold, axes, resize );

		carat.SetStartCarat( { floor, ORIENTATION_Z_POS } );
		carat.SetCurrentCarat( { floor, ORIENTATION_Z_POS } );
		view.m_camera.Update( floor.ToQVector3D(), 12, 0, 0, 26, 20, 1, 150, 800, 600 );
		CActionFactory::Get()->MarkUndoPointNow();
		view.DragExtrudeHandleStart( QPoint( 400, 300 ) );
		const bool empty = !g_TestChamber.IsSolid( floor );
		view.DragExtrudeHandle( QPoint( 400, 158 ) );
		const bool filled = view.m_extrusionSteps == 1 && g_TestChamber.IsSolid( floor ) && !view.m_chooseDragAxis;
		view.DragExtrudeHandle( QPoint( 400, 300 ) );
		const bool reverted = view.m_extrusionSteps == 0 && !g_TestChamber.IsSolid( floor );
		view.SetSelectionPortalable( true );
		const bool white = g_TestChamber.SelectionPortalabilityFactor( false ) == 1;
		view.SetSelectionPortalableToggle( false );
		const bool black = g_TestChamber.SelectionPortalabilityFactor( false ) == 0;
		view.SetSelectionPortalableToggle( true );
		const bool invert = g_TestChamber.SelectionPortalabilityFactor( false ) == 1;
		const bool cleared = view.ClearSelection() && !carat.IsValid() && !view.ClearSelection();
		Msg( "LINKED_FLOW empty=%d filled=%d reverse=%d portalable=%d cleared=%d\n",
			empty, filled, reverted, white && black && invert, cleared );
		carat = saved;
		g_nOpState = state;
		g_nOpState_BeforeView = before;
		service.m_frame->SetCursor( cursor );
	}

	static void CheckCamera( CPuzzleMaker &service )
	{
		extern double g_flDeltaTime;
		const double elapsed = g_flDeltaTime;
		const auto saved = g_nOpState, before = g_nOpState_BeforeView;
		const auto cursor = service.m_frame->GetCursor();
		Viewport view( *service.m_window->m_pViewport );
		view.ViewReset();
		const auto center = g_TestChamber.m_ivChamberSize.ToQVector3D() * 0.5f;
		const bool reset = view.m_cameraYaw == 22.5f && view.m_cameraPitch == 24 &&
			view.cameraDistance == 39 && g_nOpState == OPRT_READY &&
			( view.m_camera.pivot - center ).lengthSquared() == 0;
		view.m_widgetWidth = 800;
		view.m_widgetHeight = 500;
		view.SetZoomScale( 2 );
		view.minCameraDistance = 10;
		view.maxCameraDistance = 50;
		view.cameraDistance = 20;
		bool zoom = Near( view.GetZoomRatio(), 0.25f ) && view.GetZoomFactor() == 40;
		view.DragZoomUpdate( QVector2D( 0, 500 ) );
		zoom &= view.cameraDistance == 10;
		view.DragZoomUpdate( QVector2D( 0, -1000 ) );
		zoom &= view.cameraDistance == 50;

		g_nOpState = VWPT_PALETTE_SUPPRESSED;
		view.DragOrbitStart( true );
		bool drag = g_nOpState == VWPT_PRESS_ORBIT && view.m_nViewState == VIEW_ORBIT_BACKGROUND;
		view.DragOrbitUpdate( QVector2D( 80, 500 ) );
		drag &= Near( view.m_cameraYaw, 53.5f ) && view.m_cameraPitch == 90;
		view.DragOrbitUpdate( QVector2D( -80, -1000 ) );
		drag &= view.m_cameraPitch == -90;
		view.m_dragDelta = QVector2D( 1, 0 );
		drag &= !view.InitKineticFlick() && g_nOpState == VWPT_PALETTE_SUPPRESSED;
		g_nOpState = OPRT_READY;
		view.DragPanStart();
		drag &= g_nOpState == VWPT_PRESS_PAN && view.m_nViewState == VIEW_PAN;
		view.m_dragDelta = QVector2D( 3, 4 );
		drag &= view.InitKineticFlick() && view.m_panVelocity.length() == 5 &&
			g_nOpState == VWPT_PALETTE_SUPPRESSED;
		view.DragZoomStart();
		drag &= g_nOpState == VWPT_PRESS_ZOOM && view.m_nViewState == VIEW_ZOOM;
		drag &= view.InitKineticFlick() && view.m_zoomVelocity.length() == 5;
		view.DragOrbitStart( false );
		drag &= view.m_nViewState == VIEW_ORBIT && view.InitKineticFlick() &&
			view.m_orbitVelocity.length() == 5 && view.m_dragState == 0;
		view.ApplyKineticFlickDecay( 0.1f, 0.1f, view.m_orbitVelocity );
		drag &= Near( view.m_orbitVelocity.length(), 2.5f );
		view.ZeroKineticMotion();
		view.NudgeViewUp();
		view.NudgeViewLeft();
		view.NudgeViewIn();
		view.NudgeViewOrbitUp();
		view.NudgeViewOrbitLeft();
		bool nudge = Near( view.m_panVelocity.x(), 2.4f ) && Near( view.m_panVelocity.y(), -1.4f ) &&
			Near( view.m_zoomVelocity.y(), 1 ) && Near( view.m_orbitVelocity.x(), 2 ) &&
			Near( view.m_orbitVelocity.y(), 1.25f );
		view.NudgeViewDown();
		view.NudgeViewRight();
		view.NudgeViewOut();
		view.NudgeViewOrbitDown();
		view.NudgeViewOrbitRight();
		nudge &= !view.m_panVelocity.length() && !view.m_zoomVelocity.length() && !view.m_orbitVelocity.length();
		Msg( "LINKED_FLOW reset=%d zoom=%d drag=%d nudge=%d\n", reset, zoom, drag, nudge );

		// Avoid updating the live UI through the borrowed pointers on this copy.
		view.m_updateUI = false;
		view.m_lastWidth = view.m_widgetWidth;
		view.m_lastHeight = view.m_widgetHeight;
		view.ViewReset();
		view.SetZoomScale( 1 );
		view.m_animationAngle = view.m_pulse = 0;
		view.m_pulseFalling = false;
		// This command runs outside the regular render pass. Acquire its graphics
		// context before the frame code pushes either camera matrix.
		CGLStateScope scope;
		g_flDeltaTime = 0.05;
		view.FrameUpdate();
		bool frame = view.m_nCurWidth == 800 && view.m_nCurHeight == 500 &&
			view.m_camera.width == 800 && view.m_camera.height == 500 &&
			Near( view.m_animationAngle, 2 ) && Near( view.m_pulse, 0.09f );
		view.m_targetYaw = 32.5f;
		view.m_targetPitch = 14;
		view.m_easingOrbit = true;
		view.FrameUpdate();
		frame &= Near( view.m_cameraYaw, 23.5f ) && Near( view.m_cameraPitch, 23.3f );
		view.m_panVelocity = QVector2D( 4, -3 );
		view.m_orbitVelocity = QVector2D( 5, 6 );
		view.m_zoomVelocity = QVector2D( 0, -2 );
		for ( int i = 0; i < 16; ++i ) view.FrameUpdate();
		frame &= !view.m_easingOrbit && !view.m_panVelocity.length() &&
			!view.m_zoomVelocity.length() && !view.m_orbitVelocity.length();
		float limitX, limitY;
		view.GetMaxPanningDistance( limitX, limitY );
		const auto &pivot = view.m_camera.pivot;
		Msg( "LINKED_FLOW frame=%d angles=%.3f,%.3f distance=%.3f pivot=%.3f,%.3f,%.3f limits=%.3f,%.3f\n",
			frame, view.m_cameraYaw, view.m_cameraPitch, view.cameraDistance,
			pivot.x(), pivot.y(), pivot.z(), limitX, limitY );
		g_flDeltaTime = elapsed;
		g_nOpState = saved;
		g_nOpState_BeforeView = before;
		service.m_frame->SetCursor( cursor );
	}

	static void Check()
	{
		auto &service = g_PuzzleMaker;
		if ( service.m_events.Count() )
		{
			Msg( "LINKED_FLOW queue busy\n" );
			return;
		}
		const bool enabled = service.m_inputEnabled;
		CheckTools( service );
		CheckQueue( service );
		CheckKeys( service );
		CheckMouse( service );
		CheckPayloads();
		CheckCursors( service );
		CheckViewportStartup( service );
		CheckColors();
		CheckVectors();
		CheckTransforms( service );
		CheckProjection( service );
		CheckCursorSteps( service );
		CheckCamera( service );
		CheckDispatch( service );
		service.m_inputEnabled = enabled;
	}
};

#pragma once
#include "window_compile_probe.h"
#include "window_services_probe.h"
#include "../editorevents.h"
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
		explicit Viewport( const CQP2EditorViewport &source ) : CQP2EditorViewport( source ) {}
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
		CheckDispatch( service );
		service.m_inputEnabled = enabled;
	}
};

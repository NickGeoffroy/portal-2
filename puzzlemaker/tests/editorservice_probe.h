#pragma once
#include "window_compile_probe.h"
#include "window_services_probe.h"
#include "../editorevents.h"
#include "vgui/IInput.h"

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
				mouse->m_position.x == service.m_cursorX && mouse->m_position.y == service.m_cursorY &&
				mouse->m_modifiers == service.GetKeyboardModifiers();
			++count;
			::operator delete( event );
		}
		service.m_cursorX = oldX;
		service.m_cursorY = oldY;
		Msg( "LINKED_FLOW mouse=%d payload=%d\n", count, valid );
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
		service.m_inputEnabled = enabled;
	}
};

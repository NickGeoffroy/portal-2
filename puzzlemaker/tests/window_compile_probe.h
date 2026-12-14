#pragma once
#include "mainwindow_probe.h"
#include "vstdlib/iprocessutils.h"
#include "filesystem.h"

extern bool g_bIsDevPreview;

namespace WindowCompileProbe
{
	struct CompileWindow : MainWindowProbe::TestWindow
	{
		using CQP2EditorMainWindow::CreateProgressDialog;
		using CQP2EditorMainWindow::closeEvent;
	};

	// Keep every tool request local to the probe. No calls are forwarded
	// to the platform launcher, including the legacy publishing executable.
	struct Recorder : CBaseAppSystem<IProcessUtils>
	{
		IProcessUtils *previous;
		CUtlString command, directory;
		int calls = 0, flags = 0;

		Recorder() : previous( g_pProcessUtils ) { g_pProcessUtils = this; }
		~Recorder() { g_pProcessUtils = previous; }

		IProcess *StartProcess( const char *line, int options, const char *cwd ) override
		{
			++calls;
			command = line;
			directory = cwd;
			flags = options;
			return nullptr;
		}
		IProcess *StartProcess( int, const char **, int, const char * ) override { return nullptr; }
		int SimpleRunProcess( const char *, const char *, CUtlString * ) override { return -1; }

		bool Matches( int count, const QString &root, const char *expected ) const
		{
			return calls == count && command == expected && directory == root + "bin/" &&
				flags == ( STARTPROCESS_CONNECTSTDPIPES | STARTPROCESS_FATPIPES );
		}
	};

	// Use inside the temporary folders configured by WindowFileProbe only.
	inline void Check( CompileWindow &window, const QString &root )
	{
		Recorder recorder;
		double timer = 0;
		window.m_compileTimer = &timer;
		const char *base = root.Get();
		CUtlString expected;
		const CUtlString recovery = root + "puzzles/windowtest/error.p2c";

		window.ExportAndCompileForPreview();
		const char *path = window.m_compilePath.Get();
		expected.Format( "%sbin/vbsp.exe -entity_limit 1750 -game %s %s.vmf", base, base, path );
		Msg( "LINKED_COMPILE vbsp=%d step=%d preview=%d recovery=%d map=%d\n",
			recorder.Matches( 1, root, expected.Get() ), (int)window.m_step, g_bIsDevPreview,
			g_pFullFileSystem->FileExists( recovery.Get() ),
			window.m_puzzle.m_strMapFileName == window.m_compilePath + ".bsp" );

		// Supply completion statuses explicitly while no child processes exist.
		window.CompileMapVis( 0 );
		expected.Format( "%sbin/vvis.exe -game %sportal2 %s.bsp", base, base, path );
		Msg( "LINKED_COMPILE vvis=%d step=%d released=%d\n", recorder.Matches( 2, root, expected.Get() ),
			(int)window.m_step, !window.m_vbsp && window.m_vvis != nullptr );
		window.CompileMapLight( 0 );
		expected.Format( "%sbin/vrad.exe -final -staticproppolys -staticproplighting -textureshadows -hdr -game %sportal2 %s.bsp",
			base, base, path );
		Msg( "LINKED_COMPILE vrad=%d step=%d released=%d\n", recorder.Matches( 3, root, expected.Get() ),
			(int)window.m_step, !window.m_vvis && window.m_vrad != nullptr );

		window.CopyToGameMaps( 8 );
		Msg( "LINKED_COMPILE error=%d tool=%s step=%d stopped=%d retained=%d\n", window.m_errorCode,
			window.m_failedProcess.Get(), (int)window.m_step, !window.IsCompiling() && window.m_failed,
			g_pFullFileSystem->FileExists( recovery.Get() ) );
		window.CreateProgressDialog();
		window.m_vbsp = new QProcess( nullptr );
		window.m_step = PUZZLE_COMPILE_VBSP;
		window.m_compileCanceled = true;
		window.CompileMapVis( 0 );
		Msg( "LINKED_COMPILE canceled=%d step=%d stopped=%d\n", window.m_compileCanceled,
			(int)window.m_step, !window.IsCompiling() && !window.m_failed && recorder.calls == 3 );

		// Cancellation runs the timer and recovery cleanup without issuing
		// the game command that changes level or requests a Steam publication.
		window.CreateProgressDialog();
		timer -= 2.0;
		window.m_compileCanceled = true;
		window.CompileFinished();
		Msg( "LINKED_COMPILE timed=%d cleanup=%d\n", window.m_lastCompileTime >= 2000 &&
			abs( g_TestChamber.GetLastCompileTimeMS() - window.m_lastCompileTime ) <= 1,
			!g_pFullFileSystem->FileExists( recovery.Get() ) );

		window.LaunchPublishTool();
		expected.Format( "%sbin/p2map_publish.exe -map \"%sportal2/maps/Example Test.bsp\" -preview \"%sportal2_dlc2/screenshots/Example Test.jpg\"",
			base, base, base );
		const bool captured = recorder.Matches( 4, root, expected.Get() );
		window.PublishToSteamFinished( 0 );
		Msg( "LINKED_COMPILE publish_args=%d released=%d\n", captured, !window.m_publish );
		window.closeEvent( nullptr );
		window.m_compileTimer = nullptr;
		Msg( "LINKED_COMPILE close=1 calls=%d\n", recorder.calls );
	}
}

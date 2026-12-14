#pragma once
#include "mainwindow_probe.h"
#include "../editorfiles.h"
#include "vstdlib/iprocessutils.h"

namespace WindowServicesProbe
{
	struct Pipe : IPipeRead
	{
		const char *pending = "";
		int reads = 0;
		bool valid = true;

		int GetNumBytesAvailable() override { return V_strlen( pending ); }
		void ReadAvailable( CUtlString &text, int32 limit ) override
		{
			++reads;
			valid &= limit == PIPEREAD_INFINITE;
			text = pending;
			pending = "";
		}
		void ReadAvailable( CUtlBuffer *, int32 ) override { valid = false; }
		void ReadLine( CUtlString & ) override { valid = false; }
		void Read( CUtlString &, int32 ) override { valid = false; }
	};

	// No tools are launched. Simulate the last output arriving during a poll.
	struct Process : IProcess
	{
		Pipe out, err;
		int polls = 0, cleanup = 0;
		bool separate = true;

		void Release() override { cleanup = cleanup * 10 + 3; }
		void Abort() override { cleanup = cleanup * 10 + 2; }
		bool IsComplete() override
		{
			if ( ++polls == 1 ) return false;
			out.pending = "last";
			err.pending = "error";
			return true;
		}
		int WaitUntilComplete() override { cleanup = -1; return -1; }
		int WriteStdin( char *, int ) override { cleanup = -1; return -1; }
		IPipeRead *GetStdout() override { return &out; }
		IPipeRead *GetStderr() override { return separate ? &err : nullptr; }
		int GetExitCode() override { cleanup = cleanup * 10 + 1; return polls == 2 ? 17 : -1; }
	};

	inline void Check()
	{
		Process child;
		child.out.pending = "first";
		child.err.pending = "warning";
		QProcess process( nullptr );
		process.m_process = &child;
		bool running = process.state() == QProcess::Running && process.m_stdout == "first" &&
			process.m_stderr == "warning";
		child.out.pending = "middle";
		bool finished = process.state() == QProcess::NotRunning && process.exitCode() == 17;
		process.close();
		Msg( "LINKED_SERVICE running=%d finished=%d output=%d cleanup=%d\n", running, finished,
			process.readAllStandardOutput() == "firstmiddlelast\n\nwarningerror" &&
			child.out.valid && child.err.valid && child.out.reads == 3 && child.err.reads == 3,
			!process.m_process && child.cleanup == 123 && child.polls == 2 );

		Process canceled;
		canceled.separate = false;
		canceled.out.pending = "partial";
		QProcess tool( nullptr );
		tool.m_process = &canceled;
		tool.close();
		Msg( "LINKED_SERVICE canceled=%d merged=%d\n", tool.state() == QProcess::NotRunning &&
			tool.exitCode() == -1 && canceled.cleanup == 123 && !canceled.polls,
			tool.m_stdout == "partial" && !tool.m_stderr.Length() && !canceled.err.reads );

		MainWindowProbe::TestWindow window{};
		auto &info = window.m_puzzle;
		info.m_uFileID = ~uint64( 0 );
		window.SetPuzzleTitle( QString( "test" ) );
		window.SetPuzzleDescription( QString( "example" ) );
		window.SetPuzzleFileName( QString( "test.p2c" ) );
		window.SetMapFileName( QString( "test.bsp" ) );
		window.SetScreenShotName( QString( "test.jpg" ) );
		window.SetSteamIDPath( QString( "example/" ) );
		window.SetPuzzleFileID( 0xf0000001u );
		window.SetTimeStampCreated( 0x100000002ull );
		window.SetTimeStampModified( 0x300000004ull );
		window.SetPuzzleCoopState( true );
		Msg( "LINKED_SERVICE metadata=%d names=%d times=%d id=%d\n",
			info.m_strPuzzleTitle == "test" && info.m_strDescription == "example" && info.m_bIsCoop,
			info.m_strPuzzleFileName == "test.p2c" && info.m_strMapFileName == "test.bsp" &&
			info.m_strScreenshotFileName == "test.jpg" && info.m_strSteamIDPath == "example/",
			info.m_uTimeStamp_Created == 0x100000002ull && info.m_uTimeStamp_Modified == 0x300000004ull,
			info.m_uFileID == 0xf0000001u );

		CQP2EditorViewport viewport{};
		viewport.SetZoomToMouseMode( 2 );
		viewport.OutlineWipeSpeedChanged( 7 );
		viewport.SetShouldDrawSelectionMeshes( true );
		QFileInfo path( QString( "puzzles/test.chamber.p2c" ) );
		QFileInfo bare( QString( "puzzles/example" ) );
		Msg( "LINKED_SERVICE viewport=%d path=%d bare=%d\n", viewport.GetZoomToMouseMode() == 2 &&
			viewport.m_outlineWipeSpeed == 7 && viewport.m_selectionMeshes,
			path.completeBaseName() == "test.chamber" && path.fileName() == "test.chamber.p2c" &&
			path.path() == bare.path(), bare.fileName() == "example." );
	}
}

#pragma once
#include "../itemVMFExport.h"
#include "../editorprocess.h"
#include "tier1/convar.h"

CQP2EditorMainWindow *GetMainWindow();

namespace MainWindowProbe
{
	struct TestWindow : CQP2EditorMainWindow
	{
		using CQP2EditorMainWindow::DestroyProcess;
		using CQP2EditorMainWindow::InitializeTimer;
		using CQP2EditorMainWindow::SetFileInfo;
		using CQP2EditorMainWindow::GetSaveFileName;
	};

	inline void Check()
	{
		TestWindow window{};
		window.m_pViewport = GetMainWindow()->m_pViewport;
		auto &info = window.m_puzzle;
		info.m_strPuzzleTitle = "example";
		info.m_strDescription = "description";
		info.m_strPuzzleFileName = "example.p2c";
		info.m_strMapFileName = "example.bsp";
		info.m_strScreenshotFileName = "example.jpg";
		info.m_strSteamIDPath = "dummy";
		info.m_uFileID = info.m_uTimeStamp_Modified = 42;
		info.m_bIsCoop = true;
		window.ResetPuzzleData();
		bool reset = &window.GetPuzzleInfo() == &info && !info.m_strPuzzleTitle.Length() &&
			!info.m_strDescription.Length() && !info.m_strPuzzleFileName.Length() &&
			!info.m_strMapFileName.Length() && !info.m_strScreenshotFileName.Length() &&
			!info.m_strSteamIDPath.Length() && !info.m_uFileID && !info.m_uTimeStamp_Modified &&
			info.m_uTimeStamp_Created && !info.m_bIsCoop;
		info.m_uFileID = 23;
		window.SetFileInfo( QString( "folder/example" ) );
		window.ChamberModified();
		bool dirty = window.m_modified;
		window.ChamberUnModified();
		Msg( "LINKED_WINDOW reset=%d file=%s title=%s id=%d modified=%d%d\n", reset,
			info.m_strPuzzleFileName.Get(), window.GetSaveFileName().Get(), (int)info.m_uFileID,
			dirty, window.m_modified );

		window.InitializeTimer();
		window.AutoSaveFrequencyChanged( 17 );
		window.SetCanPlaySounds( true );
		window.SetShouldShowBudgetNumbers( true );
		window.SetBudgetBarEnabled( true );
		bool settings = window.m_autoSaveFrequency == 17 && window.m_canPlaySounds &&
			window.m_showBudgetNumbers && window.m_budgetBarEnabled;
		window.SetCanPlaySounds( false );
		window.SetShouldShowBudgetNumbers( false );
		window.SetBudgetBarEnabled( false );
		Msg( "LINKED_WINDOW timer=%d settings=%d convars=%d%d%d\n",
			window.m_now > 0 && window.m_now == window.m_last,
			settings && !window.m_canPlaySounds && !window.m_showBudgetNumbers && !window.m_budgetBarEnabled,
			window.CanPlaySounds() == ConVarRef( "puzzlemaker_play_sounds" ).GetBool(),
			window.ShouldShowBudgetNumbers() == ConVarRef( "puzzlemaker_show_budget_numbers" ).GetBool(),
			window.IsBudgetBarEnabled() == ConVarRef( "puzzlemaker_enable_budget_bar" ).GetBool() );

		// Inert wrappers allow real output and cleanup paths without launching a tool.
		int error = 19;
		QString failed( "unchanged" );
		PuzzleCompileSteps step = PUZZLE_COMPILE_NONE;
		QProcess **slots[] = { nullptr, nullptr, &window.m_vbsp, &window.m_vvis, &window.m_vrad };
		for ( int i = 0; i < 5; ++i )
		{
			window.m_step = PuzzleCompileSteps( i );
			if ( slots[i] )
			{
				QProcess *process = new QProcess( nullptr );
				process->m_stdout = QString( "12345678901234567890" );
				process->m_stderr = QString( "abc" );
				*slots[i] = process;
			}
			float fraction = window.GetCurrentCompileProgress( &error, &failed, &step );
			Msg( "LINKED_WINDOW step=%d running=%d fraction=%.7f untouched=%d\n", (int)step,
				window.IsCompiling(), fraction, error == 19 && failed == "unchanged" );
			if ( slots[i] )
				window.DestroyProcess( slots[i], "test", i == 4 ? 7 : 0 );
		}
		float result = window.GetCurrentCompileProgress( &error, &failed, &step );
		Msg( "LINKED_WINDOW failure=%d error=%d tool=%s step=%d running=%d\n",
			result == -1, error, failed.Get(), (int)step, window.IsCompiling() );
	}
}

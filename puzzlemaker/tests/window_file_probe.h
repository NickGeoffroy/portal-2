#pragma once
#include "window_compile_probe.h"
#include "filesystem.h"
#include <direct.h>

extern QString PORTAL2_INSTALL_FOLDER, PORTAL2_MOD_FOLDER;
extern bool g_bIsDevPreview;

// Run last in a disposable editor session. Only use a fresh, absolute test
// directory. The editor reads metadata from its global window during a save.
namespace WindowFileProbe
{
	struct FileWindow : WindowCompileProbe::CompileWindow
	{
		using CQP2EditorMainWindow::GetExportFileName;
		using CQP2EditorMainWindow::ReadOptionsFromRegistryAndApply;
		using CQP2EditorMainWindow::CopyFileTo;
		using CQP2EditorMainWindow::OpenChamber;
		using CQP2EditorMainWindow::SaveChamber;
		using CQP2EditorMainWindow::PREVIEW;
		using CQP2EditorMainWindow::PUBLISH;
		using CQP2EditorMainWindow::EXPORT_VMF;
	};

	inline QString Join( const QString &root, const char *path )
	{
		QString result( root );
		result += path;
		return result;
	}

	inline bool HasSuffix( QString path, const char *suffix )
	{
		V_FixSlashes( path.Get(), '/' );
		int offset = path.Length() - V_strlen( suffix );
		return offset >= 0 && !V_strcmp( path.Get() + offset, suffix );
	}

	inline void Check( const char *scratch )
	{
		if ( !V_IsAbsolutePath( scratch ) || _mkdir( scratch ) )
			return;
		const QString root = Join( QString( scratch ), "/" );
		const char *folders[] = { "puzzles", "puzzles/windowtest", "sdk_content", "sdk_content/maps",
			"portal2_dlc2", "portal2_dlc2/screenshots" };
		for ( const char *sub : folders )
			if ( _mkdir( Join( root, sub ).Get() ) )
				return;

		FileWindow window{};
		const QString mod( PORTAL2_MOD_FOLDER ), install( PORTAL2_INSTALL_FOLDER );
		const bool previousPreview = g_bIsDevPreview;
		window.ReadOptionsFromRegistryAndApply();
		Msg( "LINKED_WINDOW_FILE defaults=%d folders=%d\n",
			window.m_autoSaveFrequency == 60 && window.m_autoSaveEnabled && window.m_checkAutoSave,
			HasSuffix( PORTAL2_MOD_FOLDER, "/portal2/" ) && HasSuffix( window.m_exportFile, "/sdk_content/maps/preview.vmf" ) );
		PORTAL2_INSTALL_FOLDER = PORTAL2_MOD_FOLDER = root;
		window.m_pViewport = GetMainWindow()->m_pViewport;
		auto &live = GetMainWindow()->m_puzzle;
		const PuzzleFilesInfo_t previous( live );
		auto &info = window.m_puzzle;
		const QString normal = Join( root, "puzzles/windowtest/manual.p2c" );
		const QString autosave = Join( root, "puzzles/windowtest/autosave.p2c" );
		const QString image = Join( root, "puzzles/windowtest/autosave.jpg" );
		info.m_strSteamIDPath = "windowtest\\";
		info.m_strPuzzleTitle = "Example Test";
		info.m_uTimeStamp_Created = 4294967297ULL;
		Msg( "LINKED_WINDOW_FILE preview=%d publish=%d export=%d\n",
			HasSuffix( window.GetExportFileName( FileWindow::PREVIEW ), "/maps/preview" ),
			HasSuffix( window.GetExportFileName( FileWindow::PUBLISH ), "/maps/4294967297" ),
			HasSuffix( window.GetExportFileName( FileWindow::EXPORT_VMF ), "/maps/Example Test" ) );

		const QString source = Join( root, "source.bin" );
		CUtlBuffer bytes;
		const unsigned char test[] = { 0, 0x80, 10, 0xff, 13, 0, 42 };
		bytes.Put( test, sizeof( test ) );
		bool copied = g_pFullFileSystem->WriteFile( source.Get(), nullptr, bytes ) &&
			window.CopyFileTo( source, image );
		CUtlBuffer read;
		Msg( "LINKED_WINDOW_FILE copy=%d missing=%d\n", copied &&
			g_pFullFileSystem->ReadFile( image.Get(), nullptr, read ) &&
			read.TellMaxPut() == sizeof( test ) && !memcmp( read.Base(), test, sizeof( test ) ),
			!window.CopyFileTo( Join( root, "missing.bin" ), source ) );

		live = info;
		bool noName = !window.SaveChamber( false );
		info.m_strPuzzleFileName = normal;
		live = info;
		window.ChamberModified();
		bool saved = window.SaveChamberAs();
		Msg( "LINKED_WINDOW_FILE unnamed=%d manual=%d clean=%d timestamp=%d\n", noName,
			saved && g_pFullFileSystem->FileExists( normal.Get() ), !window.m_modified &&
			!g_TestChamber.GetChamberDirty(), info.m_uTimeStamp_Modified > 0 );

		window.ChamberModified();
		g_TestChamber.MarkChamberDirty( true );
		bool automatic = window.AutoSaveTimerUpdate();
		Msg( "LINKED_WINDOW_FILE automatic=%d retained=%d dirty=%d\n",
			automatic && g_pFullFileSystem->FileExists( autosave.Get() ),
			info.m_strPuzzleFileName == normal, window.m_modified && g_TestChamber.GetChamberDirty() );

		if ( saved )
		{
			window.OpenChamber( normal );
			Msg( "LINKED_WINDOW_FILE manual_open=%d\n", !window.m_modified );
		}
		if ( automatic )
		{
			g_pFullFileSystem->AddSearchPath( scratch, "GAME", PATH_ADD_TO_HEAD );
			window.OpenChamber( QString( "puzzles\\windowtest\\autosave.p2c" ) );
			g_pFullFileSystem->RemoveSearchPath( scratch, "GAME" );
			Msg( "LINKED_WINDOW_FILE recovered=%d restored=%d\n", window.m_modified &&
				g_TestChamber.GetChamberDirty(), info.m_strPuzzleFileName == "puzzles\\windowtest\\4294967297.p2c" );
		}
		window.ClearAutoSaveFlag();
		bool cleared = !window.m_checkAutoSave && !g_pFullFileSystem->FileExists( autosave.Get() ) &&
			!g_pFullFileSystem->FileExists( image.Get() ) && g_pFullFileSystem->FileExists( normal.Get() );
		window.CheckForAutoSave();
		Msg( "LINKED_WINDOW_FILE cleared=%d rearmed=%d\n", cleared, window.m_checkAutoSave );

		window.ExportFileToVMF();
		Msg( "LINKED_WINDOW_FILE vmf=%d preview_off=%d\n",
			HasSuffix( window.m_exportFile, "/maps/Example Test.vmf" ) &&
			g_pFullFileSystem->Size( window.m_exportFile.Get() ) > 0, !g_bIsDevPreview );
		WindowCompileProbe::Check( window, root );
		live = previous;
		PORTAL2_INSTALL_FOLDER = install;
		PORTAL2_MOD_FOLDER = mod;
		g_bIsDevPreview = previousPreview;
	}
}

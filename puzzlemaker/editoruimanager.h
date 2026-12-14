#pragma once
#include "itemVMFExport.h"

enum UI_TextFont_t
{
	UI_SMALL_FONT, UI_MEDIUM_FONT, UI_LARGE_FONT, UI_FIXED_SMALL_FONT,
	UI_FIXED_SMALL_FONT_ITALIC, UI_FIXED_TINY_FONT, UI_FIXED_MENU_FONT_BOLD,
	UI_FIXED_MEDIUM_FONT, UI_TEXT_FONT_COUNT
};
enum UI_MouseButtons { UI_MOUSE_LEFT, UI_MOUSE_RIGHT, UI_MOUSE_MID, UI_MOUSE_BUTTON_COUNT };
struct UI_MouseState_t { int m_nX, m_nY; bool m_Buttons[UI_MOUSE_BUTTON_COUNT]; };
enum ViewportBorderControls_t : int;
enum UITopMenus_t : int;
class QFont
{
public:
	QFont() = default;
	explicit QFont( unsigned long );
	QFont( const QFont & );
	unsigned long GetHandle() const;
	unsigned long m_FontHandle = 0;
};
struct TextRenderData_t
{
	wchar_t *text;
	int x, y;
	QColor color;
	UI_TextFont_t font;
};

class CEditorUIPanel;
class CEditorUIPushButton;
class CEditorUIDraggableButton;
class CEditorUILabel;
class CEditorUIPalette;
class CEditorUIMainMenu;
class CEditorUIToolbar;
class CEditorUIMenu;
class CEditorUISubMenu;
class CEditorUISubMenuItem;
class CEditorUIBudgetBar;
class CEditorUIConnectionView;
class CEditorUIBorderControls;
class CEditorUICheckBox;

class CEditorUIManager
{
public:
	CEditorUIManager();
	~CEditorUIManager();
	void Initialize( int width, int height );
	void Resize( int width, int height );
	void Update();
	void Render();
	void SetFocusPanel( CEditorUIPanel * );
	CEditorUIPanel *GetFocusPanel() const;
	void ShowPalette();
	void HidePalette();
	void GetMousePos( int &x, int &y );
	void UpdateMousePos( int x, int y );
	bool IsMouseOverUI() const;
	bool MouseMoveEvent( const UI_MouseState_t & );
	bool MousePressEvent( const UI_MouseState_t & );
	void MouseReleaseEvent( const UI_MouseState_t & );
	void GetViewportSize( int &width, int &height );
	QString GetItemErrorString( InvalidItemState_t state ) const;
	CEditorUIPanel *CreateUIPanel();
	CEditorUIPushButton *CreateUIPushButton();
	CEditorUIDraggableButton *CreateUIDraggableButton();
	void BeginConnectionView();
	void UpdateConnectionView( CEditorItemBase * );
	void EndConnectionView();
	void SetTBeamConnectionType( ConnectionType_t );
	void CommitTBeamConnection();
	void ShowTBeamConnectionMenu( CEditorItemBase *, CEditorItemBase * );
	bool IsAnyTopMenuVisible();
	bool IsTopMenuVisible( UITopMenus_t menu );
	void ShowTopMenu( UITopMenus_t menu );
	void HideTopMenus();
	void ShowContextMenu( CEditorItemBase *, bool );
	void DisableContextMenu();
	bool DisableMenus();
	CEditorUILabel *CreateLabel();
	CEditorUIPalette *GetPallete() const;
	CEditorUIMainMenu *GetMainMenu() const;
	CEditorUIToolbar *GetToolbar() const;
	CEditorUIBorderControls *GetBorderControls() const;
	ViewportBorderControls_t GetActiveBorderControl( int x, int y );
	void SetBorderAlphaScale( float );
	float GetBorderAlphaScale();
	bool IsOverLimits() const;
	const QFont &GetFont( UI_TextFont_t );
	void SetFont( UI_TextFont_t, const QFont & );
	void GetLocalizedString( const QString &, wchar_t **, bool );
	void AddText( wchar_t *, int, int, UI_TextFont_t, const QColor & );
	const QVector<TextRenderData_t> &GetTextData();

private:
	friend struct UIManagerProbe;
	CEditorUIManager( const CEditorUIManager & ) = delete;
	CEditorUIManager &operator=( const CEditorUIManager & ) = delete;
	bool UpdateMouse( const UI_MouseState_t & );
	void UpdateBorderAlphaScale();
	void SetUpItemPropertyContextMenuStrings();
	void ShowFileMenu();
	void ShowEditMenu();
	void ShowHelpMenu();
	void OpenTopMenu( UITopMenus_t, CEditorUISubMenu * );
	void AddHistoryItems( CEditorUISubMenu *, bool );
	CEditorUICheckBox *NewCheckBox();
	CEditorUISubMenu *CreateBackgroundSubMenu();
	CEditorUISubMenu *CreateSurfaceSubMenu();
	CEditorUISubMenu *CreateItemSubMenu( int, CEditorItemBase * );
	CEditorUISubMenuItem *CreateMenuItemForItemProperty( CEditorItemBase *, CEditorUISubMenu *, ItemPropertyType_t );
	CEditorUISubMenuItem *CreateConnectionsFlyOut( CEditorItemBase *, CEditorUISubMenu * );
	CEditorUISubMenuItem *CreateConnectionVisibilityFlyOut( CEditorItemBase *, CEditorUISubMenu * );

	QVector<CEditorUIMenu *> m_menus;
	CEditorUIMenu *m_context = nullptr;
	QString m_errors[INVALID_STATE_COUNT], m_properties[ITEM_PROPERTY_COUNT];
	void (*m_callbacks[ITEM_PROPERTY_COUNT])( CEditorUIPanel * ) = {};
	QVector<QString> *m_choices[ITEM_PROPERTY_COUNT] = {};
	QString m_visibility[CONNECTION_VISIBILITY_TYPE_COUNT];
	unsigned m_undo, m_redo, m_checked, m_unchecked, m_partial, m_checkMark, m_extrude, m_carve;
	UI_MouseState_t m_previous = {};
	int m_mouseX = 0, m_mouseY = 0;
	bool m_overUI = false, m_moved = false;
	QVector<CEditorUIPanel *> m_panels;
	CEditorUIPanel *m_focus = nullptr;
	QVector<CEditorUILabel *> m_labels;
	QVector<TextRenderData_t> m_textData;
	QFont m_fonts[UI_TEXT_FONT_COUNT] = {};
	CUtlMap<QString, QString> m_localized;
	CEditorUIMainMenu *m_mainMenu = nullptr;
	CEditorUIMenu *m_top[3] = {};
	CEditorUIPalette *m_palette = nullptr;
	CEditorUIConnectionView *m_connection = nullptr;
	CEditorUIBorderControls *m_border = nullptr;
	CEditorUIToolbar *m_toolbar = nullptr;
	float m_alpha = 0, m_fadeEnd = 0;
	bool m_fadingIn = false;
	ViewportViewState_t m_lastView = VIEW_READY;
	CEditorUIBudgetBar *m_budget = nullptr;
	int m_width = 0, m_height = 0;
	ConnectionType_t m_beamType = CONNECTION_STANDARD;
	bool m_pendingBeam = false;
	CEditorItemBase *m_sender = nullptr, *m_receiver = nullptr;
};
extern CEditorUIManager *g_pUIManager;
static_assert( sizeof( TextRenderData_t ) == 20 && sizeof( CEditorUIManager ) == 0x5b8, "Win32 UI manager" );

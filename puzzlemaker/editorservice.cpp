#include "editorclient.h"
#include "editorevents.h"
#include "editorprocess.h"
#include "vgui/IInput.h"

CQP2EditorMainWindow *CPuzzleMaker::GetMainWindow()
{
	static_assert( offsetof( CPuzzleMaker, m_visible ) == 4 &&
		offsetof( CPuzzleMaker, m_inputEnabled ) == 0x10 &&
		offsetof( CPuzzleMaker, m_window ) == 0x20 &&
		offsetof( CPuzzleMaker, m_events ) == 0x30 &&
		offsetof( CPuzzleMaker, m_cursorX ) == 0x90, "Win32 editor service offsets" );
	return m_window;
}

static bool Finished( QProcess *tool )
{
	return tool && tool->state() == QProcess::NotRunning;
}

static bool Running( QProcess *tool )
{
	return tool && tool->state() != QProcess::NotRunning;
}

bool CPuzzleMaker::UpdateQProcesses()
{
	// A callback deletes the completed wrapper and can start the next tool.
	// Visit the new slot in the same frame, then poll for pending work.
	if ( Finished( m_window->m_vbsp ) )
		m_window->CompileMapVis( m_window->m_vbsp->exitCode() );
	if ( Finished( m_window->m_vvis ) )
		m_window->CompileMapLight( m_window->m_vvis->exitCode() );
	if ( Finished( m_window->m_vrad ) )
		m_window->CopyToGameMaps( m_window->m_vrad->exitCode() );
	if ( Finished( m_window->m_publish ) )
		m_window->PublishToSteamFinished( m_window->m_publish->exitCode() );

	return Running( m_window->m_vbsp ) || Running( m_window->m_vvis ) ||
		Running( m_window->m_vrad ) || Running( m_window->m_publish );
}

void CPuzzleMaker::ProcessQtEventQueue()
{
	CUtlVector<IQEvent *> deferred;
	IQEvent *event;
	while ( m_events.PopItem( &event ) )
	{
		if ( event->IsReady() )
		{
			event->Process();
			// The Win32 queue releases the storage directly. Its two-slot
			// IQEvent interface has no virtual destructor.
			::operator delete( event );
		}
		else
			deferred.AddToTail( event );
	}
	// Keep the order of deferred events without polling them repeatedly.
	for ( int i = 0; i < deferred.Count(); ++i )
		m_events.PushItem( deferred[i] );
}

int CPuzzleMaker::GetKeyboardModifiers()
{
	int modifiers = Qt::NoModifier;
	if ( g_pVGuiInput->IsKeyDown( KEY_LSHIFT ) || g_pVGuiInput->IsKeyDown( KEY_RSHIFT ) )
		modifiers |= Qt::ShiftModifier;
	if ( g_pVGuiInput->IsKeyDown( KEY_LCONTROL ) || g_pVGuiInput->IsKeyDown( KEY_RCONTROL ) )
		modifiers |= Qt::ControlModifier;
	if ( g_pVGuiInput->IsKeyDown( KEY_LALT ) || g_pVGuiInput->IsKeyDown( KEY_RALT ) )
		modifiers |= Qt::AltModifier;
	return modifiers;
}

static int EditorKey( ButtonCode_t code )
{
	if ( code >= KEY_0 && code <= KEY_9 ) return Qt::Key_0 + ( code - KEY_0 );
	if ( code >= KEY_PAD_0 && code <= KEY_PAD_9 ) return Qt::Key_0 + ( code - KEY_PAD_0 );
	if ( code >= KEY_A && code <= KEY_Z ) return Qt::Key_A + ( code - KEY_A );
	if ( code >= KEY_F1 && code <= KEY_F12 ) return Qt::Key_F1 + ( code - KEY_F1 );

	switch ( code )
	{
	case KEY_PAD_DIVIDE:
	case KEY_SLASH: return Qt::Key_Slash;
	case KEY_PAD_MULTIPLY: return Qt::Key_Asterisk;
	case KEY_PAD_MINUS:
	case KEY_MINUS: return Qt::Key_Minus;
	case KEY_PAD_PLUS: return Qt::Key_Plus;
	case KEY_PAD_ENTER:
	case KEY_ENTER: return Qt::Key_Enter;
	case KEY_LBRACKET: return Qt::Key_BracketLeft;
	case KEY_RBRACKET: return Qt::Key_BracketRight;
	case KEY_SEMICOLON: return Qt::Key_Semicolon;
	case KEY_APOSTROPHE: return Qt::Key_Apostrophe;
	case KEY_BACKSLASH: return Qt::Key_Backslash;
	case KEY_EQUAL: return Qt::Key_Equal;
	case KEY_SPACE: return Qt::Key_Space;
	case KEY_BACKSPACE: return Qt::Key_Backspace;
	case KEY_TAB: return Qt::Key_Tab;
	case KEY_ESCAPE: return Qt::Key_Escape;
	case KEY_INSERT: return Qt::Key_Insert;
	case KEY_DELETE: return Qt::Key_Delete;
	case KEY_HOME: return Qt::Key_Home;
	case KEY_END: return Qt::Key_End;
	case KEY_PAGEUP: return Qt::Key_PageUp;
	case KEY_PAGEDOWN: return Qt::Key_PageDown;
	case KEY_BREAK: return Qt::Key_Pause;
	case KEY_LSHIFT:
	case KEY_RSHIFT: return Qt::Key_Shift;
	case KEY_LCONTROL:
	case KEY_RCONTROL: return Qt::Key_Control;
	case KEY_LALT:
	case KEY_RALT: return Qt::Key_Alt;
	case KEY_APP: return Qt::Key_Menu;
	case KEY_UP: return Qt::Key_Up;
	case KEY_DOWN: return Qt::Key_Down;
	case KEY_LEFT: return Qt::Key_Left;
	case KEY_RIGHT: return Qt::Key_Right;
	default: return 0;
	}
}

void CPuzzleMaker::QueueKeyEvent( int type, ButtonCode_t code )
{
	const int mapped = EditorKey( code );
	if ( !mapped ) return;
	const auto key = Qt::Key( mapped );
	const auto modifiers = Qt::KeyboardModifiers( GetKeyboardModifiers() );
	if ( type == QEvent::KeyPress && KeyBindings_GetKeyActionForKey( key, modifiers ) == KEYACTION_GAME_VIEW )
	{
		ClientCmd( m_visible ? "puzzlemaker_show 0" : "puzzlemaker_show 1" );
		return;
	}
	if ( m_inputEnabled )
		m_events.PushItem( new QKeyEvent( QEvent::Type( type ), key, modifiers, false ) );
}

void CPuzzleMaker::QueueMouseEvent( int type, ButtonCode_t code )
{
	if ( type != QEvent::MouseMove )
	{
		int x, y;
		g_pVGuiInput->GetCursorPos( x, y );
		// The client cursor callback queues a move before the button event.
		if ( x != m_cursorX || y != m_cursorY )
			OnCursorMoved( x, y );
	}

	Qt::MouseButtons button;
	switch ( code )
	{
	case BUTTON_CODE_NONE: button = Qt::NoButton; break;
	case MOUSE_LEFT: button = Qt::LeftButton; break;
	case MOUSE_MIDDLE: button = Qt::MiddleButton; break;
	case MOUSE_RIGHT: button = Qt::RightButton; break;
	default: return;
	}

	int down = Qt::NoButton;
	if ( g_pVGuiInput->IsMouseDown( MOUSE_LEFT ) ) down |= Qt::LeftButton;
	if ( g_pVGuiInput->IsMouseDown( MOUSE_MIDDLE ) ) down |= Qt::MiddleButton;
	if ( g_pVGuiInput->IsMouseDown( MOUSE_RIGHT ) ) down |= Qt::RightButton;
	const auto modifiers = Qt::KeyboardModifiers( GetKeyboardModifiers() );
	const QPoint position = { m_cursorX, m_cursorY };
	m_events.PushItem( new QMouseEvent( QEvent::Type( type ), position, button,
		Qt::MouseButtons( down ), modifiers ) );
}

void CPuzzleMaker::EnableInput( bool enabled )
{
	m_inputEnabled = enabled;
	m_events.PushItem( new QEvent( enabled ? QEvent::Enter : QEvent::Leave ) );
	if ( enabled ) SetMouseCursor( 0 );
}

void CPuzzleMaker::Shutdown()
{
	m_events.PushItem( new QEvent( QEvent::Close ) );
	ProcessQtEventQueue();
}

void CPuzzleMaker::OnKeyCodeTyped( ButtonCode_t code )
{
	QueueKeyEvent( QEvent::KeyPress, code );
}

void CPuzzleMaker::OnKeyCodeReleased( ButtonCode_t code )
{
	QueueKeyEvent( QEvent::KeyRelease, code );
}

void CPuzzleMaker::OnMousePressed( ButtonCode_t code )
{
	if ( m_inputEnabled ) QueueMouseEvent( QEvent::MousePress, code );
}

void CPuzzleMaker::OnMouseReleased( ButtonCode_t code )
{
	if ( !m_inputEnabled ) return;
	QueueMouseEvent( QEvent::MouseRelease, code );
	if ( code == MOUSE_RIGHT )
		m_events.PushItem( new QContextMenuEvent( Qt::KeyboardModifiers( GetKeyboardModifiers() ) ) );
}

void CPuzzleMaker::OnMouseDoublePressed( ButtonCode_t code )
{
	if ( m_inputEnabled ) QueueMouseEvent( QEvent::MouseDoubleClick, code );
}

void CPuzzleMaker::OnCursorMoved( int x, int y )
{
	if ( !m_inputEnabled || ( x == m_cursorX && y == m_cursorY ) ) return;
	m_cursorX = x;
	m_cursorY = y;
	QueueMouseEvent( QEvent::MouseMove, BUTTON_CODE_NONE );
}

void CPuzzleMaker::OnMouseWheeled( int delta )
{
	if ( !m_inputEnabled ) return;
	const QPoint position = { m_cursorX, m_cursorY };
	const auto modifiers = Qt::KeyboardModifiers( GetKeyboardModifiers() );
	// The Win32 editor uses eighths of a degree for each 15-degree detent.
	m_events.PushItem( new QWheelEvent( position, delta * 120, modifiers ) );
}

// The original graphics scope saves and restores the global render state.
class CGLStateScope
{
public:
	CGLStateScope();
	~CGLStateScope();
};

void QEvent::Process()
{
	CGLStateScope scope;
	CQP2EditorMainWindow *window = g_PuzzleMaker.GetMainWindow();
	switch ( m_type )
	{
	case Enter: window->m_pViewport->enterEvent( this ); break;
	case Leave: window->m_pViewport->leaveEvent( this ); break;
	case Close: window->closeEvent( this ); break;
	case KeyPress: window->m_pViewport->keyPressEvent( static_cast<QKeyEvent *>( this ) ); break;
	case KeyRelease: window->m_pViewport->keyReleaseEvent( static_cast<QKeyEvent *>( this ) ); break;
	case MousePress: window->m_pViewport->mousePressEvent( static_cast<QMouseEvent *>( this ) ); break;
	case MouseRelease: window->m_pViewport->mouseReleaseEvent( static_cast<QMouseEvent *>( this ) ); break;
	case MouseDoubleClick: window->m_pViewport->mouseDoubleClickEvent( static_cast<QMouseEvent *>( this ) ); break;
	case MouseMove: window->m_pViewport->mouseMoveEvent( static_cast<QMouseEvent *>( this ) ); break;
	case Wheel: window->m_pViewport->wheelEvent( static_cast<QWheelEvent *>( this ) ); break;
	case ContextMenu: window->m_pViewport->contextMenuEvent( static_cast<QContextMenuEvent *>( this ) ); break;
	default: break;
	}
}

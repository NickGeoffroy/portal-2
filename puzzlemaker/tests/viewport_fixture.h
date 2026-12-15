#pragma once
#include <stdlib.h>

// Headless fixtures without the live constructor have no owned resources.
#ifndef PUZZLEMAKER_TEST_VIEWPORT_LIFETIME
CQP2EditorViewport::~CQP2EditorViewport() = default;
#endif

// Standalone probes have no game or graphics backend. Fail on unexpected virtual calls.
__declspec(noreturn) static void UnexpectedViewportCall() { abort(); }

void CQP2EditorViewport::initializeGL() { UnexpectedViewportCall(); }
void CQP2EditorViewport::resizeGL( int, int ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::paintGL() { UnexpectedViewportCall(); }
bool CQP2EditorViewport::event( QEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::enterEvent( QEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::leaveEvent( QEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::mousePressEvent( QMouseEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::mouseDoubleClickEvent( QMouseEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::mouseMoveEvent( QMouseEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::mouseReleaseEvent( QMouseEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::wheelEvent( QWheelEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::keyPressEvent( QKeyEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::keyReleaseEvent( QKeyEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::MousePressLMB( QMouseEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::MouseReleaseLMB( QMouseEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::MousePressMMB( QMouseEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::MouseReleaseMMB( QMouseEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::MousePressRMB( QMouseEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::MouseReleaseRMB( QMouseEvent * ) { UnexpectedViewportCall(); }
void CQP2EditorViewport::contextMenuEvent( QContextMenuEvent * ) { UnexpectedViewportCall(); }

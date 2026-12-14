#pragma once
#include "../itemVMFExport.h"
#include <stdio.h>
#include <stdlib.h>

// The item comparison exercises real renderables. The other fixtures
// only need storage for the two embedded icons.
#ifndef TEST_ITEM_RENDERABLES
CBaseRenderable::CBaseRenderable() = default;
CBaseRenderable::~CBaseRenderable() = default;
#endif

// Include once per test executable to share the same base item implementation.
// Supply the inherited methods without linking the editor UI or renderer.
// Any unexpected calls into those services should fail the comparison.
CEditorItemBase::CEditorItemBase() : m_ID( 0 ), m_ivUp( 0, 0, 1 ), m_ivForward( 1, 0, 0 ) {}
CEditorItemBase::~CEditorItemBase() = default;
void CEditorItemBase::Copy( const CEditorItemBase *from ) { puts( "base copy" ); CopyItemData( from ); }
void CEditorItemBase::SetGroupValidPos( const IntVector3D &, const IntVector3D & ) { abort(); }
void CEditorItemBase::SetValidPos( const IntVector3D &v, const IntVector3D &n )
{
	printf( "position %u %d %d %d %d %d %d\n", GetID(), v.x(), v.y(), v.z(), n.x(), n.y(), n.z() );
}
HandleType_t CEditorItemBase::GetHandleType() const { abort(); return {}; }
void CEditorItemBase::MarkAsDeleted( bool deleted ) { printf( "delete %d\n", deleted ); }
QColor CEditorItemBase::GetRenderColor() const { return QColor{ 0x12345678 }; }
void CEditorItemBase::AddInput( CEditorItemConnection *c, bool notify ) { printf( "input %d %d\n", c->GetType(), notify ); }
void CEditorItemBase::RemoveInput( CEditorItemConnection *c ) { printf( "remove %d\n", c->GetType() ); }
void CEditorItemBase::AddOutput( CEditorItemConnection * ) { puts( "output" ); }
void CEditorItemBase::RemoveOutput( CEditorItemConnection *c ) { printf( "remove output %d\n", c->GetType() ); }
void CEditorItemBase::Validate() { puts( "validate" ); }
void CEditorItemBase::OnDeleted() { puts( "deleted" ); }
void CEditorItemBase::OnUnDeleted() { puts( "undelete" ); }
void CEditorItemBase::OnUpdate() { puts( "update" ); }
void CEditorItemBase::OnWorldChanged() { puts( "world" ); }
void CEditorItemBase::OnMoveStart() { puts( "move start" ); }
void CEditorItemBase::OnMoved( const IntVector3D &, const QVector3D &, const IntVector3D &,
	const IntVector3D &, const QVector3D &, const IntVector3D & ) { puts( "moved" ); }
void CEditorItemBase::OnMoveEnd() { puts( "move end" ); }
void CEditorItemBase::RenderIcons() { puts( "icons" ); }
void CEditorItemBase::Export( ExportLimitData_t &, QString *out ) { printf( "base export %d\n", out != nullptr ); }
void CEditorItemBase::SaveExtraData( CKeyValues * ) const { puts( "save" ); }
void CEditorItemBase::LoadExtraData( CKeyValues * ) { puts( "load" ); }
bool CEditorItemBase::CanSurfaceChangePortalability() const { abort(); return false; }
void CEditorItemBase::ExportOverlays( ExportLimitData_t &, QString * ) { abort(); }
void CEditorItemBase::SetAnimation( AnimationSequence_t a ) { printf( "play %d\n", a ); }
void CEditorItemBase::QueueNextAnimation( AnimationSequence_t ) { abort(); }
void CEditorItemBase::QueueAnimation( AnimationSequence_t a ) { printf( "queue %d\n", a ); }
void CEditorItemBase::ConnectItemToConnectionPoint( CEditorItemBase *, int a, int b )
{
	printf( "point %u %d %d\n", GetID(), a, b );
}
void CEditorItemBase::SetConfig( int config ) { printf( "config %d\n", config ); }
void CEditorItemBase::RenderOpaque() { puts( "opaque" ); }
void CEditorItemBase::RenderCollision( bool ) { abort(); }
void CEditorItemBase::RenderEmbeddingVoxels() { abort(); }
void CEditorItemBase::CopyItemData( const CEditorItemBase *from )
{
	m_ivVoxelPos = from->GetVoxelPos();
	m_ivAng = from->GetAngles();
	puts( "copy" );
}
void CEditorItemBase::CheckValidStartingState() { abort(); }
void CEditorItemBase::RecomputeCollisionVoxels() { puts( "collision" ); }
void CEditorItemBase::RecomputeConnectionPoints() { puts( "points" ); }

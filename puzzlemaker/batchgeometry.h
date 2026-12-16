#pragma once
#include "itemVMFExport.h"

// The viewport and barrier renderer both populate these Win32 lists.
class CBatchGeometry
{
	friend class BatchGeometryProbe;
protected:
	CBatchGeometry();
	~CBatchGeometry() = default;
	void SetTextureCount( int count );
	void SubmitPlain( int texture, int primitive, int corners );
	struct Geometry_t
	{
		QVector3D positions[4];
		float uv[4][2];
		QColor colors[5];
	};
	static_assert( sizeof( Geometry_t ) == 100, "Unexpected batch record layout" );
	virtual void Submit( int texture ) = 0;
	QVector<QVector<Geometry_t>> lists;
	int vertsPerItem;
public:
	void AddQuad( const QVector3D (&v)[4], QColor a, QColor b, const float ( *uv )[2] = nullptr, int texture = 0 )
	{
		const QColor colors[] = { a, b, b, a, a };
		AddQuad( v, colors, uv, texture );
	}
	void AddQuad( const QVector3D (&v)[4], const QColor (&colors)[5], const float ( *uv )[2], int texture )
	{
		if ( !lists.IsValidIndex( texture ) ) return;
		auto &list = lists[texture];
		if ( ( list.Count()+1 ) * vertsPerItem >= 32768 ) Submit( texture );
		auto &quad = list[list.AddToTail()];
		for ( int i = 0; i < 4; ++i )
		{
			quad.positions[i] = v[i];
			quad.colors[i] = colors[i];
			for ( int j = 0; j < 2; ++j ) quad.uv[i][j] = uv ? uv[i][j] : 0.f;
		}
		quad.colors[4] = colors[4];
	}
	void Draw()
	{
		for ( int i = 0; i < lists.Count(); ++i )
			if ( lists[i].Count() ) Submit( i );
		lists.RemoveAll();
	}
};

class CBatchGeometryQuadPrivate : public CBatchGeometry
{
	friend class CItemBarrierAnchor;
	friend class CEditorItemBase;
	friend class BatchGeometryProbe;
	friend class CQP2EditorViewport;
	friend class CBatchGeometrySubmitter<CBatchGeometryQuadPrivate>;
	CBatchGeometryQuadPrivate();
	void Submit( int ) override;
};
// The Win32 scene renderer passes the embedded batch at offset zero.
template <class T> class CBatchGeometrySubmitter
{
	T batch;
public:
	CBatchGeometrySubmitter() = default;
	CBatchGeometrySubmitter( const CBatchGeometrySubmitter & ) = delete;
	CBatchGeometrySubmitter &operator=( const CBatchGeometrySubmitter & ) = delete;
	~CBatchGeometrySubmitter() { batch.Draw(); }
	T *operator->() { return &batch; }
};
static_assert( sizeof( CBatchGeometrySubmitter<CBatchGeometryQuadPrivate> ) == 28, "Win32 outline batch" );

class CBatchGeometrySurfaceTexturePrivate : public CBatchGeometry
{
	friend class CItemBarrierAnchor;
	friend class CEditorItemBase;
	friend class BatchGeometryProbe;
	friend class CBatchGeometrySubmitter<CBatchGeometrySurfaceTexturePrivate>;
	CBatchGeometrySurfaceTexturePrivate();
	void Submit( int ) override;
};
static_assert( sizeof( CBatchGeometrySubmitter<CBatchGeometrySurfaceTexturePrivate> ) == 28, "Win32 surface batch" );

class CBatchGeometryTrianglePrivate : public CBatchGeometry
{
	friend class BatchGeometryProbe;
	friend class CEditorItemBase;
	friend class CBatchGeometrySubmitter<CBatchGeometryTrianglePrivate>;
	CBatchGeometryTrianglePrivate();
	void Submit( int ) override;
public:
	void AddTriangle( const QVector3D &a, const QVector3D &b, const QVector3D &c, QColor color )
	{
		auto &list = lists[0];
		if ( ( list.Count()+1 ) * vertsPerItem >= 32768 ) Submit( 0 );
		auto &triangle = list[list.AddToTail()];
		triangle.positions[0] = a;
		triangle.positions[1] = b;
		triangle.positions[2] = c;
		for ( auto &tint : triangle.colors ) tint = color;
	}
};
static_assert( sizeof( CBatchGeometry ) == 28, "Unexpected Win32 batch layout" );

#include "mdllib_common.h"
#include "studio.h"
#include "optimize.h"
#include <limits.h>

namespace
{

class CModelBufferView
{
public:
	explicit CModelBufferView( const CUtlBuffer &buffer )
		: m_pData( NULL ), m_size( 0 )
	{
		const int start = buffer.TellGet();
		const int end = buffer.TellPut();
		if ( buffer.Base() && start >= 0 && start <= end )
		{
			m_pData = static_cast<const byte *>( buffer.Base() ) + start;
			m_size = end - start;
		}
	}

	template <class T>
	const T *Array( int offset, int count ) const
	{
		if ( !m_pData || offset < 0 || offset > m_size || count < 0 ||
			static_cast<size_t>( count ) > ( m_size - offset ) / sizeof( T ) )
			return NULL;

		return reinterpret_cast<const T *>( m_pData + offset );
	}

	template <class T>
	const T *RelativeArray( const void *pParent, int offset, int count ) const
	{
		const int parentOffset = static_cast<const byte *>( pParent ) - m_pData;
		if ( offset < 0 || offset > m_size - parentOffset )
			return NULL;

		return Array<T>( parentOffset + offset, count );
	}

private:
	const byte *m_pData;
	int m_size;
};

bool AppendStripGroupIndices( const CModelBufferView &vtx, const OptimizedModel::StripGroupHeader_t &group,
	const mstudiomesh_t &mesh, CUtlVector<unsigned int> &indices )
{
	using namespace OptimizedModel;
	const Vertex_t *pVertices = vtx.RelativeArray<Vertex_t>( &group, group.vertOffset, group.numVerts );
	const unsigned short *pIndices = vtx.RelativeArray<unsigned short>( &group, group.indexOffset, group.numIndices );
	const StripHeader_t *pStrips = vtx.RelativeArray<StripHeader_t>( &group, group.stripOffset, group.numStrips );
	if ( !pVertices || !pIndices || !pStrips || mesh.vertexoffset < 0 || mesh.numvertices < 0 )
		return false;

	for ( int i = 0; i < group.numStrips; ++i )
	{
		const StripHeader_t &strip = pStrips[i];
		if ( strip.indexOffset < 0 || strip.indexOffset > group.numIndices ||
			strip.numIndices < 0 || strip.numIndices > group.numIndices - strip.indexOffset ||
			strip.numIndices > INT_MAX / static_cast<int>( sizeof( unsigned int ) ) - indices.Count() )
			return false;

		for ( int j = 0; j < strip.numIndices; ++j )
		{
			const unsigned int vertex = pIndices[strip.indexOffset + j];
			if ( vertex >= static_cast<unsigned int>( group.numVerts ) ||
				pVertices[vertex].origMeshVertID >= mesh.numvertices )
				return false;

			indices.AddToTail( static_cast<unsigned int>( mesh.vertexoffset ) + pVertices[vertex].origMeshVertID );
		}
	}
	return true;
}

bool AppendModelIndices( const CModelBufferView &mdl, const mstudiomodel_t &model,
	const CModelBufferView &vtx, const OptimizedModel::ModelHeader_t &optimizedModel, CUtlVector<unsigned int> &indices )
{
	using namespace OptimizedModel;
	if ( optimizedModel.numLODs < 1 )
		return false;

	const ModelLODHeader_t *pLOD = vtx.RelativeArray<ModelLODHeader_t>( &optimizedModel, optimizedModel.lodOffset, optimizedModel.numLODs );
	const mstudiomesh_t *pMeshes = mdl.RelativeArray<mstudiomesh_t>( &model, model.meshindex, model.nummeshes );
	if ( !pLOD || !pMeshes || pLOD->numMeshes != model.nummeshes )
		return false;

	const MeshHeader_t *pOptimizedMeshes = vtx.RelativeArray<MeshHeader_t>( pLOD, pLOD->meshOffset, pLOD->numMeshes );
	if ( !pOptimizedMeshes )
		return false;

	for ( int i = 0; i < pLOD->numMeshes; ++i )
	{
		const MeshHeader_t &mesh = pOptimizedMeshes[i];
		const StripGroupHeader_t *pGroups = vtx.RelativeArray<StripGroupHeader_t>( &mesh, mesh.stripGroupHeaderOffset, mesh.numStripGroups );
		if ( !pGroups )
			return false;

		for ( int j = 0; j < mesh.numStripGroups; ++j )
		{
			if ( !AppendStripGroupIndices( vtx, pGroups[j], pMeshes[i], indices ) )
				return false;
		}
	}
	return true;
}

void CopyMeshVertices( const mstudiovertex_t *pSource, int count, MdlLib::MdlVertex *pDestination )
{
	for ( int i = 0; i < count; ++i )
	{
		const mstudiovertex_t &source = pSource[i];
		MdlLib::MdlVertex &destination = pDestination[i];
		source.m_vecPosition.CopyToArray( destination.position );
		source.m_vecNormal.CopyToArray( destination.normal );
		destination.texcoord[0] = source.m_vecTexCoord.x;
		destination.texcoord[1] = source.m_vecTexCoord.y;
	}
}

bool ReadMeshVertices( const CModelBufferView &vvd, const vertexFileHeader_t &header,
	int vertexCount, CUtlVector<MdlLib::MdlVertex> &vertices )
{
	const int sourceCount = header.numLODVertexes[0];
	const mstudiovertex_t *pVertices = vvd.Array<mstudiovertex_t>( header.vertexDataStart, sourceCount );
	if ( !pVertices || vertexCount < 0 || vertexCount > sourceCount ||
		vertexCount > INT_MAX / static_cast<int>( sizeof( MdlLib::MdlVertex ) ) )
		return false;

	vertices.SetCount( vertexCount );
	if ( header.numFixups == 0 )
	{
		CopyMeshVertices( pVertices, vertexCount, vertices.Base() );
		return true;
	}

	const vertexFileFixup_t *pFixups = vvd.Array<vertexFileFixup_t>( header.fixupTableStart, header.numFixups );
	if ( !pFixups )
		return false;

	int written = 0;
	for ( int i = 0; i < header.numFixups; ++i )
	{
		const vertexFileFixup_t &fixup = pFixups[i];
		if ( fixup.sourceVertexID < 0 || fixup.sourceVertexID > sourceCount ||
			fixup.numVertexes < 0 || fixup.numVertexes > sourceCount - fixup.sourceVertexID )
			return false;

		const int count = MIN( fixup.numVertexes, vertexCount - written );
		if ( count > 0 )
			CopyMeshVertices( pVertices + fixup.sourceVertexID, count, vertices.Base() + written );
		written += count;
	}
	return written == vertexCount;
}

} // namespace

bool CMdlLib::ParseMdlMesh( CUtlBuffer &mdlBuffer, CUtlBuffer &vvdBuffer, CUtlBuffer &vtxBuffer, MdlLib::MdlMesh &mesh )
{
	using namespace OptimizedModel;
	const CModelBufferView mdl( mdlBuffer );
	const CModelBufferView vvd( vvdBuffer );
	const CModelBufferView vtx( vtxBuffer );
	const studiohdr_t *pMdl = mdl.Array<studiohdr_t>( 0, 1 );
	const vertexFileHeader_t *pVvd = vvd.Array<vertexFileHeader_t>( 0, 1 );
	const FileHeader_t *pVtx = vtx.Array<FileHeader_t>( 0, 1 );
	if ( !pMdl || !pVvd || !pVtx || pMdl->checksum != pVvd->checksum ||
		pMdl->checksum != pVtx->checkSum || pVvd->numLODs != 1 || pMdl->numbodyparts != pVtx->numBodyParts )
		return false;

	const mstudiobodyparts_t *pBodies = mdl.Array<mstudiobodyparts_t>( pMdl->bodypartindex, pMdl->numbodyparts );
	const BodyPartHeader_t *pOptimizedBodies = vtx.Array<BodyPartHeader_t>( pVtx->bodyPartOffset, pVtx->numBodyParts );
	if ( !pBodies || !pOptimizedBodies )
		return false;

	MdlLib::MdlMesh result;
	int vertexCount = 0;
	for ( int i = 0; i < pMdl->numbodyparts; ++i )
	{
		const mstudiobodyparts_t &body = pBodies[i];
		const BodyPartHeader_t &optimizedBody = pOptimizedBodies[i];
		const mstudiomodel_t *pModels = mdl.RelativeArray<mstudiomodel_t>( &body, body.modelindex, body.nummodels );
		const ModelHeader_t *pOptimizedModels = vtx.RelativeArray<ModelHeader_t>( &optimizedBody, optimizedBody.modelOffset, optimizedBody.numModels );
		if ( !pModels || !pOptimizedModels || body.nummodels != optimizedBody.numModels )
			return false;

		for ( int j = 0; j < body.nummodels; ++j )
		{
			if ( !AppendModelIndices( mdl, pModels[j], vtx, pOptimizedModels[j], result.ib ) )
				return false;

			// The Win32 interface reports the last model's vertex count.
			vertexCount = pModels[j].numvertices;
		}
	}

	if ( !ReadMeshVertices( vvd, *pVvd, vertexCount, result.vb ) )
		return false;

	for ( int i = 0; i < result.ib.Count(); ++i )
	{
		if ( result.ib[i] >= static_cast<unsigned int>( result.vb.Count() ) )
			return false;
	}

	mesh.checksum = pMdl->checksum;
	mesh.ib.Swap( result.ib );
	mesh.vb.Swap( result.vb );
	return true;
}

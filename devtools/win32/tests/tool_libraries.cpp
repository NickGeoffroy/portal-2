#include <stdio.h>
#include <string.h>
#include "resourcefile/resourcefile.h"
#include "vbsp2lib/vbspmathutil.h"

struct TestBlock
{
    uint32 value;
};
DEFINE_RESOURCE_BLOCK_TYPE(TestBlock, 'T', 'E', 'S', 'T')

static bool CheckResource()
{
    CResourceStream stream;
    ResourceFileHeader_t *header = Resource_AllocateHeader(&stream, 1);
    stream.Align(16);
    TestBlock *block = Resource_AllocateBlock<TestBlock>(&stream, header, 0);
    block->value = 123456;
    header->m_nSizeInBytes = stream.Tell();
    if ((uintp(block) & 15) || Resource_GetBlock<TestBlock>(header) != block)
        return false;

    // Both the block table and the data pointer must survive relocation.
    uint32 copy[64];
    if (header->m_nSizeInBytes > sizeof(copy)) return false;
    memcpy(copy, header, header->m_nSizeInBytes);
    block->value = 0;
    const ResourceFileHeader_t *moved = reinterpret_cast<const ResourceFileHeader_t *>(copy);
    const TestBlock *data = Resource_GetBlock<TestBlock>(moved);
    return data && data->value == 123456 &&
           Resource_IsBlockDefined(moved, ResourceBlockIdSelector_t<TestBlock>::RESOURCE_BLOCK_ID) &&
           !Resource_IsBlockDefined(moved, RESOURCE_BLOCK_ID_INVALID) &&
           !Resource_GetBlock(moved, RESOURCE_BLOCK_ID_INVALID);
}

static bool CheckGeometry()
{
    const Vector normal(1, 0, 0);
    CPlaneHash planes;
    int plane = planes.FindPlaneIndex(normal, 0);
    if (plane < 0 || planes.FindPlaneIndex(normal, 0) != plane ||
        planes.FindPlaneIndex(normal, 2) == plane)
        return false;
    Polygon_t quad, on, front, back;
    quad.m_Points.AddToTail(Vector(-1, -1, 0));
    quad.m_Points.AddToTail(Vector(-1,  1, 0));
    quad.m_Points.AddToTail(Vector( 1,  1, 0));
    quad.m_Points.AddToTail(Vector( 1, -1, 0));
    ChopPolygon(quad, normal, 0, &on, &front, &back);
    if (on.m_Points.Count() || front.m_Points.Count() != 4 || back.m_Points.Count() != 4)
        return false;
    CVertexHash vertices;
    for (int i = 0; i < 4; ++i)
    {
        if (front.m_Points[i].x < 0 || back.m_Points[i].x > 0) return false;
        vertices.FindVertexIndex(front.m_Points[i]);
        vertices.FindVertexIndex(back.m_Points[i]);
    }
    return vertices.GetVertices().Count() == 6 &&
           fabsf(ComputePolygonArea(front) - 2) < 0.001f &&
           fabsf(ComputePolygonArea(back) - 2) < 0.001f;
}

int main()
{
    MathLib_Init(2.2f, 2.2f, 0, 2);
    if (!CheckResource()) { puts("Resource relocation failed"); return 1; }
    if (!CheckGeometry()) { puts("BSP geometry failed"); return 2; }
    puts("Resource relocation, BSP clipping and vertex welding passed");
    return 0;
}

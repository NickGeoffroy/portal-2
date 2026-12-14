#include <windows.h>
#include <d3dx9.h>
#include <stdio.h>
#include <math.h>

int main()
{
    D3DXMATRIX a, b, identity;
    D3DXMatrixTranslation(&a, 2, -3, 5);
    float determinant = 0;
    if (!D3DXMatrixInverse(&b, &determinant, &a) || determinant != 1) return 1;
    D3DXMatrixMultiply(&identity, &a, &b);
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            if (fabs(identity.m[i][j] - (i == j ? 1.0f : 0.0f)) > 0.00001f) return 2;
    D3DXVECTOR3 input(1,2,3), output;
    D3DXVec3TransformCoord(&output, &input, &a);
    if (fabs(output.x - 3) > 0.00001 || fabs(output.y + 1) > 0.00001 || fabs(output.z - 8) > 0.00001) return 3;
    D3DXMatrixPerspectiveRH(&a, 2, 2, 1, 100);
    D3DXMatrixPerspectiveOffCenterRH(&b, -1, 1, -1, 1, 1, 100);
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            if (fabs(a.m[i][j] - b.m[i][j]) > 0.0001f) return 4;
    D3DXMatrixOrthoOffCenterRH(&a, -2, 2, -1, 1, 1, 100);
    D3DXMatrixTranspose(&b, &a);
    if (b._11 != 0.5f || b._22 != 1 || b._34 != a._43) return 5;
    D3DXVECTOR4 v(0,0,3,4), unit, transformed;
    D3DXVec4Normalize(&unit, &v);
    D3DXVec4Transform(&transformed, &unit, &identity);
    if (fabs(transformed.z - 0.6f) > 0.0001f || fabs(transformed.w - 0.8f) > 0.0001f) return 6;
    D3DXPLANE plane(2,0,0,-8), normal;
    D3DXPlaneNormalize(&normal, &plane);
    D3DXPlaneTransform(&plane, &normal, &identity);
    if (fabs(plane.a - 1) > 0.00001 || fabs(plane.d + 4) > 0.00001) return 7;

    const char shader[] = "float4 main(float4 c : COLOR0) : COLOR0 { return c; }";
    ID3DXBuffer *code = NULL, *errors = NULL;
    HRESULT result = D3DXCompileShader(shader, sizeof(shader)-1, NULL, NULL, "main", "ps_2_0",
                                      D3DXSHADER_AVOID_FLOW_CONTROL, &code, &errors, NULL);
    if (errors) errors->Release();
    if (FAILED(result) || !code || !code->GetBufferSize()) return 8;
    code->Release();
    puts("D3DX matrices, vectors, planes and pixel shader compilation passed");
    return 0;
}

#include "d3d9device.h"
#include <rpworld.h>

#include <string.h>

/* D3DX's matrix functions (D3DX's NuGet package), as d3d9device.h reaches d3d9.h */
#include <d3dx9math.h>

/* The numbers left in this file: D3DX matrices are 16-byte aligned, and 0.577350259 is 1 / sqrt(3), each component
   of a unit vector along the diagonal (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/dev/rwsdk/world/pipe/p2/d3d9/d3d9vertexshaderutils.c#1 $";

/* The matrices the D3D9 vertex shaders are given (the SDK's world/pipe/p2/d3d9/d3d9vertexshaderutils.c, rpworld.lib's
   d3d9vertexshaderutils.obj, which has the game's bytes). Android's driver is OpenGL, so only RenderWare's names carry
   over: function and global names are the SDK object's symbols, and the bodies come from the asm.

   Each matrix that RenderWare computes here is 16-byte aligned, as D3DXMATRIXA16 is for VC7. d3dx9math.h only aligns
   it for _MSC_VER >= 1300, so it's spelled out for VC6, which then gives every function that writes one, or keeps its
   address, an ebp frame, as the original has */

/* The identity, with RenderWare's flags in _14 and 1.0f in _44. 16-byte aligned: the SDK object and the exe have it
   at .rdata+0x60, after the RCS id's 0x53 bytes */
static const __declspec(align(16)) RwMatrix D3D9IdentityMatrix = {
    {1.0f, 0.0f, 0.0f}, rwMATRIXTYPEORTHONORMAL | rwMATRIXINTERNALIDENTITY,
    {0.0f, 1.0f, 0.0f}, 0,
    {0.0f, 0.0f, 1.0f}, 0,
    {0.0f, 0.0f, 0.0f}, 0x3f800000};

/* Statics that start as the identity, the file's .data (8d7390-8d7490) in the SDK object's order */
static __declspec(align(16)) D3DXMATRIX D3D9Transform = { /* the active world matrix as a D3D one */
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f};
static __declspec(align(16)) D3DXMATRIX D3D9InverseTransform = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f};
static __declspec(align(16)) D3DXMATRIX D3D9InverseNormalizedTransform = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f};
static __declspec(align(16)) D3DXMATRIX D3D9NormalizedTransform = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f};

/* Static, at the start of the file's .bss (c94c30), as in the SDK's d3d9vertexshaderutils.obj */
static __declspec(align(16)) D3DXMATRIX D3D9ViewProjTransform;

/* The active world matrix (NULL for the identity), and its inverse, normalized inverse and normalized forms, each NULL
   until it's needed */
static const RwMatrix *D3D9ActiveTransform = NULL;
static const void *D3D9ActiveInverseTransform = NULL;
static const void *D3D9ActiveInverseNormalizedTransform = NULL;
static const void *D3D9ActiveNormalizedTransform = NULL;

/* Gives a D3D matrix kept in an RwMatrix the last column D3D needs, over RenderWare's flags and padding */
#define D3D9MATRIXSETLASTCOLUMN(matrix)                                                                                \
    (matrix)._14 = 0.0f;                                                                                               \
    (matrix)._24 = 0.0f;                                                                                               \
    (matrix)._34 = 0.0f;                                                                                               \
    (matrix)._44 = 1.0f

/* The same for a transposed one */
#define D3D9MATRIXSETLASTROW(matrix)                                                                                   \
    (matrix)._41 = 0.0f;                                                                                               \
    (matrix)._42 = 0.0f;                                                                                               \
    (matrix)._43 = 0.0f;                                                                                               \
    (matrix)._44 = 1.0f

#define D3D9MATRIXISIDENTITY(matrix)                                                                                   \
    ((rwMatrixGetFlags(matrix) & rwMATRIXINTERNALIDENTITY) == rwMATRIXINTERNALIDENTITY)

#define D3D9MATRIXISORTHONORMAL(matrix) ((rwMatrixGetFlags(matrix) & rwMATRIXTYPEMASK) == rwMATRIXTYPEORTHONORMAL)

static void D3D9MatrixInvertOrthoNormalized(RwMatrix *dst, const RwMatrix *src);

void
_rwD3D9VSSetActiveWorldMatrix(const RwMatrix *worldMatrix)
{
    D3D9ActiveTransform = worldMatrix;

    if (worldMatrix != NULL)
    {
        D3D9Transform._11 = worldMatrix->right.x;
        D3D9Transform._12 = worldMatrix->right.y;
        D3D9Transform._13 = worldMatrix->right.z;

        D3D9Transform._21 = worldMatrix->up.x;
        D3D9Transform._22 = worldMatrix->up.y;
        D3D9Transform._23 = worldMatrix->up.z;

        D3D9Transform._31 = worldMatrix->at.x;
        D3D9Transform._32 = worldMatrix->at.y;
        D3D9Transform._33 = worldMatrix->at.z;

        D3D9Transform._41 = worldMatrix->pos.x;
        D3D9Transform._42 = worldMatrix->pos.y;
        D3D9Transform._43 = worldMatrix->pos.z;
    }

    D3D9ActiveInverseTransform = NULL;
    D3D9ActiveInverseNormalizedTransform = NULL;
    D3D9ActiveNormalizedTransform = NULL;
}

void
_rwD3D9VSGetComposedTransformMatrix(void *transformMatrix)
{
    if (_RwD3D9ActiveViewProjTransform == NULL)
    {
        D3DXMatrixMultiply(&D3D9ViewProjTransform, &_RwD3D9D3D9ViewTransform, &_RwD3D9D3D9ProjTransform);

        _RwD3D9ActiveViewProjTransform = &D3D9ViewProjTransform;
    }

    if (D3D9ActiveTransform != NULL)
    {
        D3DXMatrixMultiplyTranspose(transformMatrix, &D3D9Transform, _RwD3D9ActiveViewProjTransform);
    }
    else
    {
        D3DXMatrixTranspose(transformMatrix, _RwD3D9ActiveViewProjTransform);
    }
}

void
_rwD3D9VSGetWorldViewTransposedMatrix(void *worldViewMatrix)
{
    if (D3D9ActiveTransform != NULL)
    {
        D3DXMatrixMultiplyTranspose(worldViewMatrix, &D3D9Transform, &_RwD3D9D3D9ViewTransform);
    }
    else
    {
        D3DXMatrixTranspose(worldViewMatrix, &_RwD3D9D3D9ViewTransform);
    }
}

void
_rwD3D9VSGetWorldViewMatrix(void *worldViewMatrix)
{
    if (D3D9ActiveTransform != NULL)
    {
        RwMatrixMultiply(worldViewMatrix, D3D9ActiveTransform, (const RwMatrix *)&_RwD3D9D3D9ViewTransform);

        D3D9MATRIXSETLASTCOLUMN(*(D3DMATRIX *)worldViewMatrix);
    }
    else
    {
        memcpy(worldViewMatrix, &_RwD3D9D3D9ViewTransform, sizeof(D3DMATRIX));
    }
}

void
_rwD3D9VSGetInverseWorldMatrix(void *inverseWorldMatrix)
{
    if (D3D9ActiveInverseTransform == NULL)
    {
        if (D3D9ActiveTransform != NULL && !D3D9MATRIXISIDENTITY(D3D9ActiveTransform))
        {
            if (D3D9MATRIXISORTHONORMAL(D3D9ActiveTransform))
            {
                D3D9MatrixInvertOrthoNormalized((RwMatrix *)&D3D9InverseTransform, D3D9ActiveTransform);

                D3D9ActiveInverseTransform = &D3D9InverseTransform;
                D3D9ActiveInverseNormalizedTransform = D3D9ActiveInverseTransform;
            }
            else
            {
                RwMatrixInvert((RwMatrix *)&D3D9InverseTransform, D3D9ActiveTransform);

                D3D9MATRIXSETLASTCOLUMN(D3D9InverseTransform);

                D3D9ActiveInverseTransform = &D3D9InverseTransform;
            }
        }
        else
        {
            D3D9ActiveInverseNormalizedTransform = &D3D9IdentityMatrix;
            D3D9ActiveInverseTransform = &D3D9IdentityMatrix;
        }
    }

    memcpy(inverseWorldMatrix, D3D9ActiveInverseTransform, sizeof(D3DMATRIX));
}

static void
D3D9MatrixInvertOrthoNormalized(RwMatrix *dst, const RwMatrix *src)
{
    dst->pos.x = -RwV3dDotProduct(&src->pos, &src->right);
    dst->right.x = src->right.x;
    dst->up.x = src->right.y;
    dst->at.x = src->right.z;

    dst->pos.y = -RwV3dDotProduct(&src->pos, &src->up);
    dst->right.y = src->up.x;
    dst->up.y = src->up.y;
    dst->at.y = src->up.z;

    dst->pos.z = -RwV3dDotProduct(&src->pos, &src->at);
    dst->right.z = src->at.x;
    dst->up.z = src->at.y;
    dst->at.z = src->at.z;
}

void
_rwD3D9VSGetWorldMultiplyMatrix(RwMatrix *worldMultiplyMatrix, const RwMatrix *matrix)
{
    if (D3D9ActiveTransform != NULL)
    {
        RwMatrixMultiply(worldMultiplyMatrix, D3D9ActiveTransform, matrix);
    }
    else
    {
        memcpy(worldMultiplyMatrix, matrix, sizeof(RwMatrix));
    }
}

void
_rwD3D9VSGetWorldMultiplyTransposeMatrix(void *worldMultiplyMatrix, const RwMatrix *matrix)
{
    if (D3D9ActiveTransform != NULL && !D3D9MATRIXISIDENTITY(D3D9ActiveTransform))
    {
        RwMatrix tmpMatrix;

        RwMatrixMultiply(&tmpMatrix, D3D9ActiveTransform, matrix);

        D3DXMatrixTranspose(worldMultiplyMatrix, (const D3DXMATRIX *)&tmpMatrix);
    }
    else
    {
        D3DXMatrixTranspose(worldMultiplyMatrix, (const D3DXMATRIX *)matrix);
    }

    D3D9MATRIXSETLASTROW(*(D3DMATRIX *)worldMultiplyMatrix);
}

void
_rwD3D9VSGetWorldViewMultiplyTransposeMatrix(void *worldViewMultiplyMatrix, const RwMatrix *matrix)
{
    __declspec(align(16)) D3DXMATRIX worldViewMatrix;
    __declspec(align(16)) D3DXMATRIX tmpMatrix;

    if (D3D9ActiveTransform != NULL && !D3D9MATRIXISIDENTITY(D3D9ActiveTransform))
    {
        RwMatrixMultiply((RwMatrix *)&worldViewMatrix, D3D9ActiveTransform,
                         (const RwMatrix *)&_RwD3D9D3D9ViewTransform);

        RwMatrixMultiply((RwMatrix *)&tmpMatrix, (const RwMatrix *)&worldViewMatrix, matrix);

        D3D9MATRIXSETLASTCOLUMN(tmpMatrix);

        D3DXMatrixTranspose(worldViewMultiplyMatrix, &tmpMatrix);
    }
    else
    {
        RwMatrixMultiply((RwMatrix *)&tmpMatrix, (const RwMatrix *)&_RwD3D9D3D9ViewTransform, matrix);

        D3D9MATRIXSETLASTCOLUMN(tmpMatrix);

        D3DXMatrixTranspose(worldViewMultiplyMatrix, &tmpMatrix);
    }
}

void
_rwD3D9VSGetWorldNormalizedMultiplyTransposeMatrix(void *worldMultiplyMatrix, const RwMatrix *matrix)
{
    if (D3D9ActiveTransform != NULL && !D3D9MATRIXISIDENTITY(D3D9ActiveTransform))
    {
        RwMatrix tmpMatrix;

        if (D3D9MATRIXISORTHONORMAL(D3D9ActiveTransform))
        {
            RwMatrixMultiply(&tmpMatrix, D3D9ActiveTransform, matrix);
        }
        else
        {
            if (D3D9ActiveNormalizedTransform == NULL)
            {
                RwMatrixOrthoNormalize((RwMatrix *)&D3D9NormalizedTransform, D3D9ActiveTransform);

                D3D9MATRIXSETLASTCOLUMN(D3D9NormalizedTransform);

                D3D9ActiveNormalizedTransform = &D3D9NormalizedTransform;
            }

            RwMatrixMultiply(&tmpMatrix, D3D9ActiveNormalizedTransform, matrix);
        }

        D3DXMatrixTranspose(worldMultiplyMatrix, (const D3DXMATRIX *)&tmpMatrix);
    }
    else
    {
        D3DXMatrixTranspose(worldMultiplyMatrix, (const D3DXMATRIX *)matrix);
    }

    D3D9MATRIXSETLASTROW(*(D3DMATRIX *)worldMultiplyMatrix);
}

void
_rwD3D9VSGetWorldNormalizedViewMultiplyTransposeMatrix(void *worldViewMultiplyMatrix, const RwMatrix *matrix)
{
    __declspec(align(16)) D3DXMATRIX tmpMatrix;

    if (D3D9ActiveTransform != NULL && !D3D9MATRIXISIDENTITY(D3D9ActiveTransform))
    {
        __declspec(align(16)) D3DXMATRIX worldViewMatrix;

        if (D3D9MATRIXISORTHONORMAL(D3D9ActiveTransform))
        {
            RwMatrixMultiply((RwMatrix *)&worldViewMatrix, D3D9ActiveTransform,
                             (const RwMatrix *)&_RwD3D9D3D9ViewTransform);
        }
        else
        {
            if (D3D9ActiveNormalizedTransform == NULL)
            {
                RwMatrixOrthoNormalize((RwMatrix *)&D3D9NormalizedTransform, D3D9ActiveTransform);

                D3D9MATRIXSETLASTCOLUMN(D3D9NormalizedTransform);

                D3D9ActiveNormalizedTransform = &D3D9NormalizedTransform;
            }

            RwMatrixMultiply((RwMatrix *)&worldViewMatrix, D3D9ActiveNormalizedTransform,
                             (const RwMatrix *)&_RwD3D9D3D9ViewTransform);
        }

        RwMatrixMultiply((RwMatrix *)&tmpMatrix, (const RwMatrix *)&worldViewMatrix, matrix);

        D3D9MATRIXSETLASTCOLUMN(tmpMatrix);

        D3DXMatrixTranspose(worldViewMultiplyMatrix, &tmpMatrix);
    }
    else
    {
        RwMatrixMultiply((RwMatrix *)&tmpMatrix, (const RwMatrix *)&_RwD3D9D3D9ViewTransform, matrix);

        D3D9MATRIXSETLASTCOLUMN(tmpMatrix);

        D3DXMatrixTranspose(worldViewMultiplyMatrix, &tmpMatrix);
    }
}

void
_rwD3D9VSGetWorldNormalizedTransposeMatrix(void *worldMatrix)
{
    if (D3D9ActiveTransform != NULL && !D3D9MATRIXISIDENTITY(D3D9ActiveTransform))
    {
        if (D3D9MATRIXISORTHONORMAL(D3D9ActiveTransform))
        {
            D3DXMatrixTranspose(worldMatrix, &D3D9Transform);
        }
        else
        {
            if (D3D9ActiveNormalizedTransform == NULL)
            {
                RwMatrixOrthoNormalize((RwMatrix *)&D3D9NormalizedTransform, D3D9ActiveTransform);

                D3D9MATRIXSETLASTCOLUMN(D3D9NormalizedTransform);

                D3D9ActiveNormalizedTransform = &D3D9NormalizedTransform;
            }

            D3DXMatrixTranspose(worldMatrix, D3D9ActiveNormalizedTransform);
        }
    }
    else
    {
        memcpy(worldMatrix, &D3D9IdentityMatrix, sizeof(D3DMATRIX));

        D3D9MATRIXSETLASTCOLUMN(*(D3DMATRIX *)worldMatrix);
    }
}

void
_rwD3D9VSGetProjectionTransposedMatrix(void *projectionMatrix)
{
    D3DXMatrixTranspose(projectionMatrix, &_RwD3D9D3D9ProjTransform);
}

void
_rwD3D9VSGetNormalInLocalSpace(const RwV3d *normalWorldSpace, RwV3d *normalLocalSpace)
{
    if (D3D9ActiveInverseNormalizedTransform == NULL)
    {
        if (D3D9ActiveTransform != NULL && !D3D9MATRIXISIDENTITY(D3D9ActiveTransform))
        {
            if (D3D9MATRIXISORTHONORMAL(D3D9ActiveTransform))
            {
                if (D3D9ActiveInverseTransform == NULL)
                {
                    D3D9MatrixInvertOrthoNormalized((RwMatrix *)&D3D9InverseTransform, D3D9ActiveTransform);

                    D3D9ActiveInverseTransform = &D3D9InverseTransform;
                }

                D3D9ActiveInverseNormalizedTransform = D3D9ActiveInverseTransform;
            }
            else
            {
                if (D3D9ActiveInverseTransform == NULL)
                {
                    RwMatrixInvert((RwMatrix *)&D3D9InverseTransform, D3D9ActiveTransform);

                    D3D9MATRIXSETLASTCOLUMN(D3D9InverseTransform);

                    D3D9ActiveInverseTransform = &D3D9InverseTransform;
                }

                RwMatrixOrthoNormalize((RwMatrix *)&D3D9InverseNormalizedTransform, D3D9ActiveInverseTransform);

                D3D9MATRIXSETLASTCOLUMN(D3D9InverseNormalizedTransform);

                D3D9ActiveInverseNormalizedTransform = &D3D9InverseNormalizedTransform;
            }
        }
        else
        {
            D3D9ActiveInverseTransform = &D3D9IdentityMatrix;
            D3D9ActiveInverseNormalizedTransform = &D3D9IdentityMatrix;
        }
    }

    if (D3D9ActiveInverseNormalizedTransform != &D3D9IdentityMatrix)
    {
        D3DXVec3TransformNormal((D3DXVECTOR3 *)normalLocalSpace, (const D3DXVECTOR3 *)normalWorldSpace,
                                D3D9ActiveInverseNormalizedTransform);
    }
    else
    {
        /* Member by member: RwV3dAssign's structure copy gives VC6 other code */
        normalLocalSpace->x = normalWorldSpace->x;
        normalLocalSpace->y = normalWorldSpace->y;
        normalLocalSpace->z = normalWorldSpace->z;
    }
}

void
_rwD3D9VSGetPointInLocalSpace(const RwV3d *pointWorldSpace, RwV3d *pointLocalSpace)
{
    if (D3D9ActiveInverseTransform == NULL)
    {
        if (D3D9ActiveTransform != NULL && !D3D9MATRIXISIDENTITY(D3D9ActiveTransform))
        {
            if (D3D9MATRIXISORTHONORMAL(D3D9ActiveTransform))
            {
                D3D9MatrixInvertOrthoNormalized((RwMatrix *)&D3D9InverseTransform, D3D9ActiveTransform);

                D3D9ActiveInverseTransform = &D3D9InverseTransform;
            }
            else
            {
                RwMatrixInvert((RwMatrix *)&D3D9InverseTransform, D3D9ActiveTransform);

                D3D9MATRIXSETLASTCOLUMN(D3D9InverseTransform);

                D3D9ActiveInverseTransform = &D3D9InverseTransform;
            }
        }
        else
        {
            D3D9ActiveInverseTransform = &D3D9IdentityMatrix;
        }
    }

    if (D3D9ActiveInverseTransform != &D3D9IdentityMatrix)
    {
        D3DXVec3TransformCoord((D3DXVECTOR3 *)pointLocalSpace, (const D3DXVECTOR3 *)pointWorldSpace,
                               D3D9ActiveInverseTransform);
    }
    else
    {
        /* Member by member: RwV3dAssign's structure copy gives VC6 other code */
        pointLocalSpace->x = pointWorldSpace->x;
        pointLocalSpace->y = pointWorldSpace->y;
        pointLocalSpace->z = pointWorldSpace->z;
    }
}

void
_rwD3D9VSGetRadiusInLocalSpace(RwReal radiusWorldSpace, RwReal *radiusLocalSpace)
{
    if (D3D9ActiveTransform != NULL && !D3D9MATRIXISORTHONORMAL(D3D9ActiveTransform))
    {
        RwV3d vector;
        RwReal length, recip;

        if (D3D9ActiveInverseTransform == NULL)
        {
            RwMatrixInvert((RwMatrix *)&D3D9InverseTransform, D3D9ActiveTransform);

            D3D9MATRIXSETLASTCOLUMN(D3D9InverseTransform);

            D3D9ActiveInverseTransform = &D3D9InverseTransform;
        }

        /* 1/sqrt(3) each, a unit vector */
        vector.x = 0.577350259f; /* 1 / sqrt(3): a unit diagonal */
        vector.y = 0.577350259f;
        vector.z = 0.577350259f;

        D3DXVec3TransformNormal((D3DXVECTOR3 *)&vector, (const D3DXVECTOR3 *)&vector, D3D9ActiveInverseTransform);

        length = RwV3dDotProduct(&vector, &vector);

        rwInvSqrt(&recip, length);

        *radiusLocalSpace = radiusWorldSpace * recip;
    }
    else
    {
        *radiusLocalSpace = radiusWorldSpace;
    }
}

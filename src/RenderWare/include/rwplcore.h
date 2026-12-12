/* rwplcore.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RWPLCORE_H
#define RWPLCORE_H

#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* MSVC: these maths functions are called, as RenderWare's libraries were built calling them, not expanded as
   intrinsics */
#if defined(_MSC_VER)
#pragma function(acos, asin, cosh, fmod, pow, sinh, tanh)
#endif

/* the basic types */
typedef signed char RwInt8;
typedef unsigned char RwUInt8;
typedef short RwInt16;
typedef unsigned short RwUInt16;
typedef int RwInt32;
typedef unsigned int RwUInt32;
typedef float RwReal;
typedef RwInt32 RwBool;
typedef char RwChar;

/* the statement brackets RenderWare's multi-statement macros use */
#define MACRO_START do
#define MACRO_STOP while (0)

/* an enum's force-to-32-bits member's value */
#define RWFORCEENUMSIZEINT ((RwInt32)((~((RwUInt32)0)) >> 1))

/* the library's build number, after its version */
#define RWBUILDNUMBER 0xffff

#define RWPLUGINOFFSETCONST(_type, _base, _offset) ((const _type *)((const RwUInt8 *)(_base) + (_offset)))

/* strings are 8-bit: no wide forms */
#define RWSTRING(x) x
#define _RWSTRING(x) x

/* a parameter a callback doesn't use */
#define __RWUNUSED__

/* a vector's coordinate by its byte offset (an RpPlaneSector's type: 0, 4 or 8) */
#define GETCOORD(vect, y) (*(RwReal *)(((RwUInt8 *)(&((vect).x))) + (RwInt32)(y)))
#define SETCOORD(vect, y, value) (((GETCOORD(vect, y))) = (value))

/* the streams' libraries' versions */
#define rwLIBRARYVERSION34001 0x34001
#define rwLIBRARYVERSION36000 0x36000
#define rwLIBRARYVERSION36002 0x36002

/* devices' ids (RwEngineGetCurrentDevice's) */
#define rwDEVICE_NULL 4
#define rwDEVICE_D3D9 2

#define rwSTREAMSTACKSIZE 512
#define rwMATRIXALIGNMENT sizeof(RwUInt32)
#define rwCHUNKGROUPMAXNAME 32
#define rwCHUNKGROUPVERSION 0x01

/* a free list's flags */
#define rwFREELISTFLAG_STATIC 0x00000001
#define rwFREELISTFLAG_FREEBLOCKS 0x00000002

#define RwInt32MINVAL 0x80000000

/* the integer and fixed point conversions (truncating, as the original's x87 forms are) */
#define RwInt32FromRealMacro(x) ((RwInt32)(x))
#define RwFastRealToUInt32(_rin) ((RwUInt32)RwInt32FromRealMacro(_rin))
#define RwFixedToInt(a) ((a) >> 16)
#define RwIntToFixed(a) ((a) << 16)
#define RwRealToFixed(a) (RwInt32FromRealMacro((a) * 65536.0f))
#define RwFixedToReal(a) ((RwReal)(((RwReal)(a)) * ((RwReal)(1.0f / 65536.0f))))

/* data streamed in RenderWare's own byte order, which is PC's: nothing to convert */
#define RwMemLittleEndian16(mem, size) (mem)
#define RwMemLittleEndian32(mem, size) (mem)
#define RwMemNative16(mem, size) (mem)
#define RwMemNative32(mem, size) (mem)
#define RwMemRealToFloat32(mem, size) (mem)
#define RwMemFloat32ToReal(mem, size) (mem)

/* memory hints: the duration in the low bits, the flags above it, a module id in the rest */
#define RwMemoryHintGetDuration(h) ((h) & rwMEMHINTDUR_MASK)
#define RwMemoryHintGetFlags(h) ((h) & rwMEMHINTFLAG_MASK)
#define RwMemoryHintGetChunkID(h) ((h) & 0x0000ffff)

/* maths */
/* acos(x), fdlibm's single precision form */
#define RwIEEEACosfMacro(result, x) \
    { \
        int hx, ix; \
        float z, q, p, df, s, r, c, w; \
\
        _RW_GET_FLOAT_WORD(hx, x); \
        ix = hx & 0x7fffffff; \
        if (ix >= 0x3f800000) \
        { \
            (result) = (hx > 0) ? ((float)0) : (_RW_pi + ((float)2.0) * _RW_pio2_lo); \
        } \
        else if (ix < 0x3f000000) \
        { \
            if (ix <= 0x23000000) \
            { \
                (result) = _RW_pio2_hi + _RW_pio2_lo; \
            } \
            else \
            { \
                z = (x) * (x); \
                p = z * (_RW_pS0 + z * (_RW_pS1 + z * (_RW_pS2 + z * (_RW_pS3 + z * (_RW_pS4 + z * _RW_pS5))))); \
                q = _RW_one + z * (_RW_qS1 + z * (_RW_qS2 + z * (_RW_qS3 + z * _RW_qS4))); \
                r = p / q; \
                (result) = _RW_pio2_hi - ((x) - (_RW_pio2_lo - (x) * r)); \
            } \
        } \
        else if (hx < 0) \
        { \
            z = (_RW_one + (x)) * ((float)0.5); \
            p = z * (_RW_pS0 + z * (_RW_pS1 + z * (_RW_pS2 + z * (_RW_pS3 + z * (_RW_pS4 + z * _RW_pS5))))); \
            q = _RW_one + z * (_RW_qS1 + z * (_RW_qS2 + z * (_RW_qS3 + z * _RW_qS4))); \
            s = _rwSqrt(z); \
            r = p / q; \
            w = r * s - _RW_pio2_lo; \
            (result) = _RW_pi - ((float)2.0) * (s + w); \
        } \
        else \
        { \
            int idf; \
\
            z = (_RW_one - (x)) * ((float)0.5); \
            s = _rwSqrt(z); \
            df = s; \
            _RW_GET_FLOAT_WORD(idf, df); \
            _RW_SET_FLOAT_WORD(df, idf & 0xfffff000); \
            c = (z - df * df) / (s + df); \
            p = z * (_RW_pS0 + z * (_RW_pS1 + z * (_RW_pS2 + z * (_RW_pS3 + z * (_RW_pS4 + z * _RW_pS5))))); \
            q = _RW_one + z * (_RW_qS1 + z * (_RW_qS2 + z * (_RW_qS3 + z * _RW_qS4))); \
            r = p / q; \
            w = r * s + c; \
            (result) = ((float)2.0) * (df + w); \
        } \
    }
#define RwRealMin2(a, b) (((a) <= (b)) ? (a) : (b))
#define RwRealMax2(a, b) (((a) >= (b)) ? (a) : (b))
#define RwRealMin3(a, b, c) RwRealMin2(a, RwRealMin2(b, c))
#define RwRealMax3(a, b, c) RwRealMax2(a, RwRealMax2(b, c))
#define rwPIOVER2 (rwPI / ((RwReal)2.0))
#define RwCos(_x) cos(_x)
#define RwSin(_x) sin(_x)
#define RwATan2(_x, _y) atan2(_x, _y)
/* square roots and their inverses through the core's tables (_rwSqrt, _rwInvSqrt: bavector.c) */
#define rwSqrtMacro(_root, _input) (*(_root) = _rwSqrt(_input))
#define rwInvSqrtMacro(_recip, _input) (*(_recip) = _rwInvSqrt(_input))
#define rwSqrtInvSqrtMacro(_root, _recip, _input) \
    MACRO_START \
    { \
        RwReal _tmp = (_input); \
        *(_root) = _rwSqrt(_tmp); \
        *(_recip) = _rwInvSqrt(_tmp); \
    } \
    MACRO_STOP
#define rwSqrt(_root, _input) rwSqrtMacro(_root, _input)
#define rwInvSqrt(_recip, _input) rwInvSqrtMacro(_recip, _input)
#define rwSqrtInvSqrt(_root, _recip, _input) rwSqrtInvSqrtMacro(_root, _recip, _input)

/* the sine series' coefficients (_RW_S1 to _RW_S6, RwIEEESinfMacro's) */
#define _RW_S1 -1.6666667163e-01f
#define _RW_S2 8.3333337680e-03f
#define _RW_S3 -1.9841270114e-04f
#define _RW_S4 2.7557314297e-06f
#define _RW_S5 -2.5050759689e-08f
#define _RW_S6 1.5896910177e-10f

/* vectors */
#define RwV2dDotProductMacro(a, b) ((((a)->x) * ((b)->x)) + (((a)->y) * ((b)->y)))
#define RwV2dScaleMacro(o, i, s) \
    MACRO_START \
    { \
        (o)->x = ((i)->x) * (s); \
        (o)->y = ((i)->y) * (s); \
    } \
    MACRO_STOP
#define RwV2dLengthMacro(_result, _vec) \
    MACRO_START \
    { \
        (_result) = RwV2dDotProductMacro(_vec, _vec); \
        rwSqrtMacro(&(_result), (_result)); \
    } \
    MACRO_STOP
#define RwV2dNormalizeMacro(_result, _out, _in) \
    MACRO_START \
    { \
        RwReal length2 = RwV2dDotProductMacro((_in), (_in)); \
        RwReal recip; \
        rwSqrtInvSqrtMacro(&(_result), &recip, length2); \
        RwV2dScaleMacro((_out), (_in), recip); \
    } \
    MACRO_STOP
#define RwV3dAddMacro(o, a, b) \
    MACRO_START \
    { \
        (o)->x = (((a)->x) + ((b)->x)); \
        (o)->y = (((a)->y) + ((b)->y)); \
        (o)->z = (((a)->z) + ((b)->z)); \
    } \
    MACRO_STOP
#define RwV3dSubMacro(o, a, b) \
    MACRO_START \
    { \
        (o)->x = (((a)->x) - ((b)->x)); \
        (o)->y = (((a)->y) - ((b)->y)); \
        (o)->z = (((a)->z) - ((b)->z)); \
    } \
    MACRO_STOP
#define RwV3dNegateMacro(o, a) \
    MACRO_START \
    { \
        (o)->x = -(a)->x; \
        (o)->y = -(a)->y; \
        (o)->z = -(a)->z; \
    } \
    MACRO_STOP
#define RwV3dNegate(o, a) RwV3dNegateMacro(o, a)
#define RwV3dDotProductMacro(a, b) \
    ((((((((a)->x) * ((b)->x))) + ((((a)->y) * ((b)->y))))) + ((((a)->z) * ((b)->z)))))
#define RwV3dCrossProductMacro(o, a, b) RwV3dCrossProduct(o, a, b)
#define RwV3dLengthMacro(_result, _vec) \
    MACRO_START \
    { \
        (_result) = RwV3dDotProductMacro(_vec, _vec); \
        rwSqrtMacro(&(_result), (_result)); \
    } \
    MACRO_STOP
#define _rwV3dNormalizeMacro(_result, _out, _in) \
    MACRO_START \
    { \
        RwReal length2 = RwV3dDotProductMacro(_in, _in); \
        rwInvSqrtMacro(&(_result), length2); \
        RwV3dScaleMacro(_out, _in, _result); \
    } \
    MACRO_STOP
#define RwV3dNormalizeMacro(_result, _out, _in) \
    MACRO_START \
    { \
        RwReal length2 = RwV3dDotProductMacro((_in), (_in)); \
        RwReal recip; \
        rwSqrtInvSqrtMacro(&(_result), &recip, length2); \
        RwV3dScaleMacro((_out), (_in), recip); \
    } \
    MACRO_STOP

/* colours */
#define RwRGBARealAddMacro(o, a, b) RwRGBARealAdd(o, a, b)
#define RwRGBARealSubMacro(o, a, b) RwRGBARealSub(o, a, b)
#define RwRGBARealScaleMacro(o, a, scale) RwRGBARealScale(o, a, scale)
#define RwRGBARealFromRwRGBAMacro(o, i) RwRGBARealFromRwRGBA(o, i)
#define RwRGBAFromRwRGBARealMacro(o, i) \
    MACRO_START \
    { \
        RwInt32 quantize; \
        quantize = RwInt32FromRealMacro(((i)->red * (RwReal)255.0) + (RwReal)0.5); \
        (o)->red = (RwUInt8)quantize; \
        quantize = RwInt32FromRealMacro(((i)->green * (RwReal)255.0) + (RwReal)0.5); \
        (o)->green = (RwUInt8)quantize; \
        quantize = RwInt32FromRealMacro(((i)->blue * (RwReal)255.0) + (RwReal)0.5); \
        (o)->blue = (RwUInt8)quantize; \
        quantize = RwInt32FromRealMacro(((i)->alpha * (RwReal)255.0) + (RwReal)0.5); \
        (o)->alpha = (RwUInt8)quantize; \
    } \
    MACRO_STOP
#define RwRGBAFromRwRGBAReal(o, i) RwRGBAFromRwRGBARealMacro(o, i)
#define RwRGBAAssign(_target, _source) (*(_target) = *(_source))
#define RwSphereAssign(_target, _source) (*(_target) = *(_source))
#define RwSurfacePropertiesAssign(_target, _source) (*(_target) = *(_source))

/* matrices */
#define RwMatrixCopyMacro(_target, _source) (*(_target) = *(_source))
#define rwMatrixInitialize(m, t) rwMatrixSetFlags((m), (t))
#define rwMatrixIsNormal(_matrix, _epsilon) (_rwMatrixNormalError(_matrix) <= (_epsilon))
#define rwMatrixIsOrthogonal(_matrix, _epsilon) (_rwMatrixOrthogonalError(_matrix) <= (_epsilon))
#define rwMatrixIsOrthonormal(_matrix, _epsilon) \
    (rwMatrixIsNormal(_matrix, _epsilon) && rwMatrixIsOrthogonal(_matrix, _epsilon))
#define rwMatrixIsOrthonormalPositive(_matrix, _epsilon) \
    (rwMatrixIsOrthonormal(_matrix, _epsilon) && ((((RwReal)1) - (_epsilon)) <= _rwMatrixDeterminant(_matrix)))
/* the 2x2 determinants and the 3x3 inverse by cofactors (a zero determinant leaves the cofactors unscaled) */
#define rwMat01Det(_mAA) (_mAA)
#define rwMat02Det(_mAA, _mAB, _mBA, _mBB) ((_mAA) * rwMat01Det(_mBB) - (_mAB) * rwMat01Det(_mBA))
#define rwMat03Det(_mAA, _mAB, _mAC, _mBA, _mBB, _mBC, _mCA, _mCB, _mCC) \
    ((_mAA) * rwMat02Det(_mBB, _mBC, _mCB, _mCC) - (_mAB) * rwMat02Det(_mBA, _mBC, _mCA, _mCC) + \
     (_mAC) * rwMat02Det(_mBA, _mBB, _mCA, _mCB))
#define rwMat03Inv(_rAA, _rAB, _rAC, _rBA, _rBB, _rBC, _rCA, _rCB, _rCC, _mAA, _mAB, _mAC, _mBA, _mBB, _mBC, _mCA, \
                   _mCB, _mCC) \
    MACRO_START \
    { \
        (_rAA) = rwMat02Det(_mBB, _mBC, _mCB, _mCC); \
        (_rAB) = -rwMat02Det(_mAB, _mAC, _mCB, _mCC); \
        (_rAC) = rwMat02Det(_mAB, _mAC, _mBB, _mBC); \
        { \
            RwSplitBits determinant; \
            determinant.nReal = (_rAA) * (_mAA) + (_rAB) * (_mBA) + (_rAC) * (_mCA); \
            { \
                const RwReal normalize = (determinant.nInt != 0) ? (((RwReal)1) / determinant.nReal) : ((RwReal)1); \
                (_rAA) = normalize * (_rAA); \
                (_rAB) = normalize * (_rAB); \
                (_rAC) = normalize * (_rAC); \
                (_rBA) = normalize * -rwMat02Det(_mBA, _mBC, _mCA, _mCC); \
                (_rBB) = normalize * rwMat02Det(_mAA, _mAC, _mCA, _mCC); \
                (_rBC) = normalize * -rwMat02Det(_mAA, _mAC, _mBA, _mBC); \
                (_rCA) = normalize * rwMat02Det(_mBA, _mBB, _mCA, _mCB); \
                (_rCB) = normalize * -rwMat02Det(_mAA, _mAB, _mCA, _mCB); \
                (_rCC) = normalize * rwMat02Det(_mAA, _mAB, _mBA, _mBB); \
            } \
        } \
    } \
    MACRO_STOP

/* lists and objects */
#define rwLinkListEmpty(list) (((list)->link.next) == (&(list)->link))
#define rwLinkListGetLastLLLink(list) ((list)->link.prev)
#define rwLLLinkAttached(link) ((link)->next)
#define rwObjectCopy(d, s) \
    MACRO_START \
    { \
        ((RwObject *)(d))->type = ((const RwObject *)(s))->type; \
        ((RwObject *)(d))->subType = ((const RwObject *)(s))->subType; \
        ((RwObject *)(d))->flags = ((const RwObject *)(s))->flags; \
        ((RwObject *)(d))->privateFlags = ((const RwObject *)(s))->privateFlags; \
        ((RwObject *)(d))->parent = NULL; \
    } \
    MACRO_STOP
#define rwObjectGetFlags(o) (((const RwObject *)(o))->flags)

/* the render states and the 2D immediate mode: the device's functions */
#define RwRenderStateGetMacro(_state, _value) (RWSRCGLOBAL(dOpenDevice).fpRenderStateGet(_state, _value))
#define RwRenderStateSetMacro(_state, _value) (RWSRCGLOBAL(dOpenDevice).fpRenderStateSet(_state, _value))
#define RwRenderStateGet(_state, _value) RwRenderStateGetMacro(_state, _value)
#define RwRenderStateSet(_state, _value) RwRenderStateSetMacro(_state, _value)
#define RwIm2DGetNearScreenZMacro() (RWSRCGLOBAL(dOpenDevice).zBufferNear)
#define RwIm2DGetFarScreenZMacro() (RWSRCGLOBAL(dOpenDevice).zBufferFar)
#define RwIm2DRenderLineMacro(_vertices, _numVertices, _vert1, _vert2) \
    (RWSRCGLOBAL(dOpenDevice).fpIm2DRenderLine(_vertices, _numVertices, _vert1, _vert2))
#define RwIm2DRenderTriangleMacro(_vertices, _numVertices, _vert1, _vert2, _vert3) \
    (RWSRCGLOBAL(dOpenDevice).fpIm2DRenderTriangle(_vertices, _numVertices, _vert1, _vert2, _vert3))
#define RwIm2DRenderPrimitiveMacro(_primType, _vertices, _numVertices) \
    (RWSRCGLOBAL(dOpenDevice).fpIm2DRenderPrimitive(_primType, _vertices, _numVertices))
#define RwIm2DRenderIndexedPrimitiveMacro(_primType, _vertices, _numVertices, _indices, _numIndices) \
    (RWSRCGLOBAL(dOpenDevice).fpIm2DRenderIndexedPrimitive(_primType, _vertices, _numVertices, _indices, _numIndices))
#define RwIm2DGetNearScreenZ() RwIm2DGetNearScreenZMacro()
#define RwIm2DGetFarScreenZ() RwIm2DGetFarScreenZMacro()
#define RwIm2DRenderLine(_vertices, _numVertices, _vert1, _vert2) \
    RwIm2DRenderLineMacro(_vertices, _numVertices, _vert1, _vert2)
#define RwIm2DRenderTriangle(_vertices, _numVertices, _vert1, _vert2, _vert3) \
    RwIm2DRenderTriangleMacro(_vertices, _numVertices, _vert1, _vert2, _vert3)
#define RwIm2DRenderPrimitive(_primType, _vertices, _numVertices) \
    RwIm2DRenderPrimitiveMacro(_primType, _vertices, _numVertices)
#define RwIm2DRenderIndexedPrimitive(_primType, _vertices, _numVertices, _indices, _numIndices) \
    RwIm2DRenderIndexedPrimitiveMacro(_primType, _vertices, _numVertices, _indices, _numIndices)

/* the device's standard functions' index (RwGlobals' stdFunc): front-to-back render hints */
#define rwSTANDARDHINTRENDERF2B 22

/* the memory functions and the free lists' allocator, each with a hint (RwMemoryHintDuration, a flag and a module) */
#define RwMalloc(_s, _h) (RWSRCGLOBAL(memoryFuncs).rwmalloc((_s), (_h)))
#define RwFree(_p) (RWSRCGLOBAL(memoryFuncs).rwfree((_p)))
#define RwRealloc(_p, _s, _h) (RWSRCGLOBAL(memoryFuncs).rwrealloc((_p), (_s), (_h)))
#define RwCalloc(_n, _s, _h) (RWSRCGLOBAL(memoryFuncs).rwcalloc((_n), (_s), (_h)))
#define RwFreeListAlloc(_f, _h) (RWSRCGLOBAL(memoryAlloc)((_f), (_h)))
#define RwFreeListFree(_f, _p) (RWSRCGLOBAL(memoryFree)((_f), (_p)))

/* the library's build, which streamed chunks' headers carry */
#define rwLIBRARYBUILD RWBUILDNUMBER

/* the sine series' coefficients (RwSinMinusPiToPiMacro's) */
#define rwSIN_S1 _RW_S1
#define rwSIN_S2 _RW_S2
#define rwSIN_S3 _RW_S3
#define rwSIN_S4 _RW_S4
#define rwSIN_S5 _RW_S5
#define rwSIN_S6 _RW_S6

#define FALSE 0
#define MAKECHUNKID(vendorID, chunkID) ((((vendorID) & 0xFFFFFF) << 8) | ((chunkID) & 0xFF))
#define RWPLUGINOFFSET(_type, _base, _offset) ((_type *)((RwUInt8 *)(_base) + (_offset)))
#define RWRESOURCESGLOBAL(var) \
    (RWPLUGINOFFSET(rwResourcesGlobals, RwEngineInstance, resourcesModule.globalsOffset)->var)
#define RWRGBALONG(r, g, b, a) ((RwUInt32)(((a) << 24) | ((r) << 16) | ((g) << 8) | (b)))
#define RWSRCGLOBAL(variable) (((RwGlobals *)RwEngineInstance)->variable)
#define RwIm2DVertexSetRecipCameraZ(vert, recipz) ((vert)->rhw = (recipz))
#define RwIm2DVertexSetScreenX(vert, scrnx) ((vert)->x = (scrnx))
#define RwIm2DVertexSetScreenY(vert, scrny) ((vert)->y = (scrny))
#define RwIm2DVertexSetScreenZ(vert, scrnz) ((vert)->z = (scrnz))
#define RwMatrixCopy(_target, _source) (*(_target) = *(_source))
#define RwMatrixGetAt(matrix) (&(matrix)->at)
#define RwMatrixGetPos(matrix) (&(matrix)->pos)
#define RwMatrixGetRight(matrix) (&(matrix)->right)
#define RwMatrixGetUp(matrix) (&(matrix)->up)
#define RwMatrixSetIdentityMacro(m) \
    { \
        (m)->right.x = (m)->up.y = (m)->at.z = (RwReal)((1.0)); \
        (m)->right.y = (m)->right.z = (m)->up.x = (RwReal)((0.0)); \
        (m)->up.z = (m)->at.x = (m)->at.y = (RwReal)((0.0)); \
        (m)->pos.x = (m)->pos.y = (m)->pos.z = (RwReal)((0.0)); \
        rwMatrixSetFlags((m), rwMatrixGetFlags(m) | (rwMATRIXINTERNALIDENTITY | rwMATRIXTYPEORTHONORMAL)); \
    }
#define RwObjectGetType(o) (((const RwObject *)(o))->type)
#define RwRGBARealAdd(o, a, b) \
    ((o)->red = (((a)->red) + ((b)->red))), ((o)->green = (((a)->green) + ((b)->green))), \
        ((o)->blue = (((a)->blue) + ((b)->blue))), ((o)->alpha = (((a)->alpha) + ((b)->alpha)))
#define RwRGBARealFromRwRGBA(o, i) \
    ((o)->red = (((RwReal)((i)->red))) * ((RwReal)((1.0 / 255.0)))), \
        ((o)->green = (((RwReal)((i)->green))) * ((RwReal)((1.0 / 255.0)))), \
        ((o)->blue = (((RwReal)((i)->blue))) * ((RwReal)((1.0 / 255.0)))), \
        ((o)->alpha = (((RwReal)((i)->alpha))) * ((RwReal)((1.0 / 255.0))))
#define RwRGBARealScale(o, a, scale) \
    ((o)->red = ((a)->red) * (scale)), ((o)->green = ((a)->green) * (scale)), ((o)->blue = ((a)->blue) * (scale)), \
        ((o)->alpha = ((a)->alpha) * (scale))
#define RwRGBARealSub(o, a, b) \
    ((o)->red = (((a)->red) - ((b)->red))), ((o)->green = (((a)->green) - ((b)->green))), \
        ((o)->blue = (((a)->blue) - ((b)->blue))), ((o)->alpha = (((a)->alpha) - ((b)->alpha)))
#define RwResourcesUseResEntry(_ntry) \
    ((((_ntry)->link.next) ? (rwLinkListRemoveLLLink(&((_ntry)->link)), \
                              rwLinkListAddLLLink(RWRESOURCESGLOBAL(res.usedEntries), &((_ntry)->link))) \
                           : NULL), \
     (_ntry))
#define RwSinMinusPiToPiMacro(result, x) \
    { \
        const float z = (x) * (x); \
        const float v = z * (x); \
        const float r = (rwSIN_S2 + z * (rwSIN_S3 + z * (rwSIN_S4 + z * (rwSIN_S5 + z * rwSIN_S6)))); \
        (result) = (x) + v * (rwSIN_S1 + z * r); \
    }
#define RwStreamWriteChunkHeader(stream, type, size) \
    _rwStreamWriteVersionedChunkHeader(stream, type, size, rwLIBRARYCURRENTVERSION, rwLIBRARYBUILD)
#define RwV3dAdd(o, a, b) \
    { \
        (o)->x = (((a)->x) + ((b)->x)); \
        (o)->y = (((a)->y) + ((b)->y)); \
        (o)->z = (((a)->z) + ((b)->z)); \
    }
#define RwV3dCrossProduct(o, a, b) \
    { \
        (o)->x = (((a)->y) * ((b)->z)) - (((a)->z) * ((b)->y)); \
        (o)->y = (((a)->z) * ((b)->x)) - (((a)->x) * ((b)->z)); \
        (o)->z = (((a)->x) * ((b)->y)) - (((a)->y) * ((b)->x)); \
    }
#define RwV3dDotProduct(a, b) ((((((((a)->x) * ((b)->x))) + ((((a)->y) * ((b)->y))))) + ((((a)->z) * ((b)->z)))))
#define RwV3dIncrementScaled(o, a, s) RwV3dIncrementScaledMacro(o, a, s)
#define RwV3dIncrementScaledMacro(o, a, s) \
    { \
        (o)->x += (((a)->x) * ((s))); \
        (o)->y += (((a)->y) * ((s))); \
        (o)->z += (((a)->z) * ((s))); \
    }
#define RwV3dScale(o, a, s) \
    { \
        (o)->x = (((a)->x) * ((s))); \
        (o)->y = (((a)->y) * ((s))); \
        (o)->z = (((a)->z) * ((s))); \
    }
#define RwV3dScaleMacro(o, a, s) RwV3dScale(o, a, s)
#define RwV3dSub(o, a, b) \
    { \
        (o)->x = (((a)->x) - ((b)->x)); \
        (o)->y = (((a)->y) - ((b)->y)); \
        (o)->z = (((a)->z) - ((b)->z)); \
    }
#define TRUE !FALSE
#define _RW_GET_FLOAT_WORD(i, d) \
    do \
    { \
        _rwIEEEFloatShapeType gf_u; \
        gf_u.value = (d); \
        (i) = gf_u.word; \
    } while (0)
#define _RW_SET_FLOAT_WORD(d, i) \
    do \
    { \
        _rwIEEEFloatShapeType sf_u; \
        sf_u.word = (i); \
        (d) = sf_u.value; \
    } while (0)
#define _RW_one ((float)1.0000000000e+00)
#define _RW_pS0 ((float)1.6666667163e-01)
#define _RW_pS1 ((float)-3.2556581497e-01)
#define _RW_pS2 ((float)2.0121252537e-01)
#define _RW_pS3 ((float)-4.0055535734e-02)
#define _RW_pS4 ((float)7.9153501429e-04)
#define _RW_pS5 ((float)3.4793309169e-05)
#define _RW_pi ((float)3.1415925026e+00)
#define _RW_pio2_hi ((float)1.5707962513e+00)
#define _RW_pio2_lo ((float)7.5497894159e-08)
#define _RW_qS1 ((float)-2.4033949375e+00)
#define _RW_qS2 ((float)2.0209457874e+00)
#define _RW_qS3 ((float)-6.8828397989e-01)
#define _RW_qS4 ((float)7.7038154006e-02)
#define rwCHUNKHEADERSIZE (sizeof(RwUInt32) * 3)
#define rwLIBRARYBASEVERSION 0x34000
#define rwLIBRARYCURRENTVERSION 0x36003
#define rwLLLinkGetData(linkvar, type, entry) ((type *)(((RwUInt8 *)(linkvar)) - offsetof(type, entry)))
#define rwLLLinkGetNext(linkvar) ((linkvar)->next)
#define rwLLLinkInitialize(linkvar) ((linkvar)->prev = (RwLLLink *)NULL, (linkvar)->next = (RwLLLink *)NULL)
#define rwLinkListAddLLLink(list, linkvar) \
    (((linkvar)->next = (list)->link.next), ((linkvar)->prev = &(list)->link), \
     (((list)->link.next)->prev = (linkvar)), ((list)->link.next = (linkvar)))
#define rwLinkListGetFirstLLLink(list) ((list)->link.next)
#define rwLinkListGetTerminator(list) (&((list)->link))
#define rwLinkListInitialize(list) ((list)->link.next = ((RwLLLink *)(list)), (list)->link.prev = ((RwLLLink *)(list)))
#define rwLinkListRemoveLLLink(linkvar) \
    (((linkvar)->prev->next = (linkvar)->next), ((linkvar)->next->prev = (linkvar)->prev))
#define rwMAXTEXTURECOORDS 8
#define rwMatrixGetFlags(m) ((m)->flags)
#define rwMatrixSetFlags(m, flagsbit) ((m)->flags = (flagsbit))
#define rwMatrixTestFlags(m, flagsbit) ((m)->flags & (flagsbit))
#define rwObjectGetParent(object) (((const RwObject *)(object))->parent)
#define rwObjectGetPrivateFlags(c) (((const RwObject *)(c))->privateFlags)
#define rwObjectGetSubType(o) (((const RwObject *)(o))->subType)
#define rwObjectInitialize(o, t, s) \
    ((((RwObject *)(o))->type = (RwUInt8)(t)), (((RwObject *)(o))->subType = (RwUInt8)(s)), \
     (((RwObject *)(o))->flags = 0), (((RwObject *)(o))->privateFlags = 0), (((RwObject *)(o))->parent = NULL))
#define rwObjectSetFlags(o, f) (((RwObject *)(o))->flags = (RwUInt8)(f))
#define rwObjectSetParent(object, p) (((RwObject *)(object))->parent = (void *)(p))
#define rwObjectSetPrivateFlags(c, f) (((RwObject *)(c))->privateFlags = (RwUInt8)(f))
#define rwObjectTestFlags(o, f) (((const RwObject *)(o))->flags & (RwUInt8)(f))
#define rwObjectTestPrivateFlags(c, flag) (((const RwObject *)(c))->privateFlags & (flag))
#define rwPI ((RwReal)(3.1415926535f))
#define rwSECTORATOMIC -1
#define rwSECTORBUILD -2
#define rwSTANDARDCAMERABEGINUPDATE 1
#define rwSTANDARDCAMERACLEAR 21
#define rwSTANDARDCAMERAENDUPDATE 10
#define rwSTANDARDIMAGEFINDRASTERFORMAT 9
#define rwSTANDARDIMAGEGETRASTER 6
#define rwSTANDARDNATIVETEXTUREGETSIZE 25
#define rwSTANDARDNATIVETEXTUREREAD 26
#define rwSTANDARDNATIVETEXTUREWRITE 27
#define rwSTANDARDPIXELTORGB 3
#define rwSTANDARDRASTERCLEAR 14
#define rwSTANDARDRASTERCLEARRECT 13
#define rwSTANDARDRASTERCREATE 4
#define rwSTANDARDRASTERDESTROY 5
#define rwSTANDARDRASTERGETMIPLEVELS 28
#define rwSTANDARDRASTERLOCK 15
#define rwSTANDARDRASTERLOCKPALETTE 23
#define rwSTANDARDRASTERRENDER 17
#define rwSTANDARDRASTERRENDERFAST 19
#define rwSTANDARDRASTERRENDERSCALED 18
#define rwSTANDARDRASTERSETIMAGE 7
#define rwSTANDARDRASTERSHOWRASTER 20
#define rwSTANDARDRASTERSUBRASTER 12
#define rwSTANDARDRASTERUNLOCK 16
#define rwSTANDARDRASTERUNLOCKPALETTE 24
#define rwSTANDARDRGBTOPIXEL 2
#define rwSTANDARDSETRASTERCONTEXT 11
#define rwSTANDARDTEXTURESETRASTER 8
#define rwsprintf RWSRCGLOBAL(stringFuncs).vecSprintf
#define rwsscanf RWSRCGLOBAL(stringFuncs).vecSscanf
#define rwstrcat(_dst, _src) RWSRCGLOBAL(stringFuncs).vecStrcat(_dst, _src)
#define rwstrchr(_str, _ch) RWSRCGLOBAL(stringFuncs).vecStrchr(_str, _ch)
#define rwstrcmp(_s1, _s2) RWSRCGLOBAL(stringFuncs).vecStrcmp(_s1, _s2)
#define rwstrcpy(_dst, _src) RWSRCGLOBAL(stringFuncs).vecStrcpy(_dst, _src)
#define rwstrlen(_str) RWSRCGLOBAL(stringFuncs).vecStrlen(_str)
#define rwstrlwr(_str) RWSRCGLOBAL(stringFuncs).vecStrlwr(_str)
#define rwstrncpy(_dst, _src, _n) RWSRCGLOBAL(stringFuncs).vecStrncpy(_dst, _src, _n)
#define rwstrrchr(_str, _ch) RWSRCGLOBAL(stringFuncs).vecStrrchr(_str, _ch)
#define rwstrupr(_str) RWSRCGLOBAL(stringFuncs).vecStrupr(_str)

typedef struct RwChunkHeaderInfo RwChunkHeaderInfo;
typedef struct RwDevice RwDevice;
typedef struct RwEngineOpenParams RwEngineOpenParams;
typedef struct RwError RwError;
typedef struct RwFileFunctions RwFileFunctions;
typedef struct RwFreeList RwFreeList;
typedef struct RwGlobals RwGlobals;
typedef struct RwLLLink RwLLLink;
typedef struct RwLinkList RwLinkList;
typedef struct RwMatrixTag RwMatrix;
typedef struct RwMatrixTag RwMatrixTag;
typedef struct RwMatrixTolerance RwMatrixTolerance;
typedef struct RwMemory RwMemory;
typedef struct RwMetrics RwMetrics;
typedef struct RwModuleInfo RwModuleInfo;
typedef struct RwObject RwObject;
typedef struct RwPlane RwPlane;
typedef struct RwPluginRegEntry RwPluginRegEntry;
typedef struct RwPluginRegistry RwPluginRegistry;
typedef struct RwRGBAReal RwRGBAReal;
typedef struct RwRect RwRect;
typedef struct RwResEntry RwResEntry;
typedef struct RwSList RwSList;
typedef struct RwSphere RwSphere;
typedef union RwSplitBits RwSplitBits;
typedef struct RwStream RwStream;
typedef struct RwStreamCustom RwStreamCustom;
typedef union RwStreamFile RwStreamFile;
typedef struct RwStreamMemory RwStreamMemory;
typedef union RwStreamUnion RwStreamUnion;
typedef struct RwSubSystemInfo RwSubSystemInfo;
typedef struct RwSurfaceProperties RwSurfaceProperties;
typedef struct RwTexCoords RwTexCoords;
typedef struct _RwUInt128 RwUInt128;
typedef struct RwV2d RwV2d;
typedef struct RwV3d RwV3d;
typedef union _rwIEEEFloatShapeType _rwIEEEFloatShapeType;
typedef struct rwResources rwResources;
typedef struct rwResourcesGlobals rwResourcesGlobals;
typedef struct RwMemoryFunctions RwMemoryFunctions;
typedef struct RwV4dTag RwV4d;
typedef struct RwV4dTag RwV4dTag;
typedef struct RwVideoMode RwVideoMode;
typedef struct RwStringFunctions RwStringFunctions;
typedef struct RwD3D9Vertex RwD3D9Vertex;
typedef struct RwRGBA RwRGBA;
typedef struct RwChunkGroup RwChunkGroup;

enum RwErrorCodeCommon
{
    E_RW_NOERROR = -2147483648,
    E_RW_BADENGINESTATE,
    E_RW_BADOPEN,
    E_RW_BADPARAM,
    E_RW_BADVERSION,
    E_RW_DEBUGSTACK,
    E_RW_DEFAULTPIPELINECREATION,
    E_RW_FRAMENOMATRIX,
    E_RW_INVIMAGEDEPTH,
    E_RW_INVIMAGEFORMAT,
    E_RW_INVIMAGEMASK,
    E_RW_INVIMAGESIZE,
    E_RW_INVRASTERDEPTH,
    E_RW_INVRASTERFORMAT,
    E_RW_INVRASTERLOCKREQ,
    E_RW_INVRASTERMIPLEVEL,
    E_RW_INVRASTERSIZE,
    E_RW_INVRASTERUNLOCKREQ,
    E_RW_NOFRAME,
    E_RW_NOMEM,
    E_RW_NOMIPMAPGENERATIONCALLBACK,
    E_RW_NOTSSEENABLEDCPU,
    E_RW_NULLP,
    E_RW_PLUGININIT,
    E_RW_PLUGINNOTINIT,
    E_RW_RANGE,
    E_RW_READ,
    E_RW_REDUNDANT_FUNCTION,
    E_RW_WRITE,
    E_RX_MESHES_RANGES_OVERLAP,
    E_RW_STRING_TRUNCATION,
    E_RW_LASTERROR = 2147483647,
};
typedef enum RwErrorCodeCommon RwErrorCodeCommon;

enum RwErrorCodePlugin_errcore
{
    E_RW_BADWINDOW,
    E_RW_CHUNKTYPEGET,
    E_RW_DEVICEERROR,
    E_RW_DEVICEOPEN,
    E_RW_DEVICESTART,
    E_RW_ENDOFSTREAM,
    E_RW_FRAMEDESTROYSTATIC,
    E_RW_FRAMEBUFFERMISMATCH,
    E_RW_FREELISTFREED,
    E_RW_FREELISTINVADDRESS,
    E_RW_FREELISTINVMEMBOUND,
    E_RW_FREELISTTRASH,
    E_RW_INSUFFICIENTRESOURCES,
    E_RW_INVSTREAMACCESSTYPE,
    E_RW_INVSTREAMTYPE,
    E_RW_NEGCLIPPLANE,
    E_RW_NOCAMERA,
    E_RW_NOFRAMEBUFFER,
    E_RW_NOPARENT,
    E_RW_RASTERRECT,
    E_RW_RASTERSTACK,
    E_RW_RASTERSTACKEMPTY,
    E_RW_READTEXMASK,
    E_RW_STREAMOPEN,
    E_RW_SYSTEMREQUEST,
    E_RW_ZEROLENGTH,
    E_RX_CANNOT_TRANSFER_BETWEEN_NODES,
    E_RX_CANNOT_TRANSFER_FROM_NODE_TO_PIPELINE,
    E_RX_CYCLICPIPELINE,
    E_RX_DEP_DEPENDENCIESMISMATCH,
    E_RX_DEP_DUPLICATECLUSTERDEFS,
    E_RX_DEP_NULLCLUSTERDEF,
    E_RX_DEP_OUTOFMEMORY,
    E_RX_EMPTYPIPELINE,
    E_RX_FRAGMENTEDPIPELINE,
    E_RX_IM3DNOTACTIVE,
    E_RX_INVALIDENTRYPOINT,
    E_RX_INVALIDPRIMTYPE,
    E_RX_INVALIDRESUMEPIPELINE,
    E_RX_LOCKEDPIPE,
    E_RX_NODETOOMANYCLUSTERSOFINTEREST,
    E_RX_NODETOOMANYOUTPUTS,
    E_RX_PIPELINETOOMANYNODES,
    E_RX_NODE_EXECUTION_FAILED,
    E_RX_NOVERTS,
    E_RX_PACKETPTRINVALID,
    E_RX_PACKETSCOPYFAILED,
    E_RX_RUNFROMNOTVALID,
    E_RX_RUNTOANDRUNFROM,
    E_RX_RUNTONOTVALID,
    E_RX_TOOMANYVERTS,
    E_RX_UNFINISHEDPIPELINE,
    E_RX_UNLOCKEDPIPE,
    E_RX_UNPROCESSED_PACKETS,
    E_RX_UNSATISFIED_REQUIREMENTS,
    rwLASTERROR_errcore = 2147483647,
};
typedef enum RwErrorCodePlugin_errcore RwErrorCodePlugin_errcore;

enum RwAlphaTestFunction
{
    rwALPHATESTFUNCTIONNAALPHATESTFUNCTION,
    rwALPHATESTFUNCTIONNEVER,
    rwALPHATESTFUNCTIONLESS,
    rwALPHATESTFUNCTIONEQUAL,
    rwALPHATESTFUNCTIONLESSEQUAL,
    rwALPHATESTFUNCTIONGREATER,
    rwALPHATESTFUNCTIONNOTEQUAL,
    rwALPHATESTFUNCTIONGREATEREQUAL,
    rwALPHATESTFUNCTIONALWAYS,
    rwALPHATESTFUNCTIONFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwAlphaTestFunction RwAlphaTestFunction;

enum RwBlendFunction
{
    rwBLENDNABLEND,
    rwBLENDZERO,
    rwBLENDONE,
    rwBLENDSRCCOLOR,
    rwBLENDINVSRCCOLOR,
    rwBLENDSRCALPHA,
    rwBLENDINVSRCALPHA,
    rwBLENDDESTALPHA,
    rwBLENDINVDESTALPHA,
    rwBLENDDESTCOLOR,
    rwBLENDINVDESTCOLOR,
    rwBLENDSRCALPHASAT,
    rwBLENDFUNCTIONFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwBlendFunction RwBlendFunction;

enum RwCoreDeviceSystemFn
{
    rwDEVICESYSTEMOPEN,
    rwDEVICESYSTEMCLOSE,
    rwDEVICESYSTEMSTART,
    rwDEVICESYSTEMSTOP,
    rwDEVICESYSTEMREGISTER,
    rwDEVICESYSTEMGETNUMMODES,
    rwDEVICESYSTEMGETMODEINFO,
    rwDEVICESYSTEMUSEMODE,
    rwDEVICESYSTEMFOCUS,
    rwDEVICESYSTEMINITPIPELINE,
    rwDEVICESYSTEMGETMODE,
    rwDEVICESYSTEMSTANDARDS,
    rwDEVICESYSTEMGETTEXMEMSIZE,
    rwDEVICESYSTEMGETNUMSUBSYSTEMS,
    rwDEVICESYSTEMGETSUBSYSTEMINFO,
    rwDEVICESYSTEMGETCURRENTSUBSYSTEM,
    rwDEVICESYSTEMSETSUBSYSTEM,
    rwDEVICESYSTEMFINALIZESTART,
    rwDEVICESYSTEMINITIATESTOP,
    rwDEVICESYSTEMGETMAXTEXTURESIZE,
    rwDEVICESYSTEMRXPIPELINEREQUESTPIPE,
    rwDEVICESYSTEMGETMETRICBLOCK,
    rwDEVICESYSTEMGETID,
    rwDEVICESYSTEMDD = 4096,
    rwCOREDEVICESYSTEMFNFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwCoreDeviceSystemFn RwCoreDeviceSystemFn;

enum RwCorePluginID
{
    rwID_NAOBJECT,
    rwID_STRUCT,
    rwID_STRING,
    rwID_EXTENSION,
    rwID_CAMERA = 5,
    rwID_TEXTURE,
    rwID_MATERIAL,
    rwID_MATLIST,
    rwID_ATOMICSECT,
    rwID_PLANESECT,
    rwID_WORLD,
    rwID_SPLINE,
    rwID_MATRIX,
    rwID_FRAMELIST,
    rwID_GEOMETRY,
    rwID_CLUMP,
    rwID_LIGHT = 18,
    rwID_UNICODESTRING,
    rwID_ATOMIC,
    rwID_TEXTURENATIVE,
    rwID_TEXDICTIONARY,
    rwID_ANIMDATABASE,
    rwID_IMAGE,
    rwID_SKINANIMATION,
    rwID_GEOMETRYLIST,
    rwID_ANIMANIMATION,
    rwID_HANIMANIMATION = 27,
    rwID_TEAM,
    rwID_CROWD,
    rwID_DMORPHANIMATION,
    rwID_RIGHTTORENDER,
    rwID_MTEFFECTNATIVE,
    rwID_MTEFFECTDICT,
    rwID_TEAMDICTIONARY,
    rwID_PITEXDICTIONARY,
    rwID_TOC,
    rwID_PRTSTDGLOBALDATA,
    rwID_ALTPIPE,
    rwID_PIPEDS,
    rwID_PATCHMESH,
    rwID_CHUNKGROUPSTART,
    rwID_CHUNKGROUPEND,
    rwID_UVANIMDICT,
    rwID_COLLTREE,
    rwID_COREPLUGINIDMAX,
    rwCOREPLUGINIDFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwCorePluginID RwCorePluginID;

enum RwCriterionPluginID
{
    rwID_COREPLUGIN = 1,
    rwID_WORLDPLUGIN,
    rwID_TOOLPLUGIN,
    rwID_TOOL2PLUGIN,
    rwCRITERIONPLUGINIDFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwCriterionPluginID RwCriterionPluginID;

enum RwCullMode
{
    rwCULLMODENACULLMODE,
    rwCULLMODECULLNONE,
    rwCULLMODECULLBACK,
    rwCULLMODECULLFRONT,
    rwCULLMODEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwCullMode RwCullMode;

enum RwDebugType
{
    rwNADEBUGTYPE,
    rwDEBUGASSERT,
    rwDEBUGERROR,
    rwDEBUGMESSAGE,
    rwDEBUGTRACE,
    rwDEBUGTYPEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwDebugType RwDebugType;

enum RwEngineInitFlag
{
    rwENGINEINITFREELISTS,
    rwENGINEINITNOFREELISTS,
    rwENGINEINITFLAGFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwEngineInitFlag RwEngineInitFlag;

enum RwEngineStatus
{
    rwENGINESTATUSIDLE,
    rwENGINESTATUSINITED,
    rwENGINESTATUSOPENED,
    rwENGINESTATUSSTARTED,
    rwENGINESTATUSFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwEngineStatus RwEngineStatus;

enum RwFogType
{
    rwFOGTYPENAFOGTYPE,
    rwFOGTYPELINEAR,
    rwFOGTYPEEXPONENTIAL,
    rwFOGTYPEEXPONENTIAL2,
    rwFOGTYPEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwFogType RwFogType;

enum RwMatrixFlag
{
    rwMATRIXINTERNALIDENTITY = 131072,
    rwMATRIXFLAGFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwMatrixFlag RwMatrixFlag;

enum RwMatrixOptimizations
{
    rwMATRIXOPTIMIZE_IDENTITY = 131072,
    rwMATRIXOPTIMIZATIONSFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwMatrixOptimizations RwMatrixOptimizations;

enum RwMatrixType
{
    rwMATRIXTYPENORMAL = 1,
    rwMATRIXTYPEORTHOGONAL,
    rwMATRIXTYPEORTHONORMAL,
    rwMATRIXTYPEMASK = 3,
    rwMATRIXTYPEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwMatrixType RwMatrixType;

enum RwMemoryHintDuration
{
    rwMEMHINTDUR_NADURATION,
    rwMEMHINTDUR_FUNCTION = 65536,
    rwMEMHINTDUR_FRAME = 131072,
    rwMEMHINTDUR_EVENT = 196608,
    rwMEMHINTDUR_GLOBAL = 262144,
    rwMEMHINTDUR_MASK = 16711680,
    rwMEMHINTDURFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwMemoryHintDuration RwMemoryHintDuration;

enum RwOpCombineType
{
    rwCOMBINEREPLACE,
    rwCOMBINEPRECONCAT,
    rwCOMBINEPOSTCONCAT,
    rwOPCOMBINETYPEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwOpCombineType RwOpCombineType;

enum RwPluginVendor
{
    rwVENDORID_CORE,
    rwVENDORID_CRITERIONTK,
    rwVENDORID_REDLINERACER,
    rwVENDORID_CSLRD,
    rwVENDORID_CRITERIONINT,
    rwVENDORID_CRITERIONWORLD,
    rwVENDORID_BETA,
    rwVENDORID_CRITERIONRM,
    rwVENDORID_CRITERIONRWA,
    rwPLUGINVENDORFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwPluginVendor RwPluginVendor;

enum RwPrimitiveType
{
    rwPRIMTYPENAPRIMTYPE,
    rwPRIMTYPELINELIST,
    rwPRIMTYPEPOLYLINE,
    rwPRIMTYPETRILIST,
    rwPRIMTYPETRISTRIP,
    rwPRIMTYPETRIFAN,
    rwPRIMTYPEPOINTLIST,
    rwPRIMITIVETYPEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwPrimitiveType RwPrimitiveType;

enum RwRenderState
{
    rwRENDERSTATENARENDERSTATE,
    rwRENDERSTATETEXTURERASTER,
    rwRENDERSTATETEXTUREADDRESS,
    rwRENDERSTATETEXTUREADDRESSU,
    rwRENDERSTATETEXTUREADDRESSV,
    rwRENDERSTATETEXTUREPERSPECTIVE,
    rwRENDERSTATEZTESTENABLE,
    rwRENDERSTATESHADEMODE,
    rwRENDERSTATEZWRITEENABLE,
    rwRENDERSTATETEXTUREFILTER,
    rwRENDERSTATESRCBLEND,
    rwRENDERSTATEDESTBLEND,
    rwRENDERSTATEVERTEXALPHAENABLE,
    rwRENDERSTATEBORDERCOLOR,
    rwRENDERSTATEFOGENABLE,
    rwRENDERSTATEFOGCOLOR,
    rwRENDERSTATEFOGTYPE,
    rwRENDERSTATEFOGDENSITY,
    rwRENDERSTATECULLMODE = 20,
    rwRENDERSTATESTENCILENABLE,
    rwRENDERSTATESTENCILFAIL,
    rwRENDERSTATESTENCILZFAIL,
    rwRENDERSTATESTENCILPASS,
    rwRENDERSTATESTENCILFUNCTION,
    rwRENDERSTATESTENCILFUNCTIONREF,
    rwRENDERSTATESTENCILFUNCTIONMASK,
    rwRENDERSTATESTENCILFUNCTIONWRITEMASK,
    rwRENDERSTATEALPHATESTFUNCTION,
    rwRENDERSTATEALPHATESTFUNCTIONREF,
    rwRENDERSTATEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwRenderState RwRenderState;

enum RwShadeMode
{
    rwSHADEMODENASHADEMODE,
    rwSHADEMODEFLAT,
    rwSHADEMODEGOURAUD,
    rwSHADEMODEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwShadeMode RwShadeMode;

enum RwStencilFunction
{
    rwSTENCILFUNCTIONNASTENCILFUNCTION,
    rwSTENCILFUNCTIONNEVER,
    rwSTENCILFUNCTIONLESS,
    rwSTENCILFUNCTIONEQUAL,
    rwSTENCILFUNCTIONLESSEQUAL,
    rwSTENCILFUNCTIONGREATER,
    rwSTENCILFUNCTIONNOTEQUAL,
    rwSTENCILFUNCTIONGREATEREQUAL,
    rwSTENCILFUNCTIONALWAYS,
    rwSTENCILFUNCTIONFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwStencilFunction RwStencilFunction;

enum RwStencilOperation
{
    rwSTENCILOPERATIONNASTENCILOPERATION,
    rwSTENCILOPERATIONKEEP,
    rwSTENCILOPERATIONZERO,
    rwSTENCILOPERATIONREPLACE,
    rwSTENCILOPERATIONINCRSAT,
    rwSTENCILOPERATIONDECRSAT,
    rwSTENCILOPERATIONINVERT,
    rwSTENCILOPERATIONINCR,
    rwSTENCILOPERATIONDECR,
    rwSTENCILOPERATIONFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwStencilOperation RwStencilOperation;

enum RwStreamAccessType
{
    rwNASTREAMACCESS,
    rwSTREAMREAD,
    rwSTREAMWRITE,
    rwSTREAMAPPEND,
    rwSTREAMACCESSTYPEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwStreamAccessType RwStreamAccessType;

enum RwStreamType
{
    rwNASTREAM,
    rwSTREAMFILE,
    rwSTREAMFILENAME,
    rwSTREAMMEMORY,
    rwSTREAMCUSTOM,
    rwSTREAMTYPEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwStreamType RwStreamType;

enum RwTextureAddressMode
{
    rwTEXTUREADDRESSNATEXTUREADDRESS,
    rwTEXTUREADDRESSWRAP,
    rwTEXTUREADDRESSMIRROR,
    rwTEXTUREADDRESSCLAMP,
    rwTEXTUREADDRESSBORDER,
    rwTEXTUREADDRESSMODEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwTextureAddressMode RwTextureAddressMode;

enum RwTextureCoordinateIndex
{
    rwNARWTEXTURECOORDINATEINDEX,
    rwTEXTURECOORDINATEINDEX0,
    rwTEXTURECOORDINATEINDEX1,
    rwTEXTURECOORDINATEINDEX2,
    rwTEXTURECOORDINATEINDEX3,
    rwTEXTURECOORDINATEINDEX4,
    rwTEXTURECOORDINATEINDEX5,
    rwTEXTURECOORDINATEINDEX6,
    rwTEXTURECOORDINATEINDEX7,
    rwTEXTURECOORDINATEINDEXFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwTextureCoordinateIndex RwTextureCoordinateIndex;

enum RwTextureFilterMode
{
    rwFILTERNAFILTERMODE,
    rwFILTERNEAREST,
    rwFILTERLINEAR,
    rwFILTERMIPNEAREST,
    rwFILTERMIPLINEAR,
    rwFILTERLINEARMIPNEAREST,
    rwFILTERLINEARMIPLINEAR,
    rwTEXTUREFILTERMODEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwTextureFilterMode RwTextureFilterMode;

enum RwPlatformID
{
    rwID_PCD3D7 = 1,
    rwID_PCOGL,
    rwID_MAC,
    rwID_PS2,
    rwID_XBOX,
    rwID_GAMECUBE,
    rwID_SOFTRAS,
    rwID_PCD3D8,
    rwID_PCD3D9,
    rwPLATFROMIDFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RwPlatformID RwPlatformID;

enum RwVideoModeFlag
{
    rwVIDEOMODEEXCLUSIVE = 0x0001,
    rwVIDEOMODEINTERLACE = 0x0002,
    rwVIDEOMODEFFINTERLACE = 0x0004,
    rwVIDEOMODEFSAA0 = 0x0100,
    rwVIDEOMODEFSAA1 = 0x0200,
    rwVIDEOMODEFLAGFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RwVideoModeFlag RwVideoModeFlag;

enum RwCriterionCoreID
{
    rwID_NACOREID = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x00),
    rwID_VECTORMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x01),
    rwID_MATRIXMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x02),
    rwID_FRAMEMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x03),
    rwID_STREAMMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x04),
    rwID_CAMERAMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x05),
    rwID_IMAGEMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x06),
    rwID_RASTERMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x07),
    rwID_TEXTUREMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x08),
    rwID_PIPEMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x09),
    rwID_IMMEDIATEMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x0A),
    rwID_RESOURCESMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x0B),
    rwID_DEVICEMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x0C),
    rwID_COLORMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x0D),
    rwID_POLYPIPEMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x0E),
    rwID_ERRORMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x0F),
    rwID_METRICSMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x10),
    rwID_DRIVERMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x11),
    rwID_CHUNKGROUPMODULE = MAKECHUNKID(rwVENDORID_CRITERIONINT, 0x12),
    rwCRITERIONCOREIDFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RwCriterionCoreID RwCriterionCoreID;

enum RwMemoryHintFlag
{
    rwMEMHINTFLAG_RESIZABLE = 0x01000000,
    rwMEMHINTFLAG_MASK = 0xFF000000,
    rwMEMHINTFLAGFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RwMemoryHintFlag RwMemoryHintFlag;

struct RwChunkHeaderInfo
{
    RwUInt32 type;
    RwUInt32 length;
    RwUInt32 version;
    RwUInt32 buildNum;
    RwBool isComplex;
};

typedef RwBool (*RwSystemFunc)(RwInt32, void *, void *, RwInt32);

typedef RwBool (*RwRenderStateSetFunction)(RwRenderState, void *);

typedef RwBool (*RwRenderStateGetFunction)(RwRenderState, void *);

struct RwD3D9Vertex
{
    RwReal x;
    RwReal y;
    RwReal z;
    RwReal rhw;
    RwUInt32 emissiveColor;
    RwReal u;
    RwReal v;
};

typedef RwD3D9Vertex RwIm2DVertex;

typedef RwBool (*RwIm2DRenderLineFunction)(RwIm2DVertex *, RwInt32, RwInt32, RwInt32);

typedef RwBool (*RwIm2DRenderTriangleFunction)(RwIm2DVertex *, RwInt32, RwInt32, RwInt32, RwInt32);

typedef RwBool (*RwIm2DRenderPrimitiveFunction)(RwPrimitiveType, RwIm2DVertex *, RwInt32);

typedef RwUInt16 RxVertexIndex;

typedef RxVertexIndex RwImVertexIndex;

typedef RwBool (*RwIm2DRenderIndexedPrimitiveFunction)(RwPrimitiveType, RwIm2DVertex *, RwInt32, RwImVertexIndex *, RwInt32);

typedef RwBool (*RwIm3DRenderLineFunction)(RwInt32, RwInt32);

typedef RwBool (*RwIm3DRenderTriangleFunction)(RwInt32, RwInt32, RwInt32);

typedef RwBool (*RwIm3DRenderPrimitiveFunction)(RwPrimitiveType);

typedef RwBool (*RwIm3DRenderIndexedPrimitiveFunction)(RwPrimitiveType, RwImVertexIndex *, RwInt32);

struct RwDevice
{
    RwReal gammaCorrection;
    RwSystemFunc fpSystem;
    RwReal zBufferNear;
    RwReal zBufferFar;
    RwRenderStateSetFunction fpRenderStateSet;
    RwRenderStateGetFunction fpRenderStateGet;
    RwIm2DRenderLineFunction fpIm2DRenderLine;
    RwIm2DRenderTriangleFunction fpIm2DRenderTriangle;
    RwIm2DRenderPrimitiveFunction fpIm2DRenderPrimitive;
    RwIm2DRenderIndexedPrimitiveFunction fpIm2DRenderIndexedPrimitive;
    RwIm3DRenderLineFunction fpIm3DRenderLine;
    RwIm3DRenderTriangleFunction fpIm3DRenderTriangle;
    RwIm3DRenderPrimitiveFunction fpIm3DRenderPrimitive;
    RwIm3DRenderIndexedPrimitiveFunction fpIm3DRenderIndexedPrimitive;
};

struct RwEngineOpenParams
{
    void *displayID;
};

struct RwError
{
    RwInt32 pluginID;
    RwInt32 errorCode;
};

typedef RwBool (*rwFnFexist)(const RwChar *);

typedef void *(*rwFnFopen)(const RwChar *, const RwChar *);

typedef int (*rwFnFclose)(void *);

typedef size_t (*rwFnFread)(void *, size_t, size_t, void *);

typedef size_t (*rwFnFwrite)(const void *, size_t, size_t, void *);

typedef RwChar *(*rwFnFgets)(RwChar *, int, void *);

typedef int (*rwFnFputs)(const RwChar *, void *);

typedef int (*rwFnFeof)(void *);

typedef int (*rwFnFseek)(void *, long int, int);

typedef int (*rwFnFflush)(void *);

typedef int (*rwFnFtell)(void *);

struct RwFileFunctions
{
    rwFnFexist rwfexist;
    rwFnFopen rwfopen;
    rwFnFclose rwfclose;
    rwFnFread rwfread;
    rwFnFwrite rwfwrite;
    rwFnFgets rwfgets;
    rwFnFputs rwfputs;
    rwFnFeof rwfeof;
    rwFnFseek rwfseek;
    rwFnFflush rwfflush;
    rwFnFtell rwftell;
};

struct RwLLLink
{
    RwLLLink *next;
    RwLLLink *prev;
};

struct RwLinkList
{
    RwLLLink link;
};

struct RwFreeList
{
    RwUInt32 entrySize;
    RwUInt32 entriesPerBlock;
    RwUInt32 heapSize;
    RwUInt32 alignment;
    RwLinkList blockList;
    RwUInt32 flags;
    RwLLLink link;
};

typedef void (*RwFreeListCallBack)(void *, void *);

typedef RwBool (*RwStandardFunc)(void *, void *, RwInt32);

typedef int (*vecSprintfFunc)(RwChar *, const RwChar *, ...);

typedef int (*vecVsprintfFunc)(RwChar *, const RwChar *, va_list);

typedef RwChar *(*vecStrcpyFunc)(RwChar *, const RwChar *);

typedef RwChar *(*vecStrncpyFunc)(RwChar *, const RwChar *, size_t);

typedef RwChar *(*vecStrcatFunc)(RwChar *, const RwChar *);

typedef RwChar *(*vecStrncatFunc)(RwChar *, const RwChar *, size_t);

typedef RwChar *(*vecStrrchrFunc)(const RwChar *, int);

typedef RwChar *(*vecStrchrFunc)(const RwChar *, int);

typedef RwChar *(*vecStrstrFunc)(const RwChar *, const RwChar *);

typedef int (*vecStrcmpFunc)(const RwChar *, const RwChar *);

typedef RwInt32 (*vecStrncmpFunc)(const RwChar *, const RwChar *, size_t);

typedef int (*vecStricmpFunc)(const RwChar *, const RwChar *);

typedef size_t (*vecStrlenFunc)(const RwChar *);

typedef RwChar *(*vecStruprFunc)(RwChar *);

typedef RwChar *(*vecStrlwrFunc)(RwChar *);

typedef RwChar *(*vecStrtokFunc)(RwChar *, const RwChar *);

typedef int (*vecSscanfFunc)(const RwChar *, const RwChar *, ...);

struct RwStringFunctions
{
    vecSprintfFunc vecSprintf;
    vecVsprintfFunc vecVsprintf;
    vecStrcpyFunc vecStrcpy;
    vecStrncpyFunc vecStrncpy;
    vecStrcatFunc vecStrcat;
    vecStrncatFunc vecStrncat;
    vecStrrchrFunc vecStrrchr;
    vecStrchrFunc vecStrchr;
    vecStrstrFunc vecStrstr;
    vecStrcmpFunc vecStrcmp;
    vecStrncmpFunc vecStrncmp;
    vecStricmpFunc vecStricmp;
    vecStrlenFunc vecStrlen;
    vecStruprFunc vecStrupr;
    vecStrlwrFunc vecStrlwr;
    vecStrtokFunc vecStrtok;
    vecSscanfFunc vecSscanf;
};

struct RwMemoryFunctions
{
    void *(*rwmalloc)(size_t size, RwUInt32 hint);
    void (*rwfree)(void *mem);
    void *(*rwrealloc)(void *mem, size_t newSize, RwUInt32 hint);
    void *(*rwcalloc)(size_t numObj, size_t sizeObj, RwUInt32 hint);
};

typedef void *(*RwMemoryAllocFn)(RwFreeList *fl, RwUInt32 hint);

typedef RwFreeList *(*RwMemoryFreeFn)(RwFreeList *, void *);

struct RwGlobals
{
    void *curCamera;
    void *curWorld;
    RwUInt16 renderFrame;
    RwUInt16 lightFrame;
    RwUInt16 pad[2];
    RwDevice dOpenDevice;
    RwStandardFunc stdFunc[29];
    RwLinkList dirtyFrameList;
    RwFileFunctions fileFuncs;
    RwStringFunctions stringFuncs;
    RwMemoryFunctions memoryFuncs;
    RwMemoryAllocFn memoryAlloc;
    RwMemoryFreeFn memoryFree;
    RwMetrics *metrics;
    RwEngineStatus engineStatus;
    RwUInt32 resArenaInitSize;
};

struct RwV3d
{
    RwReal x;
    RwReal y;
    RwReal z;
};

struct RwMatrixTag
{
    RwV3d right;
    RwUInt32 flags;
    RwV3d up;
    RwUInt32 pad1;
    RwV3d at;
    RwUInt32 pad2;
    RwV3d pos;
    RwUInt32 pad3;
};

struct RwMatrixTolerance
{
    RwReal Normal;
    RwReal Orthogonal;
    RwReal Identity;
};

struct RwMemory
{
    RwUInt8 *start;
    RwUInt32 length;
};

struct RwModuleInfo
{
    RwInt32 globalsOffset;
    RwInt32 numInstances;
};

struct RwObject
{
    RwUInt8 type;
    RwUInt8 subType;
    RwUInt8 flags;
    RwUInt8 privateFlags;
    void *parent;
};

typedef RwObject *(*RwObjectCallBack)(RwObject *, void *);

struct RwPlane
{
    RwV3d normal;
    RwReal distance;
};

typedef RwBool (*RwPluginDataChunkAlwaysCallBack)(void *, RwInt32, RwInt32);

typedef RwInt32 (*RwPluginDataChunkGetSizeCallBack)(const void *, RwInt32, RwInt32);

typedef RwStream *(*RwPluginDataChunkReadCallBack)(RwStream *, RwInt32, void *, RwInt32, RwInt32);

typedef RwBool (*RwPluginDataChunkRightsCallBack)(void *, RwInt32, RwInt32, RwUInt32);

typedef RwStream *(*RwPluginDataChunkWriteCallBack)(RwStream *, RwInt32, const void *, RwInt32, RwInt32);

typedef void *(*RwPluginErrorStrCallBack)(void *);

typedef void *(*RwPluginObjectConstructor)(void *, RwInt32, RwInt32);

typedef void *(*RwPluginObjectCopy)(void *, const void *, RwInt32, RwInt32);

typedef void *(*RwPluginObjectDestructor)(void *, RwInt32, RwInt32);

struct RwPluginRegEntry
{
    RwInt32 offset;
    RwInt32 size;
    RwUInt32 pluginID;
    RwPluginDataChunkReadCallBack readCB;
    RwPluginDataChunkWriteCallBack writeCB;
    RwPluginDataChunkGetSizeCallBack getSizeCB;
    RwPluginDataChunkAlwaysCallBack alwaysCB;
    RwPluginDataChunkRightsCallBack rightsCB;
    RwPluginObjectConstructor constructCB;
    RwPluginObjectDestructor destructCB;
    RwPluginObjectCopy copyCB;
    RwPluginErrorStrCallBack errStrCB;
    RwPluginRegEntry *nextRegEntry;
    RwPluginRegEntry *prevRegEntry;
    RwPluginRegistry *parentRegistry;
};

struct RwPluginRegistry
{
    RwInt32 sizeOfStruct;
    RwInt32 origSizeOfStruct;
    RwInt32 maxSizeOfStruct;
    RwInt32 staticAlloc;
    RwPluginRegEntry *firstRegEntry;
    RwPluginRegEntry *lastRegEntry;
};

struct RwRGBAReal
{
    RwReal red;
    RwReal green;
    RwReal blue;
    RwReal alpha;
};

struct RwRect
{
    RwInt32 x;
    RwInt32 y;
    RwInt32 w;
    RwInt32 h;
};

typedef void (*RwResEntryDestroyNotify)(RwResEntry *);

struct RwResEntry
{
    RwLLLink link;
    RwInt32 size;
    void *owner;
    RwResEntry **ownerRef;
    RwResEntryDestroyNotify destroyNotify;
};

struct RwSList
{
    RwUInt8 *listElements;
    RwInt32 numElementsFilled;
    RwInt32 numElementsAlloced;
    RwInt32 entrySize;
};

struct RwSphere
{
    RwV3d center;
    RwReal radius;
};

union RwSplitBits
{
    RwReal nReal;
    volatile RwInt32 nInt;
    volatile RwUInt32 nUInt;
};

struct RwStreamMemory
{
    RwUInt32 position;
    RwUInt32 nSize;
    RwUInt8 *memBlock;
};

union RwStreamFile
{
    void *fpFile;
    const void *constfpFile;
};

typedef RwBool (*rwCustomStreamFnClose)(void *);

typedef RwUInt32 (*rwCustomStreamFnRead)(void *, void *, RwUInt32);

typedef RwBool (*rwCustomStreamFnWrite)(void *, const void *, RwUInt32);

typedef RwBool (*rwCustomStreamFnSkip)(void *, RwUInt32);

struct RwStreamCustom
{
    rwCustomStreamFnClose sfnclose;
    rwCustomStreamFnRead sfnread;
    rwCustomStreamFnWrite sfnwrite;
    rwCustomStreamFnSkip sfnskip;
    void *data;
};

union RwStreamUnion
{
    RwStreamMemory memory;
    RwStreamFile file;
    RwStreamCustom custom;
};

struct RwStream
{
    RwStreamType type;
    RwStreamAccessType accessType;
    RwInt32 position;
    RwStreamUnion Type;
    RwBool rwOwned;
};

struct RwSubSystemInfo
{
    RwChar name[80];
};

struct RwSurfaceProperties
{
    RwReal ambient;
    RwReal specular;
    RwReal diffuse;
};

struct RwTexCoords
{
    RwReal u;
    RwReal v;
};

struct RwV2d
{
    RwReal x;
    RwReal y;
};

union _rwIEEEFloatShapeType
{
    float value;
    unsigned int word;
};

typedef void (*rwMatrixMultFn)(RwMatrix *, const RwMatrix *, const RwMatrix *);

struct rwResources
{
    RwInt32 maxSize;
    RwInt32 currentSize;
    RwInt32 reusageSize;
    void *memHeap;
    RwLinkList entriesA;
    RwLinkList entriesB;
    RwLinkList *freeEntries;
    RwLinkList *usedEntries;
};

struct rwResourcesGlobals
{
    rwResources res;
};

typedef RwV3d *(*rwVectorMultFn)(RwV3d *, const RwV3d *, const RwMatrix *);

typedef RwV3d *(*rwVectorsMultFn)(RwV3d *, const RwV3d *, RwInt32, const RwMatrix *);

struct RwV4dTag
{
    RwReal x;
    RwReal y;
    RwReal z;
    RwReal w;
};

struct RwVideoMode
{
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwVideoModeFlag flags;
    RwInt32 refRate;
    RwInt32 format;
};

typedef long long RwInt64;

typedef unsigned long long RwUInt64;

typedef RwInt32 RwFixed;

struct RwRGBA
{
    RwUInt8 red;
    RwUInt8 green;
    RwUInt8 blue;
    RwUInt8 alpha;
};

struct RwChunkGroup
{
    RwChar name[rwCHUNKGROUPMAXNAME + 1];
};

#ifdef __cplusplus
extern "C" {
#endif

extern void *RwEngineInstance;
extern RwInt8 _rwMsbBit[256];
extern RwModuleInfo resourcesModule;
RwChunkGroup *RwChunkGroupBeginStreamRead(RwStream *stream);
const RwChunkGroup *RwChunkGroupBeginStreamWrite(const RwChunkGroup *grp, RwStream *stream);
RwChunkGroup *RwChunkGroupCreate(void);
RwBool RwChunkGroupDestroy(RwChunkGroup *grp);
RwChunkGroup *RwChunkGroupEndStreamRead(RwChunkGroup *grp, RwStream *stream);
const RwChunkGroup *RwChunkGroupEndStreamWrite(const RwChunkGroup *grp, RwStream *stream);
void RwChunkGroupSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwChunkGroup *RwChunkGroupSetName(RwChunkGroup *grp, const RwChar *name);
RwUInt32 RwChunkGroupStreamGetSize(const RwChunkGroup *grp);
RwBool RwEngineClose(void);
RwInt32 RwEngineGetCurrentSubSystem(void);
RwInt32 RwEngineGetCurrentVideoMode(void);
RwBool RwEngineGetMatrixTolerances(RwMatrixTolerance *const tolerance);
RwInt32 RwEngineGetMaxTextureSize(void);
RwMetrics *RwEngineGetMetrics(void);
RwInt32 RwEngineGetNumSubSystems(void);
RwInt32 RwEngineGetNumVideoModes(void);
RwInt32 RwEngineGetPluginOffset(RwUInt32 pluginID);
RwSubSystemInfo *RwEngineGetSubSystemInfo(RwSubSystemInfo *subSystemInfo, RwInt32 subSystemIndex);
RwInt32 RwEngineGetTextureMemorySize(void);
RwUInt32 RwEngineGetVersion(void);
RwVideoMode *RwEngineGetVideoModeInfo(RwVideoMode *modeinfo, RwInt32 modeIndex);
RwBool RwEngineInit(const RwMemoryFunctions *memFuncs, RwUInt32 initFlags, RwUInt32 resArenaSize);
RwBool RwEngineOpen(RwEngineOpenParams *initParams);
RwInt32 RwEngineRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor initCB, RwPluginObjectDestructor termCB);
RwBool RwEngineSetFocus(RwBool enable);
RwBool RwEngineSetMatrixTolerances(const RwMatrixTolerance *const tolerance);
RwBool RwEngineSetSubSystem(RwInt32 subSystemIndex);
RwBool RwEngineSetVideoMode(RwInt32 modeIndex);
RwBool RwEngineStart(void);
RwBool RwEngineStop(void);
RwBool RwEngineTerm(void);
RwError *RwErrorGet(RwError *code);
RwError *RwErrorSet(RwError *code);
RwFreeList *RwFreeListCreate(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment, RwUInt32 hint);
RwFreeList *RwFreeListCreateAndPreallocateSpace(RwInt32 entrySize, RwInt32 entriesPerBlock, RwInt32 alignment, RwInt32 numBlocksToPreallocate, RwFreeList *inPlaceSpaceForFreeListStruct, RwUInt32 hint);
RwBool RwFreeListDestroy(RwFreeList *freeList);
RwFreeList *RwFreeListForAllUsed(RwFreeList *freeList, RwFreeListCallBack fpCallBack, void *pData);
RwUInt32 RwFreeListGetFlags(RwFreeList *freeList);
RwInt32 RwFreeListPurge(RwFreeList *freeList);
RwInt32 RwFreeListPurgeAllFreeLists(void);
void RwFreeListSetFlags(RwFreeList *freeList, RwUInt32 flags);
RwMatrix *RwMatrixCreate(void);
RwBool RwMatrixDestroy(RwMatrix *matrix);
RwMatrix *RwMatrixInvert(RwMatrix *dst, const RwMatrix *src);
RwMatrix *RwMatrixMultiply(RwMatrix *dst, const RwMatrix *src1, const RwMatrix *src2);
RwMatrix *RwMatrixOptimize(RwMatrix *matrix, const RwMatrixTolerance *tolerance);
RwMatrix *RwMatrixOrthoNormalize(RwMatrix *dst, const RwMatrix *src);
const RwMatrix *RwMatrixQueryRotate(const RwMatrix *matrix, RwV3d *unitAxis, RwReal *angle, RwV3d *center);
RwMatrix *RwMatrixRotate(RwMatrix *matrix, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp);
RwMatrix *RwMatrixRotateOneMinusCosineSine(RwMatrix *matrix, const RwV3d *unitAxis, RwReal oneMinusCosine, RwReal sine, RwOpCombineType combineOp);
RwMatrix *RwMatrixScale(RwMatrix *matrix, const RwV3d *scale, RwOpCombineType combineOp);
void RwMatrixSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwMatrix *RwMatrixTransform(RwMatrix *matrix, const RwMatrix *transform, RwOpCombineType combineOp);
RwMatrix *RwMatrixTranslate(RwMatrix *matrix, const RwV3d *translation, RwOpCombineType combineOp);
RwMatrix *RwMatrixUpdate(RwMatrix *matrix);
RwFileFunctions *RwOsGetFileInterface(void);
RwMemoryFunctions *RwOsGetMemoryInterface(void);
void RwPluginRegistrySetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwResEntry *RwResourcesAllocateResEntry(void *owner, RwResEntry **ownerRef, RwInt32 size, RwResEntryDestroyNotify destroyNotify);
RwBool RwResourcesEmptyArena(void);
RwBool RwResourcesFreeResEntry(RwResEntry *entry);
RwInt32 RwResourcesGetArenaSize(void);
RwInt32 RwResourcesGetArenaUsage(void);
RwBool RwResourcesSetArenaSize(RwUInt32 size);
RwBool RwStreamClose(RwStream *stream, void *pData);
RwBool RwStreamFindChunk(RwStream *stream, RwUInt32 type, RwUInt32 *lengthOut, RwUInt32 *versionOut);
RwStream *RwStreamOpen(RwStreamType type, RwStreamAccessType accessType, const void *pData);
RwUInt32 RwStreamRead(RwStream *stream, void *buffer, RwUInt32 length);
RwStream *RwStreamReadChunkHeaderInfo(RwStream *stream, RwChunkHeaderInfo *chunkHeaderInfo);
RwStream *RwStreamReadInt16(RwStream *stream, RwInt16 *ints, RwUInt32 numBytes);
RwStream *RwStreamReadInt32(RwStream *stream, RwInt32 *ints, RwUInt32 numBytes);
RwStream *RwStreamReadReal(RwStream *stream, RwReal *reals, RwUInt32 numBytes);
void RwStreamSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwStream *RwStreamSkip(RwStream *stream, RwUInt32 offset);
RwStream *RwStreamWrite(RwStream *stream, const void *buffer, RwUInt32 length);
RwStream *RwStreamWriteInt16(RwStream *stream, const RwInt16 *ints, RwUInt32 numBytes);
RwStream *RwStreamWriteInt32(RwStream *stream, const RwInt32 *ints, RwUInt32 numBytes);
RwStream *RwStreamWriteReal(RwStream *stream, const RwReal *reals, RwUInt32 numBytes);
RwReal RwV2dLength(const RwV2d *in);
RwReal RwV2dNormalize(RwV2d *out, const RwV2d *in);
RwReal RwV3dLength(const RwV3d *in);
RwReal RwV3dNormalize(RwV3d *out, const RwV3d *in);
RwV3d *RwV3dTransformPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix);
RwV3d *RwV3dTransformPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix);
RwV3d *RwV3dTransformVector(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix);
RwV3d *RwV3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numPoints, const RwMatrix *matrix);
RwReal _rwInvSqrt(const RwReal num);
RwReal _rwMatrixDeterminant(const RwMatrix *matrix);
RwReal _rwMatrixIdentityError(const RwMatrix *matrix);
RwReal _rwMatrixNormalError(const RwMatrix *matrix);
RwReal _rwMatrixOrthogonalError(const RwMatrix *matrix);
RwInt32 _rwPluginRegistryAddPlgnStrmRightsCB(RwPluginRegistry *reg, RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);
RwInt32 _rwPluginRegistryAddPlgnStrmlwysCB(RwPluginRegistry *reg, RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwInt32 _rwPluginRegistryAddPlugin(RwPluginRegistry *reg, RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 _rwPluginRegistryAddPluginStream(RwPluginRegistry *reg, RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
const RwPluginRegistry *_rwPluginRegistryCopyObject(const RwPluginRegistry *reg, void *dstObject, const void *srcObject);
const RwPluginRegistry *_rwPluginRegistryDeInitObject(const RwPluginRegistry *reg, void *object);
RwInt32 _rwPluginRegistryGetPluginOffset(const RwPluginRegistry *reg, RwUInt32 pluginID);
RwInt32 _rwPluginRegistryGetSize(const RwPluginRegistry *reg, const void *object);
const RwPluginRegistry *_rwPluginRegistryInitObject(const RwPluginRegistry *reg, void *object);
const RwPluginRegistry *_rwPluginRegistryInvokeRights(const RwPluginRegistry *reg, RwUInt32 id, void *obj, RwUInt32 extraData);
const RwPluginRegistry *_rwPluginRegistryReadDataChunks(const RwPluginRegistry *reg, RwStream *stream, void *object);
RwBool _rwPluginRegistrySetStaticPluginsSize(RwPluginRegistry *reg, RwInt32 size);
const RwPluginRegistry *_rwPluginRegistrySkipDataChunks(const RwPluginRegistry *reg, RwStream *stream);
const RwPluginRegistry *_rwPluginRegistryWriteDataChunks(const RwPluginRegistry *reg, RwStream *stream, const void *object);
void _rwResourcesPurge(void);
RwSList *_rwSListCreate(RwInt32 size, RwUInt32 hint);
RwBool _rwSListDestroy(RwSList *sList);
RwBool _rwSListDestroyArray(RwUInt8 *array);
void _rwSListDestroyEndEntries(RwSList *sList, RwInt32 amount);
RwBool _rwSListDestroyEntry(RwSList *sList, RwInt32 entry);
void _rwSListEmpty(RwSList *sList);
void *_rwSListGetArray(RwSList *sList);
void *_rwSListGetBegin(RwSList *sList);
void *_rwSListGetEnd(RwSList *sList);
void *_rwSListGetEntry(RwSList *sList, RwInt32 entry);
void *_rwSListGetNewEntries(RwSList *sList, RwInt32 count, RwUInt32 hint);
void *_rwSListGetNewEntry(RwSList *sList, RwUInt32 hint);
RwInt32 _rwSListGetNumEntries(const RwSList *sList);
RwBool _rwSListReleaseArray(RwSList *sList);
void *_rwSListToArray(RwSList *sList);
RwReal _rwSqrt(const RwReal num);
RwStream *_rwStreamInitialize(RwStream *stream, RwBool rwOwned, RwStreamType type, RwStreamAccessType accessType, const void *pData);
RwStream *_rwStreamWriteVersionedChunkHeader(RwStream *stream, RwInt32 type, RwInt32 size, RwUInt32 version, RwUInt32 buildNum);
void _rwStringClose(void);
RwBool _rwStringDestroy(RwChar *string);
RwBool _rwStringOpen(void);
RwChar *_rwStringStreamFindAndRead(RwChar *string, RwStream *stream);
RwUInt32 _rwStringStreamGetSize(const RwChar *string);
const RwChar *_rwStringStreamWrite(const RwChar *string, RwStream *stream);
RwReal _rwV3dNormalize(RwV3d *out, const RwV3d *in);
RwInt32 _rwerror(RwInt32 code, ...);

#ifdef __cplusplus
}
#endif

#endif /* RWPLCORE_H */

// FAKEMATCH (#4918): AEUserRadioTrackManager.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../Game/Audio/AEUserRadioTrackManager.h"
#include <string.h>
#include "matrix.h"
#include "Maths.h"
#include "Quaternion.h"

// The numbers left bare in this file (#4452) are Android's literals too: the subscripts of the rotations' temporaries
// (tmp and mat, each explained where it's declared), and 0 and 1 for the unit matrix

CMatrix::CMatrix(const CMatrix &m) : m_pRwMat(NULL), m_owner(false)
{
    *this = m;
}

CMatrix::CMatrix(RwMatrix *pRwMat, bool owner)
{
    m_pRwMat = NULL;
    Attach(pRwMat, owner);
}

CMatrix::~CMatrix()
{
    if (m_owner && m_pRwMat)
        RwMatrixDestroy(m_pRwMat);
}

void CMatrix::Attach(RwMatrix *pRwMat, bool owner)
{
    if (m_pRwMat && m_owner)
        RwMatrixDestroy(m_pRwMat);
    m_pRwMat = pRwMat;
    m_owner = owner;
    Update();
}

void CMatrix::AttachRW(RwMatrix *pRwMat, bool owner)
{
    if (m_pRwMat && m_owner)
        RwMatrixDestroy(m_pRwMat);
    m_pRwMat = pRwMat;
    m_owner = owner;
    UpdateRW();
}

void CMatrix::Detach()
{
    if (m_pRwMat && m_owner)
        RwMatrixDestroy(m_pRwMat);
    m_pRwMat = NULL;
}

void CMatrix::UpdateMatrix(RwMatrix *pMatrix)
{
    xx = pMatrix->right.x;
    yx = pMatrix->right.y;
    zx = pMatrix->right.z;
    xy = pMatrix->up.x;
    yy = pMatrix->up.y;
    zy = pMatrix->up.z;
    xz = pMatrix->at.x;
    yz = pMatrix->at.y;
    zz = pMatrix->at.z;
    tx = pMatrix->pos.x;
    ty = pMatrix->pos.y;
    tz = pMatrix->pos.z;
}

void CMatrix::UpdateRwMatrix(RwMatrix *pRwMatrix) const
{
    pRwMatrix->right.x = xx;
    pRwMatrix->right.y = yx;
    pRwMatrix->right.z = zx;
    pRwMatrix->up.x = xy;
    pRwMatrix->up.y = yy;
    pRwMatrix->up.z = zy;
    pRwMatrix->at.x = xz;
    pRwMatrix->at.y = yz;
    pRwMatrix->at.z = zz;
    pRwMatrix->pos.x = tx;
    pRwMatrix->pos.y = ty;
    pRwMatrix->pos.z = tz;
    RwMatrixUpdate(pRwMatrix);
}

void CMatrix::CopyOnlyMatrix(const CMatrix &m)
{
    memcpy(this, &m, sizeof(RwMatrix));
}

CMatrix &CMatrix::operator+=(const CMatrix &m)
{
    xx += m.xx;
    xy += m.xy;
    xz += m.xz;
    yx += m.yx;
    yy += m.yy;
    yz += m.yz;
    zx += m.zx;
    zy += m.zy;
    zz += m.zz;
    tx += m.tx;
    ty += m.ty;
    tz += m.tz;
    return *this;
}

void CMatrix::SetUnity()
{
    // the twelve stores written out, three to a line, as libGTASA's rows give them: SetUnity's own lines (Matrix.cpp
    // 216 to 219, each with stores at :5 and :27, two `xx = 0.0f; ` widths apart), not ResetOrientation's (222 to 227),
    // which Android's call would put there. Calling ResetOrientation, defined below, made cl hold SetUnity to the
    // unit's end; the original has it in place (59ae70, ahead of ResetOrientation at 59aea0)
    xx = 1.0f; yx = 0.0f; zx = 0.0f;
    xy = 0.0f; yy = 1.0f; zy = 0.0f;
    xz = 0.0f; yz = 0.0f; zz = 1.0f;
    tx = 0.0f; ty = 0.0f; tz = 0.0f;
}

void CMatrix::ResetOrientation()
{
    xx = 1.0f;
    yx = 0.0f;
    zx = 0.0f;
    xy = 0.0f;
    yy = 1.0f;
    zy = 0.0f;
    xz = 0.0f;
    yz = 0.0f;
    zz = 1.0f;
}

void CMatrix::SetScale(float s)
{
    xx = s;
    yx = 0.0f;
    zx = 0.0f;
    xy = 0.0f;
    yy = s;
    zy = 0.0f;
    xz = 0.0f;
    yz = 0.0f;
    zz = s;
    tx = 0.0f;
    ty = 0.0f;
    tz = 0.0f;
}

void CMatrix::SetScale(float sx, float sy, float sz)
{
    xx = sx;
    yx = 0.0f;
    zx = 0.0f;
    xy = 0.0f;
    yy = sy;
    zy = 0.0f;
    xz = 0.0f;
    yz = 0.0f;
    zz = sz;
    tx = 0.0f;
    ty = 0.0f;
    tz = 0.0f;
}

// libGTASA's DWARF names the parameters tx, ty and tz, after the members they set, so the members are reached through
// this->. SetTranslate has no inlined ResetOrientation or SetTranslateOnly: its stores are on its own lines, three
// to a line (`xx = 1.0f; yx = 0.0f; zx = 0.0f;`), then `this->tx = tx; ...` (the stm at 250:11, the column of `=`
// after `this->tx`). An r15c splice of this text into Android's file gives libGTASA's rows exactly.
void CMatrix::SetTranslate(float tx, float ty, float tz)
{
    xx = 1.0f;
    yx = 0.0f;
    zx = 0.0f;
    xy = 0.0f;
    yy = 1.0f;
    zy = 0.0f;
    xz = 0.0f;
    yz = 0.0f;
    zz = 1.0f;
    this->tx = tx;
    this->ty = ty;
    this->tz = tz;
}

void CMatrix::SetTranslateOnly(float tx, float ty, float tz)
{
    this->tx = tx;
    this->ty = ty;
    this->tz = tz;
}

void CMatrix::SetRotateXOnly(float a)
{
    float ca = CMaths::Cos(a);
    float sa = CMaths::Sin(a);
    xx = 1.0f;
    yx = 0.0f;
    zx = 0.0f;
    xy = 0.0f;
    yy = ca;
    zy = sa;
    xz = 0.0f;
    yz = -sa;
    zz = ca;
}

void CMatrix::SetRotateYOnly(float a)
{
    float ca = CMaths::Cos(a);
    float sa = CMaths::Sin(a);
    xx = ca;
    yx = 0.0f;
    zx = -sa;
    xy = 0.0f;
    yy = 1.0f;
    zy = 0.0f;
    xz = sa;
    yz = 0.0f;
    zz = ca;
}

void CMatrix::SetRotateZOnly(float a)
{
    float ca = CMaths::Cos(a);
    float sa = CMaths::Sin(a);
    xx = ca;
    yx = sa;
    zx = 0.0f;
    xy = -sa;
    yy = ca;
    zy = 0.0f;
    xz = 0.0f;
    yz = 0.0f;
    zz = 1.0f;
}

void CMatrix::SetRotateX(float a)
{
    SetRotateXOnly(a);
    tx = 0.0f;
    ty = 0.0f;
    tz = 0.0f;
}

void CMatrix::SetRotateY(float a)
{
    SetRotateYOnly(a);
    tx = 0.0f;
    ty = 0.0f;
    tz = 0.0f;
}

void CMatrix::SetRotateZ(float a)
{
    SetRotateZOnly(a);
    tx = 0.0f;
    ty = 0.0f;
    tz = 0.0f;
}

void CMatrix::SetRotate(float ax, float ay, float az)
{
    float cax = CMaths::Cos(ax);
    float sax = CMaths::Sin(ax);
    float cay = CMaths::Cos(ay);
    float say = CMaths::Sin(ay);
    float caz = CMaths::Cos(az);
    float saz = CMaths::Sin(az);

    float saz_x_sax = saz * sax;
    float caz_x_sax = caz * sax;

    xx = cay * caz - saz_x_sax * say;
    yx = cay * saz + caz_x_sax * say;
    zx = -cax * say;
    // not -cax * saz: its fneg would be shared with zx's (fneg + fmul on arm64, where the original has two fnmul);
    // which spelling is unconfirmed (-(cax * saz) gives the same code)
    xy = -saz * cax;
    yy = cax * caz;
    zy = sax;
    xz = say * caz + saz_x_sax * cay;
    yz = say * saz - caz_x_sax * cay;
    zz = cax * cay;
    tx = 0.0f;
    ty = 0.0f;
    tz = 0.0f;
}

void CMatrix::RotateX(float a)
{
    float ca = CMaths::Cos(a);
    float sa = CMaths::Sin(a);
    // The original wrote two statements per line (402-405); the second one's products sit at columns 42 (sa) and 52 (ca)
    float tmp[8];  // the four rows' two members the rotation changes, in order
    tmp[0] = ca * yx - sa * zx;
    tmp[1] = sa * yx + ca * zx;
    tmp[2] = ca * yy - sa * zy;
    tmp[3] = sa * yy + ca * zy;
    tmp[4] = ca * yz - sa * zz;
    tmp[5] = sa * yz + ca * zz;
    tmp[6] = ca * ty - sa * tz;
    tmp[7] = sa * ty + ca * tz;

    yx = tmp[0];
    zx = tmp[1];
    yy = tmp[2];
    zy = tmp[3];
    yz = tmp[4];
    zz = tmp[5];
    ty = tmp[6];
    tz = tmp[7];
}

void CMatrix::RotateY(float a)
{
    float ca = CMaths::Cos(a);
    float sa = CMaths::Sin(a);

    // The original wrote two statements per line (424-427); the columns put a unary minus before the second one's
    // sa (its operators sit one column further right than RotateX's), which gives Reassociate the xx * sa order
    float tmp[8];  // the four rows' two members the rotation changes, in order
    tmp[0] = ca * xx + sa * zx;
    tmp[1] = -sa * xx + ca * zx;
    tmp[2] = ca * xy + sa * zy;
    tmp[3] = -sa * xy + ca * zy;
    tmp[4] = ca * xz + sa * zz;
    tmp[5] = -sa * xz + ca * zz;
    tmp[6] = ca * tx + sa * tz;
    tmp[7] = -sa * tx + ca * tz;

    xx = tmp[0];
    zx = tmp[1];
    xy = tmp[2];
    zy = tmp[3];
    xz = tmp[4];
    zz = tmp[5];
    tx = tmp[6];
    tz = tmp[7];
}

void CMatrix::RotateZ(float a)
{
    float ca = CMaths::Cos(a);
    float sa = CMaths::Sin(a);
    // The original wrote two statements per line (446-449); the second one's products sit at columns 42 (sa) and 52 (ca)
    float tmp[8];  // the four rows' two members the rotation changes, in order
    tmp[0] = ca * xx - sa * yx;
    tmp[1] = sa * xx + ca * yx;
    tmp[2] = ca * xy - sa * yy;
    tmp[3] = sa * xy + ca * yy;
    tmp[4] = ca * xz - sa * yz;
    tmp[5] = sa * xz + ca * yz;
    tmp[6] = ca * tx - sa * ty;
    tmp[7] = sa * tx + ca * ty;

    xx = tmp[0];
    yx = tmp[1];
    xy = tmp[2];
    yy = tmp[3];
    xz = tmp[4];
    yz = tmp[5];
    tx = tmp[6];
    ty = tmp[7];
}

void CMatrix::Rotate(float ax, float ay, float az)
{
    // The DWARF's locals: the rotation in mat, the product in tmp, then stored
    float cax = CMaths::Cos(ax);
    float sax = CMaths::Sin(ax);
    float cay = CMaths::Cos(ay);
    float say = CMaths::Sin(ay);
    float caz = CMaths::Cos(az);
    float saz = CMaths::Sin(az);

    float saz_x_sax = saz * sax;
    float caz_x_sax = caz * sax;

    float mat[9];  // the rotation's 3 x 3, row by row; tmp below is the product's four rows of three
    mat[0] = cay * caz - saz_x_sax * say;
    mat[1] = cay * saz + caz_x_sax * say;
    mat[2] = -say * cax;
    mat[3] = -saz * cax;
    mat[4] = cax * caz;
    mat[5] = sax;
    mat[6] = say * caz + saz_x_sax * cay;
    mat[7] = say * saz - caz_x_sax * cay;
    mat[8] = cax * cay;

    float tmp[12];
    tmp[0] = mat[0] * xx + mat[3] * yx + mat[6] * zx;
    tmp[1] = mat[1] * xx + mat[4] * yx + mat[7] * zx;
    tmp[2] = mat[2] * xx + mat[5] * yx + mat[8] * zx;
    tmp[3] = mat[0] * xy + mat[3] * yy + mat[6] * zy;
    tmp[4] = mat[1] * xy + mat[4] * yy + mat[7] * zy;
    tmp[5] = mat[2] * xy + mat[5] * yy + mat[8] * zy;
    tmp[6] = mat[0] * xz + mat[3] * yz + mat[6] * zz;
    tmp[7] = mat[1] * xz + mat[4] * yz + mat[7] * zz;
    tmp[8] = mat[2] * xz + mat[5] * yz + mat[8] * zz;
    tmp[9] = mat[0] * tx + mat[3] * ty + mat[6] * tz;
    tmp[10] = mat[1] * tx + mat[4] * ty + mat[7] * tz;
    tmp[11] = mat[2] * tx + mat[5] * ty + mat[8] * tz;

    xx = tmp[0];
    yx = tmp[1];
    zx = tmp[2];
    xy = tmp[3];
    yy = tmp[4];
    zy = tmp[5];
    xz = tmp[6];
    yz = tmp[7];
    zz = tmp[8];
    tx = tmp[9];
    ty = tmp[10];
    tz = tmp[11];
}

void CMatrix::Reorthogonalise()
{
    CVector TempUp, TempRight, TempForward;
    float Length, RLength;

    TempUp.x = yx * zy - zx * yy;
    TempUp.y = zx * xy - xx * zy;
    TempUp.z = xx * yy - yx * xy;

    Length = CMaths::Sqrt(TempUp.x * TempUp.x + TempUp.y * TempUp.y + TempUp.z * TempUp.z);
    RLength = 1.0f / Length;
    TempUp.x *= RLength;
    TempUp.y *= RLength;
    TempUp.z *= RLength;

    TempRight.x = yy * TempUp.z - zy * TempUp.y;
    TempRight.y = zy * TempUp.x - xy * TempUp.z;
    TempRight.z = xy * TempUp.y - yy * TempUp.x;

    Length = CMaths::Sqrt(TempRight.x * TempRight.x + TempRight.y * TempRight.y + TempRight.z * TempRight.z);
    RLength = 1.0f / Length;
    TempRight.x *= RLength;
    TempRight.y *= RLength;
    TempRight.z *= RLength;

    TempForward.x = TempUp.y * TempRight.z - TempUp.z * TempRight.y;
    TempForward.y = TempUp.z * TempRight.x - TempUp.x * TempRight.z;
    TempForward.z = TempUp.x * TempRight.y - TempUp.y * TempRight.x;

    xx = TempRight.x;
    yx = TempRight.y;
    zx = TempRight.z;
    xy = TempForward.x;
    yy = TempForward.y;
    zy = TempForward.z;
    xz = TempUp.x;
    yz = TempUp.y;
    zz = TempUp.z;
}

void CMatrix::ForceUpVector(CVector NewUp)
{
    // the arm64 line table's columns: the original aligns the y rows under the other rows' leading minus signs
    CVector TempRight, TempForward;

    TempRight.x = -NewUp.y * zy + NewUp.z * yy;
    TempRight.y = NewUp.x * zy - NewUp.z * xy;
    TempRight.z = -NewUp.x * yy + NewUp.y * xy;

    TempForward.x = NewUp.y * TempRight.z - NewUp.z * TempRight.y;
    TempForward.y = -NewUp.x * TempRight.z + NewUp.z * TempRight.x;
    TempForward.z = NewUp.x * TempRight.y - NewUp.y * TempRight.x;

    xx = TempRight.x;
    yx = TempRight.y;
    zx = TempRight.z;
    xy = TempForward.x;
    yy = TempForward.y;
    zy = TempForward.z;
    xz = NewUp.x;
    yz = NewUp.y;
    zz = NewUp.z;
}

// PC-only function with no name or use in any source (was FAKEMATCH #3016; closed as unimprovable, maintainer 2026-11-19)
// MatrixReturnThis is the copy of a thiscall function of an unknown class that returns its object
// (`mov eax, ecx`), which nothing in the exe calls. Without the class it's a free function with an invented name,
// and `__fastcall` passes its object in ecx as `this` would be.
// real name unknown: named from what it does; nothing calls it (was sub_59B890)
void *__fastcall MatrixReturnThis(void *p)
{
    return p;
}

void CMatrix::CheckIntegrity()
{
}

CMatrix Invert(const CMatrix &m)
{
    CMatrix mat;
    return Invert(m, mat);
}

RwMatrix *CMatrix::CopyToRwMatrix(RwMatrix *pMatrix) const
{
    pMatrix->right = *(const RwV3d *)&xx;
    pMatrix->up = *(const RwV3d *)&xy;
    pMatrix->at = *(const RwV3d *)&xz;
    pMatrix->pos = *(const RwV3d *)&tx;
    RwMatrixUpdate(pMatrix);
    return pMatrix;
}

CMatrix &Invert(const CMatrix &m, CMatrix &output)
{
    output.tx = 0.0f;
    output.ty = 0.0f;
    output.tz = 0.0f;
    output.xx = m.xx;
    output.yx = m.xy;
    output.zx = m.xz;
    output.xy = m.yx;
    output.yy = m.yy;
    output.zy = m.yz;
    output.xz = m.zx;
    output.yz = m.zy;
    output.zz = m.zz;
    output.tx += output.xx * m.tx;
    output.ty += output.yx * m.tx;
    output.tz += output.zx * m.tx;
    output.tx += output.xy * m.ty;
    output.ty += output.yy * m.ty;
    output.tz += output.zy * m.ty;
    output.tx += output.xz * m.tz;
    output.ty += output.yz * m.tz;
    output.tz += output.zz * m.tz;
    output.tx *= -1.0f;
    output.ty *= -1.0f;
    output.tz *= -1.0f;
    return output;
}

CMatrix operator*(const CMatrix &m1, const CMatrix &m2)
{
    CMatrix mat;
    mat.xx = m1.xx * m2.xx + m1.xy * m2.yx + m1.xz * m2.zx;
    mat.yx = m1.yx * m2.xx + m1.yy * m2.yx + m1.yz * m2.zx;
    mat.zx = m1.zx * m2.xx + m1.zy * m2.yx + m1.zz * m2.zx;
    mat.xy = m1.xx * m2.xy + m1.xy * m2.yy + m1.xz * m2.zy;
    mat.yy = m1.yx * m2.xy + m1.yy * m2.yy + m1.yz * m2.zy;
    mat.zy = m1.zx * m2.xy + m1.zy * m2.yy + m1.zz * m2.zy;
    mat.xz = m1.xx * m2.xz + m1.xy * m2.yz + m1.xz * m2.zz;
    mat.yz = m1.yx * m2.xz + m1.yy * m2.yz + m1.yz * m2.zz;
    mat.zz = m1.zx * m2.xz + m1.zy * m2.yz + m1.zz * m2.zz;
    mat.tx = m1.xx * m2.tx + m1.xy * m2.ty + m1.xz * m2.tz + m1.tx;
    mat.ty = m1.yx * m2.tx + m1.yy * m2.ty + m1.yz * m2.tz + m1.ty;
    mat.tz = m1.zx * m2.tx + m1.zy * m2.ty + m1.zz * m2.tz + m1.tz;
    return mat;
}

CMatrix operator+(const CMatrix &m1, const CMatrix &m2)
{
    CMatrix mat;
    mat.xx = m1.xx + m2.xx;
    mat.yx = m1.yx + m2.yx;
    mat.zx = m1.zx + m2.zx;
    mat.xy = m1.xy + m2.xy;
    mat.yy = m1.yy + m2.yy;
    mat.zy = m1.zy + m2.zy;
    mat.xz = m1.xz + m2.xz;
    mat.yz = m1.yz + m2.yz;
    mat.zz = m1.zz + m2.zz;
    mat.tx = m1.tx + m2.tx;
    mat.ty = m1.ty + m2.ty;
    mat.tz = m1.tz + m2.tz;
    return mat;
}

// The right and forward axes are kept as signed bytes scaled by 127 (they're unit vectors); the up axis is their
// cross product, and Reorthogonalise squares the three up again
void CCompressedMatrixNotAligned::DecompressIntoFullMatrix(CMatrix &Matrix)
{
    CVector ThirdVec;

    Matrix.xx = Matrix_xx / COMPRESSED_MATRIX_SCALE;
    Matrix.yx = Matrix_yx / COMPRESSED_MATRIX_SCALE;
    Matrix.zx = Matrix_zx / COMPRESSED_MATRIX_SCALE;
    Matrix.xy = Matrix_xy / COMPRESSED_MATRIX_SCALE;
    Matrix.yy = Matrix_yy / COMPRESSED_MATRIX_SCALE;
    Matrix.zy = Matrix_zy / COMPRESSED_MATRIX_SCALE;

    ThirdVec = CrossProduct(Matrix.GetRight(), Matrix.GetForward());
    Matrix.xz = ThirdVec.x;
    Matrix.yz = ThirdVec.y;
    Matrix.zz = ThirdVec.z;

    Matrix.tx = CoorX;
    Matrix.ty = CoorY;
    Matrix.tz = CoorZ;

    Matrix.Reorthogonalise();
}

void CCompressedMatrixNotAligned::CompressFromFullMatrix(CMatrix &Matrix)
{
    // the ports (#4427, ubG): PC's low bits of __ftol2's 64-bit integer (dma.h's ClFtol); an axis component past
    // 1 (a scaled or sheared matrix; 129-370 seen) wraps
    Matrix_xx = (Int8)ClFtol(Matrix.xx * COMPRESSED_MATRIX_SCALE);
    Matrix_yx = (Int8)ClFtol(Matrix.yx * COMPRESSED_MATRIX_SCALE);
    Matrix_zx = (Int8)ClFtol(Matrix.zx * COMPRESSED_MATRIX_SCALE);
    Matrix_xy = (Int8)ClFtol(Matrix.xy * COMPRESSED_MATRIX_SCALE);
    Matrix_yy = (Int8)ClFtol(Matrix.yy * COMPRESSED_MATRIX_SCALE);
    Matrix_zy = (Int8)ClFtol(Matrix.zy * COMPRESSED_MATRIX_SCALE);
    CoorX = Matrix.tx;
    CoorY = Matrix.ty;
    CoorZ = Matrix.tz;
}

// Update, UpdateRW, operator= and SetRotate(const CQuaternion &) are defined here, after the functions they call, as
// the original's addresses have them (59bb60 to 59bbf0, after CompressFromFullMatrix and ahead of the constructors).
// Android and libGTASA define them higher up (Matrix.cpp 118, 146, 175 and 344), where cl holds the first three to the
// unit's end on the callees below them; without the precompiled header (#3750) nothing holds SetRotate there, and it
// came out ahead of its place
void CMatrix::Update()
{
    UpdateMatrix(m_pRwMat);
}

void CMatrix::UpdateRW() const
{
    if (m_pRwMat)
        UpdateRwMatrix(m_pRwMat);
}

CMatrix &CMatrix::operator=(const CMatrix &m)
{
    // the 16 floats, keeping this matrix's own RwMatrix pointer and owner flag (UpdateRW copies them into it)
    memcpy(this, &m, sizeof(RwMatrix));
    UpdateRW();
    return *this;
}

void CMatrix::SetRotate(const CQuaternion &q)
{
    // Android reads q's members in each product. The original copies q.z and q.w to stack slots with integer moves
    // before any arithmetic, which is how cl initialises float locals from memory: local copies of the members, as
    // docs/symptoms/2026-11-12-1732's operand kinds expect where Android's text can't give the code
    // libGTASA's DWARF declares each local on a line of its own and names the products xx ... wz, which shadow the
    // members, so the stores go through GetRight(), GetForward() and GetUp(): an r15c splice of this form gives
    // libGTASA's rows and columns exactly (`this->xx = ...` puts every store at another column)
    float x = q.x;
    float y = q.y;
    float z = q.z;
    float w = q.w;

    float x2 = x + x;
    float y2 = y + y;
    float z2 = z + z;

    float xx = x * x2;
    float xy = x * y2;
    float xz = x * z2;

    float yy = y * y2;
    float yz = y * z2;
    float zz = z * z2;

    float wx = w * x2;
    float wy = w * y2;
    float wz = w * z2;

    GetRight().x = 1.0f - (yy + zz);
    GetRight().y = xy + wz;
    GetRight().z = xz - wy;

    GetForward().x = xy - wz;
    GetForward().y = 1.0f - (xx + zz);
    GetForward().z = yz + wx;

    GetUp().x = xz + wy;
    GetUp().y = yz - wx;
    GetUp().z = 1.0f - (xx + yy);
}

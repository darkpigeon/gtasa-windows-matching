#include <rwcore.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/driver/common/palquant.c#1 $";

/* The octree palette quantiser (the SDK's driver/common/palquant.obj in rwcore.lib, stamped 48 build 9044, which has the
   same bytes as the game). Android's palquant.cpp is another version of it (a fixed depth of 5, its own structures), so
   PC's comes from the asm, with the SDK header's structures and the SDK object's names, following Android's where the
   two agree.

   The bare 3s are the channels (#4452): a box's corners and origins (col0, col1, origin, suborigin) and the cut arrays
   are indexed 0-3 for red, green, blue and alpha, written out a channel a line as the original's are, and
   FindBestCut's channel argument counts the same way. 255.99f takes a channel mean in [0, 1] to 0-255 without
   reaching 256, 255 clamps it, image depths (4, 8, 32) are bits a pixel, and 0xf0 keeps the first of a byte's two
   packed 4-bit pixels */

/* The channels a colour box and an origin have: red, green, blue and alpha (rwcore.h's _rwPalQuantRGBABox has col0[4]
   and col1[4]) (#4452) */
#define RWPALQUANT_NUMCHANNELS 4 /* real name unknown */

typedef RwUInt32 OctantMap;

/* Each level of the tree splits on one bit of each of the 4 channels: 4 bits of an OctantMap, and 16 children
   (_rwPalQuantBranchNode's dir[16] in rwcore.h) */
#define RWPALQUANT_BRANCHBITS 4 /* real name unknown */
#define RWPALQUANT_NUMBRANCHES (1 << RWPALQUANT_BRANCHBITS) /* real name unknown */

/* The tree's depth until RwPalQuantSetMaxDepth sets another (at most rwcore.h's RWPALQUANT_MAXDEPTH) */
#define RWPALQUANT_DEFAULTDEPTH 6 /* real name unknown */

/* How LeafAddPixel weighs red and blue against green and alpha, and RepresentativeColor's inverses that undo it */
#define RWPALQUANT_REDWEIGHT 0.50936967f /* real name unknown */
#define RWPALQUANT_BLUEWEIGHT 0.19420783f /* real name unknown */
#define RWPALQUANT_INVREDWEIGHT 1.9632107f /* real name unknown */
#define RWPALQUANT_INVBLUEWEIGHT 5.1491227f /* real name unknown */

/* The tree nodes' free list's block size, in nodes */
#define RWPALQUANT_FREELISTBLOCKSIZE 1024 /* real name unknown */

static RwUInt32 QuantDepth = RWPALQUANT_DEFAULTDEPTH;

/* splice[v] spreads v's QuantDepth bits one per nibble, most significant bit in the lowest nibble; v is a channel value
   shifted down to QuantDepth bits, so below 1 << RWPALQUANT_MAXDEPTH */
static OctantMap splice[1 << RWPALQUANT_MAXDEPTH];

static void RepresentativeColor(RwRGBA *color, _rwPalQuantLeafNode *Leaf);

void RwPalQuantSetMaxDepth(RwUInt32 depth)
{
    QuantDepth = (RwUInt8)depth;
}

RwUInt32 RwPalQuantGetMaxDepth(void)
{
    return QuantDepth;
}

static void InitLeaf(_rwPalQuantLeafNode *Leaf)
{
    Leaf->palIndex = 0;
    Leaf->weight = 0.0f;
    Leaf->ac.red = 0.0f;
    Leaf->ac.green = 0.0f;
    Leaf->ac.blue = 0.0f;
    Leaf->ac.alpha = 0.0f;
    Leaf->var = 0.0f;
}

static void InitBranch(_rwPalQuantBranchNode *node)
{
    RwInt32 i;

    for (i = 0; i < RWPALQUANT_NUMBRANCHES; i++)
    {
        node->dir[i] = NULL;
    }
}

static _rwPalQuantOctNode *CreateCube(RwPalQuant *pq)
{
    return (_rwPalQuantOctNode *)RwFreeListAlloc(pq->cubefreelist, rwMEMHINTDUR_EVENT | rwID_DRIVERMODULE);
}

static void LeafAddPixel(_rwPalQuantLeafNode *Leaf, RwRGBA *color, RwReal weight)
{
    RwUInt8 mask;
    RwRGBA low;
    RwRGBAReal c;

    mask = (1 << (RWPALQUANT_MAXDEPTH - QuantDepth)) - 1;
    low.red = color->red & mask;
    low.green = color->green & mask;
    low.blue = color->blue & mask;
    low.alpha = color->alpha & mask;

    RwRGBARealFromRwRGBA(&c, &low);

    c.red *= RWPALQUANT_REDWEIGHT;
    c.blue *= RWPALQUANT_BLUEWEIGHT;

    Leaf->weight += weight;
    Leaf->var += (c.red * c.red + c.green * c.green + c.blue * c.blue + c.alpha * c.alpha) * weight;
    RwRGBARealScale(&c, &c, weight);
    RwRGBARealAdd(&Leaf->ac, &Leaf->ac, &c);
}

static _rwPalQuantOctNode *AllocateToLeaf(RwPalQuant *pq, _rwPalQuantOctNode *root, OctantMap Octs, RwInt32 depth)
{
    if (depth == 0)
    {
        return root;
    }

    if (!root->Branch.dir[Octs & (RWPALQUANT_NUMBRANCHES - 1)])
    {
        _rwPalQuantOctNode *node;

        node = CreateCube(pq);
        root->Branch.dir[Octs & (RWPALQUANT_NUMBRANCHES - 1)] = node;
        InitBranch(&node->Branch);
        if (depth == 1)
        {
            InitLeaf(&node->Leaf);
        }
    }

    return AllocateToLeaf(pq, root->Branch.dir[Octs & (RWPALQUANT_NUMBRANCHES - 1)], Octs >> RWPALQUANT_BRANCHBITS, depth - 1);
}

/* The helpers are all static, as in the SDK's object (#1649); FindBestCut also needs addvolume's body ahead of it, see
   there */
static void addvolume(_rwPalQuantOctNode *root, RwInt32 *origin, RwInt32 depth, _rwPalQuantRGBABox *region,
               _rwPalQuantLeafNode *volume);
static void StatsAdd(_rwPalQuantLeafNode *dst, _rwPalQuantLeafNode *a, _rwPalQuantLeafNode *b);

/* (rwnum, 2026-11-13) The origin's components read into r, g, b and a first. VC6 numbers locals by first use
   (symptom 2026-11-13-2023), so they take numbers below width's, and its operand sort then puts width first in the
   corner sums, the original's lea [width + corner]; read straight from origin, each corner was a C2 temporary
   (ranked 64 times its number) that went ahead of width. Box members as the corners (col1 from col0) get the sums
   right too, but a spilled member keeps its own slot in the box and the frame shrinks to 0x20.

   Gives every leaf under root inside region the palette index palIndex. origin is the node's corner, in the colour
   space of QuantDepth bits a channel, and the node is 1 << depth wide */
static void RepresentativeColor(RwRGBA *color, _rwPalQuantLeafNode *Leaf)
{
    RwReal scale;
    RwRGBAReal ac;
    RwInt32 red, green, blue, alpha;

    scale = 1.0f / Leaf->weight;
    RwRGBARealScale(&ac, &Leaf->ac, scale);

    /* undo the weighting of red and blue that LeafAddPixel applied */
    ac.red *= RWPALQUANT_INVREDWEIGHT;
    ac.blue *= RWPALQUANT_INVBLUEWEIGHT;

    red = RwInt32FromRealMacro(ac.red * 255.99f);
    green = RwInt32FromRealMacro(ac.green * 255.99f);
    blue = RwInt32FromRealMacro(ac.blue * 255.99f);
    alpha = RwInt32FromRealMacro(ac.alpha * 255.99f);

    color->red = 255;
    if (red < 255)
        color->red = (RwUInt8)red;
    color->green = 255;
    if (green < 255)
        color->green = (RwUInt8)green;
    color->blue = 255;
    if (blue < 255)
        color->blue = (RwUInt8)blue;
    color->alpha = 255;
    if (alpha < 255)
        color->alpha = (RwUInt8)alpha;
}

static void assignindex(_rwPalQuantOctNode *root, RwInt32 *origin, RwInt32 depth, _rwPalQuantRGBABox *region,
                 RwInt32 palIndex)
{
    RwInt32 r, g, b, a;
    RwInt32 width;
    RwInt32 i;
    _rwPalQuantRGBABox node;

    if (!root)
    {
        return;
    }

    r = origin[0];
    g = origin[1];
    b = origin[2];
    a = origin[3];
    node.col0[0] = r;
    node.col0[1] = g;
    node.col0[2] = b;
    node.col0[3] = a;
    width = 1 << depth;
    node.col1[0] = r + width;
    node.col1[1] = g + width;
    node.col1[2] = b + width;
    node.col1[3] = a + width;

    if (node.col1[0] - region->col0[0] <= 0 || node.col1[1] - region->col0[1] <= 0 ||
        node.col1[2] - region->col0[2] <= 0 || node.col1[3] - region->col0[3] <= 0)
    {
        return;
    }

    if (node.col0[0] - region->col1[0] >= 0 || node.col0[1] - region->col1[1] >= 0 ||
        node.col0[2] - region->col1[2] >= 0 || node.col0[3] - region->col1[3] >= 0)
    {
        return;
    }

    if (depth == 0)
    {
        root->Leaf.palIndex = (RwUInt8)palIndex;
        return;
    }

    depth--;
    for (i = 0; i < RWPALQUANT_NUMBRANCHES; i++)
    {
        RwInt32 suborigin[RWPALQUANT_NUMCHANNELS];

        suborigin[0] = origin[0] + (((i >> 3) & 1) << depth);
        suborigin[1] = origin[1] + (((i >> 2) & 1) << depth);
        suborigin[2] = origin[2] + (((i >> 1) & 1) << depth);
        suborigin[3] = origin[3] + ((i & 1) << depth);

        assignindex(root->Branch.dir[i], suborigin, depth, region, palIndex);
    }
}

/* Compiled ahead of FindBestCut, which matches only with this body in the file, as VC6 then knows which registers
   addvolume uses. The components in r, g, b and a as in assignindex (see there).

   Adds the stats of the leaves under root inside region to volume */
static void addvolume(_rwPalQuantOctNode *root, RwInt32 *origin, RwInt32 depth, _rwPalQuantRGBABox *region,
               _rwPalQuantLeafNode *volume)
{
    RwInt32 r, g, b, a;
    RwInt32 width;
    RwInt32 i;
    _rwPalQuantRGBABox node;

    if (!root)
    {
        return;
    }

    r = origin[0];
    g = origin[1];
    b = origin[2];
    a = origin[3];
    node.col0[0] = r;
    node.col0[1] = g;
    node.col0[2] = b;
    node.col0[3] = a;
    width = 1 << depth;
    node.col1[0] = r + width;
    node.col1[1] = g + width;
    node.col1[2] = b + width;
    node.col1[3] = a + width;

    if (node.col1[0] - region->col0[0] <= 0 || node.col1[1] - region->col0[1] <= 0 || node.col1[2] - region->col0[2] <= 0 ||
        node.col1[3] - region->col0[3] <= 0)
    {
        return;
    }

    if (node.col0[0] - region->col1[0] >= 0 || node.col0[1] - region->col1[1] >= 0 || node.col0[2] - region->col1[2] >= 0 ||
        node.col0[3] - region->col1[3] >= 0)
    {
        return;
    }

    /* All of the node is inside: its stats are its branch's sum */
    if (node.col0[0] - region->col0[0] >= 0 && node.col0[1] - region->col0[1] >= 0 && node.col0[2] - region->col0[2] >= 0 &&
        node.col0[3] - region->col0[3] >= 0 && region->col1[0] - node.col1[0] >= 0 && region->col1[1] - node.col1[1] >= 0 &&
        region->col1[2] - node.col1[2] >= 0 && region->col1[3] - node.col1[3] >= 0)
    {
        StatsAdd(volume, volume, &root->Leaf);
        return;
    }

    if (depth > 0)
    {
        depth--;
        for (i = 0; i < RWPALQUANT_NUMBRANCHES; i++)
        {
            RwInt32 suborigin[RWPALQUANT_NUMCHANNELS];

            suborigin[0] = origin[0] + (((i >> 3) & 1) << depth);
            suborigin[1] = origin[1] + (((i >> 2) & 1) << depth);
            suborigin[2] = origin[2] + (((i >> 1) & 1) << depth);
            suborigin[3] = origin[3] + ((i & 1) << depth);

            addvolume(root->Branch.dir[i], suborigin, depth, region, volume);
        }
    }
}

/* dst = a + b: the weights and colours add, and the variance gains the spread of the two means */
static void StatsAdd(_rwPalQuantLeafNode *dst, _rwPalQuantLeafNode *a, _rwPalQuantLeafNode *b)
{
    RwReal var;

    var = a->var + b->var;
    dst->var = var;

    if (a->weight > 0.0f && b->weight > 0.0f)
    {
        RwReal ia = 1.0f / a->weight;
        RwReal ib = 1.0f / b->weight;
        RwRGBAReal ma, mb;

        RwRGBARealScale(&ma, &a->ac, ia);
        RwRGBARealScale(&mb, &b->ac, ib);
        RwRGBARealSub(&ma, &ma, &mb);

        dst->var = var + (ma.red * ma.red + ma.green * ma.green + ma.blue * ma.blue + ma.alpha * ma.alpha) / (ia + ib);
    }

    RwRGBARealAdd(&dst->ac, &a->ac, &b->ac);
    dst->weight = a->weight + b->weight;
}

/* dst = a - b, StatsAdd the other way round. Only ever inlined into FindBestCut, so the SDK's object has no symbol
   for it and the name is a placeholder; written inline there, cl multiplies each mean the other way round */
static void sub_80ba30_inline(_rwPalQuantLeafNode *dst, _rwPalQuantLeafNode *a, _rwPalQuantLeafNode *b)
{
    RwReal var;

    dst->weight = a->weight - b->weight;
    RwRGBARealSub(&dst->ac, &a->ac, &b->ac);
    var = a->var - b->var;

    if (dst->weight > 0.0f && b->weight > 0.0f)
    {
        RwReal ib = 1.0f / b->weight;
        RwReal id = 1.0f / dst->weight;
        RwRGBAReal mb, md;

        RwRGBARealScale(&mb, &b->ac, ib);
        RwRGBARealScale(&md, &dst->ac, id);
        RwRGBARealSub(&mb, &mb, &md);

        var -= (mb.red * mb.red + mb.green * mb.green + mb.blue * mb.blue + mb.alpha * mb.alpha) / (ib + id);
    }

    dst->var = var;
}

/* Halves cube along dir until the two sides' variances balance, keeping the cut with the least total in cut[dir].
   It matches only with addvolume's draft compiled ahead of it in this file; without a body for addvolume VC6 gives it
   another frame and registers */
static RwReal FindBestCut(_rwPalQuantOctNode *root, _rwPalQuantRGBABox *cube, RwInt32 dir, RwInt32 *cut,
                   _rwPalQuantLeafNode *whole)
{
    _rwPalQuantRGBABox infcube;
    RwReal best;
    RwInt32 lo, hi;

    best = whole->var;
    infcube = *cube;

    lo = cube->col0[dir];
    hi = cube->col1[dir];

    while (hi - lo > 1)
    {
        RwInt32 origin[RWPALQUANT_NUMCHANNELS] = {0, 0, 0, 0};
        _rwPalQuantLeafNode left, right;
        RwInt32 mid;

        mid = lo + ((hi - lo) >> 1);
        infcube.col1[dir] = mid;

        InitLeaf(&left);
        addvolume(root, origin, QuantDepth, &infcube, &left);

        sub_80ba30_inline(&right, whole, &left);

        if (left.weight == 0.0f)
        {
            lo = mid;
        }
        else if (right.weight == 0.0f)
        {
            hi = mid;
        }
        else
        {
            if (left.var + right.var < best)
            {
                best = left.var + right.var;
                cut[dir] = infcube.col1[dir];
            }

            if (left.var < right.var)
            {
                lo = mid;
            }
            else
            {
                hi = mid;
            }
        }
    }

    return best;
}

/* Sums the leaves' stats up the tree, turning each leaf's from its low bits to the whole colour on the way, and
   returns root's, or NULL. The NULL result in a local set at the top gets the original's xor eax, eax on entry and the
   shared epilogue, where returning NULL straight away doesn't */
static _rwPalQuantLeafNode *CalcNodeWeights(_rwPalQuantOctNode *root, RwRGBA *origin, RwInt32 depth)
{
    _rwPalQuantLeafNode *result = NULL;

    if (root)
    {
    if (depth > 0)
    {
        RwInt32 i;

        InitLeaf(&root->Leaf);

        for (i = 0; i < RWPALQUANT_NUMBRANCHES; i++)
        {
            RwRGBA suborigin;
            RwInt32 shift = depth - QuantDepth + (RWPALQUANT_MAXDEPTH - 1);
            _rwPalQuantLeafNode *leaf;

            suborigin.red = origin->red + (((i >> 3) & 1) << shift);
            suborigin.green = origin->green + (((i >> 2) & 1) << shift);
            suborigin.blue = origin->blue + (((i >> 1) & 1) << shift);
            suborigin.alpha = origin->alpha + ((i & 1) << shift);

            leaf = CalcNodeWeights(root->Branch.dir[i], &suborigin, depth - 1);
            if (leaf)
            {
                StatsAdd(&root->Leaf, &root->Leaf, leaf);
            }
        }
    }
    else
    {
        RwRGBAReal c;

        {
            RwRGBAReal *ac = &root->Leaf.ac;

            root->Leaf.var -= (ac->red * ac->red + ac->green * ac->green + ac->blue * ac->blue + ac->alpha * ac->alpha) /
                              root->Leaf.weight;
        }
        if (root->Leaf.var < 0.0f)
        {
            root->Leaf.var = 0.0f;
        }

        RwRGBARealFromRwRGBA(&c, origin);

        c.red *= RWPALQUANT_REDWEIGHT;
        c.blue *= RWPALQUANT_BLUEWEIGHT;

        RwRGBARealScale(&c, &c, root->Leaf.weight);
        RwRGBARealAdd(&root->Leaf.ac, &root->Leaf.ac, &c);
    }

    result = &root->Leaf;
    }

    return result;
}


static RwInt32 CountLeafs(_rwPalQuantOctNode *root, RwInt32 depth)
{
    RwInt32 n = 0;

    if (root)
    {
        if (depth > 0)
        {
            RwInt32 i;

            for (i = 0; i < RWPALQUANT_NUMBRANCHES; i++)
            {
                n += CountLeafs(root->Branch.dir[i], depth - 1);
            }
        }
        else
        {
            n = 1;
        }
    }

    return n;
}

/* The pixel's octant address at every level of the tree (Android's GetOctAdr), inlined into RwPalQuantAddImage */
static OctantMap GetOctAdr(RwRGBA *c)
{
    int cs = RWPALQUANT_MAXDEPTH - QuantDepth;

    return (splice[c->red >> cs] << 3) | (splice[c->green >> cs] << 2) | (splice[c->blue >> cs] << 1) |
           splice[c->alpha >> cs];
}

/* AllocateToLeaf's first level is inlined */
void RwPalQuantAddImage(RwPalQuant *pq, RwImage *img, RwReal weight)
{
    RwInt32 stride = img->stride;
    RwRGBA *palette = img->palette;
    RwUInt8 *pixels = img->cpPixels;
    RwInt32 height = img->height;
    RwInt32 x, y;

    switch (img->depth)
    {
        case 4:
        case 8:
        {
            y = height;
            while (y--)
            {
                RwUInt8 *pixel = pixels;

                x = img->width;
                while (x--)
                {
                    RwRGBA *color = &palette[*pixel];
                    OctantMap Octs;
                    _rwPalQuantOctNode *leaf;

                    Octs = GetOctAdr(color);
                    leaf = AllocateToLeaf(pq, pq->root, Octs, QuantDepth);

                    LeafAddPixel(&leaf->Leaf, color, weight);
                    pixel++;
                }

                pixels += stride;
            }
            break;
        }
        case 32:
        {
            y = height;
            while (y--)
            {
                RwRGBA *color = (RwRGBA *)pixels;

                x = img->width;
                while (x--)
                {
                    OctantMap Octs;
                    _rwPalQuantOctNode *leaf;

                    Octs = GetOctAdr(color);
                    leaf = AllocateToLeaf(pq, pq->root, Octs, QuantDepth);

                    LeafAddPixel(&leaf->Leaf, color, weight);
                    color++;
                }

                pixels += stride;
            }
            break;
        }
    }
}

static RwInt32 ExtractNodes(_rwPalQuantOctNode *root, RwRGBA *palette, RwInt32 nodeIndex, RwInt32 depth)
{
    if (root)
    {
        if (depth > 0)
        {
            RwInt32 i;

            for (i = 0; i < RWPALQUANT_NUMBRANCHES; i++)
            {
                nodeIndex = ExtractNodes(root->Branch.dir[i], palette, nodeIndex, depth - 1);
            }
        }
        else
        {
            RepresentativeColor(&palette[nodeIndex], &root->Leaf);
            root->Leaf.palIndex = (RwUInt8)nodeIndex;
            nodeIndex++;
        }
    }

    return nodeIndex;
}

/* RwPalQuantResolvePalette's two helpers, inlined into it, so the SDK's object has no symbol for them: Android's
   palquant (a later revision, another algorithm) has nVol and nCut for the same jobs, so their names. A box's volume:
   the sums of the leaves inside it */
static __inline void
nVol(_rwPalQuantLeafNode *volume, _rwPalQuantOctNode *root, _rwPalQuantRGBABox *cube)
{
    RwInt32 origin[RWPALQUANT_NUMCHANNELS] = {0, 0, 0, 0};

    InitLeaf(volume);
    addvolume(root, origin, QuantDepth, cube, volume);
}

/* Cuts set1 in two along the channel whose best cut leaves the least variance, if that's less than the whole box's,
   the other half going to set2. The parameter order is the binary's: of the 24, only those with whole ahead of set1
   give root's and the boxes' registers (solo93, 2026-11-15) */
static __inline RwBool
nCut(_rwPalQuantOctNode *root, _rwPalQuantLeafNode *whole, _rwPalQuantRGBABox *set1, _rwPalQuantRGBABox *set2)
{
    RwReal cutvar[RWPALQUANT_NUMCHANNELS];
    RwInt32 cut[RWPALQUANT_NUMCHANNELS];
    RwInt32 dir, k;

    cutvar[0] = FindBestCut(root, set1, 0, cut, whole);
    cutvar[1] = FindBestCut(root, set1, 1, cut, whole);
    cutvar[2] = FindBestCut(root, set1, 2, cut, whole);
    cutvar[3] = FindBestCut(root, set1, 3, cut, whole);

    dir = 0;
    for (k = 0; k < RWPALQUANT_NUMCHANNELS; k++)
    {
        if (cutvar[k] < cutvar[dir])
        {
            dir = k;
        }
    }

    if (cutvar[dir] < whole->var)
    {
        *set2 = *set1;
        set1->col1[dir] = set2->col0[dir] = (RwUInt8)cut[dir];

        return TRUE;
    }

    return FALSE;
}

/* (rword, 2026-11-13) Not the function order (#2285). VC6 emits a static only after its first caller, depth first in
   definition order (docs/symptoms/2026-11-13-1535-*), so the object comes out in the binary's order with
   LeafAddPixel defined ahead of AllocateToLeaf, RepresentativeColor ahead of assignindex and CountLeafs after
   CalcNodeWeights. In that order every matched function still matches and the four drafts are unchanged (1110, 2,
   398 and 919 bytes). The file is in that order since ord9 (2026-11-25, #3750) */
/* (solo73, 2026-11-14) libGTASA's _rwPalQuantResolvePalette is another algorithm (nVar, nCut, nVol and nAssign inlined,
   uniquecols and next locals), so its rows and DWARF don't apply here */
/* Picks at most maxcols colours: every leaf's, if there are few enough, or else the means of maxcols boxes cut out of
   the colour space, each cut taken from the box with the most variance, along the channel that leaves the least.
   Returns the number of colours. Matches under VC6 (solo93, 2026-11-15) with the cut and the volumes in inlined
   helpers (their parameter copies are the root the original keeps across the four FindBestCut calls and the boxes'
   pointers), CountLeafs with one return (its count is the variable the caller's numcols copies) and one return of
   numcols here, set to maxcols ahead of the last loop, whose compare then leaves it in eax */
RwInt32 RwPalQuantResolvePalette(RwRGBA *palette, RwInt32 maxcols, RwPalQuant *pq)
{
    RwRGBA rootOrigin;
    RwInt32 numcols;
    RwInt32 i;

    rootOrigin.red = 0;
    rootOrigin.green = 0;
    rootOrigin.blue = 0;
    rootOrigin.alpha = 0;
    CalcNodeWeights(pq->root, &rootOrigin, QuantDepth);

    for (i = 0; i < maxcols; i++)
    {
        palette[i].red = 0;
        palette[i].green = 0;
        palette[i].blue = 0;
        palette[i].alpha = 0;
    }

    numcols = CountLeafs(pq->root, QuantDepth);
    if (numcols <= maxcols)
    {
        ExtractNodes(pq->root, palette, 0, QuantDepth);
    }
    else
    {
        RwInt32 k;

        pq->Mcube[0].col0[0] = 0;
        pq->Mcube[0].col0[1] = 0;
        pq->Mcube[0].col0[2] = 0;
        pq->Mcube[0].col0[3] = 0;
        pq->Mcube[0].col1[0] = 1 << QuantDepth;
        pq->Mcube[0].col1[1] = 1 << QuantDepth;
        pq->Mcube[0].col1[2] = 1 << QuantDepth;
        pq->Mcube[0].col1[3] = 1 << QuantDepth;

        nVol(&pq->Mvol[0], pq->root, &pq->Mcube[0]);
        pq->Mvv[0] = pq->Mvol[0].var;

        for (i = 1; i < maxcols; i++)
        {
            RwReal maxvar = 0.0f;
            RwInt32 which = -1;

            for (k = 0; k < i; k++)
            {
                if (pq->Mvv[k] > maxvar)
                {
                    maxvar = pq->Mvv[k];
                    which = k;
                }
            }

            if (which == -1)
            {
                break;
            }

            if (nCut(pq->root, &pq->Mvol[which], &pq->Mcube[which], &pq->Mcube[i]))
            {
                nVol(&pq->Mvol[which], pq->root, &pq->Mcube[which]);
                nVol(&pq->Mvol[i], pq->root, &pq->Mcube[i]);
                pq->Mvv[which] = pq->Mvol[which].var;
                pq->Mvv[i] = pq->Mvol[i].var;
            }
            else
            {
                /* No cut helps: this box is done, and the colour goes to another one */
                pq->Mvv[which] = 0.0f;
                i--;
            }
        }

        numcols = maxcols;

        for (i = 0; i < maxcols; i++)
        {
            RwInt32 origin[RWPALQUANT_NUMCHANNELS] = {0, 0, 0, 0};

            assignindex(pq->root, origin, QuantDepth, &pq->Mcube[i], i);
            RepresentativeColor(&palette[i], &pq->Mvol[i]);
        }
    }

    return numcols;
}

/* RepresentativeColor matches under VC6 with the scale applied by RwRGBARealScale (the SDK macro's brackets make VC6 load
   each channel and multiply it by the scale on the stack, as the original does), and each channel clamped by storing
   255 and then storing the value if it's below that */
/* Android's form, with a result local; VC6 makes the recursion a tail call as the original does */
static RwUInt8 GetIndex(_rwPalQuantOctNode *root, OctantMap Octs, RwInt32 depth)
{
    RwUInt8 result;

    if (depth == 0)
    {
        result = root->Leaf.palIndex;
    }
    else
    {
        result = GetIndex(root->Branch.dir[Octs & (RWPALQUANT_NUMBRANCHES - 1)], Octs >> RWPALQUANT_BRANCHBITS, depth - 1);
    }

    return result;
}

/* (rword, 2026-11-13) Not the function order (#2285). VC6 emits a static only after its first caller, depth first in
   definition order (docs/symptoms/2026-11-13-1535-*), so the object comes out in the binary's order with
   LeafAddPixel defined ahead of AllocateToLeaf, RepresentativeColor ahead of assignindex and CountLeafs after
   CalcNodeWeights. In that order every matched function still matches and the four drafts are unchanged (1110, 2,
   398 and 919 bytes). The file is in that order since ord9 (2026-11-25, #3750) */
/* (solo73, 2026-11-14) Matches. libGTASA's line table has no macro here: each packed loop is written out, with the
   for body a block (color at 968 and 1005 in its DWARF), and each arm of the x & 1 test two statements on two lines,
   an `&=` and an `|=` whose operation and store share one column (977:43 and 978:43, 983:43 and 984:43, with
   `nodeIndex & 0x0f` at 984:56). Under VC6 the two compound assignments give the original's packed stores (the byte
   loaded ahead of the test, and the else's xor form reading it again), where Android's single `= (... & ...) | (...)`
   (its MATCHPACKED macro) was 12 instructions off. Unpacked loops and the rest are Android's.

   Gives each of img's pixels the palette index of its colour's leaf, into dstpixels, two to a byte if dstPacked.
   From Android's _rwPalQuantMatchImage with PC's QuantDepth: GetIndex is inlined one level; the shift is worked out
   with mov edx, 8 / sub edx, edi from QuantDepth loaded for each pixel (GetOctAdr's int cs gives that), and x and
   dstLinePixels are kept in the slots of dstPacked and dstdepth. Compiled in the matching build for GetIndex, the
   static only it calls (#1649) */
void RwPalQuantMatchImage(RwUInt8 *dstpixels, RwInt32 dststride, RwInt32 dstdepth, RwBool dstPacked, RwPalQuant *pq,
                          RwImage *img)
{
    RwUInt32 x, width, height, stride;
    RwUInt8 *pixels, *dstLinePixels;
    RwUInt8 nodeIndex;
    OctantMap Octs;

    stride = img->stride;
    pixels = img->cpPixels;

    if (dstdepth == 4 && dstPacked == TRUE)
    {
        switch (img->depth)
        {
            case 4:
            case 8:
            {
                RwRGBA *palette = img->palette;

                height = img->height;
                while (height--)
                {
                    RwUInt8 *srcLinePixels = pixels;

                    dstLinePixels = dstpixels;
                    width = img->width;
                    for (x = 0; x < width; x++)
                    {
                        RwRGBA *color = &palette[*srcLinePixels++];

                        Octs = GetOctAdr(color);
                        nodeIndex = GetIndex(pq->root, Octs, QuantDepth);
                        if (x & 1)
                        {
                            *dstLinePixels &= 0x0f;
                            *dstLinePixels |= nodeIndex << 4;
                            dstLinePixels++;
                        }
                        else
                        {
                            *dstLinePixels &= 0xf0;
                            *dstLinePixels |= nodeIndex & 0x0f;
                        }
                    }

                    pixels += stride;
                    dstpixels += dststride;
                }
                break;
            }
            case 32:
            {
                height = img->height;
                while (height--)
                {
                    RwRGBA *srcLinePixels = (RwRGBA *)pixels;

                    dstLinePixels = dstpixels;
                    width = img->width;
                    for (x = 0; x < width; x++)
                    {
                        RwRGBA *color = srcLinePixels++;

                        Octs = GetOctAdr(color);
                        nodeIndex = GetIndex(pq->root, Octs, QuantDepth);
                        if (x & 1)
                        {
                            *dstLinePixels &= 0x0f;
                            *dstLinePixels |= nodeIndex << 4;
                            dstLinePixels++;
                        }
                        else
                        {
                            *dstLinePixels &= 0xf0;
                            *dstLinePixels |= nodeIndex & 0x0f;
                        }
                    }

                    pixels += stride;
                    dstpixels += dststride;
                }
                break;
            }
        }
    }
    else
    {
        switch (img->depth)
        {
            case 4:
            case 8:
            {
                RwRGBA *palette = img->palette;

                height = img->height;
                while (height--)
                {
                    RwUInt8 *srcLinePixels = pixels;

                    dstLinePixels = dstpixels;
                    width = img->width;
                    while (width--)
                    {
                        RwRGBA *color = &palette[*srcLinePixels++];

                        Octs = GetOctAdr(color);
                        nodeIndex = GetIndex(pq->root, Octs, QuantDepth);
                        *dstLinePixels++ = nodeIndex;
                    }

                    pixels += stride;
                    dstpixels += dststride;
                }
                break;
            }
            case 32:
            {
                height = img->height;
                while (height--)
                {
                    RwRGBA *srcLinePixels = (RwRGBA *)pixels;

                    dstLinePixels = dstpixels;
                    width = img->width;
                    while (width--)
                    {
                        Octs = GetOctAdr(srcLinePixels++);
                        nodeIndex = GetIndex(pq->root, Octs, QuantDepth);
                        *dstLinePixels++ = nodeIndex;
                    }

                    pixels += stride;
                    dstpixels += dststride;
                }
                break;
            }
        }
    }
}

RwBool RwPalQuantInit(RwPalQuant *pq)
{
    RwUInt32 i, j, maxval;

    maxval = 1 << QuantDepth;
    for (i = 0; i < maxval; i++)
    {
        OctantMap mask = 0;

        for (j = 0; j < QuantDepth; j++)
        {
            mask |= (i & (1 << j)) ? (1 << ((QuantDepth - 1 - j) * RWPALQUANT_BRANCHBITS)) : 0;
        }

        splice[i] = mask;
    }

    pq->cubefreelist = RwFreeListCreate(sizeof(_rwPalQuantOctNode), RWPALQUANT_FREELISTBLOCKSIZE, sizeof(RwUInt32),
                                        rwMEMHINTDUR_EVENT | rwID_DRIVERMODULE);
    pq->root = CreateCube(pq);
    InitBranch(&pq->root->Branch);

    return TRUE;
}

static void DeleteOctTree(RwPalQuant *pq, _rwPalQuantOctNode *root, RwInt32 depth)
{
    if (root)
    {
        if (depth > 0)
        {
            RwInt32 i;

            for (i = 0; i < RWPALQUANT_NUMBRANCHES; i++)
            {
                DeleteOctTree(pq, root->Branch.dir[i], depth - 1);
            }
        }

        RwFreeListFree(pq->cubefreelist, root);
    }
}

void RwPalQuantTerm(RwPalQuant *pq)
{
    DeleteOctTree(pq, pq->root, QuantDepth);
    pq->root = NULL;
    RwFreeListDestroy(pq->cubefreelist);
}

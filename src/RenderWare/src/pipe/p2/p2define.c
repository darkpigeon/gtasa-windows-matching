#include "p2define.h"
#include "p2core.h"

#include <stdarg.h>
#include <string.h>
#include <stddef.h>

#include "../../plcore/baerr.h"

/* The file's own types (libGTASA's DWARF declares them in p2define.cpp; Android's p2define.h has them) */
typedef struct P2MemoryLimits P2MemoryLimits;

struct P2MemoryLimits
{
    RwUInt8 *StalacTiteBase;
    RwUInt8 *StalacMiteBase;
};

typedef struct tagTopSortData TopSortData;

struct tagTopSortData
{
    RxPipeline *pipeline;
    RwUInt32 nodesArraySlot;
};

static P2MemoryLimits gMemoryLimits;

static RxNodeDefinition *_NodeClone(RxPipelineNode *node, RxClusterDefinition *cluster2add);

void *StalacTiteAlloc(RwUInt32 size)
{
    size = (size + rxSTALACMASK) & ~rxSTALACMASK;

    gMemoryLimits.StalacTiteBase -= size;

    if (gMemoryLimits.StalacTiteBase < gMemoryLimits.StalacMiteBase)
    {
        gMemoryLimits.StalacTiteBase += size;

        RWERRORCORE((E_RW_NOMEM, size));
        return NULL;
    }

    return gMemoryLimits.StalacTiteBase;
}

void *StalacMiteAlloc(RwUInt32 size)
{
    size = (size + rxSTALACMASK) & ~rxSTALACMASK;

    gMemoryLimits.StalacMiteBase += size;

    if (gMemoryLimits.StalacMiteBase > gMemoryLimits.StalacTiteBase)
    {
        gMemoryLimits.StalacMiteBase -= size;

        RWERRORCORE((E_RW_NOMEM, size));
        return NULL;
    }

    return gMemoryLimits.StalacMiteBase - size;
}

/* lastAddress is taken from newAddress at the top of the loop, as the original does: its back jump lands on that copy
 * (805968, mov ebp, edi), and the first pass copies the NULL newAddress starts with, from the register that also clears
 * the count. Android sets lastAddress to NULL before the loop and copies at the bottom, after the count, which VC6
 * compiles as a copy at the bottom and a separate xor ebp, ebp (72 bytes off, #1838) */
RwUInt32 PipelineCalcNumUniqueClusters(RxPipeline *pipeline)
{
    RxClusterDefinition *newAddress, *lastAddress;
    RwUInt32 numUniqueClusters;
    RwUInt32 i, j;

    numUniqueClusters = 0;
    newAddress = NULL;

    for (;;)
    {
        lastAddress = newAddress;
        newAddress = (RxClusterDefinition *)0xFFFFFFFF;

        for (i = 0; i < pipeline->numNodes; i++)
        {
            RxNodeDefinition *nodeDef = pipeline->nodes[i].nodeDef;

            for (j = 0; j < nodeDef->io.numClustersOfInterest; j++)
            {
                RxClusterDefinition *address = nodeDef->io.clustersOfInterest[j].clusterDef;

                if (address > lastAddress && address < newAddress)
                {
                    newAddress = address;
                }
            }
        }

        if (newAddress == (RxClusterDefinition *)0xFFFFFFFF)
        {
            break;
        }

        numUniqueClusters++;
    }

    return numUniqueClusters;
}

/* The static helpers below are kept out of line, as in the original, only while all their callers are compiled */
static RwBool ReallocAndFixupSuperBlock(RxPipeline *pipeline, RwUInt32 newSize)
{
    void *oldBlock, *newBlock;
    RwUInt32 i;

    oldBlock = pipeline->superBlock;
    newBlock = RwRealloc(oldBlock, newSize, rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_GLOBAL | rwID_PIPEMODULE);
    if (newBlock != NULL)
    {
        const RwUInt32 numNodes = pipeline->numNodes;
        /* the ports' (#4471): the old and new blocks may be more than 2 GB apart */
        ptrdiff_t diff;

        diff = (RwUInt8 *)newBlock - (RwUInt8 *)oldBlock;

        pipeline->superBlock = newBlock;
        pipeline->superBlockSize = newSize;

        pipeline->nodes = (RxPipelineNode *)newBlock;
        if (pipeline->embeddedPacket != NULL)
            pipeline->embeddedPacket = (RxPacket *)((RwUInt8 *)pipeline->embeddedPacket + diff);
        if (pipeline->inputRequirements != NULL)
            pipeline->inputRequirements = (RxPipelineRequiresCluster *)((RwUInt8 *)pipeline->inputRequirements + diff);

        for (i = 0; i < numNodes; i++)
        {
            if (pipeline->nodes[i].outputs != NULL)
                pipeline->nodes[i].outputs = (RwUInt32 *)((RwUInt8 *)pipeline->nodes[i].outputs + diff);
            if (pipeline->nodes[i].slotClusterRefs != NULL)
                pipeline->nodes[i].slotClusterRefs =
                    (RxPipelineCluster **)((RwUInt8 *)pipeline->nodes[i].slotClusterRefs + diff);
            if (pipeline->nodes[i].slotsContinue != NULL)
                pipeline->nodes[i].slotsContinue = (RwUInt32 *)((RwUInt8 *)pipeline->nodes[i].slotsContinue + diff);
            if (pipeline->nodes[i].privateData != NULL)
                pipeline->nodes[i].privateData = (void *)((RwUInt8 *)pipeline->nodes[i].privateData + diff);
            if (pipeline->nodes[i].inputToClusterSlot != NULL)
                pipeline->nodes[i].inputToClusterSlot =
                    (RwUInt32 *)((RwUInt8 *)pipeline->nodes[i].inputToClusterSlot + diff);
            if (pipeline->nodes[i].topSortData != NULL)
                pipeline->nodes[i].topSortData =
                    (RxPipelineNodeTopSortData *)((RwUInt8 *)pipeline->nodes[i].topSortData + diff);
        }

        return TRUE;
    }

    RWERRORCORE((E_RW_NOMEM, newSize));
    return FALSE;
}

/* The node copy is a memcpy: with a structure assignment VC6 writes the fields after it through [offset + nodes] */
static RwBool LockPipelineExpandData(RxPipeline *dstPipe, RxPipeline *srcPipe)
{
    RwInt32 i;
    RwUInt32 *outputs;
    RxPipelineNodeTopSortData *topSortArray;

    if (dstPipe != srcPipe)
    {
        for (i = srcPipe->numNodes - 1; i >= 0; i--)
        {
            memcpy(&dstPipe->nodes[i], &srcPipe->nodes[i], sizeof(RxPipelineNode));

            dstPipe->nodes[i].slotClusterRefs = NULL;
            dstPipe->nodes[i].slotsContinue = NULL;
            dstPipe->nodes[i].privateData = NULL;
            dstPipe->nodes[i].inputToClusterSlot = NULL;

            if (dstPipe->nodes[i].initializationDataSize > 0)
            {
                dstPipe->nodes[i].initializationData =
                    RwMalloc(dstPipe->nodes[i].initializationDataSize, rwMEMHINTDUR_EVENT | rwID_PIPEMODULE);
                if (dstPipe->nodes[i].initializationData == NULL)
                {
                    RWERRORCORE((E_RW_NOMEM, dstPipe->nodes[i].initializationDataSize));
                    return FALSE;
                }

                memcpy(dstPipe->nodes[i].initializationData, srcPipe->nodes[i].initializationData,
                       dstPipe->nodes[i].initializationDataSize);
            }
        }

        dstPipe->numNodes = srcPipe->numNodes;
    }

    outputs = (RwUInt32 *)&dstPipe->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)];

    for (i = srcPipe->numNodes - 1; i >= 0; i--)
    {
        dstPipe->nodes[i].outputs = &outputs[i * RXNODEMAXOUTPUTS];
        if (srcPipe->nodes[i].outputs != NULL)
        {
            memcpy(dstPipe->nodes[i].outputs, srcPipe->nodes[i].outputs, RXNODEMAXOUTPUTS * sizeof(RwUInt32));
        }
    }

    topSortArray = (RxPipelineNodeTopSortData *)&outputs[RXPIPELINEGLOBAL(maxNodesPerPipe) * RXNODEMAXOUTPUTS];

    for (i = 0; (RwUInt32)i < srcPipe->numNodes; i++)
    {
        topSortArray[i].numIns = 0;
        topSortArray[i].numInsVisited = 0;
        topSortArray[i].req = NULL;
        dstPipe->nodes[i].topSortData = &topSortArray[i];
    }

    return TRUE;
}

/* Inlined into RxLockedPipeUnlock, its only caller, so it goes with it */
static RwUInt32 CalcNodesOutputsCompactedMemSize(RxPipeline *pipeline)
{
    RwUInt32 i, size;

    size = pipeline->numNodes * sizeof(RxPipelineNode);
    for (i = 0; i < pipeline->numNodes; i++)
    {
        /* original bug: every pass adds the first node's output count, not node i's */
        size += pipeline->nodes->numOutputs * sizeof(RwUInt32);
    }

    return size;
}

/* Inlined into RxLockedPipeUnlock, its only caller, so it goes with it. Where Android adds each node's private data
 * size unconditionally and the packet only for a non-zero cluster count, PC's inlined copy tests the size and adds it
 * (`mov esi, [ecx+34h]; test esi, esi; je; add eax, esi`) and adds the packet with no test (lea eax, [eax + edx*4]
 * then the 14h of sizeof(RxPacket) - sizeof(RxCluster), straight into the block size) */
static RwUInt32 CalcUnlockPersistentMemSize(RxPipeline *pipeline, RwUInt32 numClusters)
{
    RwUInt32 i;
    RwUInt32 blockSize;

    blockSize = 0;

    blockSize += numClusters * sizeof(RxPipelineCluster);

    blockSize += numClusters * sizeof(RxPipelineRequiresCluster);

    blockSize += pipeline->numNodes * numClusters * sizeof(RxPipelineCluster *);

    blockSize += pipeline->numNodes * (numClusters + 1) * sizeof(RwUInt32);

    for (i = 0; i < pipeline->numNodes; i++)
    {
        if (pipeline->nodes[i].nodeDef->pipelineNodePrivateDataSize)
        {
            blockSize += pipeline->nodes[i].nodeDef->pipelineNodePrivateDataSize;
        }

        blockSize += pipeline->nodes[i].nodeDef->io.numClustersOfInterest * sizeof(RwUInt32);
    }

    blockSize += sizeof(RxPacket) + (numClusters - 1) * sizeof(RxCluster);

    return blockSize;
}

static RxNodeDefinition *_NodeClone(RxPipelineNode *node, RxClusterDefinition *cluster2add)
{
    RxNodeDefinition *result;
    RxNodeDefinition *source;
    RwUInt32 destnumcli, size, i;
    RwUInt8 *block;

    source = node->nodeDef;

    if (cluster2add == NULL)
    {
        destnumcli = source->io.numClustersOfInterest;
    }
    else
    {
        destnumcli = source->io.numClustersOfInterest + 1;
    }

    size = (RwUInt32)(sizeof(RxNodeDefinition) + rxP2ALIGN(strlen(source->name) + 1) +
                      rxP2ALIGN(destnumcli * sizeof(RxClusterRef)));

    size += (rxP2ALIGN(destnumcli * sizeof(RxClusterValidityReq)) +
             rxP2ALIGN(source->io.numOutputs * sizeof(RxOutputSpec)));

    for (i = 0; i < source->io.numOutputs; i++)
    {
        size += rxP2ALIGN(strlen(source->io.outputs[i].name) + 1);
        size += rxP2ALIGN(destnumcli * sizeof(RxClusterValid));
    }

    block = (RwUInt8 *)RwMalloc(size, rwMEMHINTDUR_EVENT | rwID_PIPEMODULE);

    if (block != NULL)
    {
        result = (RxNodeDefinition *)block;
        block += sizeof(RxNodeDefinition);

        result->name = (RwChar *)block;
        block += rxP2ALIGN(strlen(source->name) + 1);
        strcpy(result->name, source->name);

        result->nodeMethods = source->nodeMethods;

        result->io.numClustersOfInterest = destnumcli;
        result->io.clustersOfInterest = (RxClusterRef *)block;
        block += rxP2ALIGN(destnumcli * sizeof(RxClusterRef));

        for (i = 0; i < source->io.numClustersOfInterest; i++)
        {
            result->io.clustersOfInterest[i].forcePresent = source->io.clustersOfInterest[i].forcePresent;

            result->io.clustersOfInterest[i].clusterDef = source->io.clustersOfInterest[i].clusterDef;

            result->io.clustersOfInterest[i].reserved = source->io.clustersOfInterest[i].reserved;
        }

        if (cluster2add != NULL)
        {
            result->io.clustersOfInterest[i].forcePresent = rxCLALLOWABSENT;

            result->io.clustersOfInterest[i].clusterDef = cluster2add;

            result->io.clustersOfInterest[i].reserved = 0;
        }

        result->io.inputRequirements = (RxClusterValidityReq *)block;
        block += rxP2ALIGN(destnumcli * sizeof(RxClusterValidityReq));
        memcpy(result->io.inputRequirements, source->io.inputRequirements,
               source->io.numClustersOfInterest * sizeof(RxClusterValidityReq));

        if (cluster2add != NULL)
        {
            result->io.inputRequirements[destnumcli - 1] = rxCLREQ_DONTWANT;
        }

        result->io.numOutputs = source->io.numOutputs;
        result->io.outputs = (RxOutputSpec *)block;
        block += rxP2ALIGN(source->io.numOutputs * sizeof(RxOutputSpec));

        for (i = 0; i < source->io.numOutputs; i++)
        {
            result->io.outputs[i].name = (RwChar *)block;
            block += rxP2ALIGN(strlen(source->io.outputs[i].name) + 1);
            strcpy(result->io.outputs[i].name, source->io.outputs[i].name);

            result->io.outputs[i].outputClusters = (RxClusterValid *)block;
            block += rxP2ALIGN(destnumcli * sizeof(RxClusterValid));
            memcpy(result->io.outputs[i].outputClusters, source->io.outputs[i].outputClusters,
                   source->io.numClustersOfInterest * sizeof(RxClusterValid));

            if (cluster2add != NULL)
            {
                result->io.outputs[i].outputClusters[destnumcli - 1] = source->io.outputs[i].allOtherClusters;
            }

            result->io.outputs[i].allOtherClusters = source->io.outputs[i].allOtherClusters;
        }

        result->pipelineNodePrivateDataSize = source->pipelineNodePrivateDataSize;
        result->editable = rxNODEDEFEDITABLE;

        result->InputPipesCnt = 0;

        if (source->InputPipesCnt == 0 && source->editable)
        {
            RwFree(source);
        }

        node->nodeDef = result;

        return result;
    }

    RWERRORCORE((E_RW_NOMEM, size));
    return NULL;
}

/* Inlined into RxPipelineNodeCloneDefinition, its only caller */
static RwUInt32 IoSpecSearchForCluster(RxIoSpec *iospec, RxClusterDefinition *clusterDef)
{
    RwUInt32 n, result = (RwUInt32)-1;

    for (n = 0; n < iospec->numClustersOfInterest; n++)
    {
        if (iospec->clustersOfInterest[n].clusterDef == clusterDef)
        {
            result = n;
            break;
        }
    }

    return result;
}

/* All three errors only set result, and the work is under one `if (result)` with one `return result;` after it (rwblk,
   VC6 blocks log). After the third error VC6 knows result is FALSE, so that path skips the result test and returns 0:
   `xor eax, eax` and a copy of the epilogue (`copy ... for jmp@<the if's line> cost=8`), as the original has it in
   place. The other two errors go through the third test, so the result test's `je` goes to the shared `mov eax, ebp`
   return, and result, also stored in the third error's block, keeps ebp (prio 25). Android's early returns (the third
   error's and `if (!result) return FALSE;`) gave the result test its own epilogue copy (132 bytes), and the work under
   the if with the third error still returning FALSE left result live through the work unreferenced, so it went to
   memory (257) */
static RwBool _NodeCreate(RxPipeline *pipeline, RxPipelineNode *node, RxNodeDefinition *nodespec)
{
    RxPipelineNodeTopSortData *topSortData;
    RwUInt32 *outputs;
    RwBool result = TRUE;
    RwUInt32 n;

    n = nodespec->io.numOutputs;

    memset(node, 0, sizeof(RxPipelineNode));

    if (n > RXNODEMAXOUTPUTS)
    {
        RWERRORCORE((E_RX_NODETOOMANYOUTPUTS));
        result = FALSE;
    }

    if (nodespec->io.numClustersOfInterest > RXNODEMAXCLUSTERSOFINTEREST)
    {
        RWERRORCORE((E_RX_NODETOOMANYCLUSTERSOFINTEREST));
        result = FALSE;
    }

    /* original bug: tests the new node's output count against the node limit, not pipeline->numNodes */
    if (n >= RXPIPELINEGLOBAL(maxNodesPerPipe))
    {
        RWERRORCORE((E_RX_PIPELINETOOMANYNODES));
        result = FALSE;
    }

    if (result)
    {
        outputs = (RwUInt32 *)&pipeline->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)];
        outputs += pipeline->numNodes * RXNODEMAXOUTPUTS;

        node->outputs = outputs;
        node->numOutputs = n;

        for (n = 0; n < node->numOutputs; n++)
        {
            *outputs++ = (RwUInt32)-1;
        }

        topSortData = (RxPipelineNodeTopSortData *)((RwUInt32 *)&pipeline->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)] +
                                                    RXPIPELINEGLOBAL(maxNodesPerPipe) * RXNODEMAXOUTPUTS);
        topSortData += pipeline->numNodes;

        topSortData->numIns = 0;
        topSortData->numInsVisited = 0;
        topSortData->req = NULL;

        node->topSortData = topSortData;
        node->initializationData = NULL;
        node->initializationDataSize = 0;

        node->nodeDef = nodespec;

        pipeline->numNodes++;
    }

    return result;
}

/* Inlined into PipelineUnlockTopSort, so it goes with it */
static void PipelineTallyInputs(RxPipeline *pipeline)
{
    RxPipelineNode *nodes;
    RwUInt32 i;

    nodes = pipeline->nodes;
    for (i = 0; i < pipeline->numNodes; i++)
    {
        if (nodes->nodeDef != NULL)
        {
            nodes->topSortData->numInsVisited = 0;

            nodes->topSortData->numIns = 0;
        }
        nodes++;
    }

    nodes = pipeline->nodes;
    for (i = 0; i < pipeline->numNodes; i++)
    {
        if (nodes->nodeDef != NULL)
        {
            if (nodes->numOutputs != 0)
            {
                int j;
                RwUInt32 *outputs = nodes->outputs;

                j = nodes->numOutputs;
                do
                {
                    if (*outputs != (RwUInt32)-1)
                    {
                        pipeline->nodes[*outputs].topSortData->numIns++;
                    }
                    outputs++;
                } while (--j);
            }
        }
        nodes++;
    }
}

/* The `curNode->numOutputs != 0` test around the last loop, which Android doesn't have, gives the original's extra test
 * and jump */
static void PipelineTopSort(TopSortData *data, RwUInt32 nodeIndex)
{
    RxPipelineNode *curNode;
    RwUInt32 i;
    RwUInt32 j;

    i = data->nodesArraySlot;

    if (i != nodeIndex)
    {
        RwUInt32 tmpOutput;
        RwUInt32 *outputsI, *outputsJ;
        RxPipelineNodeTopSortData tempTopSortData;
        RxPipelineNodeTopSortData *topSortDataI, *topSortDataJ;
        RxPipelineNode tmpNode;
        RwUInt32 k, l;

        outputsI = data->pipeline->nodes[i].outputs;
        outputsJ = data->pipeline->nodes[nodeIndex].outputs;
        for (k = 0; k < RXNODEMAXOUTPUTS; k++)
        {
            tmpOutput = outputsI[k];
            outputsI[k] = outputsJ[k];
            outputsJ[k] = tmpOutput;
        }

        data->pipeline->nodes[i].outputs = outputsJ;
        data->pipeline->nodes[nodeIndex].outputs = outputsI;

        topSortDataI = data->pipeline->nodes[i].topSortData;
        topSortDataJ = data->pipeline->nodes[nodeIndex].topSortData;
        tempTopSortData = *topSortDataI;
        *topSortDataI = *topSortDataJ;
        *topSortDataJ = tempTopSortData;

        data->pipeline->nodes[i].topSortData = topSortDataJ;
        data->pipeline->nodes[nodeIndex].topSortData = topSortDataI;

        tmpNode = data->pipeline->nodes[i];
        data->pipeline->nodes[i] = data->pipeline->nodes[nodeIndex];
        data->pipeline->nodes[nodeIndex] = tmpNode;

        for (k = 0; k < data->pipeline->numNodes; k++)
        {
            RxPipelineNode *node = &data->pipeline->nodes[k];

            for (l = 0; l < node->numOutputs; l++)
            {
                if (node->outputs[l] == i)
                {
                    node->outputs[l] = nodeIndex;
                }
                else if (node->outputs[l] == nodeIndex)
                {
                    node->outputs[l] = i;
                }
            }
        }
    }

    curNode = &data->pipeline->nodes[data->nodesArraySlot];
    data->nodesArraySlot++;

    if (curNode->numOutputs != 0)
    {
        for (j = 0; j < curNode->numOutputs; j++)
        {
            RwUInt32 outIndex = curNode->outputs[j];

            if (outIndex != (RwUInt32)-1)
            {
                RxPipelineNode *outNode = &data->pipeline->nodes[outIndex];

                outNode->topSortData->numInsVisited++;
                if (outNode->topSortData->numIns == outNode->topSortData->numInsVisited)
                {
                    PipelineTopSort(data, outIndex);
                }
            }
        }
    }
}

static RwUInt32 PipelineNode2Index(RxPipeline *pipeline, RxPipelineNode *node)
{
    RwUInt32 nodeIndex = (RwUInt32)(node - pipeline->nodes);

    if (&pipeline->nodes[nodeIndex] == node && nodeIndex < pipeline->numNodes)
    {
        return nodeIndex;
    }

    return (RwUInt32)-1;
}

/* Inlined into RxLockedPipeUnlock, its only caller, so it goes with it */
static RxPipeline *PipelineUnlockTopSort(RxPipeline *pipeline)
{
    RwUInt32 i;
    TopSortData data;

    data.pipeline = pipeline;
    data.nodesArraySlot = 0;

    PipelineTallyInputs(pipeline);

    if (pipeline->nodes[pipeline->entryPoint].topSortData->numIns != 0)
    {
        RWERRORCORE((E_RX_INVALIDENTRYPOINT));
        return NULL;
    }

    for (i = 0; i < pipeline->numNodes; i++)
    {
        if (i != pipeline->entryPoint && pipeline->nodes[i].topSortData->numIns == 0)
        {
            RWERRORCORE((E_RX_FRAGMENTEDPIPELINE));
            return NULL;
        }
    }

    PipelineTopSort(&data, pipeline->entryPoint);

    for (i = 0; i < pipeline->numNodes; i++)
    {
        if (pipeline->nodes[i].topSortData->numIns != pipeline->nodes[i].topSortData->numInsVisited)
        {
            RWERRORCORE((E_RX_CYCLICPIPELINE));
            return NULL;
        }
    }

    pipeline->entryPoint = 0;

    return pipeline;
}

RxNodeDefinition *RxPipelineNodeCloneDefinition(RxPipelineNode *node, RxClusterDefinition *cluster2add)
{
    RxNodeDefinition *result = NULL;

    if (node != NULL)
    {
        /* PC tests the index after the search, where Android returns NULL from in it: the original's NULL comes from
           result, and its not-found path (the index's -1) is threaded straight to the clone */
        RwUInt32 clusterindex = (RwUInt32)-1;

        if (cluster2add != NULL)
        {
            clusterindex = IoSpecSearchForCluster(&node->nodeDef->io, cluster2add);
        }

        if (clusterindex == (RwUInt32)-1)
        {
            result = _NodeClone(node, cluster2add);
        }
    }

    return result;
}

RwUInt32 *RxPipelineNodeFindOutputByName(RxPipelineNode *node, const RwChar *outputname)
{
    if (node != NULL && node->nodeDef != NULL && outputname != NULL)
    {
        int n;
        int numouts = node->nodeDef->io.numOutputs;
        RxOutputSpec *out;

        for (n = 0, out = node->nodeDef->io.outputs; n < numouts; n++, out++)
        {
            if (!rwstrcmp(out->name, outputname))
            {
                return &node->outputs[n];
            }
        }
    }

    return NULL;
}

RwUInt32 *RxPipelineNodeFindOutputByIndex(RxPipelineNode *node, RwUInt32 outputindex)
{
    if (node != NULL && node->nodeDef != NULL && outputindex < node->numOutputs)
    {
        return &node->outputs[outputindex];
    }

    return NULL;
}

RxPipelineNode *RxPipelineNodeFindInput(RxPipelineNode *node)
{
    if (node != NULL && node->nodeDef != NULL)
    {
        return node;
    }

    return NULL;
}

RxPipeline *RxPipelineNodeRequestCluster(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *clusterDef)
{
    if (pipeline != NULL && pipeline->locked && node != NULL && node->nodeDef != NULL && clusterDef != NULL)
    {
        RxIoSpec *iospec = &node->nodeDef->io;
        RxNodeDefinition *nodespec;
        RwUInt32 i;

        for (i = 0; i < iospec->numClustersOfInterest; i++)
        {
            if (iospec->clustersOfInterest[i].clusterDef == clusterDef)
            {
                return NULL;
            }
        }

        nodespec = _NodeClone(node, clusterDef);

        if (nodespec == NULL)
        {
            return NULL;
        }

        nodespec->io.inputRequirements[nodespec->io.numClustersOfInterest - 1] = rxCLREQ_OPTIONAL;

        return pipeline;
    }

    return NULL;
}

RxPipeline *RxPipelineNodeReplaceCluster(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *oldClusterDef,
                                         RxClusterDefinition *newClusterDef)
{
    if (pipeline != NULL && pipeline->locked && node != NULL && node->nodeDef != NULL && oldClusterDef != NULL &&
        newClusterDef != NULL)
    {
        RxIoSpec *iospec = &node->nodeDef->io;
        RwUInt32 i;

        for (i = 0; i < iospec->numClustersOfInterest; i++)
        {
            if (iospec->clustersOfInterest[i].clusterDef == oldClusterDef)
            {
                break;
            }
        }

        if (i != iospec->numClustersOfInterest)
        {
            RxNodeDefinition *nodespec = _NodeClone(node, NULL);

            if (nodespec != NULL)
            {
                nodespec->io.clustersOfInterest[i].clusterDef = newClusterDef;

                return pipeline;
            }
        }
    }

    return NULL;
}

void *RxPipelineNodeCreateInitData(RxPipelineNode *node, RwUInt32 size)
{
    if (node->initializationData != NULL)
    {
        RwFree(node->initializationData);
        node->initializationData = NULL;
        node->initializationDataSize = 0;
    }

    node->initializationData = RwMalloc(size, rwMEMHINTDUR_EVENT | rwID_PIPEMODULE);
    if (node->initializationData == NULL)
    {
        RWERRORCORE((E_RW_NOMEM, size));
        return NULL;
    }

    node->initializationDataSize = size;

    return node->initializationData;
}

void *RxPipelineNodeGetInitData(RxPipelineNode *node)
{
    return node->initializationData;
}

/* (vc6frame, 2026-11-15) Matches rwcore.lib's object. The frame (0x14) comes from PipelineUnlockTopSort's result going
   straight into a local (pipeline): VC6 gives an inlined function's address-taken locals (the three RwErrors and data)
   slots that conflict with each other when the call's value is used any other way (tested, returned, an argument),
   which made the frame 0x20 (docs/symptoms/2026-11-15-1124-*). topSortBlockSize is computed first and the outputs
   loop tests numOutputs == 0 first, as the object's instruction order and its NULL store (the tested register) show.
   (audit2) libGTASA's rows back both: 1761's one column (32) is `topSortBlockSize = ` at three tabs (clang puts both
   products on the first statement's line, and Android's depChaseBlockSize first gives 33), and the memcpy is at 1844,
   six lines after the test (1838) as with the NULL arm first. 1838's second column (45) is `if (0 == ` exactly. The
   assignment to pipeline leaves no row, and its location list is the same either way. */
RxPipeline *RxLockedPipeUnlock(RxPipeline *pipeline)
{
    if (pipeline != NULL && pipeline->locked)
    {
        if (pipeline->numNodes != 0)
        {
            RxPipelineNodeTopSortData *newTopSortData;
            RxPipelineNodeTopSortData *topSortData;
            RwUInt32 numUniqueClusters;
            RwUInt32 unlockStartBlockSize;
            RwUInt32 unlockEndBlockSize;
            RwUInt32 topSortBlockSize;
            RwUInt32 depChaseBlockSize;
            RwUInt32 totalOutputs = 0;
            RwUInt32 *newOutputs;
            RwUInt32 *outputs;
            RwBool error = FALSE;
            RwUInt32 doneNodes = 0;
            RwInt32 i;

            if (pipeline->entryPoint >= pipeline->numNodes || pipeline->nodes[pipeline->entryPoint].nodeDef == NULL)
            {
                RWERRORCORE((E_RX_INVALIDENTRYPOINT));
                return NULL;
            }

            numUniqueClusters = PipelineCalcNumUniqueClusters(pipeline);

            topSortBlockSize =
                RXPIPELINEGLOBAL(maxNodesPerPipe) *
                (sizeof(RxPipelineNode) + RXNODEMAXOUTPUTS * sizeof(RwUInt32) + sizeof(RxPipelineNodeTopSortData));
            depChaseBlockSize = RXPIPELINEGLOBAL(maxNodesPerPipe) * sizeof(RxPipelineNodeTopSortData);

            depChaseBlockSize += CalcNodesOutputsCompactedMemSize(pipeline);
            depChaseBlockSize += pipeline->numNodes * sizeof(rxReq);
            depChaseBlockSize += pipeline->numNodes * numUniqueClusters * sizeof(RwReqEntry);
            depChaseBlockSize += pipeline->numNodes * numUniqueClusters * sizeof(RwScopeTrace);
            depChaseBlockSize += CalcUnlockPersistentMemSize(pipeline, numUniqueClusters);

            unlockStartBlockSize = topSortBlockSize;
            if (depChaseBlockSize > unlockStartBlockSize)
            {
                unlockStartBlockSize = depChaseBlockSize;
            }

            if (unlockStartBlockSize > pipeline->superBlockSize)
            {
                if (!ReallocAndFixupSuperBlock(pipeline, unlockStartBlockSize))
                {
                    return NULL;
                }
            }

            gMemoryLimits.StalacTiteBase = (RwUInt8 *)pipeline->superBlock + unlockStartBlockSize;
            gMemoryLimits.StalacMiteBase = NULL;

            pipeline = PipelineUnlockTopSort(pipeline);
            if (pipeline == NULL)
            {
                return NULL;
            }

            /* Move the nodes' top-sort data to the end of the block, then pack their outputs right after the nodes */
            outputs = (RwUInt32 *)&pipeline->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)];
            topSortData = (RxPipelineNodeTopSortData *)&outputs[RXPIPELINEGLOBAL(maxNodesPerPipe) * RXNODEMAXOUTPUTS];
            topSortData += pipeline->numNodes - 1;

            newTopSortData = (RxPipelineNodeTopSortData *)((RwUInt8 *)pipeline->superBlock + unlockStartBlockSize);
            newTopSortData -= 1;

            for (i = pipeline->numNodes - 1; i >= 0; i--)
            {
                *newTopSortData = *topSortData;

                pipeline->nodes[i].topSortData = newTopSortData;

                topSortData--;
                newTopSortData--;
            }

            newOutputs = (RwUInt32 *)&pipeline->nodes[pipeline->numNodes];
            for (i = 0; (RwUInt32)i < pipeline->numNodes; i++)
            {
                if (0 == pipeline->nodes[i].numOutputs)
                {
                    pipeline->nodes[i].outputs = NULL;
                }
                else
                {
                    memcpy(newOutputs, outputs, pipeline->nodes[i].numOutputs * sizeof(RwUInt32));
                    pipeline->nodes[i].outputs = newOutputs;
                }

                outputs += RXNODEMAXOUTPUTS;
                newOutputs += pipeline->nodes[i].numOutputs;
                totalOutputs += pipeline->nodes[i].numOutputs;
            }

            /* The dependency chase's stalagmites (the data the unlocked pipeline keeps) start at &outputs[totalOutputs],
             * past the old outputs' slots rather than after the packed outputs (newOutputs): the final block keeps the
             * space between unused. Its stalactites (scratch) grow down from below the moved top-sort data. */
            gMemoryLimits.StalacMiteBase = (RwUInt8 *)&outputs[totalOutputs];
            gMemoryLimits.StalacTiteBase = (RwUInt8 *)topSortData;

            if (_rxChaseDependencies(pipeline))
            {
                return NULL;
            }

            unlockEndBlockSize = (RwUInt32)(gMemoryLimits.StalacMiteBase - (RwUInt8 *)pipeline->superBlock);

            if (!ReallocAndFixupSuperBlock(pipeline, unlockEndBlockSize))
            {
                goto failed;
            }

            for (i = 0; (RwUInt32)i < pipeline->numNodes; i++)
            {
                pipeline->nodes[i].topSortData = NULL;
            }

            /* Initialise the nodes, last to first: a definition's nodeInit runs when its first pipeline unlocks
             * (InputPipesCnt counts the unlocked pipelines using it), then the node's pipelineNodeInit. On a failure,
             * doneNodes counts the nodes after this one, which the clean-up below terminates again. */
            for (i = pipeline->numNodes - 1; i >= 0; i--)
            {
                RxNodeDefinition *nodeDef = pipeline->nodes[i].nodeDef;
                RxPipelineNode *node = &pipeline->nodes[i];

                if (nodeDef->InputPipesCnt++ == 0)
                {
                    if (NULL != nodeDef->nodeMethods.nodeInit)
                    {
                        if (!nodeDef->nodeMethods.nodeInit(nodeDef))
                        {
                            error = TRUE;
                            doneNodes = pipeline->numNodes - 1 - i;
                            break;
                        }
                    }
                }

                if (nodeDef->nodeMethods.pipelineNodeInit != NULL)
                {
                    if (!nodeDef->nodeMethods.pipelineNodeInit(node))
                    {
                        nodeDef->InputPipesCnt--;
                        if (nodeDef->InputPipesCnt == 0)
                        {
                            if (NULL != nodeDef->nodeMethods.nodeTerm)
                            {
                                nodeDef->nodeMethods.nodeTerm(nodeDef);
                            }
                        }

                        error = TRUE;
                        doneNodes = pipeline->numNodes - 1 - i;
                        break;
                    }
                }
            }

            if (!error)
            {
                for (i = pipeline->numNodes - 1; i >= 0; i--)
                {
                    RxNodeDefinition *nodeDef = pipeline->nodes[i].nodeDef;
                    RxPipelineNode *node = &pipeline->nodes[i];

                    if (nodeDef->nodeMethods.pipelineNodeConfig != NULL)
                    {
                        if (!nodeDef->nodeMethods.pipelineNodeConfig(node, pipeline))
                        {
                            error = TRUE;
                            doneNodes = pipeline->numNodes;
                            break;
                        }
                    }
                }
            }

            if (error)
            {
                for (i = pipeline->numNodes - doneNodes; (RwUInt32)i < pipeline->numNodes; i++)
                {
                    RxNodeDefinition *nodeDef = pipeline->nodes[i].nodeDef;
                    RxPipelineNode *node = &pipeline->nodes[i];

                    if (nodeDef->nodeMethods.pipelineNodeTerm != NULL)
                    {
                        nodeDef->nodeMethods.pipelineNodeTerm(node);
                    }

                    nodeDef->InputPipesCnt--;
                    if (nodeDef->InputPipesCnt == 0)
                    {
                        if (NULL != nodeDef->nodeMethods.nodeTerm)
                        {
                            nodeDef->nodeMethods.nodeTerm(nodeDef);
                        }
                    }
                }
                goto failed;
            }
        }

        pipeline->locked = FALSE;

        return pipeline;
    }

    if (pipeline == NULL)
    {
        RWERRORCORE((E_RW_NULLP));
    }
    else
    {
        RWERRORCORE((E_RX_UNLOCKEDPIPE));
    }

    return NULL;

failed:
    /* The pipeline stays locked: give its nodes their locked layout back */
    LockPipelineExpandData(pipeline, pipeline);

    return NULL;
}

RxPipeline *RxPipelineLock(RxPipeline *pipeline)
{
    if (!pipeline->locked)
    {
        RwUInt32 lockedBlockSize;

        lockedBlockSize =
            RXPIPELINEGLOBAL(maxNodesPerPipe) *
            (sizeof(RxPipelineNode) + RXNODEMAXOUTPUTS * sizeof(RwUInt32) + sizeof(RxPipelineNodeTopSortData));

        if (pipeline->nodes != NULL)
        {
            if (lockedBlockSize > pipeline->superBlockSize)
            {
                if (!ReallocAndFixupSuperBlock(pipeline, lockedBlockSize))
                {
                    return NULL;
                }
            }

            if (!LockPipelineExpandData(pipeline, pipeline))
            {
                return NULL;
            }
        }
        else
        {
            pipeline->superBlock = RwMalloc(lockedBlockSize, rwMEMHINTFLAG_RESIZABLE | rwMEMHINTDUR_EVENT | rwID_PIPEMODULE);
            if (pipeline->superBlock == NULL)
            {
                RWERRORCORE((E_RW_NOMEM, lockedBlockSize));
                return NULL;
            }

            pipeline->superBlockSize = lockedBlockSize;

            pipeline->nodes = (RxPipelineNode *)pipeline->superBlock;
        }

        pipeline->locked = TRUE;

        /* Terminate the nodes, undoing RxLockedPipeUnlock's initialisation */
        if (pipeline->nodes != NULL)
        {
            RwUInt32 n;

            for (n = 0; n < pipeline->numNodes; n++)
            {
                RxNodeMethods *nodeMethods = &pipeline->nodes[n].nodeDef->nodeMethods;

                if (nodeMethods->pipelineNodeTerm != NULL)
                {
                    nodeMethods->pipelineNodeTerm(&pipeline->nodes[n]);
                }

                pipeline->nodes[n].nodeDef->InputPipesCnt--;
                if (pipeline->nodes[n].nodeDef->InputPipesCnt == 0)
                {
                    if (nodeMethods->nodeTerm != NULL)
                    {
                        nodeMethods->nodeTerm(pipeline->nodes[n].nodeDef);
                    }
                }

                pipeline->nodes[n].slotClusterRefs = NULL;
            }
        }
    }

    return pipeline;
}

RxPipeline *RxPipelineClone(RxPipeline *pipeline)
{
    if (pipeline != NULL && !pipeline->locked)
    {
        RxPipeline *clonePipe;
        RxPipeline *result;

        clonePipe = RxPipelineCreate();

        if (clonePipe != NULL)
        {
            clonePipe->pluginId = pipeline->pluginId;
            clonePipe->pluginData = pipeline->pluginData;

            if (pipeline->numNodes == 0)
            {
                return clonePipe;
            }

            result = RxPipelineLock(clonePipe);

            if (result != NULL)
            {
                if (LockPipelineExpandData(clonePipe, pipeline))
                {
                    result = RxLockedPipeUnlock(clonePipe);

                    if (result != NULL)
                    {
                        return clonePipe;
                    }
                }
            }

            _rxPipelineDestroy(clonePipe);
        }
    }

    return NULL;
}

RxPipelineNode *RxPipelineFindNodeByName(RxPipeline *pipeline, const RwChar *name, RxPipelineNode *start,
                                         RwInt32 *nodeIndex)
{

    if (pipeline != NULL && name != NULL && pipeline->numNodes != 0)
    {
        RxPipelineNode *node = pipeline->nodes;
        RwInt32 n = pipeline->numNodes;

        if (start != NULL)
        {
            while (node != start && n > 0)
            {
                node++;
                n--;
            }

            node++;
            n--;
        }

        for (; n > 0; n--)
        {
            if (node->nodeDef != NULL)
            {
                if (!rwstrcmp(node->nodeDef->name, name))
                {
                    if (nodeIndex != NULL)
                    {
                        *nodeIndex = pipeline->numNodes - n;
                    }

                    return node;
                }
            }

            node++;
        }
    }

    if (nodeIndex != NULL)
    {
        *nodeIndex = -1;
    }

    return NULL;
}

RxPipelineNode *RxPipelineFindNodeByIndex(RxPipeline *pipeline, RwUInt32 nodeindex)
{
    if (pipeline != NULL && nodeindex < pipeline->numNodes)
    {
        return &pipeline->nodes[nodeindex];
    }

    return NULL;
}

/* The original inlines RxLockedPipeAddPath. prevnode is NULL from its declaration (the original zeroes it, in esi,
 * ahead of the too-many-nodes test; Android sets it after va_start): set after va_start, VC6 kept pipeline out of ebp
 * and merged the NULL pipeline's error into the other errors' code, where the original gives it its own. */
RxPipeline *RxLockedPipeAddFragment(RxPipeline *pipeline, RwUInt32 *firstIndex, RxNodeDefinition *nodeDef0, ...)
{
    if (pipeline != NULL && pipeline->locked)
    {
        va_list va;
        RxNodeDefinition *nodeDef;
        RwUInt32 fragLength;

        va_start(va, nodeDef0);
        fragLength = 0;
        for (nodeDef = nodeDef0; nodeDef != NULL; nodeDef = va_arg(va, RxNodeDefinition *))
        {
            fragLength++;
        }
        va_end(va);

        if (fragLength != 0)
        {
            RwUInt32 oldnumnodes, n;
            RxPipelineNode *prevnode = NULL;

            oldnumnodes = pipeline->numNodes;

            if (pipeline->numNodes + fragLength > RXPIPELINEGLOBAL(maxNodesPerPipe))
            {
                RWERRORCORE((E_RX_PIPELINETOOMANYNODES));
                return NULL;
            }

            va_start(va, nodeDef0);
            n = 0;
            for (nodeDef = nodeDef0; nodeDef != NULL; nodeDef = va_arg(va, RxNodeDefinition *))
            {
                RxPipelineNode *node = &pipeline->nodes[oldnumnodes + n];

                if (!_NodeCreate(pipeline, node, nodeDef))
                {
                    break;
                }

                if (prevnode != NULL)
                {
                    if (!RxLockedPipeAddPath(pipeline, RxPipelineNodeFindOutputByIndex(prevnode, 0),
                                             RxPipelineNodeFindInput(node)))
                    {
                        PipelineNodeDestroy(node, pipeline);
                        break;
                    }
                }

                prevnode = node;
                n++;
            }
            va_end(va);

            if (n == fragLength)
            {
                if (firstIndex != NULL)
                {
                    *firstIndex = oldnumnodes;
                }

                return pipeline;
            }
            else
            {
                while (n--)
                {
                    PipelineNodeDestroy(&pipeline->nodes[oldnumnodes + n], pipeline);
                }
            }
        }
    }
    else
    {
        if (pipeline == NULL)
        {
            RWERRORCORE((E_RW_NULLP));
        }
        else
        {
            RWERRORCORE((E_RX_UNLOCKEDPIPE));
        }
    }

    return NULL;
}

RxPipeline *RxLockedPipeReplaceNode(RxPipeline *pipeline, RxPipelineNode *node, RxNodeDefinition *nodeDef)
{
    if (pipeline != NULL && pipeline->locked && node != NULL && node->nodeDef != NULL && nodeDef != NULL)
    {
        RwUInt32 commonOuts, oldIndex, newIndex;
        RxPipelineNode *newNode;
        RwUInt32 i, j;

        newNode = &pipeline->nodes[pipeline->numNodes];
        if (!_NodeCreate(pipeline, newNode, nodeDef))
        {
            return NULL;
        }

        commonOuts = (newNode->numOutputs < node->numOutputs) ? newNode->numOutputs : node->numOutputs;

        if (commonOuts > 0)
        {
            memcpy(newNode->outputs, node->outputs, commonOuts * sizeof(RwUInt32));
        }

        /* original bug: clears the old node's surplus outputs, not newNode's (_NodeCreate already set those to -1) */
        if (commonOuts < newNode->numOutputs)
        {
            memset(&node->outputs[commonOuts], 0xFF, (newNode->numOutputs - commonOuts) * sizeof(RwUInt32));
        }

        newIndex = (RwUInt32)(newNode - pipeline->nodes);
        oldIndex = (RwUInt32)(node - pipeline->nodes);
        for (i = 0; i < pipeline->numNodes; i++)
        {
            for (j = 0; j < pipeline->nodes[i].numOutputs; j++)
            {
                if (pipeline->nodes[i].outputs[j] == oldIndex)
                {
                    pipeline->nodes[i].outputs[j] = newIndex;
                }
            }
        }

        PipelineNodeDestroy(node, pipeline);

        return pipeline;
    }

    return NULL;
}

RxPipeline *RxLockedPipeDeleteNode(RxPipeline *pipeline, RxPipelineNode *node)
{
    RwBool deletable;

    if (pipeline != NULL && pipeline->locked && node != NULL)
    {
        deletable = (node->nodeDef != NULL);

        if (deletable)
        {
            PipelineNodeDestroy(node, pipeline);

            return pipeline;
        }
    }

    return NULL;
}

RxPipeline *RxLockedPipeSetEntryPoint(RxPipeline *pipeline, RxPipelineNode *in)
{
    if (pipeline != NULL && pipeline->locked && in != NULL && in->nodeDef != NULL)
    {
        const RwUInt32 nodeIndex = PipelineNode2Index(pipeline, in);

        if (nodeIndex != (RwUInt32)-1)
        {
            pipeline->entryPoint = nodeIndex;

            return pipeline;
        }
    }

    return NULL;
}

RxPipelineNode *RxLockedPipeGetEntryPoint(RxPipeline *pipeline)
{
    RxPipelineNode *entryNode = NULL;

    if (pipeline != NULL && pipeline->locked && pipeline->entryPoint != (RwUInt32)-1)
    {
        entryNode = RxPipelineFindNodeByIndex(pipeline, pipeline->entryPoint);
    }

    return entryNode;
}

RxPipeline *RxLockedPipeAddPath(RxPipeline *pipeline, RwUInt32 *out, RxPipelineNode *in)
{
    if (pipeline != NULL && pipeline->locked && out != NULL && *out == (RwUInt32)-1 && in != NULL &&
        in->nodeDef != NULL)
    {
        const RwUInt32 nodeIndex = PipelineNode2Index(pipeline, in);

        if (nodeIndex != (RwUInt32)-1)
        {
            *out = nodeIndex;

            return pipeline;
        }
    }

    return NULL;
}

RxPipeline *RxLockedPipeDeletePath(RxPipeline *pipeline, RwUInt32 *out, RxPipelineNode *in)
{
    if (pipeline != NULL && pipeline->locked && out != NULL && in != NULL && &pipeline->nodes[*out] == in)
    {
        *out = (RwUInt32)-1;

        return pipeline;
    }

    return NULL;
}

RxPipeline *RxPipelineInsertDebugNode(RxPipeline *pipeline, RxPipelineNode *before, RxPipelineNode *after,
                                      RxNodeDefinition *debugNodeDef)
{
    if (pipeline != NULL && (before != NULL || after != NULL) && debugNodeDef != NULL)
    {
        RxLockedPipe *lpipe;
        RxPipelineNode *debugNode;
        RxClusterDefinition **clusterRefs;
        RwUInt32 i, j, numClustersToRequest;
        RwUInt32 outputNum = (RwUInt32)-1;
        RwUInt32 afterNum = (RwUInt32)-1;
        RwUInt32 debugNum = (RwUInt32)-1;

        if (before == NULL)
        {
            if (after != &pipeline->nodes[0])
            {
                return NULL;
            }
        }
        else
        {
            if (PipelineNode2Index(pipeline, before) == (RwUInt32)-1)
            {
                return NULL;
            }
        }

        if (after == NULL)
        {
            if (before->numOutputs != 0)
            {
                return NULL;
            }
        }
        else
        {
            afterNum = PipelineNode2Index(pipeline, after);
            if (afterNum == (RwUInt32)-1)
            {
                return NULL;
            }
        }

        if (before != NULL && after != NULL)
        {
            for (i = 0; i < before->numOutputs; i++)
            {
                if (before->outputs[i] == afterNum)
                {
                    outputNum = i;
                    i = before->numOutputs;
                }
            }

            if (outputNum == (RwUInt32)-1)
            {
                return NULL;
            }
        }

        clusterRefs =
            (RxClusterDefinition **)RwMalloc(pipeline->packetNumClusterSlots * 2 * sizeof(RxClusterDefinition *), rwMEMHINTDUR_FUNCTION | rwID_PIPEMODULE);
        if (clusterRefs == NULL)
        {
            RWERRORCORE((E_RW_NOMEM, pipeline->packetNumClusterSlots * 2 * sizeof(RxClusterDefinition *)));
            return NULL;
        }

        numClustersToRequest = 0;
        if (before != NULL)
        {
            for (i = 0; i < pipeline->packetNumClusterSlots; i++)
            {
                if (before->slotClusterRefs[i] != NULL)
                {
                    RxClusterDefinition *newClusterRef = before->slotClusterRefs[i]->clusterRef;

                    for (j = 0; j < numClustersToRequest; j++)
                    {
                        if (clusterRefs[j] == newClusterRef)
                        {
                            j = numClustersToRequest + 1;
                        }
                    }

                    if (j == numClustersToRequest)
                    {
                        clusterRefs[j] = newClusterRef;
                        numClustersToRequest++;
                    }
                }
            }
        }

        if (after != NULL)
        {
            for (i = 0; i < pipeline->packetNumClusterSlots; i++)
            {
                if (after->slotClusterRefs[i] != NULL)
                {
                    RxClusterDefinition *newClusterRef = after->slotClusterRefs[i]->clusterRef;

                    for (j = 0; j < numClustersToRequest; j++)
                    {
                        if (clusterRefs[j] == newClusterRef)
                        {
                            j = numClustersToRequest + 1;
                        }
                    }

                    if (j == numClustersToRequest)
                    {
                        clusterRefs[j] = newClusterRef;
                        numClustersToRequest++;
                    }
                }
            }
        }

        lpipe = RxPipelineLock(pipeline);
        if (lpipe != NULL)
        {
            /* original bug: a failed RxLockedPipeAddFragment leaves lpipe NULL, and it's used regardless */
            lpipe = RxLockedPipeAddFragment(lpipe, &debugNum, debugNodeDef, NULL);

            debugNode = &(lpipe->nodes[debugNum]);

            for (i = 0; i < numClustersToRequest; i++)
            {
                RxPipelineNodeRequestCluster(pipeline, debugNode, clusterRefs[i]);
            }

            if (before != NULL)
            {
                RxLockedPipeDeletePath(lpipe, RxPipelineNodeFindOutputByIndex(before, outputNum), after);
                RxLockedPipeAddPath(lpipe, RxPipelineNodeFindOutputByIndex(before, outputNum), debugNode);
            }

            if (after != NULL)
            {
                RxLockedPipeAddPath(lpipe, RxPipelineNodeFindOutputByIndex(debugNode, 0), after);
            }

            pipeline = RxLockedPipeUnlock(lpipe);
            if (pipeline == NULL)
            {
                _rxPipelineDestroy(lpipe);
            }

            RwFree(clusterRefs);

            return pipeline;
        }
    }

    return NULL;
}

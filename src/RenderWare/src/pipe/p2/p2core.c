#include <rwcore.h>

#include <string.h>

#include "../../plcore/baerr.h"

/* The numbers left in this file: the pipeline heap's first 4096 bytes, a pipeline's 64 nodes at most and the free
   list's block size (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/pipe/p2/p2core.c#1 $";

/* Android's, with its values (the original's): the first of the file's .data (8e2698) */
RwInt32 _rxHeapInitialSize = 4096; /* the pipeline heap's first size, in bytes */

RwInt32 _rxPipelineMaxNodes = 64; /* a pipeline's nodes, at most */

RwBool RxPipelineInstanced = FALSE;

RxHeap *_rxHeapGlobal = NULL;

static RwInt32 _rxPipesFreeListBlockSize = 64; /* a free list's default block size */
static RwInt32 _rxPipesFreeListPreallocBlocks = 1;
static RwFreeList _rxPipesFreeList;

#include "p2define.h"

RwBool _rxPipelineClose(void)
{
    if (RxPipelineInstanced)
    {
        RwFreeListDestroy(RXPIPELINEGLOBAL(pipesFreeList));
        RXPIPELINEGLOBAL(pipesFreeList) = NULL;

        RxHeapDestroy(_rxHeapGlobal);
        _rxHeapGlobal = NULL;

        RxPipelineInstanced = FALSE;
    }

    return TRUE;
}

void RxPipelineSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rxPipesFreeListBlockSize = blockSize;
    _rxPipesFreeListPreallocBlocks = numBlocksToPrealloc;
}

RwBool _rxPipelineOpen(void)
{
    if (!RxPipelineInstanced)
    {
        _rxHeapGlobal = RxHeapCreate(_rxHeapInitialSize);

        if (_rxHeapGlobal != NULL)
        {
            RXPIPELINEGLOBAL(pipesFreeList) =
                RwFreeListCreateAndPreallocateSpace(sizeof(RxPipeline), _rxPipesFreeListBlockSize, sizeof(RwUInt32),
                                                    _rxPipesFreeListPreallocBlocks, &_rxPipesFreeList,
                                                    rwMEMHINTDUR_GLOBAL | rwID_PIPEMODULE);

            if (RXPIPELINEGLOBAL(pipesFreeList) == NULL)
            {
                RxHeapDestroy(_rxHeapGlobal);
                _rxHeapGlobal = NULL;

                return FALSE;
            }

            RXPIPELINEGLOBAL(maxNodesPerPipe) = _rxPipelineMaxNodes;

            RxRenderStateVectorSetDefaultRenderStateVector(&RXPIPELINEGLOBAL(defaultRenderState));

            rwLLLinkInitialize(&RXPIPELINEGLOBAL(allPipelines).link);

            RxPipelineInstanced = TRUE;

            return TRUE;
        }
    }

    return FALSE;
}

RxPipelineNode *PipelineNodeDestroy(RxPipelineNode *node, RxPipeline *pipeline)
{
    if (pipeline->locked == FALSE)
    {
        if (node->nodeDef->nodeMethods.pipelineNodeTerm != NULL)
        {
            node->nodeDef->nodeMethods.pipelineNodeTerm(node);
        }

        node->nodeDef->InputPipesCnt--;

        if (node->nodeDef->InputPipesCnt == 0)
        {
            if (node->nodeDef->nodeMethods.nodeTerm != NULL)
            {
                node->nodeDef->nodeMethods.nodeTerm(node->nodeDef);
            }

            if (node->nodeDef->editable)
            {
                RwFree(node->nodeDef);
                node->nodeDef = NULL;
            }
        }

        if (node->initializationData != NULL)
        {
            RwFree(node->initializationData);
            node->initializationData = NULL;
            node->initializationDataSize = 0;
        }

        memset(node, 0, sizeof(RxPipelineNode));
    }
    else
    {
        RwInt32 nodeIndex;

        if (node->initializationData != NULL)
        {
            RwFree(node->initializationData);
            node->initializationData = NULL;
            node->initializationDataSize = 0;
        }

        if (node->nodeDef->InputPipesCnt == 0)
        {
            if (node->nodeDef->editable)
            {
                RwFree(node->nodeDef);
                node->nodeDef = NULL;
            }
        }

        nodeIndex = (RwInt32)(node - pipeline->nodes);

        if ((RwUInt32)nodeIndex < pipeline->numNodes - 1)
        {
            RxPipelineNodeTopSortData *topSortData, *nextTopSortData;
            RwUInt32 *output, *nextOutput;
            RwUInt32 i, j;

            output = (RwUInt32 *)&pipeline->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)] + nodeIndex * RXNODEMAXOUTPUTS;
            nextOutput = output + RXNODEMAXOUTPUTS;
            for (i = nodeIndex; i < pipeline->numNodes - 1; i++)
            {
                memcpy(output, nextOutput, RXNODEMAXOUTPUTS * sizeof(RwUInt32));

                output = nextOutput;
                nextOutput += RXNODEMAXOUTPUTS;
            }

            /* The original starts at the first node's sort data, not nodeIndex's */
            topSortData =
                (RxPipelineNodeTopSortData *)((RwUInt32 *)&pipeline->nodes[RXPIPELINEGLOBAL(maxNodesPerPipe)] +
                                              RXPIPELINEGLOBAL(maxNodesPerPipe) * RXNODEMAXOUTPUTS);
            nextTopSortData = topSortData + 1;
            for (i = nodeIndex; i < pipeline->numNodes - 1; i++)
            {
                *topSortData = *nextTopSortData;

                topSortData = nextTopSortData;
                nextTopSortData++;
            }

            for (i = nodeIndex; i < pipeline->numNodes - 1; i++)
            {
                memcpy(&(pipeline->nodes[i]), &(pipeline->nodes[i + 1]), sizeof(RxPipelineNode));

                pipeline->nodes[i].outputs -= RXNODEMAXOUTPUTS;
                pipeline->nodes[i].topSortData -= 1;
            }

            for (i = 0; i < pipeline->numNodes - 1; i++)
            {
                for (j = 0; j < pipeline->nodes[i].numOutputs; j++)
                {
                    if (pipeline->nodes[i].outputs[j] >= (RwUInt32)nodeIndex)
                    {
                        if (pipeline->nodes[i].outputs[j] == (RwUInt32)nodeIndex)
                        {
                            pipeline->nodes[i].outputs[j] = (RwUInt32)-1;
                        }
                        else
                        {
                            pipeline->nodes[i].outputs[j]--;
                        }
                    }
                }
            }
        }
    }

    pipeline->numNodes--;

    return node;
}

RxHeap *RxHeapGetGlobalHeap(void)
{
    return _rxHeapGlobal;
}

RxPacket *RxPacketCreate(RxPipelineNode *self)
{
    RxPacket *createdPacket;

    _rxExecCtxGlobal.pipeline->embeddedPacketState = rxPKST_INUSE;
    createdPacket = _rxExecCtxGlobal.pipeline->embeddedPacket;

    createdPacket->inputToClusterSlot = self->inputToClusterSlot;
    createdPacket->slotsContinue = self->slotsContinue;
    createdPacket->slotClusterRefs = self->slotClusterRefs;

    return createdPacket;
}

RxCluster *RxClusterSetStride(RxCluster *cluster, RwInt32 stride)
{
    cluster->stride = (RwUInt16)stride;

    return cluster;
}

RxCluster *RxClusterSetExternalData(RxCluster *cluster, void *data, RwInt32 stride, RwInt32 numElements)
{
    if (cluster->data != NULL && !(cluster->flags & rxCLFLAGS_EXTERNAL) && cluster->data != data)
    {
        RxHeapFree(_rxHeapGlobal, cluster->data);
        cluster->data = NULL;
    }

    cluster->data = data;
    cluster->currentData = data;

    cluster->stride = (RwUInt16)stride;

    cluster->flags |= (rxCLFLAGS_CLUSTERVALID | rxCLFLAGS_EXTERNAL);
    cluster->numAlloced = numElements;
    cluster->numUsed = numElements;

    return cluster;
}

RxCluster *RxClusterSetData(RxCluster *cluster, void *data, RwInt32 stride, RwInt32 numElements)
{
    if (cluster->data != NULL && !(cluster->flags & rxCLFLAGS_EXTERNAL) && cluster->data != data)
    {
        RxHeapFree(_rxHeapGlobal, cluster->data);
        cluster->data = NULL;
    }

    cluster->data = data;
    cluster->currentData = data;

    cluster->stride = (RwUInt16)stride;
    cluster->flags |= rxCLFLAGS_CLUSTERVALID;
    cluster->numAlloced = numElements;
    cluster->numUsed = numElements;

    return cluster;
}

RxCluster *RxClusterInitializeData(RxCluster *cluster, RwUInt32 numElements, RwUInt16 stride)
{
    void *allocResult;
    RwUInt32 size = numElements * stride;

    if (cluster->data != NULL && !(cluster->flags & rxCLFLAGS_EXTERNAL))
    {
        RxHeapFree(_rxHeapGlobal, cluster->data);
    }

    allocResult = RxHeapAlloc(_rxHeapGlobal, size);

    cluster->data = allocResult;
    cluster->currentData = allocResult;

    cluster->numAlloced = numElements;
    cluster->numUsed = 0;

    cluster->flags |= rxCLFLAGS_CLUSTERVALID;
    cluster->stride = stride;

    return cluster;
}

RxCluster *RxClusterResizeData(RxCluster *cluster, RwUInt32 numElements)
{
    RwUInt32 newSize = cluster->stride * numElements;
    void *allocresult;

    allocresult = RxHeapRealloc(_rxHeapGlobal, cluster->data, newSize, TRUE);

    cluster->data = allocresult;
    cluster->currentData = allocresult;

    cluster->flags |= rxCLFLAGS_CLUSTERVALID;

    if (cluster->numUsed > numElements)
    {
        cluster->numUsed = numElements;
    }

    cluster->numAlloced = numElements;

    return cluster;
}

RxCluster *RxClusterDestroyData(RxCluster *cluster)
{
    if (!(cluster->flags & rxCLFLAGS_EXTERNAL))
    {
        RxHeapFree(_rxHeapGlobal, cluster->data);
    }

    cluster->data = NULL;

    cluster->numAlloced = 0;
    cluster->numUsed = 0;

    cluster->flags = rxCLFLAGS_NULL;

    return NULL;
}

RxCluster *RxClusterLockWrite(RxPacket *packet, RwUInt32 clusterIndex, RxPipelineNode *node)
{
    RwUInt32 slot = packet->inputToClusterSlot[clusterIndex];

    if (slot != (RwUInt32)-1)
    {
        RxCluster *cluster = &packet->clusters[slot];

        if (cluster->clusterRef == NULL)
        {
            RxPipelineCluster *pipelineClusterRef = packet->slotClusterRefs[slot];

            cluster->clusterRef = pipelineClusterRef;
            cluster->attributes = pipelineClusterRef->creationAttributes;
        }

        cluster->flags |= rxCLFLAGS_MODIFIED;

        if ((cluster->flags & rxCLFLAGS_EXTERNALMODIFIABLE) == rxCLFLAGS_EXTERNAL)
        {
            void *p = cluster->data;
            RwUInt32 numAlloced = cluster->numAlloced;
            RwUInt32 numUsed = cluster->numUsed;

            cluster->flags &= ~rxCLFLAGS_EXTERNAL;
            cluster->data = NULL;

            RxClusterInitializeData(cluster, numAlloced, cluster->stride);

            cluster->numUsed = numUsed;

            memcpy(cluster->data, p, numUsed * cluster->stride);
        }

        cluster->currentData = cluster->data;

        return cluster;
    }

    return NULL;
}

void RxClusterUnlock(RxCluster *cluster)
{
}

RwUInt32 RxPipelineNodeSendConfigMsg(RxPipelineNode *dest, RwUInt32 msg, RwUInt32 intparam, void *ptrparam)
{
    if (dest != NULL)
    {
        RxConfigMsgHandlerFn configmsghandler = dest->nodeDef->nodeMethods.configMsgHandler;

        if (configmsghandler != NULL)
        {
            return configmsghandler(dest, msg, intparam, ptrparam);
        }

        return 0;
    }

    return (RwUInt32)-1;
}

RxPipelineNode *RxPipelineNodeForAllConnectedOutputs(RxPipelineNode *node, RxPipeline *pipeline,
                                                     RxPipelineNodeOutputCallBack callbackfn, void *callbackdata)
{
    if (node != NULL && pipeline != NULL)
    {
        if (node >= pipeline->nodes && node < &pipeline->nodes[pipeline->numNodes] && callbackfn != NULL)
        {
            RwUInt32 n;

            for (n = 0; n < node->numOutputs; n++)
            {
                RwUInt32 outputindex = node->outputs[n];

                if (outputindex < pipeline->numNodes)
                {
                    if (callbackfn(node, &pipeline->nodes[outputindex], callbackdata) == NULL)
                    {
                        break;
                    }
                }
            }

            return node;
        }
    }

    return NULL;
}

void _rwPipelineCheckForTramplingOfNodePrivateSpace(RxPipeline *pipeline)
{
}

RxPipelineCluster *RxPipelineNodeGetPipelineCluster(RxPipelineNode *node, RwUInt32 clustersOfInterestIndex)
{
    RxPipelineCluster *result = NULL;

    if (node != NULL && clustersOfInterestIndex < node->nodeDef->io.numClustersOfInterest)
    {
        RwUInt32 packetSlotIndex = node->inputToClusterSlot[clustersOfInterestIndex];

        if (packetSlotIndex != (RwUInt32)-1)
        {
            result = node->slotClusterRefs[packetSlotIndex];
        }
    }

    return result;
}

RwUInt32 RxPipelineClusterGetCreationAttributes(RxPipelineCluster *cluster)
{
    RwUInt32 result = (RwUInt32)-1;

    if (cluster != NULL)
    {
        result = cluster->creationAttributes;
    }

    return result;
}

RxPipelineCluster *RxPipelineClusterSetCreationAttributes(RxPipelineCluster *cluster, RwUInt32 creationAttributes)
{
    RxPipelineCluster *result = NULL;

    if (cluster != NULL)
    {
        cluster->creationAttributes = creationAttributes;
        result = cluster;
    }

    return result;
}

RwUInt32 RxClusterGetAttributes(RxCluster *cluster)
{
    RwUInt32 result = (RwUInt32)-1;

    if (cluster != NULL)
    {
        result = cluster->attributes;
    }

    return result;
}

RxCluster *RxClusterSetAttributes(RxCluster *cluster, RwUInt32 attributes)
{
    RxCluster *result = NULL;

    if (cluster != NULL)
    {
        cluster->attributes = attributes;
        result = cluster;
    }

    return result;
}

RxPipeline *RxPipelineExecute(RxPipeline *pipeline, void *data, RwBool heapReset)
{
    RxPipelineNode *node;

    if (heapReset)
    {
        if (_rxHeapGlobal->dirty)
        {
            _rxHeapReset(_rxHeapGlobal);
        }
    }

    _rxExecCtxGlobal.exitCode = TRUE;
    _rxExecCtxGlobal.pipeline = pipeline;
    _rxExecCtxGlobal.params.dataParam = data;
    _rxExecCtxGlobal.params.heap = RxHeapGetGlobalHeap();

    pipeline->embeddedPacketState = rxPKST_PACKETLESS;

    node = &pipeline->nodes[0];

    {
        const RxNodeDefinition *nodeDef = node->nodeDef;
        RwUInt32 exitCode = nodeDef->nodeMethods.nodeBody(node, &_rxExecCtxGlobal.params);

        /* The store is of the result itself (#446). VC6 tests a call result used once with test eax, eax; the
         * original's cmp eax, edi needs exitCode to be a variable with a second reference (the logging compiler's
         * allocator shows the live range only then), and this store, which VC6 turns into the 0 it knows exitCode
         * holds, is the one second reference that leaves nothing else in the code. Android's = FALSE is its
         * decompiler's reading of the same store */
        if (!exitCode)
        {
            _rxExecCtxGlobal.exitCode = exitCode;
        }

        if (pipeline->embeddedPacketState > rxPKST_UNUSED)
        {
            pipeline->embeddedPacketState = rxPKST_INUSE;
            _rxPacketDestroy(pipeline->embeddedPacket);
        }
    }

    _rxExecCtxGlobal.pipeline = NULL;
    _rxExecCtxGlobal.params.dataParam = NULL;
    _rxExecCtxGlobal.params.heap = NULL;

    if (!_rxExecCtxGlobal.exitCode)
    {
        return NULL;
    }

    return pipeline;
}

RxPipeline *RxPipelineCreate(void)
{
    RxPipeline *pipeline;

    pipeline = (RxPipeline *)RwFreeListAlloc(RXPIPELINEGLOBAL(pipesFreeList), rwMEMHINTDUR_EVENT | rwID_PIPEMODULE);

    if (pipeline != NULL)
    {
        memset(pipeline, 0, sizeof(RxPipeline));
        pipeline->locked = FALSE;

        return pipeline;
    }

    RWERRORCORE((E_RW_NOMEM, sizeof(RxPipeline)));
    return NULL;
}

void _rxPipelineDestroy(RxPipeline *Pipeline)
{
    if (Pipeline != NULL)
    {
        RwUInt32 i, numNodes;
        RxPipelineNode *Node;

        Node = Pipeline->nodes;

        numNodes = Pipeline->numNodes;
        for (i = 0; i < numNodes; i++)
        {
            PipelineNodeDestroy(Node, Pipeline);
            Node++;
        }

        Pipeline->nodes = NULL;

        if (Pipeline->superBlock != NULL)
        {
            RwFree(Pipeline->superBlock);
            Pipeline->superBlock = NULL;
            Pipeline->superBlockSize = 0;
        }

        RwFreeListFree(RXPIPELINEGLOBAL(pipesFreeList), Pipeline);
    }
}

#include "p2define.h"
#include "p2resort.h"
#include "../../plcore/baerr.h"

#include <string.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/pipe/p2/p2dep.c#1 $";

/* The helpers are static, as in Android and in the SDK's p2dep.obj. _rxChaseDependencies calls them
 * out of line, so VC6 emits them; it inlines _ReqAddEntry,
 * _IoSpecSearch4Cluster and _PropDownElimPath everywhere else, as the original does (#822) */

/* PC's code returns NULL once, at the end, where Android returns it after each failed allocation: the SDK's p2dep.obj
 * (and the game) share one `xor eax, eax` epilogue */
static rxReq *_ReqCreate(RxPipelineNode *node, RwUInt32 numClusters)
{
    rxReq *req;

    req = (rxReq *)StalacTiteAlloc(sizeof(rxReq));
    if (req != NULL)
    {
        req->reqentries = (RwReqEntry *)StalacTiteAlloc(numClusters * sizeof(RwReqEntry));
        if (req->reqentries != NULL)
        {
            req->numused = 0;
            req->numalloced = numClusters;
            req->node = node;
            req->unavailslots = 0;

            return req;
        }
    }

    return NULL;
}

static RwReqEntry *_ReqSearch4Cluster(rxReq *req, RxClusterDefinition *clusterDef)
{
    if (req->numused)
    {
        RwReqEntry *reqentry = req->reqentries;
        RwUInt32 n;

        for (n = 0; n < req->numused; n++)
        {
            if (reqentry->clusterDef == clusterDef)
            {
                return reqentry;
            }

            reqentry++;
        }
    }

    return NULL;
}

static RwReqEntry *_ReqAddEntry(rxReq *req, RxClusterDefinition *clusterDef, RxClusterValidityReq required,
                                RwUInt32 inputs, RxPipelineNode *originatingNode)
{
    RwReqEntry *reqentry;

    reqentry = _ReqSearch4Cluster(req, clusterDef);

    if (reqentry != NULL)
    {
        if (required == rxCLREQ_REQUIRED)
        {
            reqentry->required = rxCLREQ_REQUIRED;
            reqentry->originatingNode = originatingNode;
        }

        return reqentry;
    }

    reqentry = &req->reqentries[req->numused];
    req->numused++;

    reqentry->clusterDef = clusterDef;
    reqentry->required = required;
    reqentry->inputs = inputs;
    /* st after req, where Android has it before next: the order the original stores them in, inlined or not */
    reqentry->next = NULL;
    reqentry->req = req;
    reqentry->st = NULL;
    reqentry->outbf = 0;
    reqentry->assignedslot = (RwUInt32)-1;
    reqentry->originatingNode = originatingNode;

    return reqentry;
}

static void _ReqDeleteEntry(rxReq *req, RwReqEntry *reqentry)
{
    if (reqentry != &req->reqentries[req->numused - 1])
    {
        *reqentry = req->reqentries[req->numused - 1];
    }

    req->numused--;
}

static RwUInt32 _IoSpecSearch4Cluster(RxIoSpec *iospec, RxClusterDefinition *clusterDef)
{
    RwUInt32 i;

    for (i = 0; i < iospec->numClustersOfInterest; i++)
    {
        if (iospec->clustersOfInterest[i].clusterDef == clusterDef)
        {
            return i;
        }
    }

    return (RwUInt32)-1;
}

static void _PropDownElimPath(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *clusterDef)
{
    RwUInt32 i;
    RxIoSpec *iospec = &node->nodeDef->io;
    RwReqEntry *reqentry = _ReqSearch4Cluster(node->topSortData->req, clusterDef);

    if (reqentry != NULL)
    {
        reqentry->inputs--;

        if (reqentry->inputs == 0)
        {
            _ReqDeleteEntry(node->topSortData->req, reqentry);

            for (i = 0; i < node->numOutputs; i++)
            {
                if (node->outputs[i] != (RwUInt32)-1)
                {
                    RxOutputSpec *outspec = &node->nodeDef->io.outputs[i];
                    RwUInt32 n = _IoSpecSearch4Cluster(iospec, clusterDef);
                    RxClusterValid presinout;

                    if (n == (RwUInt32)-1)
                    {
                        presinout = outspec->allOtherClusters;
                    }
                    else
                    {
                        presinout = outspec->outputClusters[n];
                    }

                    if (presinout == rxCLVALID_NOCHANGE)
                    {
                        _PropDownElimPath(pipeline, &pipeline->nodes[node->outputs[i]], clusterDef);
                    }
                }
            }
        }
    }
}

/* As _ReqCreate, PC's code returns NULL on its own */
static RwScopeTrace *_ScopeTraceCreate(RwScopeTrace **headref)
{
    RwScopeTrace *scopetrace;

    scopetrace = (RwScopeTrace *)StalacTiteAlloc(sizeof(RwScopeTrace));
    if (scopetrace)
    {
        scopetrace->continuation = NULL;
        scopetrace->head = NULL;
        scopetrace->parent = NULL;
        scopetrace->next = *headref;
        *headref = scopetrace;

        return scopetrace;
    }

    return NULL;
}

static void _ScopeTraceAddEntry(RwScopeTrace *scopetrace, RwReqEntry *reqentry)
{
    reqentry->next = scopetrace->head;
    scopetrace->head = reqentry;
}

static void _ScopeTraceMerge(RwScopeTrace **headref, RwScopeTrace *p, RwScopeTrace *q)
{
    RwScopeTrace *proot = p;
    RwScopeTrace *qroot = q;

    while (proot->parent != NULL)
    {
        proot = proot->parent;
    }

    while (qroot->parent != NULL)
    {
        qroot = qroot->parent;
    }

    if (proot != qroot)
    {
        RwScopeTrace *prootfinalpage = proot;

        while (prootfinalpage->continuation != NULL)
        {
            prootfinalpage = prootfinalpage->continuation;
        }

        prootfinalpage->continuation = qroot;

        qroot->parent = proot;

        while (*headref != qroot)
        {
            headref = &(*headref)->next;
        }

        *headref = (*headref)->next;
    }
}

/* inlined into _rxChaseDependencies, its only caller */
static RwUInt32 _PropagateDependenciesAndKillDeadPaths(RxPipeline *pipeline)
{
    RwUInt32 numUniqueClusters;
    RwUInt32 i, j, k;
    RxPipelineNode *node;

    i = pipeline->numNodes;
    node = &pipeline->nodes[pipeline->numNodes - 1];

    do
    {
        RxIoSpec *iospec = &node->nodeDef->io;

        /* The first loop reads its bounds and clusters through node->nodeDef->io, not iospec (Android's text). Compiled
           with r15c, both give libGTASA's code, but only this form gives its DWARF: iospec has no location at all in
           the original, as here (Android's iospec reads give it one), and the cluster reads get the original's rows
           and columns, 530:35 and 530:57 for cluster's, 541:61 for cluster2's (Android's give one row) */
        for (j = 0; j < node->nodeDef->io.numClustersOfInterest; j++)
        {
            RxClusterDefinition *cluster =
                node->nodeDef->io.clustersOfInterest[j].clusterDef;

            if (cluster == NULL)
            {
                RWERRORCORE((E_RX_DEP_NULLCLUSTERDEF, node->nodeDef->name, j));
                return E_RX_DEP_NULLCLUSTERDEF;
            }

            for (k = j + 1; k < node->nodeDef->io.numClustersOfInterest; k++)
            {
                RxClusterDefinition *cluster2 =
                    node->nodeDef->io.clustersOfInterest[k].clusterDef;

                if (cluster == cluster2)
                {
                    /* cluster2 named in the duplicate error, where Android names cluster (the same pointer there;
                       libGTASA's code and DWARF are the same for both, so Android's choice isn't evidence). The SDK
                       object reads the name through cluster2's register (`mov eax, [esi]` at 80f3ed, esi loaded at
                       80f131) while cluster sits in its slot ([esp+20h]), and VC6 doesn't swap a pointer for one it
                       was just compared equal to: with cluster->name it reads through cluster (fm8, 724 bytes off).
                       So the read the asm executes is cluster2->name. */
                    RWERRORCORE((E_RX_DEP_DUPLICATECLUSTERDEFS, node->nodeDef->name, cluster2->name));
                    return E_RX_DEP_DUPLICATECLUSTERDEFS;
                }
            }
        }

        numUniqueClusters = PipelineCalcNumUniqueClusters(pipeline);
        if ((node->topSortData->req = _ReqCreate(node, numUniqueClusters)) == NULL)
        {
            RWERRORCORE((E_RX_DEP_OUTOFMEMORY));
            return E_RX_DEP_OUTOFMEMORY;
        }

        for (j = 0; j < node->numOutputs; j++)
        {
            if (node->outputs[j] != (RwUInt32)-1)
            {
                RxPipelineNode *outnode = &pipeline->nodes[node->outputs[j]];
                RxOutputSpec *outspec = &node->nodeDef->io.outputs[j];

                for (k = 0; k < outnode->topSortData->req->numused; k++)
                {
                    RwReqEntry *reqentry =
                        (k < outnode->topSortData->req->numused) ? &outnode->topSortData->req->reqentries[k] : NULL;
                    RwUInt32 n = _IoSpecSearch4Cluster(iospec, reqentry->clusterDef);
                    RxClusterValid presinout =
                        (n == (RwUInt32)-1) ? outspec->allOtherClusters : outspec->outputClusters[n];

                    if (presinout == rxCLVALID_NOCHANGE)
                    {
                        if (!_ReqAddEntry(node->topSortData->req, reqentry->clusterDef, reqentry->required,
                                          node->topSortData->numIns, reqentry->originatingNode))
                        {
                            RWERRORCORE((E_RX_DEP_OUTOFMEMORY));
                            return E_RX_DEP_OUTOFMEMORY;
                        }
                    }
                    else
                    {
                        if (reqentry->required == rxCLREQ_REQUIRED)
                        {
                            if (presinout != rxCLVALID_VALID)
                            {
                                RWERRORCORE((E_RX_DEP_DEPENDENCIESMISMATCH, reqentry->clusterDef->name,
                                         reqentry->originatingNode->nodeDef->name, node->nodeDef->name, j,
                                         outspec->name));
                                return E_RX_DEP_DEPENDENCIESMISMATCH;
                            }
                        }
                        else
                        {
                            if (presinout == rxCLVALID_INVALID)
                            {
                                _PropDownElimPath(pipeline, outnode, reqentry->clusterDef);
                            }
                        }
                    }
                }
            }
        }

        for (j = 0; j < iospec->numClustersOfInterest; j++)
        {
            if (iospec->inputRequirements[j] != rxCLREQ_DONTWANT)
            {
                if (!_ReqAddEntry(node->topSortData->req, iospec->clustersOfInterest[j].clusterDef,
                                  iospec->inputRequirements[j], node->topSortData->numIns, node))
                {
                    RWERRORCORE((E_RX_DEP_OUTOFMEMORY));
                    return E_RX_DEP_OUTOFMEMORY;
                }
            }
        }
    } while (node--, --i);

    return 0;
}

static RwUInt32 _ForAllNodeReqsAddOutputClustersAndBuildContinuityBitfields(RxPipeline *pipeline)
{
    RwUInt32 i, j, k;
    RxPipelineNode *node;

    i = pipeline->numNodes;
    node = pipeline->nodes;

    do
    {
        RxIoSpec *iospec = &node->nodeDef->io;

        for (j = 0; j < iospec->numClustersOfInterest; j++)
        {
            if (iospec->clustersOfInterest[j].forcePresent != rxCLALLOWABSENT)
            {
                if (!_ReqAddEntry(node->topSortData->req, iospec->clustersOfInterest[j].clusterDef, rxCLREQ_DONTWANT, 1,
                                  node))
                {
                    RWERRORCORE((E_RX_DEP_OUTOFMEMORY));
                    return E_RX_DEP_OUTOFMEMORY;
                }
            }
        }

        for (j = 0; j < node->numOutputs; j++)
        {
            if (node->outputs[j] != (RwUInt32)-1)
            {
                RxPipelineNode *outnode = &pipeline->nodes[node->outputs[j]];
                RxOutputSpec *outspec = &node->nodeDef->io.outputs[j];

                for (k = 0; k < outnode->topSortData->req->numused; k++)
                {
                    RwReqEntry *reqentry =
                        (k < outnode->topSortData->req->numused) ? &outnode->topSortData->req->reqentries[k] : NULL;
                    RwUInt32 n = _IoSpecSearch4Cluster(iospec, reqentry->clusterDef);
                    RxClusterValid presinout =
                        (n == (RwUInt32)-1) ? outspec->allOtherClusters : outspec->outputClusters[n];

                    if (presinout != rxCLVALID_INVALID)
                    {
                        RwReqEntry *drivingreqe;

                        if (presinout != rxCLVALID_NOCHANGE)
                        {
                            if (!(drivingreqe = _ReqAddEntry(node->topSortData->req, reqentry->clusterDef,
                                                             rxCLREQ_DONTWANT, 1, node)))
                            {
                                RWERRORCORE((E_RX_DEP_OUTOFMEMORY));
                                return E_RX_DEP_OUTOFMEMORY;
                            }
                        }
                        else
                        {
                            drivingreqe = _ReqSearch4Cluster(node->topSortData->req, reqentry->clusterDef);
                        }

                        if (drivingreqe)
                        {
                            drivingreqe->outbf |= 1 << j;
                        }
                    }
                }
            }
        }
    } while (node++, --i);

    return 0;
}

static RwUInt32 _TraceClusterScopes(RxPipeline *pipeline, RwScopeTrace **stheadref)
{
    RxPipelineNode *node;
    RwUInt32 i, j, k;

    i = pipeline->numNodes;
    node = pipeline->nodes;

    do
    {
        for (k = 0; k < node->topSortData->req->numused; k++)
        {
            RwReqEntry *reqentry =
                (k < node->topSortData->req->numused) ? &node->topSortData->req->reqentries[k] : NULL;

            if (reqentry->st == NULL)
            {
                reqentry->st = _ScopeTraceCreate(stheadref);
                if (reqentry->st == NULL)
                {
                    RWERRORCORE((E_RX_DEP_OUTOFMEMORY));
                    return E_RX_DEP_OUTOFMEMORY;
                }

                _ScopeTraceAddEntry(reqentry->st, reqentry);
            }
        }

        for (j = 0; j < node->numOutputs; j++)
        {
            if (node->outputs[j] != (RwUInt32)-1)
            {
                RxPipelineNode *outnode = &pipeline->nodes[node->outputs[j]];

                for (k = 0; k < outnode->topSortData->req->numused; k++)
                {
                    RwReqEntry *reqentry =
                        (k < outnode->topSortData->req->numused) ? &outnode->topSortData->req->reqentries[k] : NULL;

                    if (reqentry->required != rxCLREQ_DONTWANT)
                    {
                        RwReqEntry *drivingreqe = _ReqSearch4Cluster(node->topSortData->req, reqentry->clusterDef);

                        if (drivingreqe && ((1 << j) & drivingreqe->outbf))
                        {
                            if (reqentry->st == NULL)
                            {
                                _ScopeTraceAddEntry(drivingreqe->st, reqentry);
                                reqentry->st = drivingreqe->st;
                            }
                            else
                            {
                                _ScopeTraceMerge(stheadref, reqentry->st, drivingreqe->st);
                            }
                        }
                    }
                }
            }
        }
    } while (node++, --i);

    return 0;
}

static RwUInt32 _AssignClusterSlots(RxPipeline *pipeline, RwScopeTrace **stheadref)
{
    RwUInt32 numslotsused = 0;
    RwScopeTrace *st;

    for (st = *stheadref; st != NULL; st = st->next)
    {
        RwScopeTrace *st2;
        RwUInt32 unavailslots = 0;
        RwUInt32 assignedslot;

        st2 = st;
        do
        {
            RwReqEntry *reqentry;

            for (reqentry = st2->head; reqentry != NULL; reqentry = reqentry->next)
            {
                unavailslots |= reqentry->req->unavailslots;
            }

            st2 = st2->continuation;
        } while (st2 != NULL);

        assignedslot = 0;
        while (unavailslots & 1)
        {
            unavailslots >>= 1;
            assignedslot++;
        }

        if (assignedslot >= numslotsused)
        {
            numslotsused = assignedslot + 1;
        }

        st2 = st;
        do
        {
            RwReqEntry *reqentry;

            for (reqentry = st2->head; reqentry != NULL; reqentry = reqentry->next)
            {
                reqentry->assignedslot = assignedslot;
                reqentry->req->unavailslots |= 1 << assignedslot;
            }

            st2 = st2->continuation;
        } while (st2 != NULL);
    }

    pipeline->packetNumClusterSlots = numslotsused;

    return 0;
}

typedef void (*EnumPipelineClustersCallBack)(RxClusterDefinition *, RwUInt32, void *);

static RwUInt32 _EnumPipelineClusters(RwScopeTrace *head, EnumPipelineClustersCallBack fp, void *callbackprivatedata)
{
    RwScopeTrace *st;
    RwUInt32 numpipelineclusters = 0;

    for (st = head; st != NULL; st = st->next)
    {
        RwScopeTrace *stdedupe;

        for (stdedupe = head; stdedupe != st; stdedupe = stdedupe->next)
        {
            if (stdedupe->head->clusterDef == st->head->clusterDef)
            {
                break;
            }
        }

        if (stdedupe == st)
        {
            if (fp != NULL)
            {
                fp(st->head->clusterDef, numpipelineclusters, callbackprivatedata);
            }

            numpipelineclusters++;
        }
    }

    return numpipelineclusters;
}

static RwUInt32 _CountHeadNodeRqdsAndOpts(RxPipeline *pipeline)
{
    RxPipelineNode *node = &pipeline->nodes[0];
    RwUInt32 i, count = 0;

    for (i = 0; i < node->topSortData->req->numused; i++)
    {
        RwReqEntry *reqentry = (i < node->topSortData->req->numused) ? &node->topSortData->req->reqentries[i] : NULL;

        if ((reqentry->required == rxCLREQ_REQUIRED) || (reqentry->required == rxCLREQ_OPTIONAL))
        {
            count++;
        }
    }

    return count;
}

static void _WriteHeadNodeRqdsAndOpts2PipelineRequirements(RxPipeline *pipeline)
{
    RxPipelineNode *node = &pipeline->nodes[0];
    RwUInt32 i, count = 0;

    for (i = 0; i < node->topSortData->req->numused; i++)
    {
        RwReqEntry *reqentry = (i < node->topSortData->req->numused) ? &node->topSortData->req->reqentries[i] : NULL;

        if ((reqentry->required == rxCLREQ_REQUIRED) || (reqentry->required == rxCLREQ_OPTIONAL))
        {
            RxPipelineRequiresCluster *reqcl;

            reqcl = &pipeline->inputRequirements[count++];

            reqcl->clusterDef = reqentry->clusterDef;
            reqcl->rqdOrOpt = reqentry->required;
            reqcl->slotIndex = reqentry->assignedslot;
        }
    }

    pipeline->numInputRequirements = count;

    _rx_rxRadixExchangeSort(pipeline->inputRequirements, count, sizeof(RxPipelineRequiresCluster), 0, 0, 0xFFFFFFFF);
}

static void _MyEnumPipelineClustersCallBack(RxClusterDefinition *clusterdef, RwUInt32 pipelineclusterindex, void *data)
{
    RxPipelineCluster **array = (RxPipelineCluster **)data;
    RxPipelineCluster *pipelineCluster = (RxPipelineCluster *)StalacMiteAlloc(sizeof(RxPipelineCluster));

    if (*array == NULL)
    {
        *array = pipelineCluster;
    }

    pipelineCluster->clusterRef = clusterdef;
    pipelineCluster->creationAttributes = clusterdef->defaultAttributes;
}

/* The packet is sized for packetNumClusterSlots - 1 clusters with no test for 0, as PC does. The counts are tested
 * > 0, and pipelineCluster and reqEntry are initialised where declared (VC6 keeps reqEntry's bounds test then) */
static RwUInt32 _ForAllNodesWriteClusterAllocations(RxPipeline *pipeline, RwScopeTrace *stHead)
{
    RwUInt32 numPipelineRequiresClusters;
    RwUInt32 numPipelineClusters;
    RxPipelineCluster *pipelineClusters;
    RxPipelineNode *node;
    RwUInt8 *titeBase, *miteBase;
    RwUInt32 slotsContinueAND;
    RwUInt32 i, j, k;

    numPipelineRequiresClusters = _CountHeadNodeRqdsAndOpts(pipeline);
    numPipelineClusters = _EnumPipelineClusters(stHead, NULL, NULL);

    titeBase = (RwUInt8 *)StalacTiteAlloc(0);

    miteBase = (RwUInt8 *)StalacMiteAlloc(0);

    i = (RwUInt32)(titeBase - miteBase);

    memset(miteBase, 0, i);

    pipeline->embeddedPacket =
        (RxPacket *)StalacMiteAlloc(sizeof(RxPacket) + (pipeline->packetNumClusterSlots - 1) * sizeof(RxCluster));

    pipeline->embeddedPacket->numClusters = (RwUInt16)pipeline->packetNumClusterSlots;
    pipeline->embeddedPacket->pipeline = pipeline;
    pipeline->embeddedPacketState = rxPKST_PACKETLESS;

    pipelineClusters = NULL;
    _EnumPipelineClusters(stHead, _MyEnumPipelineClustersCallBack, &pipelineClusters);

    for (i = 0; i < pipeline->numNodes; i++)
    {
        node = &pipeline->nodes[i];

        if (pipeline->packetNumClusterSlots > 0)
        {
            node->slotClusterRefs =
                (RxPipelineCluster **)StalacMiteAlloc(pipeline->packetNumClusterSlots * sizeof(RxPipelineCluster *));
        }

        node->slotsContinue =
            (RwUInt32 *)StalacMiteAlloc(rxSTALACUNIT + pipeline->packetNumClusterSlots * rxSTALACUNIT);

        if (node->nodeDef->io.numClustersOfInterest > 0)
        {
            node->inputToClusterSlot =
                (RwUInt32 *)StalacMiteAlloc(node->nodeDef->io.numClustersOfInterest * rxSTALACUNIT);
        }

        if (node->nodeDef->pipelineNodePrivateDataSize)
        {
            j = (node->nodeDef->pipelineNodePrivateDataSize + rxSTALACMASK) & ~rxSTALACMASK;
            node->privateData = (void *)StalacMiteAlloc(j);
        }

        slotsContinueAND = 0xFFFFFFFF;

        for (j = 0; j < node->topSortData->req->numused; j++)
        {
            RxPipelineCluster *pipelineCluster = NULL;
            RwReqEntry *reqEntry =
                (j < node->topSortData->req->numused) ? &node->topSortData->req->reqentries[j] : NULL;

            for (k = 0; k < numPipelineClusters; k++)
            {
                if (pipelineClusters[k].clusterRef == reqEntry->clusterDef)
                {
                    pipelineCluster = &pipelineClusters[k];
                    break;
                }
            }

            node->slotClusterRefs[reqEntry->assignedslot] = pipelineCluster;

            node->slotsContinue[reqEntry->assignedslot + 1] = reqEntry->outbf;

            slotsContinueAND &= reqEntry->outbf;
        }

        node->slotsContinue[0] = slotsContinueAND;

        for (j = 0; j < node->nodeDef->io.numClustersOfInterest; j++)
        {
            node->inputToClusterSlot[j] = (RwUInt32)-1;
            for (k = 0; k < pipeline->packetNumClusterSlots; k++)
            {
                if ((node->slotClusterRefs[k] != NULL) &&
                    (node->slotClusterRefs[k]->clusterRef == node->nodeDef->io.clustersOfInterest[j].clusterDef))
                {
                    node->inputToClusterSlot[j] = k;
                    break;
                }
            }
        }
    }

    if (numPipelineRequiresClusters > 0)
    {
        pipeline->inputRequirements = (RxPipelineRequiresCluster *)StalacMiteAlloc(numPipelineRequiresClusters *
                                                                                   sizeof(RxPipelineRequiresCluster));
    }

    _WriteHeadNodeRqdsAndOpts2PipelineRequirements(pipeline);

    return 0;
}

/* The original inlines _PropagateDependenciesAndKillDeadPaths but calls _ReqCreate, _ReqAddEntry and
 * _IoSpecSearch4Cluster from it, while it inlines _ReqAddEntry and _IoSpecSearch4Cluster into the smaller
 * _ForAllNodeReqsAddOutputClustersAndBuildContinuityBitfields (the #822 helpers static, as in the SDK). It matches with
 * the propagation's first loop reading the clusters through node->nodeDef->io (#2538): `iospec->` reads under VC6 give
 * node ebp and iospec ebx where the original has node in ebx and iospec and cluster in their slots (solo93,
 * 2026-11-15), and r15c compiles of Android's p2dep.cpp show the nodeDef reads are libGTASA's too (its location lists
 * and the rows 530:35/57 and 541:61, #3396) */
RwUInt32 _rxChaseDependencies(RxPipeline *pipeline)
{
    RwScopeTrace *sthead = NULL;
    RwUInt32 result;

    result = _PropagateDependenciesAndKillDeadPaths(pipeline);
    if (result != 0)
    {
        return result;
    }

    result = _ForAllNodeReqsAddOutputClustersAndBuildContinuityBitfields(pipeline);
    if (result != 0)
    {
        return result;
    }

    result = _TraceClusterScopes(pipeline, &sthead);
    if (result != 0)
    {
        return result;
    }

    result = _AssignClusterSlots(pipeline, &sthead);
    if (result != 0)
    {
        return result;
    }

    result = _ForAllNodesWriteClusterAllocations(pipeline, sthead);

    return result;
}

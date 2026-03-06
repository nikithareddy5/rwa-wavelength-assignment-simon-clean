/*
 * Copyright (C) 1994-2023 All Rights Reserved
 * Byrav Ramamurthy
 * School of Computing
 * University of Nebraska-Lincoln
 * USA
 */

#ifndef NETWORK_H_
#include "limits.h"
#include "network.h"
#endif

Network::Network(const char *topoFname, const char *physFname, \
                 unsigned int nW, RouteAIndex rai, WAIndex wai)
{

    networkStructural.numWavelengths = numWavelengths = nW;
    routingAlgo=rai;
    wavAssignAlgo=wai;
    GetTopology(topoFname);
    FormArrays();
    FormCostMatrix();
    FormNetworkStructural();
    for(int i=0;i<NUM_BLOCKING_TYPES;i++)
        numBlockedCalls[i]=0;
    offeredCalls=0;
    blockedCalls=0;

#ifdef _ALLOW_TRACE_
    traceWavelengthId=0;
    tracing=FALSE;
#endif
}

void Network::GetTopology(const char *fname)
{
    ifstream infile(fname);

    unsigned char item;
    char letter;
    NodeId node;
    Station* stationPtr;
    CrossConnect* crossConnectPtr;
    PhysLink* link;
    NodeId srcId,destId;
    PhysLinkId linkId;
    double length;
    int i,j;
    int lineNum=1;
    // initialize the private members
    for (i=0; i < MAX_NODES; i++)
        NodeArray[i] = 0;

    for (i=0; i < MAX_LINKS; i++)
        LinkArray[i] = 0;

    numNodes = 0;
    numStations = 0;
    numPhysLinks = 0;

    if (!infile)
    {
        cerr << "cannot open input file" << fname << '\n' ;
        exit(1);
    }

    //parse file

    item = 0;

    while ( (!infile.eof()) && (item != 'e'))
    {
        infile >> item;

        switch (item)
        {
        case '#':
                //infile >> letter;
                //while (letter != '\n')
                        //infile >> letter;

            // One line comment
            infile.get(letter);
            while (letter != '\n')
                infile.get(letter);
            lineNum++;
            break;
        case '\n':
            lineNum++;
            break;
        case 's':
            // station
            infile >> letter;
            if (letter != '(')
            {
                cerr << "Parse Error in " << fname << ':' << lineNum << '\n' ;
                exit(1);
            }
            infile >> node;
            stationPtr = new Station(node);
            AddNode(stationPtr);
            infile >> letter;
            if (letter != ')')
            {
                cerr << "Parse Error in " << fname << ':' << lineNum << '\n' ;
                exit(1);
            }
            lineNum++;
            break;

        case 'c':
            // cross-connect
            infile >> letter;
            if (letter != '(')
            {
                cerr << "Parse Error in " << fname << ':' << lineNum << '\n' ;
                exit(1);
            }
            infile >> node;
            crossConnectPtr = new CrossConnect(node);
            AddNode(crossConnectPtr);
            infile >> letter;
            if (letter != ')')
            {
                cerr << "Parse Error in " << fname << ':' << lineNum << '\n' ;
                exit(1);
            }
            lineNum++;
            break;

        case 'l':
            // link, format l(linkid,srcid,dstid,length)
            infile >> letter;
            if (letter != '(')
            {
                cerr << "Parse Error in " << fname << ':' << lineNum << '\n' ;
                exit(1);
            }
            infile >> linkId;
            infile >> letter;
            if (letter != ',')
            {
                cerr << "Parse Error in " << fname << ':' << lineNum << '\n' ;
                exit(1);
            }
            infile >> srcId;
            infile >> letter;
            if (letter != ',')
            {
                cerr << "Parse Error in " << fname << ':' << lineNum << '\n' ;
                exit(1);
            }
            infile >> destId;
            infile >> letter;
            if (letter != ',')
            {
                cerr << "Parse Error in " << fname << ':' << lineNum << '\n' ;
                exit(1);
            }
            infile >> length;
            infile >> letter;
            if (letter != ')')
            {
                cerr << "Parse Error in " << fname << ':' << lineNum << '\n' ;
                exit(1);
            }
            if (IsThere(srcId) && IsThere(destId))
            {
                link = new PhysLink(linkId, srcId,destId,length);
                AddPhysLink(link);
            }
            else
            {
                cerr << "Parse Error in " << fname << ':' << lineNum << '\n' ;
                exit(1);
            }
            lineNum++;
            break;
        case 'e':
            break;
        default:
            cerr << "Parse Error in " << fname << ':' << lineNum << '\n' ;
            exit(1);

        }
    }
}

void Network::AddNode(Node* nodePtr)
{
#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
    assert(nodePtr != NULL);
#endif

  NodeArray[nodePtr->GetNodeId()-1] = nodePtr;
  numNodes ++;
  if (nodePtr->GetNodeType() == NSTATION)
    numStations++;
}

void Network::AddPhysLink(PhysLink* linkPtr)
{
#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
    assert(linkPtr != NULL);
#endif

    NodeId locSrcId = linkPtr->GetSrcId();
    NodeId locDestId = linkPtr->GetDestId();
        LinkArray[linkPtr->GetPhysLinkId()-1]=linkPtr;
    NodeArray[locSrcId-1]->AddOutLink(linkPtr);
    NodeArray[locDestId-1]->AddInLink(linkPtr);
    numPhysLinks ++;
}

inline int Network::IsThere(NodeId srcId)
{
  if (NodeArray[srcId-1] != 0) return 1;
  else return 0;
}

Boolean Network::CheckResources(int src, int dest, ConnectionId cId)
{

#ifdef _ALLOW_TRACE_
  if (!InTracing())
#endif
    offeredCalls++;

    currCallPtr = new Connection(src+1, dest+1, cId);

#ifdef _ALLOW_VERBOSE_
  if (operatingModes.verboseLevel>=1)
    printf("Trying Station %d -> Station %d (ID:%d)\n",src+1, dest+1, cId);
#endif

    Station *sptr = (Station *) NodeArray[src];
    Station *dptr = (Station *) NodeArray[dest];

    if (sptr->GetNumOutConnections()==numWavelengths)
    {
#ifdef _ALLOW_VERBOSE_
  if (operatingModes.verboseLevel>=1)
        printf("\tBLOCKED: No laser available at source\n");
#endif

#ifdef _ALLOW_TRACE_
  if (!InTracing())
  {
#endif
        numBlockedCalls[SOURCE_BUSY]++;
        blockedCalls++;
#ifdef _ALLOW_TRACE_
    }
#endif
        return FALSE;
    }
    else if (dptr->GetNumInConnections()==numWavelengths)
    {
#ifdef _ALLOW_VERBOSE_
  if (operatingModes.verboseLevel>=1)
        printf("\tBLOCKED: No receiver available at destination\n");
#endif

#ifdef _ALLOW_TRACE_
  if (!InTracing())
  {
#endif
        numBlockedCalls[DESTINATION_BUSY]++;
        blockedCalls++;
#ifdef _ALLOW_TRACE_
    }
#endif
        return FALSE;
    }

    if (AssignRoute(routingAlgo))
    {
        if (AssignWavelength(wavAssignAlgo))
        {
#ifdef _ALLOW_VERBOSE_
  if (operatingModes.verboseLevel>=1)
        printf("\tFound: Wavelength %d free\n",currCallPtr->GetWavelength());
#endif
        return TRUE;
        }
        else
        {
#ifdef _ALLOW_TRACE_
  if (!InTracing())
  {
#endif
            blockedCalls++;
#ifdef _ALLOW_TRACE_
    }
#endif
            return FALSE;
        }
    }
    else
    {
#ifdef _ALLOW_VERBOSE_
  if (operatingModes.verboseLevel>=1)
        printf("\tBLOCKED: No path to destination!\n");
#endif
#ifdef _ALLOW_TRACE_
  if (!InTracing())
  {
#endif
        numBlockedCalls[NO_ROUTE]++;
#ifdef _ALLOW_TRACE_
    }
#endif
    }
#ifdef _ALLOW_TRACE_
  if (!InTracing())
  {
#endif
    blockedCalls++;
#ifdef _ALLOW_TRACE_
    }
#endif
    return FALSE;
}

void Network::ReserveResources(int src, int dest, ConnectionId cId, double *hTimePtr)
{
    PhysLinkId path[MAX_LINKS];
    PhysLinkId currLinkId, nextLinkId;
    NodeId nId;
    CrossConnect *cptr;
    Station *sptr;
    WavelengthId waveId = currCallPtr->GetWavelength();
    unsigned int pathLength=currCallPtr->GetPathLength();

#ifdef _ALLOW_VERBOSE_
  if (operatingModes.verboseLevel>=1)
  {
      printf("\tESTABLISHED: On wavelength %d\n",waveId);
  }
#endif

    currCallPtr->SetHoldingTime(*hTimePtr);
    currCallPtr->GetPath(path);

    AddConnectionToList(currCallPtr);

    currLinkId=path[0];
    nId = LinkArray[currLinkId-1]->GetSrcId();
    sptr = (Station *)NodeArray[nId-1];
    sptr->SetupStartConnection(waveId);

    for(int j=0;j<pathLength-1;j++)
    {
        currLinkId=path[j];
        nextLinkId=path[j+1];
        nId = LinkArray[currLinkId-1]->GetDestId();
        cptr = (CrossConnect *)NodeArray[nId-1];
        cId = currCallPtr->GetConnectionId();
        waveId = currCallPtr->GetWavelength();


        LinkArray[currLinkId-1]->SetupConnection(cId, waveId);
        cptr->SetupConnection(currLinkId, nextLinkId, cId, waveId);
    }

    {
        currLinkId=path[pathLength-1];
        cId = currCallPtr->GetConnectionId();
        waveId = currCallPtr->GetWavelength();
        nId = LinkArray[currLinkId-1]->GetDestId();

        LinkArray[currLinkId-1]->SetupConnection(cId, waveId);
        sptr = (Station *)NodeArray[nId-1];
        sptr->SetupEndConnection(waveId);
    }
}

int Network::FreeResources(int src, int dest, ConnectionId cId)
{
    PhysLinkId path[MAX_LINKS];
    PhysLinkId currLinkId;
    NodeId nId;
    CrossConnect *cptr;
    Station *sptr;
    WavelengthId waveId;
    Connection *connPtr = GetConnectionPtr(cId);
    unsigned int pathLength=connPtr->GetPathLength();
    connPtr->GetPath(path);

#ifdef _ALLOW_VERBOSE_
    if (operatingModes.verboseLevel>=1)
      printf("\tRELEASED: Station %d -> Station %d (ID:%d)\n",src+1, dest+1, cId);
#endif

    currLinkId=path[0];
    nId = LinkArray[currLinkId-1]->GetSrcId();
    sptr = (Station *)NodeArray[nId-1];
    waveId = connPtr->GetWavelength();
    sptr->FreeStartConnection(waveId);

    for(int j=0;j<pathLength-1;j++)
    {
        currLinkId=path[j];
        nId = LinkArray[currLinkId-1]->GetDestId();
        cptr = (CrossConnect *)NodeArray[nId-1];
        cId = connPtr->GetConnectionId();
        waveId = connPtr->GetWavelength();

        LinkArray[currLinkId-1]->\
            FreeConnection(cId, waveId, connPtr->GetHoldingTime());

        cptr->FreeConnection(cId, waveId);
    }
    {
        currLinkId=path[pathLength-1];
        cId = connPtr->GetConnectionId();
        waveId = connPtr->GetWavelength();
        nId = LinkArray[currLinkId-1]->GetDestId();
        sptr = (Station *)NodeArray[nId-1];

        LinkArray[currLinkId-1]->\
            FreeConnection(cId, waveId, connPtr->GetHoldingTime());

        sptr->FreeEndConnection(waveId);
    }
    RemoveConnectionFromList(connPtr);
    delete connPtr;
}

void Network::FormArrays()
{
  for(int i=0;i<numNodes;i++)
  {
      Node *nPtr = NodeArray[i];
      nPtr->FormNodeArrays();
  }
  unsigned int total = GetNumPhysLinks()*GetNumWavelengths();

#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
  {
      assert(numNodes <= MAX_NODES);
      assert(numWavelengths <= MAX_WAVELENGTHS);
      assert(numPhysLinks <= MAX_LINKS);
  }
#endif

  numConnections=0;
  Calls = new Connection *[total];
  for(unsigned int i=0;i<total;i++)
      Calls[i]=NULL;
}

void Network::FormCostMatrix()
{
  CostMatrix = new float[numNodes*numNodes];

  for(int i=0;i<numNodes;i++)
      for(int j=0;j<numNodes;j++)
          CostMatrix[i*numNodes+j]=MAX_NUM;

  for(int i=0;i<numNodes;i++)
  {
      Node *nPtr = NodeArray[i];
      int index;
      NodeId locSrcId = i+1;

      if (nPtr->GetNodeType()==NSTATION)
      {
          for(int j=0;j<nPtr->GetNumOutLinks();j++)
          {
              PortId pId=j+1;

              NodeId locDestId = nPtr->GetOutputNodeId(pId);
              index = (locSrcId-1)*numNodes+(locDestId-1);
#ifdef _ALLOW_ASSERT_
              if (operatingModes.assertMode)
                assert((index>=0)&&(index<numNodes*numNodes));
#endif
              CostMatrix[index]=1;
          }
      }
      else if (nPtr->GetNodeType()==NCROSSCONNECT)
      {
          for(int j=0;j<nPtr->GetNumOutLinks();j++)
          {
              PortId pId=j+1;

              NodeId locDestId = nPtr->GetOutputNodeId(pId);
              index = (locSrcId-1)*numNodes+(locDestId-1);
#ifdef _ALLOW_ASSERT_
              if (operatingModes.assertMode)
                assert((index>=0)&&(index<numNodes*numNodes));
#endif
              CostMatrix[index]=1;
          }
      }
  }
}

void Network::AddConnectionToList(Connection *cPtr)
{
  unsigned int total = GetNumPhysLinks()*GetNumWavelengths();
  for(unsigned int i=0;i<total;i++)
  {
      if (Calls[i]==NULL)
      {
          Calls[i]=cPtr;
          numConnections++;
          break;
      }
  }
}

Boolean Network::RemoveConnectionFromList(Connection *cPtr)
{
  unsigned int total = GetNumPhysLinks()*GetNumWavelengths();
  for(unsigned int i=0;i<total;i++)
  {
      if (Calls[i]==cPtr)
      {
          Calls[i]=NULL;
          numConnections--;
          return TRUE;
          break;
      }
  }
  return FALSE;
}

Network::Connection* Network::GetConnectionPtr(ConnectionId cId)
{
  unsigned int total = GetNumPhysLinks()*GetNumWavelengths();
  for(unsigned int i=0;i<total;i++)
    {
        if (Calls[i] != (Network::Connection *)NULL)
            if (Calls[i]->GetConnectionId()==cId)
                return Calls[i];
    }
    return (Network::Connection *)NULL;
}

Node::Node(NodeId n)
{
  int i;
  nodeId = n;
#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
    assert((nodeId>0)&&(nodeId<=MAX_NODES));
#endif
  numInLinks = 0;
  numOutLinks = 0;
  for (i=0; i < MAX_NODE_DEGREE; i++)
    {
      inLinkPtr[i] = (PhysLink*)0;
      outLinkPtr[i] = (PhysLink*)0;
    }
}

void Node::AddOutLink(PhysLink* link)
{
  outLinkPtr[numOutLinks++] = link;
}

void Node::AddInLink(PhysLink* link)
{
  inLinkPtr[numInLinks++] = link;
}

inline PhysLink* Node::GetInLinkPtr(unsigned int portId)
{
#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
    assert((portId>0) && (portId<=numInLinks));
#endif
  return (inLinkPtr[portId-1]);
}

inline PhysLink* Node::GetOutLinkPtr(unsigned int portId)
{
#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
    assert((portId>0) && (portId<=numOutLinks));
#endif
  return (outLinkPtr[portId-1]);
}

void Node::FormNodeArrays()
{
    int nIn = GetNumInLinks();
    int nOut = GetNumOutLinks();

#ifdef _ALLOW_ASSERT_
    if (operatingModes.assertMode)
    {
        assert (nIn == nOut);
        assert (numPorts <= MAX_NODE_DEGREE);
    }

#endif

    numPorts = nIn;

    for(int j=0;j<GetNumInLinks();j++)
        inputNodeId[j]=GetInLinkPtr(j+1)->GetSrcId();
    for(int j=0;j<GetNumOutLinks();j++)
        outputNodeId[j]=GetOutLinkPtr(j+1)->GetDestId();
}

NodeId Node::GetInputNodeId(PortId pId)
{
#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
    assert((pId > 0) && (pId <= numPorts));
#endif
    return inputNodeId[pId-1];
}

NodeId Node::GetOutputNodeId(PortId pId)
{
#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
    assert((pId > 0) && (pId <= numPorts));
#endif
    return outputNodeId[pId-1];
}

CrossConnect::CrossConnect(NodeId n): Node(n)
{                               // Runs Node(n) before executing the following lines.
  nodeType = NCROSSCONNECT;
  for(int i=0;i<networkStructural.numWavelengths;i++)
  {
      crossConnectNumConnections[i]=0;
      active[i]=NULL;
  }
}

Station::Station(NodeId n): Node(n)
{
  nodeType = NSTATION;
  numInConnections = numOutConnections=0;

  for (int i=0; i < MAX_WAVELENGTHS; i++)
  {
      transmitter_used[i] = FALSE;
      receiver_used[i] = FALSE;
  }

}

int Station::FreeStartConnection(WavelengthId locWaveId)
{
#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
    assert(numOutConnections>0);
#endif
    numOutConnections--;

#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
    assert(transmitter_used[locWaveId-1]==TRUE);
#endif
    transmitter_used[locWaveId-1]=FALSE;
}

int Station::FreeEndConnection(WavelengthId locWaveId)
{
#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
    assert(numInConnections>0);
#endif
    numInConnections--;

#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
    assert(receiver_used[locWaveId-1]==TRUE);
#endif
    receiver_used[locWaveId-1]=FALSE;

}

inline int Station::SetupStartConnection(WavelengthId locWaveId)
{
    numOutConnections++;
#ifdef _ALLOW_ASSERT_
    if (operatingModes.assertMode)
      assert(transmitter_used[locWaveId-1]==FALSE);
#endif
    transmitter_used[locWaveId-1]=TRUE;
}

inline int Station::SetupEndConnection(WavelengthId locWaveId)
{
    numInConnections++;
#ifdef _ALLOW_ASSERT_
    if (operatingModes.assertMode)
      assert(receiver_used[locWaveId-1]==FALSE);
#endif
    receiver_used[locWaveId-1]=TRUE;
}

PhysLink::PhysLink(PhysLinkId LinkId, NodeId SrcId, NodeId DestId, double Length)
{
  int i;

  srcId = SrcId;                // STUPID C++ requirement
  destId = DestId;
  length = Length;
  linkId = LinkId;

#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
    assert((linkId > 0) && (linkId <= MAX_LINKS));
#endif
  for (i=0; i < MAX_WAVELENGTHS; i++)
  {
      wavelength_used[i] = FALSE;
      connections[i]=0;
      wavelength_busyTime[i]=0;
      linkWavelengthUtil[i].reset();
  }

  linkUsed=FALSE;
  linkNumConnections=0;
  busyTime=0;

  linkUtil.reset();
}

inline NodeId PhysLink::GetSrcId()
{
  return srcId;
}

inline NodeId PhysLink::GetDestId()
{
  return destId;
}

inline double PhysLink::GetLength()
{
  return length;
}

inline Boolean PhysLink::IsUsed(WavelengthId locWaveId)
{
    return wavelength_used[locWaveId-1];
}

inline int PhysLink::SetupConnection(ConnectionId cId, WavelengthId locWaveId)
{
    linkNumConnections++;
    linkUsed=TRUE;

#ifdef _ALLOW_ASSERT_
    if (operatingModes.assertMode)
      assert(wavelength_used[locWaveId-1]==FALSE);
#endif

    wavelength_used[locWaveId-1]=TRUE;

#ifdef _ALLOW_ASSERT_
    if (operatingModes.assertMode)
      assert(connections[locWaveId-1]==0);
#endif
    connections[locWaveId-1]=cId;
}

int PhysLink::FreeConnection(ConnectionId cId, WavelengthId locWaveId, double hTime)
{
#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
  {
      assert(linkNumConnections>0);
      assert(linkUsed==TRUE);
      assert(wavelength_used[locWaveId-1]==TRUE);
      assert(connections[locWaveId-1]>0);
  }

#endif
    linkNumConnections--;
    if (linkNumConnections==0)
        linkUsed=FALSE;
    wavelength_used[locWaveId-1]=FALSE;
    connections[locWaveId-1]=0;
    linkWavelengthUtil[locWaveId-1].setValue(hTime);

}

PortPair CrossConnect::GetPortIds(PhysLinkId iLink, PhysLinkId oLink)
{
  PortPair newPair;
  unsigned int i;
  bool inputFound, outputFound;

  i=1;
  inputFound=FALSE;
  while (i <= GetNumInLinks())
  {
      if ((GetInLinkPtr(i)->GetPhysLinkId()) == iLink)
      {
          newPair.inputPortId = i;
          inputFound=TRUE;
      }
      i++;
  }

  i=1;
  outputFound=FALSE;
  while (i <= GetNumOutLinks())
  {
      if ((GetOutLinkPtr(i)->GetPhysLinkId()) == oLink)
      {
          newPair.outputPortId = i;
          outputFound=TRUE;
      }
      i++;
  }

#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
    assert((inputFound)&&(outputFound));
#endif
  return newPair;               // allocate on heap?
}

void CrossConnect::SetupConnection(PhysLinkId firstLinkId, PhysLinkId nextLinkId,
                                  ConnectionId locCId, WavelengthId locWaveId)
{
    crossConnectNumConnections[locWaveId-1]++;
    struct ConnectionList *p, *q;

    p = q = active[locWaveId-1];

    while (p != NULL)
    {
        q = p;
        p = p->next;
    }

    p = new struct ConnectionList;
    p->cId = locCId;
    p->cross = GetPortIds(firstLinkId, nextLinkId);
    p->next = NULL;

    if (q != NULL)
        q->next = p;
    else
        active[locWaveId-1]=p;
}

int CrossConnect::FreeConnection(ConnectionId locCId, WavelengthId locWaveId)
{
    crossConnectNumConnections[locWaveId-1]--;
    struct ConnectionList *p, *q;
    PortPair locCross;

    p = q = active[locWaveId-1];

    while (p->cId != locCId)    // Assume connection can be found
    {
        q = p;
        p = p->next;
    }

#ifdef _ALLOW_ASSERT_
    if (operatingModes.assertMode)
      assert((p!=NULL) && (q!=NULL));
#endif

    locCross.inputPortId = p->cross.inputPortId;
    locCross.outputPortId = p->cross.outputPortId;

    if (p != active[locWaveId-1]) // Not Head of the list?
    {
        q->next = p->next;
        delete p;
    }
    else
    {
                                // q and p both point to the head
        active[locWaveId-1]=active[locWaveId-1]->next;
                                // Incise head
        delete p;
                                // free it
    }
}

unsigned int CrossConnect::CrossConnectNumConnections()
{
    unsigned int ret=0;
    for(int i=0; i<networkStructural.numWavelengths; i++)
        ret += crossConnectNumConnections[i];
    return ret;
}

PhysLinkId Network::GetLinkGivenNodes(NodeId srcId, NodeId destId)
{
#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
  {
      assert ((srcId > 0) && (srcId <= GetNumNodes()));
      assert ((destId > 0) && (destId <= GetNumNodes()));
  }
#endif
  Node *srcPtr, *destPtr;

  srcPtr = NodeArray[srcId-1];

  for(int i=1;i<=srcPtr->GetNumOutLinks();i++)
  {
      if (srcPtr->GetOutLinkPtr(i)->GetDestId() == destId)
          return srcPtr->GetOutLinkPtr(i)->GetPhysLinkId();
  }
  return (PhysLinkId)0;
}

Network::Connection::Connection(NodeId SrcId, NodeId DestId, ConnectionId callId)
{
    srcId = SrcId;
    destId = DestId;
    connId = callId;
#ifdef _ALLOW_DEBUG_
    cout << "Connection " << connId << ": " << srcId << " to " << destId << endl;
#endif
}

void Network::Connection::SetPath(PhysLinkId links[], int count)
{
    numPhysLinksOnRoute=count;

    for (int i=0; i<count; i++)
        linkRoute[i]=links[i];
}

void Network::Connection::GetPath(PhysLinkId links[])
{
    for (int i=0; i<numPhysLinksOnRoute; i++)
        links[i]=linkRoute[i];
}

inline unsigned int Network::Connection::GetPathLength()
{
    return numPhysLinksOnRoute;
}

inline void Network::Connection::SetWavelength(WavelengthId wav)
{
    waveId = wav;
}

/*** AllPairsRouting ***/
void Network::AllPairsRoutes(RouteAIndex routeChoice)
{
    struct RouteElement *nodeRoute,*p;
    PhysLinkId locLinks[MAX_LINKS];
    int linkCount=0;
    float pathLen, travLen, linkLen, leftCenterLen, rightCenterLen;
    NodeId firstId, secondId;
    NodeId leftCenter, rightCenter;
    Boolean foundCenter=FALSE;
    NodeId locSrcId=1;
    NodeId locDestId=1;

    int numNodes = GetNumStations();

    for (locSrcId=1; locSrcId<=numNodes; locSrcId++){
      for (locDestId=1; locDestId<=numNodes; locDestId++){

        if (locDestId==locSrcId)
          continue;

        switch(routeChoice)
          {
          case SHORTEST_PATH:
            pathLen = ShortestHopPath(CostMatrix, GetNumNodes(),        \
                                  locSrcId-1, locDestId-1,      \
                                  &nodeRoute);

            //      printf("Computing Cost from %d to %d as %.2f\n", locSrcId, locDestId, pathLen);

            if (pathLen < MAX_NUM)
              {
                linkCount=0;
                travLen=0;
                foundCenter=FALSE;
                leftCenter=locSrcId;
                rightCenter=locDestId;
                p=nodeRoute;
                firstId=locSrcId;
                secondId=p->node+1;
                locLinks[linkCount++]=GetLinkGivenNodes(firstId,secondId);

                if (operatingModes.routesList) {

                  if (operatingModes.verboseLevel>=2)
                    printf("%d->%d (Cost: %.2f) ", locSrcId, locDestId, pathLen);
                  else
                    printf("%d->%d ", locSrcId, locDestId, pathLen);

                  printf("%d ",firstId);
                }

                linkLen=LinkArray[locLinks[linkCount-1]-1]->GetLength();
                travLen += linkLen;

#ifdef _ALLOW_VERBOSE_
                if (operatingModes.verboseLevel>=2) {
                  printf("(%.2f) ", linkLen);
                }
#endif

                while(p->node!=locDestId-1)
                  {
                    p=p->next;
                    firstId=secondId;
                    secondId=p->node+1;
                    locLinks[linkCount++]=GetLinkGivenNodes(firstId,secondId);

                    if (operatingModes.routesList)
                      printf("%d ",firstId);

                    linkLen=LinkArray[locLinks[linkCount-1]-1]->GetLength();
                    travLen += linkLen;

                    if ((travLen >= pathLen/2) && !(foundCenter)) {
                      if (travLen > pathLen/2) {
                        leftCenter=firstId;
                        rightCenter=secondId;

                        leftCenterLen=travLen-linkLen;
                        rightCenterLen=travLen;

                      }
                      else
                        rightCenter=leftCenter=secondId;

                      foundCenter=TRUE;
                    }

#ifdef _ALLOW_VERBOSE_
                if (operatingModes.verboseLevel>=2) {
                  printf("(%.2f) ", linkLen);
                }
#endif
                  }

                if (operatingModes.routesList)
                  printf("%d",locDestId);

#ifdef _ALLOW_VERBOSE_

                if (operatingModes.verboseLevel>=3)
                  printf(" (LinkCount: %d)",linkCount);

                if (operatingModes.verboseLevel>=2)
                  if (leftCenter != rightCenter) {
                    printf(" (Half: %.2f between %d and %d",pathLen/2, leftCenter, rightCenter);

#ifdef _ALLOW_VERBOSE_
                if (operatingModes.verboseLevel>=3) {
                  if (fabs(pathLen/2-leftCenterLen) < fabs(pathLen/2-rightCenterLen))
                    printf(" for %.2f at %d", fabs((pathLen-leftCenterLen)-leftCenterLen), leftCenter);
                  else
                    printf(" for %.2f at %d", fabs((pathLen-rightCenterLen)-rightCenterLen), rightCenter);
                }
#endif
                printf(")");
                  }
                  else
                  printf(" (Half: %.2f at %d for 0.00 )",pathLen/2, leftCenter);

#endif
                if (operatingModes.routesList)
                  printf("\n");

              }
            else
              {
#ifdef _ALLOW_ASSERT_
                if (operatingModes.assertMode)
                  assert(0);            // Only for disconnected graphs!
#endif
              }

            //      currCallPtr->SetPath(locLinks, linkCount);

            if (pathLen < MAX_NUM)
              delete(nodeRoute);

            break;

          default:
#ifdef _ALLOW_ASSERT_
            if (operatingModes.assertMode)
              assert(0);
#endif
            break;
          }
      }
    }
}

Boolean Network::AssignRoute(RouteAIndex routeChoice)
{
    struct RouteElement *nodeRoute,*p;
    PhysLinkId locLinks[MAX_LINKS];
    int linkCount=0;
    float ret;
    NodeId firstId, secondId;
    NodeId locSrcId=GetCurrCallPtr()->GetSrcId();
    NodeId locDestId=currCallPtr->GetDestId();

    switch(routeChoice)
    {
    case SHORTEST_PATH:
        ret = ShortestHopPath(CostMatrix, GetNumNodes(), \
                              locSrcId-1, locDestId-1, \
                              &nodeRoute);

        if (ret < MAX_NUM)
        {
            p=nodeRoute;
            firstId=locSrcId;
            secondId=p->node+1;
            locLinks[linkCount++]=GetLinkGivenNodes(firstId,secondId);

#ifdef _ALLOW_VERBOSE_
        if (operatingModes.verboseLevel>=2)
                printf("%d ",firstId);
#endif
            while(p->node!=locDestId-1)
            {
                p=p->next;
                firstId=secondId;
                secondId=p->node+1;
#ifdef _ALLOW_VERBOSE_
        if (operatingModes.verboseLevel>=2)
                printf("%d ",firstId);
#endif
                locLinks[linkCount++]=GetLinkGivenNodes(firstId,secondId);
            }
#ifdef _ALLOW_VERBOSE_
        if (operatingModes.verboseLevel>=2)
                printf("%d\n",locDestId);
#endif
        }
        else
        {
#ifdef _ALLOW_ASSERT_
          if (operatingModes.assertMode)
            assert(0);          // Only for disconnected graphs!
#endif
        }
        currCallPtr->SetPath(locLinks, linkCount);
        delete(nodeRoute);
        break;
    default:
#ifdef _ALLOW_ASSERT_
        if (operatingModes.assertMode)
          assert(0);
#endif
        break;
    }

    if (ret < MAX_NUM)
        return TRUE;
    else
        return FALSE;
}

Boolean Network::AssignWavelength(WAIndex WAchoice)
{
    switch(WAchoice)
    {
    case RANDOM:
    {

        Boolean done=FALSE,tried[MAX_WAVELENGTHS];
        int wavCount=0;

        for(int i=0;i<numWavelengths;i++)
            tried[i]=FALSE;
        while ((!done) && (wavCount < numWavelengths))
        {
            static UniformStream uniWave = \
                UniformStream((double)0, (double)numWavelengths);
            WavelengthId waveId = (WavelengthId)uniWave()+1;
#ifdef _ALLOW_ASSERT_
            if (operatingModes.assertMode)
              assert((waveId>0)&&(waveId<=numWavelengths));
#endif
            if (tried[waveId-1])
                continue;
            else
            {
                tried[waveId-1]=TRUE;
                wavCount++;
            }

            PhysLinkId path[MAX_LINKS];
            unsigned int pathLength=currCallPtr->GetPathLength();

            currCallPtr->GetPath(path);
            Boolean free=TRUE;
            for(int j=0;j<pathLength;j++)
            {
                PhysLinkId currLinkId=path[j];
                free = free && (!LinkArray[currLinkId-1]->IsUsed(waveId));
            }

            if (free)
            {
                {
                    currCallPtr->SetWavelength(waveId);
                    return TRUE;
                }
            }                   // if (free)
        }                       // while
#ifdef _ALLOW_VERBOSE_
        if (operatingModes.verboseLevel>=1)
          printf("\tBLOCKED: No free wavelength\n");
#endif
#ifdef _ALLOW_TRACE_
        if (!InTracing())
#endif
            numBlockedCalls[NO_FREE_WAVELENGTH]++;
        return FALSE;
        break;
    }

case MOST_USED:
{
    int usageCount[GetNumWavelengths()] = {}; // Array to track usage count of each wavelength globally

    // Calculate global usage count for each wavelength
    for (int i = 0; i < GetNumWavelengths(); ++i)
    {
        for (int j = 0; j < GetNumPhysLinks(); ++j)
        {
            if (LinkArray[j]->IsUsed(i + 1))
            {
                ++usageCount[i];
            }
        }
    }

    // Get the current path
    PhysLinkId path[MAX_LINKS];
    unsigned int pathLength = currCallPtr->GetPathLength();
    currCallPtr->GetPath(path);

    // Find the most-used wavelength that is free along the current path
    int mostUsedId = -1;
    int maxUsage = -1;

    for (int i = 0; i < GetNumWavelengths(); ++i)
    {
        // Check if the wavelength is free along the entire path
        bool free = true;
        for (unsigned int j = 0; j < pathLength; ++j)
        {
            PhysLinkId currLinkId = path[j];
            if (LinkArray[currLinkId - 1]->IsUsed(i + 1))
            {
                free = false;
                break;
            }
        }

        // If free and has the highest global usage count, update mostUsedId
        if (free && usageCount[i] > maxUsage)
        {
            maxUsage = usageCount[i];
            mostUsedId = i;
        }
    }

    // Assign the most-used free wavelength if found
    if (mostUsedId != -1)
    {
        currCallPtr->SetWavelength(mostUsedId + 1);
        return TRUE;
    }
    else
    {
#ifdef _ALLOW_VERBOSE_
        if (operatingModes.verboseLevel >= 1)
        {
            printf("\tBLOCKED: No free wavelength in MOST_USED\n");
        }
#endif
#ifdef _ALLOW_TRACE_
        if (!InTracing())
#endif
            numBlockedCalls[NO_FREE_WAVELENGTH]++;
        return FALSE;
    }
    break;
}

case LEAST_USED:
    {
        int usageCount[GetNumWavelengths()] = {}; // Array to track usage count of each wavelength globally

        // Calculate global usage count for each wavelength
        for (int i = 0; i < GetNumWavelengths(); ++i)
        {
            for (int j = 0; j < GetNumPhysLinks(); ++j)
            {
                if (LinkArray[j]->IsUsed(i + 1))
                {
                    ++usageCount[i];
                }
            }
        }

        // Get the current path
        PhysLinkId path[MAX_LINKS];
        unsigned int pathLength = currCallPtr->GetPathLength();
        currCallPtr->GetPath(path);

        // Find the least-used wavelength that is free along the current path
        int leastUsedId = -1;
        int minUsage = INT_MAX;

        for (int i = 0; i < GetNumWavelengths(); ++i)
        {
            // Check if the wavelength is free along the entire path
            bool free = true;
            for (unsigned int j = 0; j < pathLength; ++j)
            {
                PhysLinkId currLinkId = path[j];
                if (LinkArray[currLinkId - 1]->IsUsed(i + 1))
                {
                    free = false;
                    break;
                }
            }

            // If free and has the lowest global usage count, update leastUsedId
            if (free && usageCount[i] < minUsage)
            {
                minUsage = usageCount[i];
                leastUsedId = i;
            }
        }

        // Assign the least-used free wavelength if found
        if (leastUsedId != -1)
        {
            currCallPtr->SetWavelength(leastUsedId + 1);
            return TRUE;
        }
        else
        {
#ifdef _ALLOW_VERBOSE_
            if (operatingModes.verboseLevel >= 1)
                printf("\tBLOCKED: No free wavelength in LEAST_USED\n");
#endif
#ifdef _ALLOW_TRACE_
            if (!InTracing())
#endif
                numBlockedCalls[NO_FREE_WAVELENGTH]++;
            return FALSE;
        }
        break;
    }

 case FIRST_FIT:
    for(int i=0;i<GetNumWavelengths();i++)
    {
        WavelengthId waveId=i+1;
        PhysLinkId path[MAX_LINKS];
        unsigned int pathLength=currCallPtr->GetPathLength();

        currCallPtr->GetPath(path);
        Boolean free=TRUE;
        for(int j=0;j<pathLength;j++)
        {
            PhysLinkId currLinkId=path[j];
            free = free && (!LinkArray[currLinkId-1]->IsUsed(waveId));
        }

        if (free)
        {
            currCallPtr->SetWavelength(waveId);
            return TRUE;
        }
    }
#ifdef _ALLOW_VERBOSE_
    if (operatingModes.verboseLevel>=1)
      printf("\tBLOCKED: No free wavelength\n");
#endif
#ifdef _ALLOW_TRACE_
  if (!InTracing())
#endif
      numBlockedCalls[NO_FREE_WAVELENGTH]++;
    return FALSE;
    break;
default:
#ifdef _ALLOW_ASSERT_
if (operatingModes.assertMode)
     assert(0);
#endif
break;
}
}

int GetNumXtalkTerms(PortId crossConnectSize, \
                              PortId numPortsUsed,\
                              PortId primSrcId,\
                              PortId primDestId,\
                              PortId secSrcId,\
                              PortId secDestId,\
                              int order)
{
    if (order != 2)             // Only Chi-square crosstalk enumerated
    {
#ifdef _ALLOW_ASSERT_
      if (operatingModes.assertMode)
        assert(1==0);
#endif
        return 0;
    }

    if (crossConnectSize != 4)  // Only 4x4 crossconnects used!
    {

#ifdef _ALLOW_ASSERT_
      if (operatingModes.assertMode)
        assert(1==0);
#endif
        return 0;
    }

#ifdef _ALLOW_ASSERT_
    if (operatingModes.assertMode)
    {
        assert((numPortsUsed >= 2) && (numPortsUsed <= crossConnectSize));
        assert((primSrcId > 0) && (primSrcId <= numPortsUsed));
        assert((primDestId > 0) && (primDestId <= numPortsUsed));
        assert((secSrcId > 0) && (secSrcId <= numPortsUsed));
        assert((secDestId > 0) && (secDestId <= numPortsUsed));
        assert((primSrcId != secSrcId));
        assert((primDestId != secDestId));
    }
#endif

    if ((primSrcId==1)&&(primDestId==1))
    {
        if ((secSrcId==2)&&(secDestId==2))
            return 1;

        if ((secSrcId==3)&&(secDestId==2))
            return 1;
    }
    else if ((primSrcId==1)&&(primDestId==2))
    {
        if ((secSrcId==2)&&(secDestId==1))
            return 1;

        if ((secSrcId==3)&&(secDestId==1))
            return 1;
    }
    else if ((primSrcId==1)&&(primDestId==3))
    {
        if ((secSrcId==2)&&(secDestId==4))
            return 1;

        if ((secSrcId==3)&&(secDestId==4))
            return 1;
    }
    else if ((primSrcId==1)&&(primDestId==4))
    {
        if ((secSrcId==2)&&(secDestId==3))
            return 1;

        if ((secSrcId==3)&&(secDestId==3))
            return 1;
    }

    if ((primSrcId==2)&&(primDestId==1))
    {
        if ((secSrcId==1)&&(secDestId==2))
            return 1;

        if ((secSrcId==3)&&(secDestId==2))
            return 1;
    }
    else if ((primSrcId==2)&&(primDestId==2))
    {
        if ((secSrcId==1)&&(secDestId==1))
            return 1;

        if ((secSrcId==3)&&(secDestId==1))
            return 1;
    }
    else if ((primSrcId==2)&&(primDestId==3))
    {
        if ((secSrcId==1)&&(secDestId==4))
            return 1;

        if ((secSrcId==3)&&(secDestId==4))
            return 1;
    }
    else if ((primSrcId==2)&&(primDestId==4))
    {
        if ((secSrcId==1)&&(secDestId==3))
            return 1;

        if ((secSrcId==3)&&(secDestId==3))
            return 1;
    }

    if ((primSrcId==3)&&(primDestId==1))
    {
        if ((secSrcId==1)&&(secDestId==2))
            return 1;

        if ((secSrcId==4)&&(secDestId==2))
            return 1;
    }
    else if ((primSrcId==3)&&(primDestId==2))
    {
        if ((secSrcId==1)&&(secDestId==1))
            return 1;

        if ((secSrcId==4)&&(secDestId==1))
            return 1;
    }
    else if ((primSrcId==3)&&(primDestId==3))
    {
        if ((secSrcId==1)&&(secDestId==4))
            return 1;

        if ((secSrcId==4)&&(secDestId==4))
            return 1;
    }
    else if ((primSrcId==3)&&(primDestId==4))
    {
        if ((secSrcId==1)&&(secDestId==3))
            return 1;

        if ((secSrcId==4)&&(secDestId==3))
            return 1;
    }

    if ((primSrcId==4)&&(primDestId==1))
    {
        if ((secSrcId==1)&&(secDestId==2))
            return 1;

        if ((secSrcId==3)&&(secDestId==2))
            return 1;
    }
    else if ((primSrcId==4)&&(primDestId==2))
    {
        if ((secSrcId==1)&&(secDestId==1))
            return 1;

        if ((secSrcId==3)&&(secDestId==1))
            return 1;
    }
    else if ((primSrcId==4)&&(primDestId==3))
    {
        if ((secSrcId==1)&&(secDestId==4))
            return 1;

        if ((secSrcId==3)&&(secDestId==4))
            return 1;
    }
    else if ((primSrcId==4)&&(primDestId==4))
    {
        if ((secSrcId==1)&&(secDestId==3))
            return 1;

        if ((secSrcId==3)&&(secDestId==3))
            return 1;
    }

    return 0;

}

void Network::FormNetworkStructural()
{
#ifdef _ALLOW_ASSERT_
  if (operatingModes.assertMode)
    assert(networkStructural.numWavelengths == GetNumWavelengths());
#endif
    networkStructural. numPhysLinks = GetNumPhysLinks();
    networkStructural. numStations = GetNumStations();
    networkStructural. numCrossConnects = GetNumNodes() - GetNumStations();
}

void Network::PrintStats()
{
    printf("Offered Calls : %d\n", offeredCalls);
    printf("Blocked Calls : %d\n", blockedCalls);
    printf("Blocking Probability : %E\n", (double)blockedCalls/offeredCalls);
    printf("Network blocking probability : %E\n",
           (double)(blockedCalls-numBlockedCalls[SOURCE_BUSY]-numBlockedCalls[DESTINATION_BUSY])/offeredCalls);

    printf("Calls in progress : %d\n", numConnections);
    printf("Number of calls blocked due to : %s : %d\n", \
           "SOURCE_BUSY", numBlockedCalls[SOURCE_BUSY]);
    printf("Number of calls blocked due to : %s : %d\n", \
           "DESTINATION_BUSY", numBlockedCalls[DESTINATION_BUSY]);
    printf("Number of calls blocked due to : %s : %d\n", \
           "NO_FREE_WAVELENGTH", numBlockedCalls[NO_FREE_WAVELENGTH]);
    printf("Number of calls blocked due to : %s : %d\n", \
           "NO_ROUTE", numBlockedCalls[NO_ROUTE]);
}

#ifdef _ALLOW_TRACE_
void Network::TraceCall(void)
{
    PhysLinkId path[MAX_LINKS];
    PhysLinkId currLinkId, nextLinkId;
    NodeId nId,stnId;
    NodeId srcId = currCallPtr->GetSrcId();
    NodeId destId = currCallPtr->GetDestId();
    CrossConnect *cptr;
    ConnectionId cId = currCallPtr->GetConnectionId();
    Station *sptr;
    WavelengthId waveId = currCallPtr->GetWavelength();
    unsigned int pathLength=currCallPtr->GetPathLength();
    Boolean free = TRUE;

    traceWavelengthId=waveId;
    tracing=TRUE;

    NodeId origSrcId = srcId;
    NodeId origDestId = destId;
    ConnectionId origCId = cId;


    currCallPtr->GetPath(path);

    currLinkId=path[0];
    nId = LinkArray[currLinkId-1]->GetSrcId();

#ifdef _ALLOW_VERBOSE_
    if (operatingModes.verboseLevel>=1)
    {
        printf("Tracing %d -> %d\n",srcId,destId);
        printf("THROUGH STATIONS: ");
    }
#endif

    int countFree=0;
    for(int j=1;j<pathLength-2;j++)
    {
        currLinkId=path[j];
        nId = LinkArray[currLinkId-1]->GetDestId();
        cptr = (CrossConnect *)NodeArray[nId-1];
        stnId = cptr->GetInputNodeId(1);

#ifdef _ALLOW_VERBOSE_
        if (operatingModes.verboseLevel>=1)
        {
            printf("%d ",stnId);
        }
#endif

        sptr = (Station *)NodeArray[stnId-1];
        if (!sptr->IsUsedReceiver(waveId))
          countFree++;

    }

#ifdef _ALLOW_VERBOSE_
    if (operatingModes.verboseLevel>=1)
    {
        printf("\n");
    }

#endif

    if ((countFree > 2) && (pathLength > 5) && (pathLength < 9))
    {
        printf("%%%% B e g i n %%%%%%%%%\n");
        printf("FOUND: ");
        printf("%d -> %d\n",srcId,destId);
        printf("%d out of %d intermediate stations have free receivers on wavelength %d.\n",
               countFree, pathLength-3, waveId);
        delete currCallPtr;

        printf("Other calls in progress (Total %d)\n", numConnections);

        for(int i=0;i<GetNumPhysLinks()*GetNumWavelengths();i++)
        {
            if (Calls[i] != NULL)
            {
                printf("%d -> %d (ID:%d) [Wavelength:%d] \n",
                       Calls[i]->GetSrcId(), Calls[i]->GetDestId(),
                       Calls[i]->GetConnectionId(), Calls[i]->GetWavelength());

                PhysLinkId loc_path[MAX_LINKS];
                PhysLinkId loc_linkId;
                NodeId loc_nId,loc_stnId;
                CrossConnect *loc_cptr;
                Station *loc_sptr;
                unsigned int loc_pathLength=Calls[i]->GetPathLength();

                Calls[i]->GetPath(loc_path);

                printf("INTERMEDIATE STATIONS: ");
                for(int j=1;j<loc_pathLength-2;j++)
                {
                    loc_linkId=loc_path[j];
                    loc_nId = LinkArray[loc_linkId-1]->GetDestId();
                    loc_cptr = (CrossConnect *)NodeArray[loc_nId-1];
                    loc_stnId = loc_cptr->GetInputNodeId(1);

                    printf("%d ",loc_stnId);

                }
                printf("\n");
            }
        }

        for(int j=1;j<pathLength-2;j++)
        {
            currLinkId=path[j];
            nId = LinkArray[currLinkId-1]->GetDestId();
            cptr = (CrossConnect *)NodeArray[nId-1];
            stnId = cptr->GetInputNodeId(1);

            CheckResources(srcId-1, stnId-1, cId);

            printf("TRACED: ");
            printf("%d -> %d\n",srcId,stnId);

            delete currCallPtr;
        }

        printf("%%%% E  n d %%%%%%%%%\n");
    }

    CheckResources(origSrcId-1, origDestId-1, origCId);

    traceWavelengthId=0;
    tracing=FALSE;
}
#endif
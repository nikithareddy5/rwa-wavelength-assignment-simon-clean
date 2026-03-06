#include <ostream>
#include <fstream>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "simulator.h"
#include "Random.h"
#include "network.h"

void RWA_Scheduler::ArrivalHandler::handle(Event* e)
{
    ArrivalEvent *arr_e = (ArrivalEvent *)e;
    parentPtr->offeredCalls++;

    if (parentPtr->GetMaxNumCalls())
        if (parentPtr->offeredCalls > parentPtr->GetMaxNumCalls())
        {
            parentPtr->offeredCalls--; // The last call wasn't really offered!
            parentPtr->end();
        }

#ifdef _ALLOW_VERBOSE_
    if (operatingModes.verboseLevel>=2)
          cout << "Timestamp : " << parentPtr->engPtr->clock() << endl;
#endif


                                // Check resource availability
    if (parentPtr->netPtr->CheckResources(arr_e->src, arr_e->dest, arr_e->callId))
    {                           // If available, reserve the resources

#ifdef _ALLOW_TRACE_
      if (operatingModes.traceMode)
        parentPtr->netPtr->TraceCall();
#endif

        double svc_time = (*(parentPtr->servicePtr))();
        parentPtr->netPtr->ReserveResources(arr_e->src, arr_e->dest, arr_e->callId, &svc_time);
                                // Generate the corresponding departure event
        Event *dep = parentPtr->generateDepartureEvent(arr_e, svc_time);
        parentPtr->engPtr->schedule(parentPtr->depPtr, dep, svc_time);
                                // Remove the arrival event
        delete(arr_e);

    }
    else                        // Blocked calls are lost
    {
        parentPtr->blockedCalls++;
                                // Remove the arrival event
        delete(arr_e);
    }
                                // Generate and schedule the next arrival event
    Event *tmp_e = parentPtr->generateArrivalEvent(parentPtr->offeredCalls+1);
    parentPtr->engPtr->schedule\
        (parentPtr->arrPtr, tmp_e, (*(parentPtr->interArrivalTimePtr))());
}

void RWA_Scheduler::DepartureHandler::handle(Event* e)
{                               // Free resources from the network
  DepartureEvent *dep_e = (DepartureEvent *)e;

#ifdef _ALLOW_VERBOSE_
  if (operatingModes.verboseLevel>=2)
    cout << "Timestamp : " << parentPtr->engPtr->clock() <<  endl;
#endif

  parentPtr->netPtr->FreeResources(dep_e->src, dep_e->dest, dep_e->callId);
  // Keep track of utilization
  parentPtr->completedCalls++;
                                // Remove the departure event
  delete(dep_e);

}

void RWA_Scheduler::ExitHandler::handle(Event* e)
{
    parentPtr->end();
}

Event *RWA_Scheduler::generateArrivalEvent(ConnectionId Id)
{
  int num_stns = netPtr->GetNumStations();
  static UniformStream uni_stream = UniformStream((double)0, (double)(num_stns));

  ArrivalEvent *e = new (ArrivalEvent);

  double act_src = uni_stream();
  double act_dest = uni_stream();

#ifdef _ALLOW_VERBOSE_
    if (operatingModes.verboseLevel>=3)
  cout << endl << "Act src = " << act_src << " Act dest = " << act_dest << endl;
#endif

  int src = (int) act_src;
  int dest = (int) act_dest;

  while (dest == src)
  {
    dest = (int) uni_stream();
#ifdef _ALLOW_VERBOSE_
    if (operatingModes.verboseLevel>=3)
      cout << endl << "src = dest = " << src << " BINGO! " << endl;
#endif
  }

#ifdef _ALLOW_ASSERT_
    if (operatingModes.assertMode)
        assert((src < num_stns)&&(dest < num_stns));
#endif

  e->src = src;
  e->dest = dest;
  e->callId = Id;

#ifdef _ALLOW_VERBOSE_
  if (operatingModes.verboseLevel>=3)
  {
      cout << "src =" << src;
      cout << " dest =" << dest << endl;
  }
#endif

  return (Event *)e;
}

Event *RWA_Scheduler::generateDepartureEvent(ArrivalEvent *arr_e, double svc_time)
{
  DepartureEvent *e = new (DepartureEvent);

  e->src = arr_e->src;
  e->dest = arr_e->dest;
  e->callId = arr_e->callId;
  e->duration = svc_time;

  return (Event *)e;
}

RWA_Scheduler::RWA_Scheduler(const char *fname)
{
  Scheduler::init();            // Allocate space in heap for the new instance
  Scheduler& engine = Scheduler::instance();
  engPtr=&engine;

  offeredCalls=blockedCalls=completedCalls=0;
  maxNumCalls=0;

  arrPtr = new ArrivalHandler(this);
  depPtr = new DepartureHandler(this);
  exitPtr = new ExitHandler(this);

  GetParameters(fname);

  netPtr = new Network(topoFileName, physFileName, \
                       numW, routingAlgo, wavAssignAlgo);

  servicePtr = new ExponentialStream(svcTime);
  interArrivalTimePtr = new ExponentialStream(iaTime);
}

int RWA_Scheduler::start()
{
  cout << "Start Time: " << engPtr->clock() << endl;
}

int RWA_Scheduler::end()
{
  netPtr->PrintStats();

//   cout << "Number of offered calls = " << offeredCalls << endl;
//   cout << "Number of blocked calls = " << blockedCalls << endl;
//   cout << "Number of completed calls = " << completedCalls << endl;
//   cout << "Total Blocking Probability = " << (double)blockedCalls/offeredCalls << endl;

  cout << "End Time: " << engPtr->clock() << endl;
  exit(0);

}

int RWA_Scheduler::run(double stop_time)
{
  start();
  Event *e1 = new Event;        // the exit event!
  Event *e2 = generateArrivalEvent(offeredCalls+1);

  engPtr->schedule(exitPtr, e1, stop_time);
  engPtr->schedule(arrPtr, e2, (*interArrivalTimePtr)());

  engPtr->run();

  end();
}

int RWA_Scheduler::run(unsigned long int numCalls)
{
  start();

  Event *e = generateArrivalEvent(offeredCalls+1);

  engPtr->schedule(arrPtr, e, (*interArrivalTimePtr)());

  engPtr->run();
  end();
}

int RWA_Scheduler::run()
{
  // new feature - AllPairs

  // netPtr->AllPairsRoutes(SHORTEST_HOP_PATH);
  //  netPtr->AllPairsRoutes(SHORTEST_LENGTH_PATH);

  netPtr->AllPairsRoutes(netPtr->GetRoutingAlgo());

}

RWA_Scheduler::ArrivalHandler::ArrivalHandler(RWA_Scheduler *pptr)
{
  parentPtr=pptr;
}

RWA_Scheduler::DepartureHandler::DepartureHandler(RWA_Scheduler *pptr)
{
  parentPtr=pptr;
}

RWA_Scheduler::ExitHandler::ExitHandler(RWA_Scheduler *pptr)
{
  parentPtr=pptr;
}

void RWA_Scheduler::GetParameters(const char *fname)
{
    ifstream infile(fname);

    if (!infile)
    {
        cerr << "cannot open input file " << fname << endl ;
        exit(1);
    }

    char line[MAX_LINE_LENGTH];
    char word[MAX_LINE_LENGTH];

    topoFileName=new char[MAX_LINE_LENGTH];
    physFileName=new char[MAX_LINE_LENGTH];

    int lineNum=1;
    int numParams=0;

    while (!infile.eof())
    {
        infile >> line;

        switch (line[0])
        {
        case '#':
            // One line comment
            lineNum++;
            break;

        case '\0':
        case '\n':
        case ' ':
            lineNum++;
            break;

        case 'A':               // Assignment : Wavelength assignment algo
            numParams++;
            lineNum++;
            infile >> word;
            SetWavAssignAlgo(word);
            lineNum++;
            break;

        case 'C':               // Calls : Number of offered calls to simulate
            numParams++;
            lineNum++;
            infile >> maxNumCalls;
            lineNum++;
            break;

        case 'F':               // Filename : File contains network topology
            numParams++;
            lineNum++;
            infile >> topoFileName;
            lineNum++;
            break;

        case 'L': // Load = Lambda/Mu : Arrival rate/Service rate in Erlangs
            numParams++;
            lineNum++;
            infile >> lambda;
            iaTime = 1/lambda;
            mu = 1.0;
            svcTime = 1/mu;
            lineNum++;
            break;

        case 'R':               // Routing : routing algo
            numParams++;
            lineNum++;
            infile >> word;
            SetRoutingAlgo(word);
            lineNum++;
            break;

        case 'N':               // Number of Wavelengths used
            numParams++;
            lineNum++;
            infile >> numW;
            lineNum++;
            break;

        default:
            cerr << "Unknown input " << '(' << fname << ":" << lineNum << ')' << endl;
            lineNum++;
            break;
        }
    }

    if (numParams != NUM_PARAMS)
    {
        printf("Missing or Extra Parameters in File %s\n", fname);
        printf("Number of parameters read = %d; expected=%d\n", numParams,NUM_PARAMS);
        exit(1);
    }
}

void RWA_Scheduler::SetWavAssignAlgo(const char *choice)
{
    if (!strncmp(choice, "RANDOM", strlen(choice)))
        wavAssignAlgo=RANDOM;
    else if (!strncmp(choice, "MOST_USED", strlen(choice)))
        wavAssignAlgo=MOST_USED;
    else if (!strncmp(choice, "LEAST_USED", strlen(choice)))
        wavAssignAlgo=LEAST_USED;
    else if (!strncmp(choice, "FIRST_FIT", strlen(choice)))
        wavAssignAlgo=FIRST_FIT;
    else
    {
        printf("It is Unknown Wavelength assignment scheme; Using RANDOM...\n");
        wavAssignAlgo=RANDOM;
    }

}

void RWA_Scheduler::SetRoutingAlgo(const char *choice)
{
    if (!strncmp(choice, "SHORTEST_PATH", strlen(choice)))
        routingAlgo=SHORTEST_PATH;
    else
    {
        printf("Unknown Routing scheme; Using SHORTEST_HOP_PATH...\n");
        routingAlgo=SHORTEST_PATH;
    }
}
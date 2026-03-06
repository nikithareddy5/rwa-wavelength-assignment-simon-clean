#ifndef TYPES_H_
#define TYPES_H_
#include "defns.h"
#include "const.h"

enum CompType {STATION, CROSSCONNECT, ROUTER, FIBER, AMPLIFIER, FILTER, \
SPLITTER, COMBINER, CROSSBAR, PROTECTION_SWITCH, WAVELENGTH_CONVERTER};
enum NodeType {NSTATION, NCROSSCONNECT, NROUTER};
enum WAIndex {RANDOM, FIRST_FIT, MOST_USED, LEAST_USED};
enum RouteAIndex {SHORTEST_PATH};
enum BlockingType {SOURCE_BUSY, DESTINATION_BUSY, NO_FREE_WAVELENGTH, NO_ROUTE, \
UNACCEPTABLE_BER};

typedef unsigned int NodeId;
typedef unsigned int PhysLinkId;
typedef unsigned int WavelengthId;
typedef unsigned long int ConnectionId;
typedef unsigned char PortId;
typedef unsigned int AmpId;
typedef unsigned int SegmentId;

typedef struct ppair {
  PortId inputPortId;
  PortId outputPortId;
} PortPair;

struct RouteElement {
  int node;
  struct RouteElement *next;
};

struct ConnectionList {
  ConnectionId cId;
  PortPair cross;
  struct ConnectionList *next;
};

struct Constants1 {
  /*  float q = 1.602e-19;       */
  float q;
  /*  float h = 6.626e-34;        */
  float h;
};

struct Constants3 {
  unsigned int numWavelengths;
  unsigned int numPhysLinks;
  unsigned int numStations;
  unsigned int numCrossConnects;
};

struct ModeList {
  Boolean debugMode;
  Boolean assertMode;
  short verboseLevel;
  Boolean traceMode;
  Boolean routesList;
};

#endif
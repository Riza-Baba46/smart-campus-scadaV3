#include <cassert>
#include "../SmartCampusLocal/level.h"
int main(){
  assert(levelPercent(-1,70,130)==-1);
  assert(levelPercent(50,70,130)==100);
  assert(levelPercent(70,70,130)==100);
  assert(levelPercent(85,70,130)==75);
  assert(levelPercent(100,70,130)==50);
  assert(levelPercent(115,70,130)==25);
  assert(levelPercent(130,70,130)==0);
  assert(levelPercent(190,70,130)==0);
  assert(classifyDistance(70,70,130)==STATUS_FULL);
  assert(classifyDistance(71,70,130)==STATUS_MEDIUM);
  assert(classifyDistance(129,70,130)==STATUS_MEDIUM);
  assert(classifyDistance(130,70,130)==STATUS_EMPTY);
  assert(classifyDistance(-1,70,130)==STATUS_UNKNOWN);
  AlarmGate a;
  assert(a.update(STATUS_FULL)==0); assert(a.update(STATUS_FULL)==0);
  assert(a.update(STATUS_EMPTY)==0); assert(a.update(STATUS_EMPTY)==1);
  assert(a.update(STATUS_EMPTY)==0); assert(a.update(STATUS_UNKNOWN)==0);
  assert(a.update(STATUS_FULL)==0); assert(a.update(STATUS_EMPTY)==0);
  assert(a.update(STATUS_MEDIUM)==0); assert(a.update(STATUS_MEDIUM)==2);
  assert(a.update(STATUS_FULL)==0); assert(a.update(STATUS_FULL)==0);
  AlarmGate b; assert(b.update(STATUS_EMPTY)==0); assert(b.update(STATUS_EMPTY)==1);
}

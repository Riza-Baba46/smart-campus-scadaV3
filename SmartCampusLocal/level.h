#pragma once
// Pure logic, also compiled by the host-side unit test.
enum TowelStatus { STATUS_UNKNOWN, STATUS_FULL, STATUS_MEDIUM, STATUS_EMPTY };
inline const char* statusText(TowelStatus s) {
  switch (s) { case STATUS_FULL: return "FULL"; case STATUS_MEDIUM: return "MEDIUM";
    case STATUS_EMPTY: return "EMPTY"; default: return "MEASURING"; }
}
inline TowelStatus classifyDistance(int d, int full, int empty) {
  if (d < 0) return STATUS_UNKNOWN;
  if (d <= full) return STATUS_FULL;
  if (d >= empty) return STATUS_EMPTY;
  return STATUS_MEDIUM;
}
inline int levelPercent(int d, int full, int empty) {
  if (d < 0 || empty <= full) return -1;
  if (d <= full) return 100;
  if (d >= empty) return 0;
  // Round half up, with endpoint clamping above.
  return ((empty-d)*100 + (empty-full)/2)/(empty-full);
}
// Telegram only: require two consecutive valid samples for empty/recovery.
// Preserve the last confirmed state across measurement failures; do not send a false recovery.
struct AlarmGate {
  int confirmed = -1, candidate = -1, count = 0;
  int update(TowelStatus s) {
    if (s == STATUS_UNKNOWN) { candidate = -1; count = 0; return 0; }
    int next = s == STATUS_EMPTY ? 1 : 0;
    if (next == confirmed) { candidate = -1; count = 0; return 0; }
    if (next != candidate) { candidate = next; count = 1; return 0; }
    if (++count < 2) return 0;
    int previous = confirmed; confirmed = next; candidate = -1; count = 0;
    return next == 1 ? 1 : previous == 1 ? 2 : 0;
  }
};

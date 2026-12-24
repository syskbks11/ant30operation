#ifndef ANT30_IF1_PROTOCOL_H
#define ANT30_IF1_PROTOCOL_H

struct tReqIf1 {
  double lo1freq;  // GHz
  double lo1amp;   // dBm
};

struct tAnsIf1 {
  double ansLo1Freq;  // GHz
  double ansLo1Amp;   // dBm
};

static_assert(sizeof(tReqIf1) == 16 && sizeof(tAnsIf1) == 16, "Invalid IF1 wire layout");

#endif

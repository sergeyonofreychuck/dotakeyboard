// Radio configuration and evidence logging around kb.begin() (T039; FR-05, FR-09, NFR-12).
#pragma once

class HijelHID_BLEKeyboard;

namespace dk {

// Right before kb.begin(): TX power, link policy, advertising interval and the
// connection-parameter log callback, all from cfg:: (NFR-07).
void radioPreBegin(HijelHID_BLEKeyboard& kb);

// Right after kb.begin(): TX power readback (research R6) and modem-sleep result (R4).
void radioPostBegin();

// After authentication, from the hid task: `I CONN tx=P<n>` for connection handle 0.
void radioLogConnTx();

}  // namespace dk

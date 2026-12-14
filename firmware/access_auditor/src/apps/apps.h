// apps.h: every screen of the auditor. Each open*() builds its screen and
// registers its tick / exit hooks with ui::.
#pragma once

namespace apps {

void openHome();
void openRfAudit();    // RF replay audit: setup -> capture presses -> verdict
void openCardAudit();  // 13.56 MHz card audit
void openIr();         // IR decode + replay
void openScan24();     // 2.4 GHz channel activity (NRF24)
void openGps();        // GPS status
void openSelfTest();   // per-module hardware check

}  // namespace apps

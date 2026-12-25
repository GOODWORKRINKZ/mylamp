#pragma once

namespace lamp::update {

// The firmware the lamp is running right now, as the bootloader sees it. After an update over
// the air it is on probation: unless keepRunningImage() is called, the next restart of any kind
// brings the previous firmware back.
bool isRunningImageOnProbation();

void keepRunningImage();

// Restarts into the previous firmware. Returns only when there is none to return to.
void returnToPreviousImage();

}  // namespace lamp::update

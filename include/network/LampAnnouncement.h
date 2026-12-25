#pragma once

namespace lamp::network {

// Makes the lamp answer to a name, http://mylamp.local, and shows up in the lists of devices.
class LampAnnouncement {
 public:
  // Call when a network has come up. Later networks are picked up without another call.
  void announce();

 private:
  bool announced_ = false;
};

}  // namespace lamp::network

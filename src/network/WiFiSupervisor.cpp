#include "network/WiFiSupervisor.h"

namespace lamp::network {

bool operator==(const WiFiState& left, const WiFiState& right) {
  return left.link == right.link && left.address == right.address &&
         left.problem == right.problem && left.ownNetworkUp == right.ownNetworkUp;
}

bool operator!=(const WiFiState& left, const WiFiState& right) {
  return !(left == right);
}

void WiFiSupervisor::configure(const NetworkSettings& settings, uint32_t nowMs) {
  const bool sameHomeNetwork = settings.clientSsid == settings_.clientSsid &&
                               settings.clientPassword == settings_.clientPassword;
  const bool renamed = settings.accessPointName != settings_.accessPointName;
  settings_ = settings;

  if (state_.ownNetworkUp && renamed) {
    raiseOwnNetwork(nowMs);
  }

  if (!wantsHomeNetwork()) {
    // The new way to reach the lamp first, then the old one goes.
    if (!state_.ownNetworkUp) {
      raiseOwnNetwork(nowMs);
    }
    adapter_.stopStation();
    attemptRunning_ = false;
    state_.link = WiFiLink::kAccessPoint;
    state_.problem = JoinProblem::kNone;
    refreshAddress();
    return;
  }

  if (attemptRunning_ && sameHomeNetwork && adapter_.stationConnected()) {
    return;
  }
  state_.link = WiFiLink::kConnecting;
  state_.problem = JoinProblem::kNone;
  offlineSinceMs_ = nowMs;
  patienceMs_ = kAttemptMs;
  beginAttempt(nowMs);
  refreshAddress();
}

bool WiFiSupervisor::tick(uint32_t nowMs) {
  if (!wantsHomeNetwork()) {
    keepOwnNetwork(nowMs);
  } else if (adapter_.stationConnected()) {
    stayInHomeNetwork(nowMs);
  } else {
    seekHomeNetwork(nowMs);
  }
  refreshAddress();

  const bool changed = state_ != reported_;
  reported_ = state_;
  return changed;
}

bool WiFiSupervisor::wantsHomeNetwork() const {
  return settings_.preferredMode == NetworkMode::kClient && !settings_.clientSsid.empty();
}

void WiFiSupervisor::raiseOwnNetwork(uint32_t nowMs) {
  ownNetworkTriedMs_ = nowMs;
  state_.ownNetworkUp = adapter_.startAccessPoint(settings_.accessPointName);
}

void WiFiSupervisor::keepOwnNetwork(uint32_t nowMs) {
  if (!state_.ownNetworkUp && nowMs - ownNetworkTriedMs_ >= kOwnNetworkRetryMs) {
    raiseOwnNetwork(nowMs);
  }
}

void WiFiSupervisor::stayInHomeNetwork(uint32_t nowMs) {
  if (state_.link != WiFiLink::kOnline) {
    state_.link = WiFiLink::kOnline;
    state_.problem = JoinProblem::kNone;
    onlineSinceMs_ = nowMs;
  }
  if (state_.ownNetworkUp && nowMs - onlineSinceMs_ >= kFarewellMs) {
    adapter_.stopAccessPoint();
    state_.ownNetworkUp = false;
  }
}

void WiFiSupervisor::seekHomeNetwork(uint32_t nowMs) {
  if (state_.link == WiFiLink::kOnline) {
    // Lost just now. The radio is already on its way back by itself: a new attempt only if that
    // comes to nothing.
    state_.link = WiFiLink::kConnecting;
    offlineSinceMs_ = nowMs;
    patienceMs_ = kOutagePatienceMs;
    attemptStartedMs_ = nowMs;
  }

  const JoinProblem problem = adapter_.stationProblem();
  if (problem != JoinProblem::kNone) {
    state_.problem = problem;
  }

  if (state_.link == WiFiLink::kConnecting) {
    if (nowMs - offlineSinceMs_ >= patienceMs_) {
      fallBack(nowMs);
    } else if (nowMs - attemptStartedMs_ >= kAttemptMs) {
      beginAttempt(nowMs);
    }
    return;
  }

  keepOwnNetwork(nowMs);
  if (attemptRunning_) {
    if (problem != JoinProblem::kNone || nowMs - attemptStartedMs_ >= kAttemptMs) {
      pauseAttempts(nowMs);
    }
    return;
  }
  const uint32_t pauseMs =
      adapter_.accessPointGuests() > 0 ? kRetryPauseWithGuestsMs : kRetryPauseMs;
  if (nowMs - pauseStartedMs_ >= pauseMs) {
    beginAttempt(nowMs);
  }
}

void WiFiSupervisor::fallBack(uint32_t nowMs) {
  state_.link = WiFiLink::kFallback;
  if (!state_.ownNetworkUp) {
    raiseOwnNetwork(nowMs);
  }
  pauseAttempts(nowMs);
}

void WiFiSupervisor::beginAttempt(uint32_t nowMs) {
  attemptRunning_ = true;
  attemptStartedMs_ = nowMs;
  adapter_.beginStation(settings_.clientSsid, settings_.clientPassword);
}

void WiFiSupervisor::pauseAttempts(uint32_t nowMs) {
  attemptRunning_ = false;
  pauseStartedMs_ = nowMs;
  adapter_.stopStation();
}

void WiFiSupervisor::refreshAddress() {
  if (state_.link == WiFiLink::kOnline) {
    state_.address = adapter_.stationAddress();
  } else if (state_.ownNetworkUp) {
    state_.address = adapter_.accessPointAddress();
  } else {
    state_.address.clear();
  }
}

}  // namespace lamp::network

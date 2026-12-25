#include "network/NetworkReport.h"

namespace lamp::network {

namespace {

const char* linkToString(WiFiLink link) {
  switch (link) {
    case WiFiLink::kAccessPoint:
      return "access-point";
    case WiFiLink::kConnecting:
      return "connecting";
    case WiFiLink::kOnline:
      return "online";
    case WiFiLink::kFallback:
      return "fallback";
  }
  return "";
}

const char* problemToString(JoinProblem problem) {
  switch (problem) {
    case JoinProblem::kNone:
      return "";
    case JoinProblem::kNetworkNotFound:
      return "network-not-found";
    case JoinProblem::kPasswordRejected:
      return "password-rejected";
  }
  return "";
}

std::string buildStatusLine(const WiFiState& state, const NetworkSettings& settings) {
  switch (state.link) {
    case WiFiLink::kOnline:
      return state.address;
    case WiFiLink::kConnecting:
      return "WiFi: " + settings.clientSsid;
    case WiFiLink::kAccessPoint:
    case WiFiLink::kFallback:
      break;
  }
  return "AP: " + settings.accessPointName;
}

}  // namespace

NetworkReport buildNetworkReport(const WiFiState& state, const NetworkSettings& settings) {
  const bool client = state.link == WiFiLink::kOnline || state.link == WiFiLink::kConnecting;

  NetworkReport report;
  report.mode = client ? "client" : "ap";
  report.statusLine = buildStatusLine(state, settings);
  report.link = linkToString(state.link);
  report.address = state.address;
  report.problem = problemToString(state.problem);
  if (state.link != WiFiLink::kAccessPoint) {
    report.homeNetwork = settings.clientSsid;
  }
  if (state.ownNetworkUp) {
    report.ownNetwork = settings.accessPointName;
  }
  return report;
}

}  // namespace lamp::network

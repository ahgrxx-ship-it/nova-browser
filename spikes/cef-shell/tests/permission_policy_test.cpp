#include "permission_policy.h"

#include <iostream>

using nort::permissions::Action;
using nort::permissions::Decide;
using nort::permissions::HasKind;
using nort::permissions::Kind;
using nort::permissions::Request;

namespace {
bool Check(bool condition, const char* label) {
  if (!condition) std::cerr << label << " failed\n";
  return condition;
}

bool Expect(const Request& request, Action action, const char* label) {
  const auto decision = Decide(request);
  if (decision.action == action) return true;
  std::cerr << label << " failed (action " << static_cast<int>(decision.action)
            << ", expected " << static_cast<int>(action) << ")\n";
  return false;
}
}  // namespace

int main() {
  // Regression: a location prompt mixed with an unmanaged type used to be
  // delegated to Chromium, which could then grant the blocked location.
  {
    Request request;
    request.geolocation = true;
    request.other_types = true;
    request.stored[2] = 2;  // location blocked
    if (!Expect(request, Action::Deny, "blocked location in a mixed prompt")) return 1;
    const auto decision = Decide(request);
    if (!Check(decision.blocked == nort::permissions::Bit(Kind::Geolocation),
               "blocked location is reported")) return 1;
  }

  // The same bypass through one prompt that also asks for the camera.
  {
    Request request;
    request.geolocation = true;
    request.camera = true;
    request.other_types = true;
    request.stored[0] = 0;  // camera still asks
    request.stored[2] = 2;  // location blocked
    if (!Expect(request, Action::Deny, "blocked kind denies the whole prompt")) return 1;
  }

  // Camera and microphone blocking are honoured on the prompt path too.
  {
    Request request;
    request.camera = true;
    request.other_types = true;
    request.stored[0] = 2;
    if (!Expect(request, Action::Deny, "blocked camera in a mixed prompt")) return 1;
  }
  {
    Request request;
    request.microphone = true;
    request.stored[1] = 2;
    if (!Expect(request, Action::Deny, "blocked microphone")) return 1;
  }

  // Notifications blocked with another managed kind allowed still denies.
  {
    Request request;
    request.notifications = true;
    request.geolocation = true;
    request.stored[2] = 1;
    request.stored[3] = 2;
    if (!Expect(request, Action::Deny, "notification block wins over an allowed kind")) return 1;
  }

  // Nothing managed in the request: CEF keeps default handling.
  {
    Request request;
    request.other_types = true;
    request.stored[0] = request.stored[1] = request.stored[2] = request.stored[3] = 2;
    if (!Expect(request, Action::Delegate, "no managed kind delegates")) return 1;
  }

  // Mixed prompt, only ASK left: the unmanaged part cannot be granted behind
  // the user's back, so the prompt is delegated rather than accepted here.
  {
    Request request;
    request.geolocation = true;
    request.other_types = true;
    if (!Expect(request, Action::Delegate, "mixed ask delegates")) return 1;
  }

  // Every managed kind allowed and nothing else: no prompt is needed.
  {
    Request request;
    request.camera = true;
    request.microphone = true;
    request.stored[0] = 1;
    request.stored[1] = 1;
    if (!Expect(request, Action::Allow, "all allowed is granted")) return 1;
  }
  {
    Request request;
    request.geolocation = true;
    request.notifications = true;
    request.stored[2] = 1;
    request.stored[3] = 1;
    if (!Expect(request, Action::Allow, "allowed location and notifications")) return 1;
  }

  // A single unset row turns an otherwise allowed request into a question.
  {
    Request request;
    request.camera = true;
    request.microphone = true;
    request.stored[0] = 1;
    request.stored[1] = 0;
    if (!Expect(request, Action::Ask, "unset microphone asks")) return 1;
  }
  {
    Request request;
    request.notifications = true;
    if (!Expect(request, Action::Ask, "unset notifications asks")) return 1;
  }

  // Unknown stored values must never be read as an implicit grant.
  for (const int value : {-1, 3, 99}) {
    Request request;
    request.geolocation = true;
    request.stored[2] = value;
    if (!Expect(request, Action::Ask, "unknown stored value asks")) return 1;
  }

  // Media requests: a blocked capture kind cancels, screen-only requests keep
  // CEF default handling.
  {
    Request request;
    request.microphone = true;
    request.stored[1] = 2;
    if (!Expect(request, Action::Deny, "blocked microphone capture")) return 1;
  }
  {
    Request request;
    request.stored[0] = 2;
    if (!Expect(request, Action::Delegate, "screen capture is not managed")) return 1;
  }

  // The managed mask names exactly the requested kinds.
  {
    Request request;
    request.camera = true;
    request.notifications = true;
    request.stored[0] = 2;
    const auto decision = Decide(request);
    if (!Check(decision.managed == (nort::permissions::Bit(Kind::Camera) |
                                    nort::permissions::Bit(Kind::Notifications)),
               "managed mask lists camera and notifications")) return 1;
    if (!Check(HasKind(decision.managed, Kind::Camera) &&
                   !HasKind(decision.managed, Kind::Microphone) &&
                   !HasKind(decision.managed, Kind::Geolocation),
               "managed mask excludes unrequested kinds")) return 1;
  }

  std::cout << "permission_policy: ok\n";
  return 0;
}

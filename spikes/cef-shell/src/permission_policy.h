#ifndef NORT_PERMISSION_POLICY_H_
#define NORT_PERMISSION_POLICY_H_

#include <cstdint>

// The Privacy Center stores four per-site permissions. CEF reports them through
// two different callbacks and can combine them in a single prompt, but a
// CefPermissionPromptCallback only answers the whole prompt at once. Answering
// "false" (default handling) therefore hands every permission in a mixed prompt
// to Chromium, which may grant one NORT has blocked. All the decisions live
// here so they can be tested without CEF, and a stored BLOCK always wins over
// delegation.
namespace nort::permissions {

// Values of the profile rows; they match the FFI/privacy::set contract.
enum class Stored : int { Ask = 0, Allow = 1, Block = 2 };

// Storage order of the four rows (camera, microphone, location, notifications).
enum class Kind : int { Camera = 0, Microphone = 1, Geolocation = 2, Notifications = 3 };
constexpr int kKindCount = 4;

enum class Action {
  Delegate,  // No managed permission at risk; leave the request to CEF.
  Deny,      // A stored BLOCK applies to this request; refuse the whole prompt.
  Allow,     // Every managed permission in the request is already allowed.
  Ask,       // At least one managed permission is unset; ask the user.
};

struct Request {
  bool camera = false;
  bool microphone = false;
  bool geolocation = false;
  bool notifications = false;
  // The request also carries permission types NORT does not store. A prompt
  // callback can only accept or deny all of them together, so accepting here
  // would grant something NORT never asked about. Unless a managed kind is
  // blocked, such a request is delegated instead of answered.
  bool other_types = false;
  // Stored values in Kind order. Anything outside 0..2 is read as Ask: a value
  // this build does not understand must never become an implicit grant.
  int stored[kKindCount] = {0, 0, 0, 0};
};

struct Decision {
  Action action = Action::Delegate;
  // Managed kinds present in the request, one bit per Kind.
  unsigned managed = 0;
  // Managed kinds present in the request whose stored value is Block.
  unsigned blocked = 0;
};

inline unsigned Bit(Kind kind) { return 1u << static_cast<unsigned>(kind); }

inline bool HasKind(unsigned mask, Kind kind) { return (mask & Bit(kind)) != 0; }

inline int StoredValue(const Request& request, Kind kind) {
  const int value = request.stored[static_cast<int>(kind)];
  return value >= 0 && value <= 2 ? value : static_cast<int>(Stored::Ask);
}

inline bool Requested(const Request& request, Kind kind) {
  switch (kind) {
    case Kind::Camera: return request.camera;
    case Kind::Microphone: return request.microphone;
    case Kind::Geolocation: return request.geolocation;
    case Kind::Notifications: return request.notifications;
  }
  return false;
}

// Pure decision shared by every permission callback.
//
//   * No managed kind requested                  -> Delegate (CEF decides).
//   * Any requested managed kind is Block        -> Deny, even when the prompt
//                                                   mixes in unmanaged types.
//   * Unmanaged types mixed in, nothing blocked  -> Delegate (cannot answer
//                                                   the managed part alone).
//   * All requested managed kinds are Allow      -> Allow.
//   * Otherwise                                  -> Ask.
inline Decision Decide(const Request& request) {
  Decision decision;
  constexpr Kind kKinds[kKindCount] = {Kind::Camera, Kind::Microphone,
                                       Kind::Geolocation, Kind::Notifications};
  for (const Kind kind : kKinds) {
    if (!Requested(request, kind)) continue;
    decision.managed |= Bit(kind);
    if (StoredValue(request, kind) == static_cast<int>(Stored::Block))
      decision.blocked |= Bit(kind);
  }
  if (decision.managed == 0) return decision;
  if (decision.blocked != 0) {
    decision.action = Action::Deny;
    return decision;
  }
  if (request.other_types) return decision;
  bool allowed = true;
  for (const Kind kind : kKinds) {
    if (!HasKind(decision.managed, kind)) continue;
    if (StoredValue(request, kind) != static_cast<int>(Stored::Allow)) {
      allowed = false;
      break;
    }
  }
  decision.action = allowed ? Action::Allow : Action::Ask;
  return decision;
}

}  // namespace nort::permissions

#endif  // NORT_PERMISSION_POLICY_H_

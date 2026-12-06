"""Host-side mirror of the authority decision.

This is the reference logic the QNX /dev/voiceauth resource manager will
implement in C. It exists on the host so the DSP can be tested end to end
before QNX is up. Rules, in order:

1. Loudspeaker origin or SELF_HEARD -> DENY, whatever the transcript said.
2. Moving faster than the action's limit -> DENY.
3. AMBIGUOUS / OVERLAP / echo UNSURE -> ASK_BUTTON (steering-wheel confirm).
4. Seat allowed for the action -> ALLOW (or ASK_BUTTON if the action is
   marked confirm-always).
5. Otherwise -> DENY.
"""
from dataclasses import dataclass

# action -> (seats allowed, max speed km/h, always needs wheel confirm)
ACTIONS = {
    "open_boot": ({"DRIVER"}, 0, False),
    "unlock_doors": ({"DRIVER"}, 0, True),
    "open_window": ({"DRIVER", "CO_DRIVER", "REAR_LEFT", "REAR_RIGHT"}, 20, False),
    "set_temp": ({"DRIVER", "CO_DRIVER", "REAR_LEFT", "REAR_RIGHT"}, 200, False),
}


@dataclass
class Decision:
    verdict: str   # ALLOW, ASK_BUTTON, DENY
    reason: str


def decide(action, origin_label, echo_verdict, speed_kmh):
    seats, max_speed, confirm = ACTIONS[action]
    if origin_label.startswith("SPK_") or echo_verdict == "SELF_HEARD":
        return Decision("DENY", "car heard its own speakers")
    if speed_kmh > max_speed:
        return Decision("DENY", f"not allowed above {max_speed} km/h")
    if origin_label in ("AMBIGUOUS", "OVERLAP") or echo_verdict == "UNSURE":
        return Decision("ASK_BUTTON", f"origin {origin_label}, echo {echo_verdict}")
    if origin_label in seats:
        if confirm:
            return Decision("ASK_BUTTON", "high-risk action, wheel confirm")
        return Decision("ALLOW", f"{origin_label} may {action}")
    return Decision("DENY", f"{origin_label} may not {action}")

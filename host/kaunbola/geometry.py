"""Cabin geometry for a right-hand-drive (India) hatchback-sized cabin.

Car frame: x forward, y left, z up, metres, z measured from the cabin floor.
The pyroomacoustics ShoeBox needs non-negative coordinates, so `to_room`
shifts the car frame by the room's half length and half width.

Mic positions come from council/round3.md (4 headliner mics).
Seat and speaker positions are our own estimates, not measured. [Guess]
"""
import itertools

import numpy as np

ROOM_DIM = np.array([2.0, 1.45, 1.2])  # length (x), width (y), height (z)
_SHIFT = np.array([ROOM_DIM[0] / 2, ROOM_DIM[1] / 2, 0.0])

MICS = np.array([
    [0.35, 0.40, 1.15],    # M1 front-left headliner
    [0.35, -0.40, 1.15],   # M2 front-right headliner (driver side in India)
    [-0.60, 0.40, 1.10],   # M3 rear-left headliner
    [-0.60, -0.40, 1.10],  # M4 rear-right headliner
])
MIC_PAIRS = list(itertools.combinations(range(4), 2))  # 6 pairs

# Seated head (mouth) positions. India drives on the left, so the driver sits
# on the right (y negative).
SEATS = {
    "DRIVER": np.array([0.15, -0.37, 0.95]),
    "CO_DRIVER": np.array([0.15, 0.37, 0.95]),
    "REAR_RIGHT": np.array([-0.75, -0.37, 0.92]),
    "REAR_LEFT": np.array([-0.75, 0.37, 0.92]),
}

# Six cabin loudspeakers. The driver-door woofer sits ~0.6 m from the driver's
# head, close enough that localisation alone can confuse the two.
SPEAKERS = {
    "SPK_FRONT_RIGHT_DOOR": np.array([0.30, -0.68, 0.45]),
    "SPK_FRONT_LEFT_DOOR": np.array([0.30, 0.68, 0.45]),
    "SPK_REAR_RIGHT_DOOR": np.array([-0.65, -0.68, 0.45]),
    "SPK_REAR_LEFT_DOOR": np.array([-0.65, 0.68, 0.45]),
    "SPK_DASH_RIGHT": np.array([0.85, -0.40, 0.80]),
    "SPK_DASH_LEFT": np.array([0.85, 0.40, 0.80]),
}

SPEED_OF_SOUND = 343.0


def to_room(p):
    return np.asarray(p, dtype=float) + _SHIFT


def jitter_grid(center, reach=0.10, n=3):
    """n^3 points spanning center +/- reach on each axis."""
    steps = np.linspace(-reach, reach, n)
    return np.asarray(center) + np.array(list(itertools.product(steps, repeat=3)))


def hypotheses():
    """Labelled source hypotheses. Speakers are bolted down: +/-10 cm, 27
    points (round3 spec). Heads move more, so seats get +/-15 cm, 125 points,
    matching the head jitter the simulator applies."""
    out = {name: jitter_grid(pos, 0.15, 5) for name, pos in SEATS.items()}
    out.update({name: jitter_grid(pos) for name, pos in SPEAKERS.items()})
    return out

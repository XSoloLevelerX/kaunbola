"""KaunBola host-side DSP: simulated cabin, seat localisation, self-hearing."""
from . import echo, geometry, policy, sim, srp  # noqa: F401


def analyse(mics, ref, action, speed_kmh):
    """Run the full origin pipeline on one utterance."""
    loc = srp.localise(mics)
    ech = echo.check(mics, ref)
    dec = policy.decide(action, loc.label, ech.verdict, speed_kmh)
    return loc, ech, dec

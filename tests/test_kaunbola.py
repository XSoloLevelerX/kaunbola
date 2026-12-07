import subprocess
import sys
from pathlib import Path

import numpy as np
import pytest

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "host"))
import make_demo  # noqa: E402
from kaunbola import echo, policy, sim  # noqa: E402


@pytest.mark.parametrize("case", list(make_demo.CASES))
def test_demo_cases_get_expected_verdict(case):
    _, _, r = make_demo.run_case(case, snr_db=20.0, seed=100 + list(make_demo.CASES).index(case))
    assert r["verdict"] == r["expected"], r


def test_radio_is_caught_by_echo_not_by_localisation():
    _, _, r = make_demo.run_case("radio_open_boot", 20.0, seed=101)
    assert r["echo"] == "SELF_HEARD" and r["coherence"] >= echo.SELF_HEARD_MIN


def test_gcc_phat_finds_delay():
    rng = np.random.default_rng(0)
    ref = rng.standard_normal(16000)
    sig = np.concatenate([np.zeros(400), ref[:-400]])
    assert echo.gcc_phat_lag(sig, ref, 4000) == 400


def test_policy_fails_safe():
    assert policy.decide("open_boot", "DRIVER", "SELF_HEARD", 0).verdict == "DENY"
    assert policy.decide("open_boot", "SPK_DASH_LEFT", "HUMAN", 0).verdict == "DENY"
    assert policy.decide("open_boot", "DRIVER", "HUMAN", 80).verdict == "DENY"
    assert policy.decide("open_boot", "AMBIGUOUS", "HUMAN", 0).verdict == "ASK_BUTTON"
    assert policy.decide("unlock_doors", "DRIVER", "HUMAN", 0).verdict == "ASK_BUTTON"
    assert policy.decide("open_boot", "DRIVER", "HUMAN", 0).verdict == "ALLOW"


def test_wavprobe_reads_four_channels(tmp_path):
    wav = tmp_path / "x.wav"
    sim.write_wav(wav, 0.1 * np.random.default_rng(1).standard_normal((1600, 4)))
    out = subprocess.run([str(ROOT / "build/host/wavprobe"), str(wav)],
                         capture_output=True, text=True, check=True).stdout
    assert "channels=4" in out and "rate=16000" in out and "frames=1600" in out


@pytest.mark.parametrize("case", list(make_demo.CASES))
def test_c_origin_matches_python(case, tmp_path):
    """The C DSP that runs on QNX must agree with the Python reference."""
    mics, ref, r = make_demo.run_case(case, 20.0, seed=100 + list(make_demo.CASES).index(case))
    m, f = tmp_path / "m.wav", tmp_path / "r.wav"
    sim.write_wav(m, mics)
    sim.write_wav(f, ref if ref is not None else np.zeros(len(mics)))
    out = subprocess.run([str(ROOT / "build/host/origin"), str(m), str(f)],
                         capture_output=True, text=True, check=True).stdout
    got = dict(kv.split("=") for kv in out.split())
    want_origin = "CABIN_SPK" if r["origin"].startswith("SPK_") else r["origin"]
    assert got["origin"] == want_origin and got["echo"] == r["echo"], (out, r)
    assert abs(float(got["coherence"]) - r["coherence"]) < 0.05

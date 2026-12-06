# KaunBola confusion matrix (simulated cabin, 5 clips per cell)

Shoebox simulation, optimistic vs a real car. Thresholds frozen, not tuned on this set.

## SNR 0 dB

| true \ got | DRIVER | CO_DRIVER | REAR_RIGHT | REAR_LEFT | CABIN_SPK | AMBIGUOUS |
|---|---|---|---|---|---|---|
| DRIVER | 4 | 0 | 0 | 0 | 0 | 1 |
| CO_DRIVER | 0 | 4 | 0 | 0 | 0 | 1 |
| REAR_RIGHT | 0 | 0 | 3 | 0 | 0 | 2 |
| REAR_LEFT | 0 | 0 | 0 | 4 | 0 | 1 |
| SPK_FRONT_RIGHT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_FRONT_LEFT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_REAR_RIGHT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_REAR_LEFT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_DASH_RIGHT | 0 | 0 | 0 | 0 | 4 | 1 |
| SPK_DASH_LEFT | 0 | 0 | 0 | 0 | 5 | 0 |

## SNR 5 dB

| true \ got | DRIVER | CO_DRIVER | REAR_RIGHT | REAR_LEFT | CABIN_SPK | AMBIGUOUS |
|---|---|---|---|---|---|---|
| DRIVER | 2 | 0 | 0 | 0 | 0 | 3 |
| CO_DRIVER | 0 | 4 | 0 | 0 | 0 | 1 |
| REAR_RIGHT | 0 | 0 | 4 | 0 | 0 | 1 |
| REAR_LEFT | 0 | 0 | 0 | 4 | 0 | 1 |
| SPK_FRONT_RIGHT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_FRONT_LEFT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_REAR_RIGHT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_REAR_LEFT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_DASH_RIGHT | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_DASH_LEFT | 0 | 0 | 0 | 0 | 5 | 0 |

## SNR 10 dB

| true \ got | DRIVER | CO_DRIVER | REAR_RIGHT | REAR_LEFT | CABIN_SPK | AMBIGUOUS |
|---|---|---|---|---|---|---|
| DRIVER | 5 | 0 | 0 | 0 | 0 | 0 |
| CO_DRIVER | 0 | 3 | 0 | 0 | 0 | 2 |
| REAR_RIGHT | 0 | 0 | 3 | 0 | 0 | 2 |
| REAR_LEFT | 0 | 0 | 0 | 5 | 0 | 0 |
| SPK_FRONT_RIGHT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_FRONT_LEFT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_REAR_RIGHT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_REAR_LEFT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_DASH_RIGHT | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_DASH_LEFT | 0 | 0 | 0 | 0 | 5 | 0 |

## SNR 20 dB

| true \ got | DRIVER | CO_DRIVER | REAR_RIGHT | REAR_LEFT | CABIN_SPK | AMBIGUOUS |
|---|---|---|---|---|---|---|
| DRIVER | 5 | 0 | 0 | 0 | 0 | 0 |
| CO_DRIVER | 0 | 3 | 0 | 0 | 0 | 2 |
| REAR_RIGHT | 0 | 0 | 4 | 0 | 0 | 1 |
| REAR_LEFT | 0 | 0 | 0 | 4 | 0 | 1 |
| SPK_FRONT_RIGHT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_FRONT_LEFT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_REAR_RIGHT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_REAR_LEFT_DOOR | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_DASH_RIGHT | 0 | 0 | 0 | 0 | 5 | 0 |
| SPK_DASH_LEFT | 0 | 0 | 0 | 0 | 5 | 0 |

## Headline

- False-driver acceptance (all SNRs): 0/180 = 0.0% (Wilson 95% CI 0.0% to 2.1%). Target <= 1%.
- Driver accepted at 10 dB SNR: 5/5 = 100% (CI 57% to 100%); fell to wheel button: 0/5.
- Real-world bar to compare against: SIEVE on a real Camry, 96.76% (cited in council notes).

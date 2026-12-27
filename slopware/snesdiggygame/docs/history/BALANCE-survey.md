# Historical survey balance measurements

These results describe the retired survey objective, not the release candidate.

Historical survey ROM SHA-256:
`646ea8fd1437050eccc904fac172eea73aca8f810e7016808c281f1da7778d35`.

## Historical survey campaign model

**All 24 modeled campaigns completed the four surveys, recovered the core and
entered the production victory state.** Eight generated seeds were used for
three timing profiles. The resulting estimates are:

| Profile | Completed | Fastest, minutes | Median, minutes | Slowest, minutes |
| --- | ---: | ---: | ---: | ---: |
| Fast decisions | 8/8 | 41.8 | 55.9 | 62.8 |
| Moderate decisions | 8/8 | 62.8 | 76.8 | 97.2 |
| Cautious decisions | 8/8 | 95.8 | 108.6 | 140.3 |

The moderate profile produces roughly **63-97 minutes**, median **77 minutes**.
This makes the build a reasonable candidate to playtest against the 90-minute
brief. It does **not** prove a 90-minute human completion time; fast play can be
substantially shorter, and cautious play longer.

The native adapter links the actual `src/game.c`. Mining, drill fuel, ore
hardness/grades/value, finite inventory, sample protection, sales, shop prices,
upgrade purchases, sample deposits, grants and core victory use production
functions/data. The model starts with the actual starting cash and equipment.
It earns every purchase and must travel back along opened routes to sell or
refill. Completed stations alone enable the surface travel shortcut. All final
cash balances reconcile with starting cash + ore sales + grants - purchases.

The policy purchases required drill grades, supplies, pack capacity, tank
capacity after fuel-limited sorties, and the jet when affordable. It mines for
money when upgrades or supplies are missing. There is no supplied upgrade,
unlimited pack, free fuel, free ladder stock or reward for merely reaching an
uncalibrated station.

### Timing assumptions and limitations

These are **tile-level economic/travel simulations**, not controller-driven
full-ROM playthroughs. Full map knowledge helps the planner. Collision, gravity,
moving boulders, discovery under limited visibility and rescue are omitted.
Paid ladder bundles cover up to four contiguous vertical cells; their precise
placement animation and collision geometry are abstracted. The optional power
drill is not purchased by this policy, so a player using it can dig faster.

Movement takes eight 30 Hz game ticks per tile; upward jet movement takes six.
Mining uses the real eight-tick cooldown and actual required hits. Jet and lamp
charges accrue during the modeled applicable actions, with counters retained.
All three profiles use the same rules and planning policy. They differ in
explicit, assumed player delays:

| Profile | Pause per newly visited cell | Time per shop visit |
| --- | ---: | ---: |
| Fast | 0 seconds | 5 seconds |
| Moderate | 0.75 seconds, rounded to ticks | 15 seconds |
| Cautious | 2 seconds | 25 seconds |

Each purchase additionally costs two assumed seconds and each ladder placement
0.4 seconds. These are sensitivity parameters, **not measured human reaction
or shopping times**. The fast profile is not a proven optimal strategy.

In the moderate profile, median return travel is about **14 minutes**, and
median modeled shopping time about **24 minutes** across **67.5 visits**. This
exposes a remaining pacing concern: the shop assumptions and supply-heavy policy
account for a substantial part of the estimate. A player who buys and navigates
faster may finish well under 90 minutes. There is no blanket claim that grind
has been eliminated. This is a much stronger estimate than the old six-minute
mining-only calculation, but a timed human run remains the next validation step.

Median cumulative moderate-profile survey completion times are **20.5, 54.4,
65.2 and 73.6 minutes**. The second district is the slowest part of this policy's
progression. Those milestones are measurements of the model, not promised pacing
for every player or seed.

## Production-controller fuel benchmarks

A separate C probe runs actual `game_tick` input in 64 generated worlds, without
assuming player decision times. Of the starting-drill straight-down runs:

- 17 exhaust fuel; 47 meet an obstacle the simple controller does not bypass.
- Fuel-limited runs reach depth **115-131**, median **125**.
- Fuel-limited runs last **105.8-111.8 seconds**, median **107.2 seconds** of
  continuous digging. The previous build's corresponding median was **31.4
  seconds**, with fuel exhaustion at depth **41.5**.

This controller does not navigate sideways or complete surveys; blocked runs
must not be counted as successful first-station arrivals.

The separate 64-seed sample-route calculation now needs roughly **100-127 fuel**
for the first survey, including its stated movement/lamp allowance. All 64 fit
the 160-unit tank, even with a further 25% allowance. Routes use perfect knowledge
and abstract traversal, so this is a budget sensitivity check, not proof that
all real first trips fit. It removes the earlier budget mismatch, where the same
itineraries needed approximately **243-309 fuel** from a 120-unit tank.

## Reproduction and evidence

```powershell
python scripts/simulate_campaign.py --seeds 8
python scripts/simulate_balance.py --seeds 64
python tests/run_tests.py
```

- `scripts/campaign_bridge.c`: native adapter to production rules.
- `scripts/simulate_campaign.py`: complete economic/travel model.
- `build/balance/campaign.json`: latest current-objective smoke completions, time categories,
  purchase/supply counter, timing assumption, source hashes and ROM identity.
- `build/balance/probe.json`: real controller benchmarks and generated worlds.
- `build/balance/routes.json` and `summary.json`: current fuel-route calculations.
- `build/balance/before-fuel-tuning/`: preserved earlier fuel audit data.
- `VALIDATION.md`: rebuilt ROM hashes and emulator regression results.

Both regular and 50x ROMs pass gameplay and audio emulator checks. Balance
conclusions use the regular economy only; the 50x testing payouts are excluded.
No cartridge save system was added.

# Fuel balance and campaign estimates

The current generator restores small, evenly spread ore deposits alongside connected rock bands and
irregular cave sections. Hardness, fuel charges, prices and gates are unchanged.
The `build/balance/campaign.json` report belongs to the preceding presentation
build. The polish passes retain the same generation, prices, mining and fuel
rules; direct ore lookup is checked against the original table for all tile IDs.
The estimates below have not been rerun against the optimized ROM.

The current game sells all ore, activates optional travel stops without samples,
and ends as soon as the core is recovered. The tuning target is about 90 minutes;
actual human pacing still needs a full campaign playtest. Earlier survey-objective
measurements are retained in the source tree at `docs/history/BALANCE-survey.md`.

## Current objective smoke simulation

The current native-rule model completed **all nine runs**: three generated
seeds (997, 1994, 2991), each under three timing profiles.

| Profile | Range, minutes | Median, minutes |
| --- | ---: | ---: |
| Efficient | 47.15-53.83 | 50.55 |
| Deliberate | 67.23-77.78 | 74.74 |
| Cautious | 93.22-112.46 | 99.74 |

The policy chooses all optional travel stops for resupply. These are assumed
travel/decision timings with full map knowledge, not human pacing validation.
No claim that every seed takes 90 minutes is made. `build/generation/report.json`
also covers static progression reachability for 32 seeds. Historical survey results use different objectives and maps.

## Implemented changes

- Starting fuel and tank capacity increased from **120 to 160**.
- The drill consumes **one fuel per three damaging hits**, previously one per hit.
- Partial charges persist across targets, button release, menus and refills;
  starting a new game resets them. Empty tanks still stop drilling.
- Jet and lamp consumption are unchanged. Walking, normal jumping, climbing,
  equipment placement and rescue remain available without fuel.
- Updated production-rule tests, instructions and both ROM variants.


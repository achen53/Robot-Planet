# Balance Updates

## Balance testing 1

### Player and weapons

- Health upgrades add 25% of starting max HP per pick (+25 with the standard loadout). Speed upgrades add 20 units/s.
- Passive regeneration starts at 2 HP/s and gains 0.6 HP/s per upgrade. Losing HP applies a ×0.125 regeneration multiplier for 5 seconds. Further HP damage refreshes the timer.
- Cannon multiplies the player's finite piercing budget by 1.5 and rounds down, with a minimum of one hit.

### Abilities

| Ability | Changes |
| --- | --- |
| Shield | Gains 15% of max HP per cast, capped at 30%. All shield-generating casts have a 10 s cooldown. |
| Shield Power | Gains 25% per cast, capped at 50%. The damage bonus doubles above half the shield cap. |
| Reflection | Gains 30% per cast, capped at 60%, and still reflects absorbed damage 1:1. |
| Recovery | Gains 20–40% per cast based on missing HP, capped at 300% of max HP. Healing has no cooldown and consumes the entire shield at the existing rate of 2 shield per HP, up to missing HP. |
| Rage | Starts at 5 s and gains 0.5 s per active kill, capped at 10 s. Endless Rage removes that cap. Last Stand adds flat 2% lifesteal. Frenzy scales fire rate and projectile speed from ×1.75 at full HP to ×3 at 35% HP or lower. |
| Big Bullet | 5 s cooldown. Base and Magazine use ×2 damage and ×2 pierce. Heavy Shot uses ×3 damage and ×3 pierce. Double Shot uses ×1.5 damage per projectile and heals 2% of max HP per kill. |
| Shockwave | Radius and push gain 7.5% per level after level 1. Bullet Clear uses 40% of normal radius. Aftershock deals 50% of target max HP at the origin, capped at 50 damage per wave. |
| Fire Zone and Rekindle | Deal ×2 player base damage on cast. |
| Slow Burn | Deals ×1.5 player base damage per tick, with three ticks spaced 1.5 s apart. The last tick lands at 4.5 s. |
| Wildfire | Moves at 100 units/s, has 20% more radius, and deals ×0.75 player base damage per second. Starts with four ticks and gains one tick and one second per enemy it kills, up to 10 seconds. |

### Boss

- Max HP increases from 3,000 to 5,000. Fan, wall, missile, orbit, and empowered pillar damage are 20% higher. Contact damage goes from 5 to 6.
- Reactor Overload lasts 25 seconds and its bullets deal 16 damage, double the previous 8.

## Change 2

- Base Shield, Shield Power, and Reflection gain 15, 25, and 30 shield per cast respectively, plus 5% of total max HP. Their caps are 30 + 10% of bonus max HP, 50 + 10% of total max HP, and 60 + 10% of bonus max HP respectively.
- Shield Recovery gains 20 + 10% of bonus max HP at full HP, rising to 40 + 20% of bonus max HP at 40% HP or lower. Its cap is 40 + 20% of bonus max HP. Bonus max HP is the amount gained above starting max HP. Healing spends 2 shield per HP restored and keeps any unused shield.
- Passive regeneration restores 4% of max HP per second outside combat. Every hit, including a fully shielded hit, lowers it to 10% of normal (0.4% of max HP per second) for 5 seconds. Each Health Regen upgrade cuts the combat timer by 1 second, to a minimum of 3 seconds after two picks.
- Switching between carried weapons starts a 1-second swap cooldown, shown in the weapon HUD. Pickups remain available during that countdown. Firing uses the weapon's own cooldown.

## Balance 3

### Shields

- Base Shield, Shield Power, and Reflection now grant 15, 25, and 30 shield per cast respectively, plus 5% of bonus max HP.
- Shield Power's cap is now 50 + 10% of bonus max HP. Its attack bonus still scales with current shield and doubles above half of the cap.

### Player and weapons

- Health upgrades now add 20% of starting max HP per pick. Five picks take the standard player from 100 to 200 max HP.
- Cannon fires 0.75 shots/s for 26.25 DPS at starting player stats. Each shot deals 35 damage.
- Sprayer fires 1.04 volleys/s for up to 29.12 DPS at starting player stats if all seven 4-damage pellets hit. Both fire-rate buffs apply to the player only.

### Overworld spawns

| Enemy | Base cap | Growth per eligible player level-up | Ceiling |
| --- | ---: | ---: | ---: |
| Basic | 70 | +5 | 100 |
| Ranged | 30 | +3 | 50 |
| Dasher, Shielder, Sprayer, Cannoneer, Sniper | 5 each | +1.5 each | — |

- Advanced caps round cumulative growth down, giving 5 → 6 → 8 → 9 → 11. Cannoneers unlock at level 3, Sprayers at level 4, and Shielders at level 5. Dashers unlock after Structure 1. Snipers require Structure 1 and level 6.

### Structure waves

| Wave | Structure 1 (21 total) | Structure 2 (50 total) |
| --- | --- | --- |
| 1 | 4 Basic | 4 Basic, 4 Ranged, 2 Cannoneers, 2 Snipers, 2 Sprayers |
| 2 | 2 Basic, 1 Ranged, 1 Sprayer | 2 Dashers, 2 Snipers, 2 Sprayers, 2 Cannoneers |
| 3 | 3 Basic, 1 Sniper, 1 Cannoneer | 2 Shielders, 2 Snipers, 2 Sprayers, 2 Cannoneers |
| 4 | 1 Sniper, 1 Ranged, 1 Sprayer, 1 Shielder, 1 Cannoneer | 4 Dashers, 4 Snipers |
| 5 (final) | 2 Sprayers, 1 Dasher | 4 Ranged, 2 Shielders, 2 Cannoneers, 2 Dashers, 2 Snipers |

### Shockwave

- Minimum damage after distance falloff is 12 for base Shockwave and Bullet Clear, 25 for Epicenter, and 15 per wave for Aftershock.

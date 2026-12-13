# Animals (0.10.0)

## The list

`tools/gen_animals.py --write` builds the Animals lines of `data/peds.txt` and `src/models_default.inc` from
`tools/animal_models.txt` (every animal model in the Vice Viewer VI name list) and adds the Chinese names to
`data/locales/zh-CN.ini`. 310 models: Mammals 124, Birds 82, Fish 54, Reptiles 32, Crustaceans & Insects 11,
Amphibians 7; Land 150, Water 86, Sky 74 (0.9.2 had 94 under one Animals heading).

Model prefixes: `cra_` amphibians, `crb_` birds, `crc_` crustaceans, `crf_` fish, `cri_` insects and spiders, `crm_`
mammals, `crr_` reptiles, and the older `a_c_` ones. Names are `cr?_<species>_<variant>_<m|f>_<nn>`. A numbered
family with a gap (bald eagle `_00` and `_03`) gets the missing numbers too; the plugin checks every name in game
(IS_MODEL_A_PED) and hides the ones the game rejects, so the count in game can be lower.

The category is `Animals/<Class>/<Habitat>` and the 4th column `name=` is the shown name (peds::label). Habitat
comes from the class (fish water, birds sky) unless the species table overrides it (bats sky; alligators, otters and
most turtles water; chickens and other flightless birds land).

## Controls (src/animals.cpp)

As a player animal the game gives movement only. Kerosene drives the animal task set (RDR2's, present in GTA VI):

| Control | Call | Fallback |
|---|---|---|
| Attack (R / pad B) | Kerosene's: a pounce from up to reach + 4 / 3.5 / 1.6 m (3 frames of velocity, 3 m/s up), then the bite: APPLY_DAMAGE_TO_PED 90 / 45 / 10, PLAY_PAIN, a knock-back impulse | TASK_COMBAT_ANIMAL_CHARGE_PED for 0.7 s only for the bite clip, ended when the animal moves 1.2 m (chasing) |
| Jump (Space / pad A) | TASK_JUMP | 3-frame velocity hop if the ped didn't leave the ground |
| Call (E / pad X) | TASK_BARK (dogs), TASK_COMBAT_ANIMAL_WARN | PLAY_PAIN with nobody around |
| Fly (birds) | TASK_FLY_TO_COORD every 0.3 s toward the camera | notice: use Player > Noclip |
| Held still | SET_BLOCKING_OF_NON_TEMPORARY_EVENTS every second | moving > 1 m/s on the ground, no WASD / stick for 0.6 s: CLEAR_PED_TASKS, then CLEAR_PED_TASKS_IMMEDIATELY 0.6 s later |

On becoming one: the animal weapon item where weaponinfo has one (weapon_animal, _alligator, _bear, _cougar, _horse,
_shark, _snake; there is no GIVE_WEAPON_TO_PED, weapons are inventory items), a controls notice, and a notice when a
water animal isn't in the water (IS_ENTITY_IN_WATER). Nothing fires while the menu is open.

## Not known yet (check in game)

Every step logs an `animal:` line in ViceHook.log. To confirm:
- whether TASK_COMBAT_ANIMAL_CHARGE_PED plays a bite clip on the player's own ped in 0.7 s (the hit lands either way;
  `started chasing after the bite` means the AI tried to run after the ped);
- what moves an animal on its own (`moved on its own` / `kept moving` lines): 0.10.0's first build gave it the charge
  task from 7 m and never ended the call tasks, so it ran after peds and walked on after a bark;
- whether TASK_JUMP jumps a quadruped (`has no jump of its own: a hop instead` when the fallback ran);
- which species have a warn / bark sound;
- whether TASK_FLY_TO_COORD flies a player bird (`didn't take off` when ignored);
- whether the animal weapon item is accepted (the `became` line shows the weapon in its paws and the animal weapon asked for).
